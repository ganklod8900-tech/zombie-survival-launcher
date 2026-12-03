//go:build windows

package main

import (
	"fmt"
	"syscall"
	"unsafe"
)

func checkFreeSpace(directory string, required uint64) error {
	path, err := syscall.UTF16PtrFromString(directory)
	if err != nil {
		return err
	}
	var available uint64
	ok, _, callErr := kernel32.NewProc("GetDiskFreeSpaceExW").Call(uintptr(unsafe.Pointer(path)), uintptr(unsafe.Pointer(&available)), 0, 0)
	if ok == 0 {
		return callErr
	}
	if available < required {
		return fmt.Errorf("Недостаточно места: нужно %.0f МБ, доступно %.0f МБ. Выбери другой диск в настройках", float64(required)/(1<<20), float64(available)/(1<<20))
	}
	return nil
}
