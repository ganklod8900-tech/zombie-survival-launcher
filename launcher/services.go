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

const launcherVersion = "0.5.0"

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
		for _, n := range []string{"openmp", "releases"} {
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
	for _, n := range []string{"openmp", "releases"} {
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
	for _, n := range []string{"openmp", "releases"} {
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
}

func exportDiagnostics(file string, s Settings, base string, source UpdateSource, hostRunning bool, code string) error {
	root := cacheRoot(s, base)
	_, signedErr := cachedServer(filepath.Join(root, "releases"), source)
	diagnosticMu.Lock()
	events := append([]diagnosticEvent(nil), diagnosticEvents...)
	diagnosticMu.Unlock()
	report := diagnostics{Events: events, Version: launcherVersion, OS: runtime.GOOS, Arch: runtime.GOARCH, GameOK: validateGame(s.Game) == nil, ClientOK: clientComponents(s.Game, os.Getenv("LOCALAPPDATA")) == nil, PublisherOK: signedErr == nil, ClientCacheOK: hashMatches(filepath.Join(root, "openmp", "omp-launcher.exe"), clientSHA), HostRunning: hostRunning, LastCode: code}
	b, e := json.MarshalIndent(report, "", "  ")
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

type HostController struct {
	mu    sync.Mutex
	cmd   *exec.Cmd
	input io.WriteCloser
	done  chan struct{}
	last  error
}

func pythonCommand(ctx context.Context, root, script string, args ...string) (*exec.Cmd, error) {
	names := []string{"python3", "python"}
	if runtime.GOOS == "windows" {
		names = []string{"py", "python"}
	}
	for _, name := range names {
		p, e := exec.LookPath(name)
		if e != nil {
			continue
		}
		prefix := []string{}
		if name == "py" {
			prefix = []string{"-3"}
		}
		probeCtx, cancel := context.WithTimeout(ctx, 3*time.Second)
		test := exec.CommandContext(probeCtx, p, append(prefix, "-c", "import sys;sys.exit(0 if sys.version_info >= (3,11) else 1)")...)
		hideConsole(test)
		e = test.Run()
		cancel()
		if e != nil {
			continue
		}
		arguments := append(append(prefix, script), args...)
		c := exec.Command(p, arguments...)
		c.Dir = root
		hideConsole(c)
		return c, nil
	}
	return nil, errors.New("Установи Python 3.11 или новее с python.org")
}
func validateHostRoot(root string) error {
	if !filepath.IsAbs(root) {
		return errors.New("Выбери папку сервера")
	}
	executable := "omp-server"
	if runtime.GOOS == "windows" {
		executable += ".exe"
	}
	for _, name := range []string{"start.py", "manage.py", "config.json", "gamemodes/zs.amx", executable} {
		info, e := os.Stat(filepath.Join(root, name))
		if e != nil || !info.Mode().IsRegular() {
			return fmt.Errorf("В папке сервера нет %s; распакуй комплект и установи runtime по README", name)
		}
	}
	return nil
}
func (h *HostController) Running() bool { h.mu.Lock(); defer h.mu.Unlock(); return h.cmd != nil }
func (h *HostController) Start(ctx context.Context, root string) error {
	h.mu.Lock()
	if h.cmd != nil {
		h.mu.Unlock()
		return errors.New("Сервер уже запущен")
	}
	if e := validateHostRoot(root); e != nil {
		h.mu.Unlock()
		return e
	}
	c, e := pythonCommand(ctx, root, "start.py", "--controlled")
	if e != nil {
		h.mu.Unlock()
		return e
	}
	input, e := c.StdinPipe()
	if e != nil {
		h.mu.Unlock()
		return e
	}
	if e = c.Start(); e != nil {
		input.Close()
		h.mu.Unlock()
		return e
	}
	h.last = nil
	h.cmd = c
	h.input = input
	h.done = make(chan struct{})
	done := h.done
	h.mu.Unlock()
	go func() {
		err := c.Wait()
		input.Close()
		h.mu.Lock()
		h.last = err
		h.cmd = nil
		h.input = nil
		close(done)
		h.mu.Unlock()
	}()
	select {
	case <-done:
		return errors.New("Сервер завершился при старте. Проверь его config.json и runtime")
	case <-time.After(time.Second):
		return nil
	}
}
func (h *HostController) Stop(ctx context.Context) error {
	h.mu.Lock()
	if h.cmd == nil {
		h.mu.Unlock()
		return errors.New("Сервер уже остановлен")
	}
	input, done := h.input, h.done
	h.mu.Unlock()
	if _, e := io.WriteString(input, "stop\n"); e != nil {
		return e
	}
	timer := time.NewTimer(30 * time.Second)
	defer timer.Stop()
	select {
	case <-done:
		h.mu.Lock()
		e := h.last
		h.mu.Unlock()
		if e != nil {
			return errors.New("Сервер завершился с ошибкой; проверь локальные журналы")
		}
		return nil
	case <-ctx.Done():
		return ctx.Err()
	case <-timer.C:
		return errors.New("Сервер ещё сохраняется. Подожди и проверь статус; принудительная остановка не выполнялась")
	}
}
func (h *HostController) Manage(ctx context.Context, root, action, file string) error {
	if action != "backup" && action != "restore" {
		return errors.New("Неизвестная операция")
	}
	if action == "restore" && h.Running() {
		return errors.New("Сначала останови сервер")
	}
	if e := validateHostRoot(root); e != nil {
		return e
	}
	args := []string{action}
	if action == "restore" {
		args = append(args, file)
	}
	c, e := pythonCommand(ctx, root, "manage.py", args...)
	if e != nil {
		return e
	}
	if e = c.Run(); e != nil {
		return errors.New("Операция сервера не выполнена. Проверь файл резервной копии, блокировку и локальные журналы")
	}
	return nil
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
