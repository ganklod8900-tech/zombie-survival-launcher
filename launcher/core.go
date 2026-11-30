package main

import (
	"archive/zip"
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"os"
	"path"
	"path/filepath"
	"regexp"
	"strings"
	"time"
)

const clientURL = "https://github.com/openmultiplayer/launcher/releases/download/v1.7.0/omp-launcher.exe"
const clientSHA = "8a877b1062972bb28302f3354dbf4428779d593f56014e35928062becf430daa"
const maxGameBytes uint64 = 12 << 30

type contextReader struct {
	ctx    context.Context
	reader io.Reader
}

func (r contextReader) Read(b []byte) (int, error) {
	if e := r.ctx.Err(); e != nil {
		return 0, e
	}
	return r.reader.Read(b)
}

type Settings struct {
	Game string `json:"game"`
	Host string `json:"host"`
	Port string `json:"port"`
	Name string `json:"nickname"`
}

func defaults() Settings { return Settings{Host: "127.0.0.1", Port: "7777", Name: "Your_Name"} }
func loadSettings(file string) Settings {
	s := defaults()
	b, e := os.ReadFile(file)
	if e == nil {
		if json.Unmarshal(b, &s) != nil {
			return defaults()
		}
	}
	return s
}
func saveSettings(file string, s Settings) error {
	b, e := json.MarshalIndent(s, "", "  ")
	if e != nil {
		return e
	}
	if e = os.MkdirAll(filepath.Dir(file), 0700); e != nil {
		return e
	}
	temp, e := os.CreateTemp(filepath.Dir(file), "settings-*.tmp")
	if e != nil {
		return e
	}
	name := temp.Name()
	defer os.Remove(name)
	if _, e = temp.Write(b); e == nil {
		e = temp.Sync()
	}
	if ce := temp.Close(); e == nil {
		e = ce
	}
	if e != nil {
		return e
	}
	return replaceFile(name, file)
}
func validateGame(dir string) error {
	for _, name := range []string{"gta_sa.exe", "data/gta.dat", "models/gta3.img"} {
		info, e := os.Stat(filepath.Join(dir, filepath.FromSlash(name)))
		if e != nil || info.IsDir() {
			return fmt.Errorf("Не найдена классическая GTA SA: %s", name)
		}
	}
	for _, name := range []string{"moonloader", "CLEO", "modloader", "moonloader.asi", "cleo.asi"} {
		if _, e := os.Stat(filepath.Join(dir, name)); e == nil {
			return fmt.Errorf("В копии обнаружен %s. Для кооператива выбери чистую копию игры", name)
		}
	}
	f, e := os.Open(filepath.Join(dir, "gta_sa.exe"))
	if e != nil {
		return e
	}
	defer f.Close()
	var sig [2]byte
	if _, e = io.ReadFull(f, sig[:]); e != nil || string(sig[:]) != "MZ" {
		return errors.New("gta_sa.exe не является Windows-программой")
	}
	return nil
}
func launchArgs(s Settings, password string) ([]string, error) {
	if e := validateGame(s.Game); e != nil {
		return nil, e
	}
	if !regexp.MustCompile(`^[A-Za-z0-9_]{3,24}$`).MatchString(s.Name) {
		return nil, errors.New("Ник: 3–24 латинских буквы, цифры или _")
	}
	if len(s.Host) == 0 || len(s.Host) > 253 {
		return nil, errors.New("Укажи IPv4 или DNS-имя сервера")
	}
	if ip := net.ParseIP(s.Host); ip != nil {
		if ip.To4() == nil {
			return nil, errors.New("Для этого клиента укажи IPv4, не IPv6")
		}
	} else {
		for _, label := range strings.Split(s.Host, ".") {
			if !regexp.MustCompile(`^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?$`).MatchString(label) {
				return nil, errors.New("Некорректный адрес сервера")
			}
		}
	}
	var port int
	if _, e := fmt.Sscanf(s.Port, "%d", &port); e != nil || port < 1 || port > 65535 || fmt.Sprint(port) != s.Port {
		return nil, errors.New("Порт должен быть числом от 1 до 65535")
	}
	if strings.ContainsAny(password, "\x00\r\n") {
		return nil, errors.New("В пароле есть недопустимые символы")
	}
	a := []string{"--host", s.Host, "--port", s.Port, "--name", s.Name, "--gamepath", s.Game}
	if password != "" {
		a = append(a, "--password", password)
	}
	return a, nil
}
func hashFile(file string) (string, error) {
	f, e := os.Open(file)
	if e != nil {
		return "", e
	}
	defer f.Close()
	h := sha256.New()
	_, e = io.Copy(h, f)
	return hex.EncodeToString(h.Sum(nil)), e
}
func download(ctx context.Context, url, digest, destination string, progress func(string)) error {
	if h, e := hashFile(destination); e == nil && h == digest {
		return nil
	}
	if !strings.HasPrefix(url, "https://") {
		return errors.New("Загрузка разрешена только по HTTPS")
	}
	if e := os.MkdirAll(filepath.Dir(destination), 0700); e != nil {
		return e
	}
	tmp, e := os.CreateTemp(filepath.Dir(destination), "download-*.partial")
	if e != nil {
		return e
	}
	defer os.Remove(tmp.Name())
	client := &http.Client{Timeout: 10 * time.Minute, CheckRedirect: func(r *http.Request, via []*http.Request) error {
		if r.URL.Scheme != "https" || len(via) > 10 {
			return errors.New("Недопустимое перенаправление")
		}
		return nil
	}}
	req, e := http.NewRequestWithContext(ctx, "GET", url, nil)
	if e != nil {
		tmp.Close()
		return e
	}
	req.Header.Set("User-Agent", "ZS-Coop-Launcher/1.0")
	resp, e := client.Do(req)
	if e != nil {
		tmp.Close()
		return e
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		tmp.Close()
		return fmt.Errorf("Сервер загрузки: HTTP %d", resp.StatusCode)
	}
	h := sha256.New()
	buf := make([]byte, 128*1024)
	var total int64
	last := time.Now()
	for {
		n, re := resp.Body.Read(buf)
		if n > 0 {
			total += int64(n)
			if total > 150<<20 {
				tmp.Close()
				return errors.New("Файл превышает лимит 150 МБ")
			}
			if _, e = tmp.Write(buf[:n]); e != nil {
				tmp.Close()
				return e
			}
			h.Write(buf[:n])
			if time.Since(last) > time.Second {
				progress(fmt.Sprintf("Загрузка клиента: %d МБ", total>>20))
				last = time.Now()
			}
		}
		if re == io.EOF {
			break
		}
		if re != nil {
			tmp.Close()
			return re
		}
	}
	if hex.EncodeToString(h.Sum(nil)) != digest {
		tmp.Close()
		return errors.New("SHA-256 не совпал. Файл не будет запущен")
	}
	if e = tmp.Sync(); e != nil {
		tmp.Close()
		return e
	}
	if e = tmp.Close(); e != nil {
		return e
	}
	return replaceFile(tmp.Name(), destination)
}
func safeArchiveName(name string) (string, error) {
	name = strings.ReplaceAll(name, "\\", "/")
	if name == "" || strings.HasPrefix(name, "/") || strings.ContainsAny(name, ":\x00") {
		return "", errors.New("Недопустимый путь в ZIP")
	}
	for _, part := range strings.Split(strings.TrimSuffix(name, "/"), "/") {
		if part == ".." || part == "." || part == "" || strings.TrimRight(part, " .") != part {
			return "", errors.New("Небезопасный путь в ZIP")
		}
		base := strings.ToUpper(strings.SplitN(part, ".", 2)[0])
		if base == "CON" || base == "PRN" || base == "AUX" || base == "NUL" || regexp.MustCompile(`^(COM|LPT)[1-9]$`).MatchString(base) {
			return "", errors.New("Служебное имя Windows в ZIP")
		}
	}
	return path.Clean(name), nil
}
func installGame(ctx context.Context, archive, versions string, progress func(string)) (string, error) {
	z, e := zip.OpenReader(archive)
	if e != nil {
		return "", e
	}
	defer z.Close()
	if len(z.File) > 100000 {
		return "", errors.New("Слишком много файлов в архиве")
	}
	var total uint64
	seen := map[string]bool{}
	roots := []string{}
	for _, f := range z.File {
		name, e := safeArchiveName(f.Name)
		if e != nil {
			return "", e
		}
		if f.Mode()&os.ModeSymlink != 0 {
			return "", errors.New("Ссылки в ZIP не поддерживаются")
		}
		if f.FileInfo().IsDir() {
			continue
		}
		key := strings.ToLower(name)
		if seen[key] {
			return "", errors.New("В ZIP повторяются имена файлов")
		}
		seen[key] = true
		if f.UncompressedSize64 > maxGameBytes-total {
			return "", errors.New("Архив больше 12 ГБ")
		}
		total += f.UncompressedSize64
		if strings.EqualFold(path.Base(name), "gta_sa.exe") {
			roots = append(roots, path.Dir(name))
		}
	}
	if len(roots) != 1 {
		return "", errors.New("В ZIP должна быть ровно одна копия классической GTA SA с gta_sa.exe")
	}
	if e = os.MkdirAll(versions, 0700); e != nil {
		return "", e
	}
	stage, e := os.MkdirTemp(versions, ".install-")
	if e != nil {
		return "", e
	}
	defer os.RemoveAll(stage)
	var copied uint64
	last := time.Now()
	for _, f := range z.File {
		if e = ctx.Err(); e != nil {
			return "", e
		}
		name, _ := safeArchiveName(f.Name)
		target := filepath.Join(stage, filepath.FromSlash(name))
		if f.FileInfo().IsDir() {
			if e = os.MkdirAll(target, 0755); e != nil {
				return "", e
			}
			continue
		}
		if e = os.MkdirAll(filepath.Dir(target), 0755); e != nil {
			return "", e
		}
		src, e := f.Open()
		if e != nil {
			return "", e
		}
		dst, e := os.OpenFile(target, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0644)
		if e != nil {
			src.Close()
			return "", e
		}
		n, e := io.Copy(dst, contextReader{ctx: ctx, reader: io.LimitReader(src, int64(f.UncompressedSize64)+1)})
		src.Close()
		ce := dst.Close()
		if e != nil {
			return "", e
		}
		if ce != nil {
			return "", ce
		}
		if uint64(n) != f.UncompressedSize64 {
			return "", errors.New("Размер файла в ZIP не совпал")
		}
		copied += uint64(n)
		if time.Since(last) > time.Second {
			progress(fmt.Sprintf("Установка GTA: %d / %d МБ", copied>>20, total>>20))
			last = time.Now()
		}
	}
	game := filepath.Join(stage, filepath.FromSlash(roots[0]))
	if e = validateGame(game); e != nil {
		return "", e
	}
	final := filepath.Join(versions, fmt.Sprintf("GTA-SA-%d", time.Now().UnixNano()))
	if e = os.Rename(stage, final); e != nil {
		return "", e
	}
	return filepath.Join(final, filepath.FromSlash(roots[0])), nil
}

func validateInstaller(file string) error {
	if !strings.EqualFold(filepath.Ext(file), ".exe") {
		return errors.New("Выбери локальный установщик .exe")
	}
	f, e := os.Open(file)
	if e != nil {
		return e
	}
	defer f.Close()
	var b [2]byte
	if _, e = io.ReadFull(f, b[:]); e != nil || string(b[:]) != "MZ" {
		return errors.New("Файл не является Windows-установщиком")
	}
	return nil
}
