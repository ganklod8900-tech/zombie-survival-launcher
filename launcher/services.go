package main

import (
	"archive/zip"
	"context"
	"debug/pe"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"time"
)

const launcherVersion = "0.29.1"

func cacheRoot(s Settings, base string) string {
	if s.CacheDir != "" {
		return s.CacheDir
	}
	return base
}
func prepareCache(dir, legacy string) error {
	if dir == "" || !filepath.IsAbs(dir) {
		return errors.New("Укажи абсолютный путь к кэшу")
	}
	marker := filepath.Join(dir, ".zs-cache.json")
	if b, e := os.ReadFile(marker); e == nil {
		if string(b) != "ZS launcher cache v1\n" {
			return errors.New("Неизвестная метка кэша")
		}
		return nil
	}
	if filepath.Clean(dir) != filepath.Clean(legacy) {
		for _, n := range []string{"openmp", "releases", "client-assets", "server-runtime"} {
			if _, e := os.Lstat(filepath.Join(dir, n)); !os.IsNotExist(e) {
				return errors.New("Выбери новую папку кэша без openmp и releases")
			}
		}
	}
	if e := os.MkdirAll(dir, 0700); e != nil {
		return e
	}
	return os.WriteFile(marker, []byte("ZS launcher cache v1\n"), 0600)
}
func clearCache(dir string) error {
	b, e := os.ReadFile(filepath.Join(dir, ".zs-cache.json"))
	if e != nil || string(b) != "ZS launcher cache v1\n" {
		return errors.New("Эта папка не является кэшем лаунчера")
	}
	for _, n := range []string{"openmp", "releases", "client-assets", "server-runtime"} {
		scanErr := filepath.WalkDir(filepath.Join(dir, n), func(p string, d os.DirEntry, e error) error {
			if os.IsNotExist(e) {
				return nil
			}
			if e != nil {
				return e
			}
			name := strings.ToLower(d.Name())
			if name == "gta_sa.exe" || name == "start.py" || name == "config.json" || strings.Contains(name, ".sqlite") || strings.HasSuffix(name, ".db") {
				return errors.New("В кэше найдены игра или сохранения. Очистка отменена")
			}
			return nil
		})
		if scanErr != nil {
			return scanErr
		}
	}
	for _, n := range []string{"openmp", "releases", "client-assets", "server-runtime"} {
		if e = os.RemoveAll(filepath.Join(dir, n)); e != nil {
			return e
		}
	}
	return nil
}
func validPE(file string) error {
	f, e := pe.Open(file)
	if e != nil {
		return fmt.Errorf("Компонент %s отсутствует или повреждён", filepath.Base(file))
	}
	defer f.Close()
	if f.FileHeader.Machine != pe.IMAGE_FILE_MACHINE_I386 && f.FileHeader.Machine != pe.IMAGE_FILE_MACHINE_AMD64 {
		return errors.New("Неподдерживаемый компонент Windows")
	}
	return nil
}
func clientComponents(game, local string) error {
	for _, p := range []string{filepath.Join(game, "samp.dll"), filepath.Join(local, "mp.open.launcher", "omp", "omp-client.dll")} {
		if e := validPE(p); e != nil {
			return e
		}
	}
	return nil
}
func startDetached(c *exec.Cmd) error {
	if e := c.Start(); e != nil {
		return e
	}
	go c.Wait()
	return nil
}

type releaseNews struct {
	Tag  string `json:"tag_name"`
	Body string `json:"body"`
	URL  string `json:"html_url"`
}

var newsMu sync.Mutex
var newsSaved string
var newsAt time.Time

func latestNews(ctx context.Context, force bool) (string, error) {
	newsMu.Lock()
	defer newsMu.Unlock()
	if !force && time.Since(newsAt) < 15*time.Minute {
		return newsSaved, nil
	}
	ctx, cancel := context.WithTimeout(ctx, 15*time.Second)
	defer cancel()
	req, e := http.NewRequestWithContext(ctx, "GET", "https://api.github.com/repos/ganklod8900-tech/zombie-survival-launcher/releases/latest", nil)
	if e != nil {
		return "", e
	}
	req.Header.Set("Accept", "application/vnd.github+json")
	req.Header.Set("User-Agent", "ZS-Launcher/"+launcherVersion)
	response, e := http.DefaultClient.Do(req)
	if e == nil {
		defer response.Body.Close()
		if response.StatusCode != 200 {
			e = fmt.Errorf("GitHub HTTP %d", response.StatusCode)
		} else {
			var r releaseNews
			b, readErr := io.ReadAll(io.LimitReader(response.Body, 65537))
			if readErr != nil {
				e = readErr
			} else if len(b) > 65536 {
				e = errors.New("Слишком длинные новости")
			} else if e = json.Unmarshal(b, &r); e == nil {
				if len(r.Body) > 8192 {
					r.Body = r.Body[:8192]
				}
				newsSaved = r.Tag + "\r\n" + strings.ReplaceAll(r.Body, "\n", "\r\n")
				newsAt = time.Now()
				return newsSaved, nil
			}
		}
	}
	if newsSaved != "" {
		return "Сохранённые новости (сеть недоступна):\r\n" + newsSaved, nil
	}
	return "", e
}

type diagnosticEvent struct {
	At   string `json:"at_utc"`
	Code string `json:"code"`
}

var diagnosticMu sync.Mutex
var diagnosticEvents []diagnosticEvent

func recordDiagnostic(code string) {
	diagnosticMu.Lock()
	defer diagnosticMu.Unlock()
	diagnosticEvents = append(diagnosticEvents, diagnosticEvent{time.Now().UTC().Format(time.RFC3339), code})
	if len(diagnosticEvents) > 30 {
		diagnosticEvents = diagnosticEvents[len(diagnosticEvents)-30:]
	}
}

type diagnostics struct {
	Events        []diagnosticEvent `json:"recent_events"`
	Version       string            `json:"launcher_version"`
	OS            string            `json:"os"`
	Arch          string            `json:"architecture"`
	GameOK        bool              `json:"game_ok"`
	ClientOK      bool              `json:"client_components_ok"`
	PublisherOK   bool              `json:"signed_server_cache_ok"`
	ClientCacheOK bool              `json:"official_launcher_hash_ok"`
	HostRunning   bool              `json:"host_running"`
	LastCode      string            `json:"last_operation_code"`
	Graphics      *graphicsReport   `json:"graphics,omitempty"`
}

func buildDiagnostics(s Settings, base string, source UpdateSource, hostRunning bool, code string) ([]byte, error) {
	root := cacheRoot(s, base)
	_, signedErr := cachedServer(filepath.Join(root, "releases"), source)
	diagnosticMu.Lock()
	events := append([]diagnosticEvent(nil), diagnosticEvents...)
	diagnosticMu.Unlock()
	report := diagnostics{Events: events, Version: launcherVersion, OS: runtime.GOOS, Arch: runtime.GOARCH, GameOK: validateGame(s.Game) == nil, ClientOK: clientComponents(s.Game, os.Getenv("LOCALAPPDATA")) == nil, PublisherOK: signedErr == nil, ClientCacheOK: hashMatches(filepath.Join(root, "openmp", "omp-launcher.exe"), clientSHA), HostRunning: hostRunning, LastCode: code, Graphics: readGraphicsReport(s.Game)}
	return json.MarshalIndent(report, "", "  ")
}
func exportDiagnostics(file string, s Settings, base string, source UpdateSource, hostRunning bool, code string) error {
	b, e := buildDiagnostics(s, base, source, hostRunning, code)
	if e != nil {
		return e
	}
	f, e := os.Create(file)
	if e != nil {
		return e
	}
	z := zip.NewWriter(f)
	w, e := z.Create("report.json")
	if e == nil {
		_, e = w.Write(b)
	}
	if closeErr := z.Close(); e == nil {
		e = closeErr
	}
	if closeErr := f.Close(); e == nil {
		e = closeErr
	}
	return e
}

func hashMatches(file, digest string) bool { h, e := hashFile(file); return e == nil && h == digest }

func diagnosticCode(e error) string {
	if e == nil {
		return "ok"
	}
	if errors.Is(e, context.Canceled) {
		return "canceled"
	}
	if errors.Is(e, context.DeadlineExceeded) {
		return "network_timeout"
	}
	var network interface{ Timeout() bool }
	if errors.As(e, &network) {
		return "network"
	}
	var pathError *os.PathError
	if errors.As(e, &pathError) {
		return "filesystem"
	}
	s := strings.ToLower(e.Error())
	if strings.Contains(s, "sha-256") || strings.Contains(s, "подпись") || strings.Contains(s, "контрольн") {
		return "integrity"
	}
	if strings.Contains(s, "http") || strings.Contains(s, "загруз") {
		return "download"
	}
	if strings.Contains(s, "python") || strings.Contains(s, "runtime") {
		return "host_setup"
	}
	if strings.Contains(s, "блокиров") || strings.Contains(s, "сохранен") || strings.Contains(s, "сервер") {
		return "host"
	}
	return "component"
}
