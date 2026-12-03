package main

import (
	"context"
	"crypto/ed25519"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"time"
)

type Release struct {
	MinimumLauncher string `json:"minimum_launcher,omitempty"`
	Schema          int    `json:"schema"`
	Version         string `json:"version"`
	ServerURL       string `json:"server_url"`
	ServerSHA       string `json:"server_sha256"`
}
type UpdateSource struct {
	URL       string `json:"updates_url"`
	PublicKey string `json:"updates_key"`
}

func readSource(file string) (UpdateSource, error) {
	var s UpdateSource
	b, e := os.ReadFile(file)
	if os.IsNotExist(e) {
		return s, nil
	}
	if e != nil {
		return s, e
	}
	e = json.Unmarshal(b, &s)
	return s, e
}
func verifyPublisherSignature(raw, sig []byte, key string) error {
	pub, e := base64.StdEncoding.DecodeString(key)
	if e != nil || len(pub) != ed25519.PublicKeySize {
		return errors.New("Неверный публичный ключ обновлений")
	}
	signature, e := base64.StdEncoding.DecodeString(strings.TrimSpace(string(sig)))
	if e != nil || len(signature) != ed25519.SignatureSize || !ed25519.Verify(pub, raw, signature) {
		return errors.New("Подпись обновления не совпала; файлы не установлены")
	}
	return nil
}
func verifyRelease(raw, sig []byte, key string) (Release, error) {
	var out Release
	if err := verifyPublisherSignature(raw, sig, key); err != nil {
		return out, err
	}
	decoder := json.NewDecoder(strings.NewReader(string(raw)))
	decoder.DisallowUnknownFields()
	if e := decoder.Decode(&out); e != nil {
		return out, e
	}
	if e := decoder.Decode(new(any)); e != io.EOF {
		return out, errors.New("Лишние данные в манифесте")
	}
	h, e := hex.DecodeString(out.ServerSHA)
	if out.Schema != 1 || !regexp.MustCompile(`^[A-Za-z0-9._-]{1,64}$`).MatchString(out.Version) || e != nil || len(h) != 32 || out.ServerSHA != strings.ToLower(out.ServerSHA) || !strings.HasPrefix(out.ServerURL, "https://") {
		return out, errors.New("Некорректный формат обновления")
	}
	if out.MinimumLauncher != "" && !launcherMeetsMinimum(launcherVersion, out.MinimumLauncher) {
		return out, fmt.Errorf("Для этого пакета нужен лаунчер %s или новее. Скачай новый EXE из Releases", out.MinimumLauncher)
	}
	return out, nil
}
func launcherMeetsMinimum(have, want string) bool {
	if !regexp.MustCompile(`^\d{1,6}\.\d{1,6}\.\d{1,6}$`).MatchString(want) {
		return false
	}
	a, b := strings.Split(have, "."), strings.Split(want, ".")
	if len(a) != 3 {
		return false
	}
	for i := 0; i < 3; i++ {
		x, e := strconv.Atoi(a[i])
		y, f := strconv.Atoi(b[i])
		if e != nil || f != nil {
			return false
		}
		if x != y {
			return x > y
		}
	}
	return true
}
func fetchSmall(ctx context.Context, url string, limit int64) ([]byte, error) {
	if !strings.HasPrefix(url, "https://") {
		return nil, errors.New("Источник обновлений должен использовать HTTPS")
	}
	client := http.Client{Timeout: 30 * time.Second, CheckRedirect: func(r *http.Request, v []*http.Request) error {
		if r.URL.Scheme != "https" || len(v) > 10 {
			return errors.New("Недопустимое перенаправление")
		}
		return nil
	}}
	request, e := http.NewRequestWithContext(ctx, "GET", url, nil)
	if e != nil {
		return nil, e
	}
	response, e := client.Do(request)
	if e != nil {
		return nil, e
	}
	defer response.Body.Close()
	if response.StatusCode != 200 {
		return nil, fmt.Errorf("Источник обновлений: HTTP %d", response.StatusCode)
	}
	b, e := io.ReadAll(io.LimitReader(response.Body, limit+1))
	if e != nil {
		return nil, e
	}
	if int64(len(b)) > limit {
		return nil, errors.New("Ответ обновлений слишком велик")
	}
	return b, nil
}
func syncRelease(ctx context.Context, source UpdateSource, cache string, progress func(string)) (string, error) {
	if source.URL == "" {
		return "", nil
	}
	raw, e := fetchSmall(ctx, source.URL, 16<<10)
	if e != nil {
		return "", e
	}
	sig, e := fetchSmall(ctx, source.URL+".sig", 256)
	if e != nil {
		return "", e
	}
	release, e := verifyRelease(raw, sig, source.PublicKey)
	if e != nil {
		return "", e
	}
	folder := filepath.Join(cache, release.ServerSHA)
	if e = os.MkdirAll(folder, 0700); e != nil {
		return "", e
	}
	bundle := filepath.Join(folder, "zs-server.zip")
	progress("Загрузка файлов сервера мода " + release.Version)
	if e = download(ctx, release.ServerURL, release.ServerSHA, bundle, progress); e != nil {
		return "", e
	}
	// Persist a complete release as one pointer, after verification and download.
	data, _ := json.Marshal(struct {
		Manifest  string `json:"manifest"`
		Signature string `json:"signature"`
	}{base64.StdEncoding.EncodeToString(raw), string(sig)})
	temp, e := os.CreateTemp(cache, "release-*.tmp")
	if e != nil {
		return "", e
	}
	name := temp.Name()
	defer os.Remove(name)
	if _, e = temp.Write(data); e == nil {
		e = temp.Sync()
	}
	closeErr := temp.Close()
	if e == nil {
		e = closeErr
	}
	if e != nil {
		return "", e
	}
	if e = replaceFile(name, filepath.Join(cache, "active.json")); e != nil {
		return "", e
	}
	return release.Version, nil
}
func cachedServer(cache string, source UpdateSource) ([]byte, error) {
	_, data, err := cachedServerRelease(cache, source)
	return data, err
}
func cachedServerRelease(cache string, source UpdateSource) (Release, []byte, error) {
	b, e := os.ReadFile(filepath.Join(cache, "active.json"))
	if e != nil {
		return Release{}, nil, e
	}
	var active struct {
		Manifest  string `json:"manifest"`
		Signature string `json:"signature"`
	}
	if e = json.Unmarshal(b, &active); e != nil {
		return Release{}, nil, e
	}
	raw, e := base64.StdEncoding.DecodeString(active.Manifest)
	if e != nil {
		return Release{}, nil, e
	}
	release, e := verifyRelease(raw, []byte(active.Signature), source.PublicKey)
	if e != nil {
		return Release{}, nil, e
	}
	file := filepath.Join(cache, release.ServerSHA, "zs-server.zip")
	h, e := hashFile(file)
	if e != nil {
		return Release{}, nil, e
	}
	if h != release.ServerSHA {
		return Release{}, nil, errors.New("Сохранённый пакет повреждён")
	}
	data, err := os.ReadFile(file)
	return release, data, err
}
