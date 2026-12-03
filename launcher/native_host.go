package main

import (
	"bufio"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"sync/atomic"
	"time"
)

type workerEvent struct {
	State string `json:"state"`
}
type workerState struct {
	Session   string `json:"session"`
	PID       int    `json:"pid"`
	Ready     bool   `json:"ready"`
	At        int64  `json:"at"`
	Version   int    `json:"version,omitempty"`
	ServerPID int    `json:"server_pid,omitempty"`
	Stopping  bool   `json:"stopping,omitempty"`
	Detached  bool   `json:"detached,omitempty"`
}

func workerStatePath(root string) string         { return filepath.Join(root, ".zs-worker.json") }
func workerStopPath(root, session string) string { return filepath.Join(root, ".zs-stop-"+session) }
func workerKeepPath(root, session string) string { return filepath.Join(root, ".zs-keep-"+session) }
func workerResultPath(root string) string        { return filepath.Join(root, ".zs-worker-result.json") }

type workerResult struct {
	Session string `json:"session"`
	Saved   bool   `json:"saved"`
}

func readWorker(root string) (workerState, error) {
	var s workerState
	b, e := os.ReadFile(workerStatePath(root))
	if e != nil {
		return s, e
	}
	e = json.Unmarshal(b, &s)
	if e != nil {
		return s, e
	}
	if len(s.Session) != 64 || time.Now().Unix()-s.At > 20 {
		return s, errors.New("Устаревшее состояние сервера")
	}
	return s, nil
}
func runNativeWorker(root, session string) (exitCode int) {
	var detached atomic.Bool
	var outputMu sync.Mutex
	emit := func(state string) {
		outputMu.Lock()
		defer outputMu.Unlock()
		if detached.Load() || regular(workerKeepPath(root, session)) {
			return
		}
		_ = json.NewEncoder(os.Stdout).Encode(workerEvent{state})
	}
	if len(session) != 64 || validateHostRoot(root) != nil {
		emit("invalid_host")
		return 1
	}
	lock, e := acquireHostLock(savePath(root))
	if e != nil {
		emit("locked")
		return 1
	}
	defer lock.Close()
	defer func() {
		report, _ := json.Marshal(workerResult{Session: session, Saved: exitCode == 0})
		_ = atomicWrite(workerResultPath(root), report)
	}()
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	if e = initializeSave(ctx, root); e != nil {
		emit("database_error")
		return 1
	}
	if _, e = backupSave(ctx, savePath(root), filepath.Join(root, "scriptfiles", "backups")); e != nil {
		emit("backup_error")
		return 1
	}
	for _, flag := range []string{"selftest.flag", "restartcheck.flag", "crashcheck.flag", "migrationcheck.flag", "v2migrationcheck.flag", "v3migrationcheck.flag", "v4migrationcheck.flag", "campaignmid.flag", "campaignresume.flag", "livingtest.flag", "livingrestart.flag"} {
		if regular(filepath.Join(root, "scriptfiles", flag)) {
			emit("test_flag")
			return 1
		}
	}
	if e = atomicWrite(serverControlPath(root, "session"), []byte(session)); e != nil {
		emit("start_error")
		return 1
	}
	defer func() {
		if b, err := os.ReadFile(serverControlPath(root, "session")); err == nil && string(b) == session {
			_ = os.Remove(serverControlPath(root, "session"))
			_ = os.Remove(serverControlPath(root, "stop"))
		}
	}()
	_ = os.Remove(serverControlPath(root, "stop"))
	_ = os.Remove(serverControlPath(root, "stopped"))
	command := exec.Command(filepath.Join(root, hostExecutable()))
	command.Dir = root
	configureServerProcess(command)
	input, e := command.StdinPipe()
	if e != nil {
		emit("start_error")
		return 1
	}
	stream, e := command.StdoutPipe()
	if e != nil {
		emit("start_error")
		return 1
	}
	command.Stderr = io.Discard
	if e = command.Start(); e != nil {
		input.Close()
		emit("start_error")
		return 1
	}
	defer input.Close()
	var storageFailed atomic.Bool
	readDone := make(chan struct{})
	ready := make(chan struct{}, 1)
	go func() {
		defer close(readDone)
		scan := bufio.NewScanner(stream)
		scan.Buffer(make([]byte, 4096), 128<<10)
		for scan.Scan() {
			line := scan.Text()
			if strings.Contains(line, "ZS READY:") {
				select {
				case ready <- struct{}{}:
				default:
				}
			}
			if strings.Contains(line, "ZS STORAGE FAILURE") {
				storageFailed.Store(true)
				emit("storage_error")
			}
		}
	}()
	exited := make(chan error, 1)
	go func() { exited <- command.Wait() }()
	stopRequested := make(chan bool, 1)
	go func() {
		scan := bufio.NewScanner(os.Stdin)
		for scan.Scan() {
			if strings.TrimSpace(scan.Text()) == "stop" {
				stopRequested <- true
				return
			}
		}
		stopRequested <- false
	}()
	heartbeat := time.NewTicker(2 * time.Second)
	defer heartbeat.Stop()
	periodic := time.NewTicker(10 * time.Minute)
	defer periodic.Stop()
	poll := time.NewTicker(250 * time.Millisecond)
	defer poll.Stop()
	isReady, stopping := false, false
	var stoppedAt time.Time
	signalSent := false
	writeState := func() {
		b, _ := json.Marshal(workerState{Session: session, PID: os.Getpid(), Ready: isReady && !stopping, At: time.Now().Unix(), Version: 3, ServerPID: command.Process.Pid, Stopping: stopping, Detached: detached.Load()})
		_ = atomicWrite(workerStatePath(root), b)
	}
	writeState()
	defer func() {
		s, e := readWorker(root)
		if e == nil && s.Session == session {
			_ = os.Remove(workerStatePath(root))
		}
		_ = os.Remove(workerStopPath(root, session))
		_ = os.Remove(workerKeepPath(root, session))
	}()
	requestStop := func() {
		if stopping {
			return
		}
		stopping = true
		stoppedAt = time.Now()
		writeState()
		_ = atomicWrite(serverControlPath(root, "stop"), []byte(session))
		_, _ = input.Write(serverConsoleCommand("exit", runtime.GOOS))
		emit("stopping")
	}
	for {
		select {
		case <-ready:
			if !stopping {
				isReady = true
				writeState()
				emit("ready")
			}
		case explicit := <-stopRequested:
			keep, err := os.ReadFile(workerKeepPath(root, session))
			if !explicit && isReady && !stopping && err == nil && string(keep) == session {
				detached.Store(true)
				writeState()
			} else {
				requestStop()
			}
		case <-poll.C:
			if stopping && !signalSent && runtime.GOOS == "windows" && time.Since(stoppedAt) > 5*time.Second {
				signalSent = true
				signalCtx, done := context.WithTimeout(ctx, 3*time.Second)
				_ = gracefulServerSignal(signalCtx, root, command.Process.Pid)
				done()
			}
			if regular(workerStopPath(root, session)) {
				requestStop()
			}
		case <-heartbeat.C:
			writeState()
		case <-periodic.C:
			backupCtx, done := context.WithTimeout(ctx, 30*time.Second)
			_, err := backupSave(backupCtx, savePath(root), filepath.Join(root, "scriptfiles", "backups"))
			done()
			if err != nil {
				emit("backup_error")
			}
		case processErr := <-exited:
			<-readDone
			backupCtx, done := context.WithTimeout(ctx, 30*time.Second)
			_, err := backupSave(backupCtx, savePath(root), filepath.Join(root, "scriptfiles", "backups"))
			done()
			if err != nil {
				emit("backup_error")
				return 1
			}
			if storageFailed.Load() {
				emit("storage_error")
				return 1
			}
			if processErr != nil {
				emit("process_error")
				return 1
			}
			emit("stopped")
			return 0
		}
	}
}

type HostController struct {
	mu            sync.Mutex
	operation     sync.Mutex
	cmd           *exec.Cmd
	input         io.WriteCloser
	done          chan struct{}
	last          error
	root          string
	session       string
	starting      bool
	workerCommand func(string, string) *exec.Cmd
}

func (h *HostController) SetRoot(root string) { h.mu.Lock(); h.root = root; h.mu.Unlock() }
func (h *HostController) Running() bool {
	h.mu.Lock()
	running := h.cmd != nil || h.starting
	root := h.root
	h.mu.Unlock()
	if running {
		return true
	}
	if root != "" {
		_, e := readWorker(root)
		if e == nil {
			lock, e := acquireHostLock(savePath(root))
			if e != nil {
				return true
			}
			lock.Close()
		}
	}
	return false
}
func (h *HostController) Start(ctx context.Context, root string) error {
	h.operation.Lock()
	defer h.operation.Unlock()
	if h.Running() {
		return errors.New("Сервер уже запущен")
	}
	if e := validateHostRoot(root); e != nil {
		return e
	}
	session, e := randomHex(32)
	if e != nil {
		return e
	}
	h.mu.Lock()
	h.root = root
	h.session = session
	h.starting = true
	h.last = nil
	h.mu.Unlock()
	defer func() { h.mu.Lock(); h.starting = false; h.mu.Unlock() }()
	var c *exec.Cmd
	if h.workerCommand != nil {
		c = h.workerCommand(root, session)
	} else {
		self, e := os.Executable()
		if e != nil {
			return e
		}
		c = exec.Command(self, "--host-worker", root, session)
	}
	hideConsole(c)
	input, e := c.StdinPipe()
	if e != nil {
		return e
	}
	stream, e := c.StdoutPipe()
	if e != nil {
		input.Close()
		return e
	}
	c.Stderr = io.Discard
	if e = c.Start(); e != nil {
		input.Close()
		return e
	}
	h.mu.Lock()
	h.cmd = c
	h.input = input
	h.done = make(chan struct{})
	done := h.done
	h.mu.Unlock()
	events := make(chan string, 16)
	readDone := make(chan struct{})
	go func() {
		defer close(readDone)
		decoder := json.NewDecoder(stream)
		for {
			var event workerEvent
			if decoder.Decode(&event) != nil {
				return
			}
			select {
			case events <- event.State:
			default:
			}
		}
	}()
	go func() {
		err := c.Wait()
		<-readDone
		input.Close()
		h.mu.Lock()
		h.last = err
		h.cmd = nil
		h.input = nil
		close(done)
		h.mu.Unlock()
	}()
	timer := time.NewTimer(30 * time.Second)
	defer timer.Stop()
	for {
		select {
		case event := <-events:
			switch event {
			case "ready":
				return nil
			case "database_error", "backup_error", "test_flag", "invalid_host", "locked", "start_error", "storage_error":
				return fmt.Errorf("Сервер не готов (%s). Проверь сохранения и log.txt", event)
			}
		case <-done:
			return errors.New("Сервер завершился при запуске. Проверь log.txt")
		case <-timer.C:
			return errors.New("Запуск ещё не подтверждён. Проверь log.txt; остановка доступна в панели")
		case <-ctx.Done():
			_ = atomicWrite(workerStopPath(root, session), []byte("stop\n"))
			return ctx.Err()
		}
	}
}
func (h *HostController) KeepRunning() error {
	h.operation.Lock()
	defer h.operation.Unlock()
	h.mu.Lock()
	root, session := h.root, h.session
	h.mu.Unlock()
	state, err := readWorker(root)
	if err != nil || !state.Ready || state.Stopping {
		return errors.New("Мир ещё запускается или уже завершает работу")
	}
	if state.Version < 3 {
		return errors.New("У этого мира запущен прежний сервер. Сохрани и останови его один раз, затем снова открой мир")
	}
	if state.Detached {
		return nil
	}
	if state.Session != session {
		return errors.New("Не удалось подтвердить сервер этого окна")
	}
	return atomicWrite(workerKeepPath(root, session), []byte(session))
}

func (h *HostController) Stop(ctx context.Context) error {
	ctx, cancel := context.WithTimeout(ctx, 40*time.Second)
	defer cancel()
	h.operation.Lock()
	defer h.operation.Unlock()
	h.mu.Lock()
	input, done, root := h.input, h.done, h.root
	h.mu.Unlock()
	var adopted workerState
	if input != nil {
		if _, e := io.WriteString(input, "stop\n"); e != nil {
			select {
			case <-done:
				return h.stopResult()
			default:
			}
			if s, err := readWorker(root); err == nil {
				_ = atomicWrite(workerStopPath(root, s.Session), []byte("stop\n"))
			} else {
				return e
			}
		}
	} else {
		s, e := readWorker(root)
		if e != nil {
			lock, lockErr := acquireHostLock(savePath(root))
			if lockErr == nil {
				lock.Close()
				return h.stopResult()
			}
			return errors.New("Сервер удерживает базу, но его состояние недоступно")
		}
		adopted = s
		if e = atomicWrite(workerStopPath(root, s.Session), []byte("stop\n")); e != nil {
			return e
		}
		if e = stopLegacyWorker(ctx, root, s); e != nil {
			return e
		}
		done = make(chan struct{})
		go func() {
			for {
				lock, e := acquireHostLock(savePath(root))
				if e == nil {
					lock.Close()
					close(done)
					return
				}
				select {
				case <-ctx.Done():
					return
				case <-time.After(200 * time.Millisecond):
				}
			}
		}()
	}
	timer := time.NewTimer(40 * time.Second)
	defer timer.Stop()
	select {
	case <-done:
		if adopted.Version >= 3 {
			var report workerResult
			data, err := os.ReadFile(workerResultPath(root))
			if err != nil || json.Unmarshal(data, &report) != nil || report.Session != adopted.Session || !report.Saved {
				return errors.New("Сервер остановлен, но сохранение не подтверждено. Открой журнал и проверь резервные копии")
			}
		}
		return h.stopResult()
	case <-ctx.Done():
		return ctx.Err()
	case <-timer.C:
		return errors.New("Сервер ещё завершает работу. Принудительная остановка не выполнялась")
	}
}
func (h *HostController) Manage(ctx context.Context, root, action, file string) error {
	h.operation.Lock()
	defer h.operation.Unlock()
	switch action {
	case "backup":
		_, e := backupSaveKind(ctx, savePath(root), filepath.Join(root, "scriptfiles", "backups"), "manual")
		return e
	case "restore":
		if h.Running() {
			return errors.New("Сначала останови сервер")
		}
		return restoreSave(ctx, root, file)
	default:
		return errors.New("Неизвестная операция")
	}
}

func (h *HostController) stopResult() error {
	h.mu.Lock()
	defer h.mu.Unlock()
	if h.last != nil {
		return errors.New("Сервер завершился с ошибкой: проверь log.txt и последнюю резервную копию")
	}
	return nil
}
