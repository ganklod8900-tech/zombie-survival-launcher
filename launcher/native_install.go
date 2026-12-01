package main

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

const nativeRuntimeURL = "https://github.com/openmultiplayer/open.mp/releases/download/v1.6.7.3218/open.mp-win-x86.zip"
const nativeRuntimeSHA = "db44b6cedc78e79fa4c7470ec81186ad9e880ad34529ae78fddfea70ec603223"

func hostExecutable() string {
	if runtime.GOOS == "windows" {
		return "omp-server.exe"
	}
	return "omp-server"
}
func regular(file string) bool { info, e := os.Lstat(file); return e == nil && info.Mode().IsRegular() }
func validateHostRoot(root string) error {
	if !filepath.IsAbs(root) {
		return errors.New("Выбери папку сервера")
	}
	for _, name := range []string{"config.json", "gamemodes/zs.amx", hostExecutable()} {
		if !regular(filepath.Join(root, name)) {
			return fmt.Errorf("Не найден %s. Нажми «Подготовить сервер»", name)
		}
	}
	return nil
}
func recognizeHost(root string) error {
	if !filepath.IsAbs(root) {
		return errors.New("Укажи абсолютный путь сервера")
	}
	entries, e := os.ReadDir(root)
	if os.IsNotExist(e) {
		return nil
	}
	if e != nil {
		return e
	}
	if len(entries) == 0 {
		return nil
	}
	if _, e = hostIdentity(root); e == nil {
		return nil
	}
	if regular(filepath.Join(root, "config.json")) && regular(filepath.Join(root, "schema.sql")) && regular(filepath.Join(root, "gamemodes/zs.amx")) {
		return nil
	}
	return errors.New("Выбери пустую папку или существующий сервер ZS")
}
func noLinkedParents(root, target string) error {
	rel, e := filepath.Rel(root, target)
	if e != nil {
		return e
	}
	if info, err := os.Lstat(root); err == nil && info.Mode()&os.ModeSymlink != 0 {
		return errors.New("Папка сервера не должна быть ссылкой")
	}
	current := root
	for _, part := range strings.Split(rel, string(filepath.Separator)) {
		current = filepath.Join(current, part)
		info, e := os.Lstat(current)
		if os.IsNotExist(e) {
			continue
		}
		if e != nil {
			return e
		}
		if info.Mode()&os.ModeSymlink != 0 {
			return errors.New("Ссылки в папке сервера не поддерживаются")
		}
	}
	return nil
}
func installGameBundle(root string, bundle []byte) error {
	z, e := zip.NewReader(bytes.NewReader(bundle), int64(len(bundle)))
	if e != nil {
		return e
	}
	if len(z.File) > 2048 {
		return errors.New("Слишком много файлов комплекта")
	}
	files := map[string][]byte{}
	var total uint64
	schemaOK := false
	for _, f := range z.File {
		if f.FileInfo().IsDir() {
			continue
		}
		if f.Mode()&os.ModeSymlink != 0 {
			return errors.New("Ссылка в комплекте")
		}
		if !strings.HasPrefix(f.Name, "zs-multiplayer/") {
			return errors.New("Неизвестный формат комплекта")
		}
		name, e := safeArchiveName(strings.TrimPrefix(f.Name, "zs-multiplayer/"))
		if e != nil {
			return e
		}
		if strings.HasPrefix(name, "scriptfiles/") && !terrainAssetName(name) {
			continue
		}
		if f.UncompressedSize64 > 8<<20 {
			return errors.New("Файл комплекта слишком велик")
		}
		total += f.UncompressedSize64
		if total > 128<<20 {
			return errors.New("Комплект слишком велик")
		}
		r, e := f.Open()
		if e != nil {
			return e
		}
		b, e := io.ReadAll(io.LimitReader(r, (8<<20)+1))
		r.Close()
		if e != nil {
			return e
		}
		if uint64(len(b)) != f.UncompressedSize64 {
			return errors.New("Повреждённый комплект")
		}
		if name == "schema.sql" {
			if sha256.Sum256(b) != sha256.Sum256([]byte(nativeSchema)) {
				return errors.New("Комплект требует другую версию лаунчера")
			}
			schemaOK = true
		}
		files[name] = b
	}
	if !schemaOK || len(files["gamemodes/zs.amx"]) == 0 || len(files["config.json"]) == 0 {
		return errors.New("Неполный комплект")
	}
	backupDir := filepath.Join(root, ".code-backup", time.Now().UTC().Format("20060102T150405.000000000"))
	for name, b := range files {
		target := filepath.Join(root, filepath.FromSlash(name))
		if e = noLinkedParents(root, target); e != nil {
			return e
		}
		if name == "config.json" && regular(target) {
			continue
		}
		old, e := os.ReadFile(target)
		if e == nil {
			if bytes.Equal(old, b) {
				continue
			}
			if e = atomicWrite(filepath.Join(backupDir, filepath.FromSlash(name)), old); e != nil {
				return e
			}
		} else if !os.IsNotExist(e) {
			return e
		}
		if e = atomicWrite(target, b); e != nil {
			return e
		}
	}
	return nil
}
func installRuntimeZip(root, file string) error {
	z, e := zip.OpenReader(file)
	if e != nil {
		return e
	}
	defer z.Close()
	stage, e := os.MkdirTemp(root, ".runtime-*")
	if e != nil {
		return e
	}
	defer os.RemoveAll(stage)
	files := []string{}
	var total uint64
	for _, f := range z.File {
		if f.FileInfo().IsDir() {
			continue
		}
		raw := strings.ReplaceAll(f.Name, "\\", "/")
		if strings.HasPrefix(strings.ToLower(raw), "server/") {
			raw = raw[7:]
		}
		name, e := safeArchiveName(raw)
		if e != nil {
			return e
		}
		lower := strings.ToLower(name)
		allowed := lower == "omp-server.exe" || (!strings.Contains(lower, "/") && strings.HasSuffix(lower, ".dll")) || (strings.HasPrefix(lower, "components/") && strings.HasSuffix(lower, ".dll"))
		if !allowed {
			continue
		}
		if f.Mode()&os.ModeSymlink != 0 || f.UncompressedSize64 > 128<<20 {
			return errors.New("Недопустимый файл runtime")
		}
		total += f.UncompressedSize64
		if total > 512<<20 {
			return errors.New("Runtime слишком велик")
		}
		r, e := f.Open()
		if e != nil {
			return e
		}
		b, e := io.ReadAll(io.LimitReader(r, (128<<20)+1))
		r.Close()
		if e != nil {
			return e
		}
		if uint64(len(b)) != f.UncompressedSize64 {
			return errors.New("Повреждённый runtime")
		}
		if e = atomicWrite(filepath.Join(stage, filepath.FromSlash(name)), b); e != nil {
			return e
		}
		files = append(files, name)
	}
	if !regular(filepath.Join(stage, "omp-server.exe")) {
		return errors.New("В архиве нет сервера Windows")
	}
	for _, name := range files {
		target := filepath.Join(root, filepath.FromSlash(name))
		if e = noLinkedParents(root, target); e != nil {
			return e
		}
		if e = os.MkdirAll(filepath.Dir(target), 0700); e != nil {
			return e
		}
		if e = replaceFile(filepath.Join(stage, filepath.FromSlash(name)), target); e != nil {
			return e
		}
	}
	return nil
}
func prepareNativeHost(ctx context.Context, root string, bundle []byte, cache string, port int, friends bool, progress func(string)) error {
	if regular(filepath.Join(root, "scriptfiles", "restore.pending")) {
		return errors.New("Сначала заверши восстановление сохранения")
	}
	if e := recognizeHost(root); e != nil {
		return e
	}
	if e := os.MkdirAll(root, 0700); e != nil {
		return e
	}
	lock, e := acquireHostLock(savePath(root))
	if e != nil {
		return e
	}
	defer lock.Close()
	identity, e := hostIdentity(root)
	if e != nil {
		id, e := randomHex(32)
		if e != nil {
			return e
		}
		identity = HostIdentity{ID: id, Version: "0.0.0"}
		b, _ := json.Marshal(identity)
		if e = atomicWrite(filepath.Join(root, ".zs-host.json"), b); e != nil {
			return e
		}
	}
	if versionGreater(identity.Version, launcherVersion) {
		return errors.New("Обнови лаунчер: этот сервер создан более новой версией")
	}
	if regular(savePath(root)) {
		db, e := openSave(ctx, savePath(root), true)
		if e != nil {
			return e
		}
		var version int
		e = db.QueryRowContext(ctx, "PRAGMA user_version;").Scan(&version)
		db.Close()
		if e != nil {
			return e
		}
		if version > nativeSchemaVersion {
			return errors.New("Этот сервер новее лаунчера")
		}
	}
	progress("Устанавливаю серверный мод…")
	if e = installGameBundle(root, bundle); e != nil {
		return e
	}
	for _, dir := range []string{"models", "npcmodes", "filterscripts", "scriptfiles"} {
		if e = os.MkdirAll(filepath.Join(root, dir), 0700); e != nil {
			return e
		}
	}
	if !regular(filepath.Join(root, hostExecutable())) {
		if runtime.GOOS != "windows" {
			return errors.New("Автоматическая загрузка runtime предназначена для Windows")
		}
		archive := filepath.Join(cache, "server-runtime", "open.mp-win-x86.zip")
		progress("Загружаю официальный open.mp для сервера…")
		if e = download(ctx, nativeRuntimeURL, nativeRuntimeSHA, archive, progress); e != nil {
			return e
		}
		if e = installRuntimeZip(root, archive); e != nil {
			return e
		}
	}
	progress("Проверяю сохранения и настраиваю сервер…")
	if e = initializeSave(ctx, root); e != nil {
		return e
	}
	if e = configureHost(root, port, friends); e != nil {
		return e
	}
	identity.Version = launcherVersion
	b, _ := json.MarshalIndent(identity, "", "  ")
	if e = atomicWrite(filepath.Join(root, ".zs-host.json"), b); e != nil {
		return e
	}
	return validateHostRoot(root)
}

func versionGreater(a, b string) bool {
	var ax, ay, az, bx, by, bz int
	if _, e := fmt.Sscanf(a, "%d.%d.%d", &ax, &ay, &az); e != nil {
		return false
	}
	if _, e := fmt.Sscanf(b, "%d.%d.%d", &bx, &by, &bz); e != nil {
		return false
	}
	if ax != bx {
		return ax > bx
	}
	if ay != by {
		return ay > by
	}
	return az > bz
}

// Only immutable height chunks may be replaced inside the save directory.
func terrainAssetName(name string) bool {
	const prefix = "scriptfiles/zs_terrain/"
	if !strings.HasPrefix(name, prefix) {
		return false
	}
	tail := strings.TrimPrefix(name, prefix)
	if len(tail) != 6 || tail[2:] != ".bin" || tail[0] < '0' || tail[0] > '3' || tail[1] < '0' || tail[1] > '9' {
		return false
	}
	return int(tail[0]-'0')*10+int(tail[1]-'0') < 36
}
