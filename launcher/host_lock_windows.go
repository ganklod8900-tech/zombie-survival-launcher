//go:build windows

package main

import (
	"errors"
	"os"
	"path/filepath"
	"strings"
	"syscall"
	"unsafe"
)

func acquireHostLock(database string) (*os.File, error) {
	name := strings.TrimSuffix(database, filepath.Ext(database)) + ".server.lock"
	if e := os.MkdirAll(filepath.Dir(name), 0700); e != nil {
		return nil, e
	}
	f, e := os.OpenFile(name, os.O_CREATE|os.O_RDWR, 0600)
	if e != nil {
		return nil, e
	}
	var overlap syscall.Overlapped
	ok, _, _ := kernel32.NewProc("LockFileEx").Call(f.Fd(), 3, 0, 1, 0, uintptr(unsafe.Pointer(&overlap)))
	if ok == 0 {
		f.Close()
		return nil, errors.New("Сервер уже запущен или идёт восстановление")
	}
	return f, nil
}
