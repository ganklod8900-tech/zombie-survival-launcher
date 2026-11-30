//go:build windows

package main

import (
	"context"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

func processEntries() []syscall.ProcessEntry32 {
	h, e := syscall.CreateToolhelp32Snapshot(syscall.TH32CS_SNAPPROCESS, 0)
	if e != nil {
		return nil
	}
	defer syscall.CloseHandle(h)
	var p syscall.ProcessEntry32
	p.Size = uint32(unsafe.Sizeof(p))
	out := []syscall.ProcessEntry32{}
	for e = syscall.Process32First(h, &p); e == nil; e = syscall.Process32Next(h, &p) {
		out = append(out, p)
	}
	return out
}
func isOwnServer(root string, pid int) bool {
	h, e := syscall.OpenProcess(0x1000, false, uint32(pid))
	if e != nil {
		return false
	}
	defer syscall.CloseHandle(h)
	b := make([]uint16, 32768)
	n := uint32(len(b))
	ok, _, _ := kernel32.NewProc("QueryFullProcessImageNameW").Call(uintptr(h), 0, uintptr(unsafe.Pointer(&b[0])), uintptr(unsafe.Pointer(&n)))
	if ok == 0 {
		return false
	}
	expected, _ := filepath.Abs(filepath.Join(root, "omp-server.exe"))
	return strings.EqualFold(syscall.UTF16ToString(b[:n]), expected)
}

// Executed only in a separate helper so attaching a console cannot affect the GUI.
func runServerSignal(root string, pid int) int {
	if !isOwnServer(root, pid) {
		return 1
	}
	kernel32.NewProc("FreeConsole").Call()
	ok, _, _ := kernel32.NewProc("AttachConsole").Call(uintptr(pid))
	if ok == 0 {
		return 1
	}
	defer kernel32.NewProc("FreeConsole").Call()
	var pids [16]uint32
	count, _, _ := kernel32.NewProc("GetConsoleProcessList").Call(uintptr(unsafe.Pointer(&pids[0])), uintptr(len(pids)))
	if count == 0 || count > uintptr(len(pids)) {
		return 1
	}
	for _, member := range pids[:count] {
		if int(member) != pid && int(member) != os.Getpid() {
			return 1
		}
	}
	kernel32.NewProc("SetConsoleCtrlHandler").Call(0, 1)
	ok, _, _ = kernel32.NewProc("GenerateConsoleCtrlEvent").Call(0, 0)
	if ok == 0 {
		return 1
	}
	time.Sleep(150 * time.Millisecond)
	return 0
}
func gracefulServerSignal(ctx context.Context, root string, pid int) error {
	if !isOwnServer(root, pid) {
		return errors.New("Процесс сервера не принадлежит выбранному миру")
	}
	self, e := os.Executable()
	if e != nil {
		return e
	}
	command := exec.CommandContext(ctx, self, "--signal-server", root, strconv.Itoa(pid))
	hideConsole(command)
	return command.Run()
}
func recoverPreviousLauncher() bool {
	local := os.Getenv("LOCALAPPDATA")
	if local == "" {
		return false
	}
	s := loadSettings(filepath.Join(local, "ZSCoopLauncher", "settings.json"))
	root := s.HostDir
	if root == "" {
		root = filepath.Join(local, "ZSCoopLauncher", "Host")
	}
	state, e := readWorker(root)
	if e != nil || state.Version >= 2 {
		return false
	}
	server, gui := 0, uint32(0)
	for _, p := range processEntries() {
		if int(p.ProcessID) == state.PID {
			gui = p.ParentProcessID
		}
		if int(p.ParentProcessID) == state.PID && isOwnServer(root, int(p.ProcessID)) {
			server = int(p.ProcessID)
		}
	}
	if server == 0 || gui == 0 {
		return false
	}
	ctx, cancel := context.WithTimeout(context.Background(), 20*time.Second)
	defer cancel()
	_ = atomicWrite(workerStopPath(root, state.Session), []byte("stop\n"))
	if e = gracefulServerSignal(ctx, root, server); e != nil {
		return false
	}
	if e = waitPrepared(ctx, 200*time.Millisecond, func() bool {
		lock, e := acquireHostLock(savePath(root))
		if e != nil {
			return false
		}
		lock.Close()
		return true
	}); e != nil {
		return false
	}
	if checkSave(ctx, savePath(root)) != nil {
		return false
	}
	callback := syscall.NewCallback(func(h, l uintptr) uintptr {
		var pid uint32
		user32.NewProc("GetWindowThreadProcessId").Call(h, uintptr(unsafe.Pointer(&pid)))
		owner, _, _ := user32.NewProc("GetWindow").Call(h, 4)
		if pid == gui && owner == 0 {
			user32.NewProc("PostMessageW").Call(h, 0x10, 0, 0)
		}
		return 1
	})
	user32.NewProc("EnumWindows").Call(callback, 0)
	process, e := syscall.OpenProcess(0x100000, false, gui)
	if e != nil {
		return true
	}
	defer syscall.CloseHandle(process)
	result, _ := syscall.WaitForSingleObject(process, 10000)
	return result == 0
}

func stopLegacyWorker(ctx context.Context, root string, state workerState) error {
	if state.Version >= 2 {
		return nil
	}
	for _, p := range processEntries() {
		if int(p.ParentProcessID) == state.PID && isOwnServer(root, int(p.ProcessID)) {
			return gracefulServerSignal(ctx, root, int(p.ProcessID))
		}
	}
	return nil
}
