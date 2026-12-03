//go:build windows

package main

import (
	"path/filepath"
	"strings"
	"syscall"
	"unsafe"
)

func gameProcessRunning() bool { return findGameProcess("") }

func findGameProcess(dir string) bool {
	snapshot, e := syscall.CreateToolhelp32Snapshot(syscall.TH32CS_SNAPPROCESS, 0)
	if e != nil {
		return false
	}
	defer syscall.CloseHandle(snapshot)
	var entry syscall.ProcessEntry32
	entry.Size = uint32(unsafe.Sizeof(entry))
	for e = syscall.Process32First(snapshot, &entry); e == nil; e = syscall.Process32Next(snapshot, &entry) {
		if strings.EqualFold(syscall.UTF16ToString(entry.ExeFile[:]), "gta_sa.exe") {
			if dir == "" || gamePathMatches(entry.ProcessID, filepath.Join(dir, "gta_sa.exe")) {
				return true
			}
		}
	}
	return false
}

type gameWindow struct {
	path   string
	handle uintptr
}

var gameWindowCallback = syscall.NewCallback(findGameWindow)

func findGameWindow(window, parameter uintptr) uintptr {
	var pid uint32
	user32.NewProc("GetWindowThreadProcessId").Call(window, uintptr(unsafe.Pointer(&pid)))
	target := (*gameWindow)(unsafe.Pointer(parameter))
	visible, _, _ := user32.NewProc("IsWindowVisible").Call(window)
	if visible == 0 || !gamePathMatches(pid, target.path) {
		return 1
	}
	target.handle = window
	return 0
}

func focusGame(dir string) bool {
	if dir == "" {
		return false
	}
	window := gameWindow{path: filepath.Join(dir, "gta_sa.exe")}
	user32.NewProc("EnumWindows").Call(gameWindowCallback, uintptr(unsafe.Pointer(&window)))
	if window.handle == 0 {
		return false
	}
	user32.NewProc("ShowWindow").Call(window.handle, 9)
	user32.NewProc("SetForegroundWindow").Call(window.handle)
	return true
}

func gamePathMatches(pid uint32, expected string) bool {
	process, err := syscall.OpenProcess(0x1000, false, pid)
	if err != nil {
		return false
	}
	defer syscall.CloseHandle(process)
	path := make([]uint16, 32768)
	size := uint32(len(path))
	found, _, _ := kernel32.NewProc("QueryFullProcessImageNameW").Call(uintptr(process), 0, uintptr(unsafe.Pointer(&path[0])), uintptr(unsafe.Pointer(&size)))
	return found != 0 && strings.EqualFold(filepath.Clean(syscall.UTF16ToString(path[:size])), filepath.Clean(expected))
}
