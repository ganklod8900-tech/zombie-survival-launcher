package main

import (
	"context"
	"crypto/sha256"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"github.com/bodgit/sevenzip"
	"io"
	"os"
	"path/filepath"
	"time"
)

const clientArchiveURL = "https://assets.open.mp/samp_clients.7z"
const clientArchiveSHA = "0f9d3b9729788aec3e01e44fd904d4b1cf339866e400f992addea7cec046d1c2"
const ompPluginURL = "https://assets.open.mp/omp-client-7.dll"
const ompPluginSHA = "6c73f390a4935d03dd0c4fb15da58a573954121fe7d30924d2ac951db499b7ab"

//go:embed assets/client-files.json
var clientAssetsJSON []byte

type clientAsset struct {
	ArchivePath string `json:"archive_path"`
	Target      string `json:"target"`
	SHA         string `json:"sha256"`
	Size        int64  `json:"size"`
}

func clientAssets() ([]clientAsset, error) {
	var files []clientAsset
	e := json.Unmarshal(clientAssetsJSON, &files)
	return files, e
}
func nativeClientReady(game, local string) bool {
	files, e := clientAssets()
	if e != nil {
		return false
	}
	for _, f := range files {
		if !hashMatches(filepath.Join(game, filepath.FromSlash(f.Target)), f.SHA) {
			return false
		}
	}
	return hashMatches(filepath.Join(local, "mp.open.launcher", "omp", "omp-client.dll"), ompPluginSHA)
}
func installClientArchive(ctx context.Context, game, archive string) error {
	if !hashMatches(archive, clientArchiveSHA) {
		return errors.New("Архив клиента не прошёл проверку SHA-256")
	}
	if e := validateGame(game); e != nil {
		return e
	}
	files, e := clientAssets()
	if e != nil {
		return e
	}
	wanted := map[string]clientAsset{}
	for _, f := range files {
		wanted[f.ArchivePath] = f
	}
	stage, e := os.MkdirTemp(game, ".zs-client-stage-")
	if e != nil {
		return fmt.Errorf("Нет доступа к папке GTA. Выбери копию в C:\\Games: %w", e)
	}
	defer os.RemoveAll(stage)
	z, e := sevenzip.OpenReader(archive)
	if e != nil {
		return e
	}
	defer z.Close()
	found := 0
	for _, f := range z.File {
		info, ok := wanted[f.Name]
		if !ok {
			continue
		}
		if e = ctx.Err(); e != nil {
			return e
		}
		name, e := safeArchiveName(info.Target)
		if e != nil {
			return e
		}
		if int64(f.UncompressedSize) != info.Size {
			return errors.New("Не совпадает размер компонента клиента")
		}
		target := filepath.Join(stage, filepath.FromSlash(name))
		if e = os.MkdirAll(filepath.Dir(target), 0700); e != nil {
			return e
		}
		input, e := f.Open()
		if e != nil {
			return e
		}
		output, e := os.OpenFile(target, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
		if e != nil {
			input.Close()
			return e
		}
		hash := sha256.New()
		n, copyErr := io.Copy(io.MultiWriter(output, hash), io.LimitReader(contextReader{ctx: ctx, reader: input}, info.Size+1))
		input.Close()
		syncErr := output.Sync()
		closeErr := output.Close()
		if copyErr != nil {
			return copyErr
		}
		if syncErr != nil {
			return syncErr
		}
		if closeErr != nil {
			return closeErr
		}
		if n != info.Size || hex.EncodeToString(hash.Sum(nil)) != info.SHA {
			return errors.New("Компонент клиента повреждён")
		}
		found++
	}
	if found != len(files) {
		return errors.New("В архиве не хватает компонентов клиента")
	}
	backup := filepath.Join(game, ".zs-client-backup", time.Now().UTC().Format("20060102T150405.000000000"))
	for _, f := range files {
		if e = ctx.Err(); e != nil {
			return e
		}
		target := filepath.Join(game, filepath.FromSlash(f.Target))
		if e = noLinkedParents(game, target); e != nil {
			return e
		}
		if hashMatches(target, f.SHA) {
			continue
		}
		if old, err := os.ReadFile(target); err == nil {
			if e = atomicWrite(filepath.Join(backup, filepath.FromSlash(f.Target)), old); e != nil {
				return e
			}
		} else if !os.IsNotExist(err) {
			return err
		}
		if e = os.MkdirAll(filepath.Dir(target), 0700); e != nil {
			return e
		}
		if e = replaceFile(filepath.Join(stage, filepath.FromSlash(f.Target)), target); e != nil {
			return e
		}
	}
	return nil
}
func ensureNativeClient(ctx context.Context, s Settings, local, cache string, progress func(string)) error {
	if nativeClientReady(s.Game, local) {
		return nil
	}
	archive := filepath.Join(cache, "client-assets", "samp_clients.7z")
	progress("Устанавливаю сетевой клиент и игровые ресурсы…")
	if e := download(ctx, clientArchiveURL, clientArchiveSHA, archive, progress); e != nil {
		return e
	}
	if e := installClientArchive(ctx, s.Game, archive); e != nil {
		return e
	}
	plugin := filepath.Join(local, "mp.open.launcher", "omp", "omp-client.dll")
	if !hashMatches(plugin, ompPluginSHA) {
		cached := filepath.Join(cache, "client-assets", "omp-client-7.dll")
		if e := download(ctx, ompPluginURL, ompPluginSHA, cached, progress); e != nil {
			return e
		}
		if old, e := os.ReadFile(plugin); e == nil {
			if e = atomicWrite(plugin+".previous", old); e != nil {
				return e
			}
		}
		b, e := os.ReadFile(cached)
		if e != nil {
			return e
		}
		if e = atomicWrite(plugin, b); e != nil {
			return e
		}
	}
	if !nativeClientReady(s.Game, local) {
		return errors.New("Установка клиента не завершилась. Повтори «Играть»")
	}
	return nil
}
