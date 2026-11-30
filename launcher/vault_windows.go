//go:build windows

package main

import (
	"errors"
	"syscall"
	"unsafe"
)

type secretBlob struct {
	Size uint32
	Data *byte
}

func dpapi(data []byte, protect bool) ([]byte, error) {
	var input secretBlob
	input.Size = uint32(len(data))
	if len(data) > 0 {
		input.Data = &data[0]
	}
	var output secretBlob
	dll := syscall.NewLazyDLL("crypt32.dll")
	name := "CryptUnprotectData"
	if protect {
		name = "CryptProtectData"
	}
	ok, _, _ := dll.NewProc(name).Call(uintptr(unsafe.Pointer(&input)), 0, 0, 0, 0, 1, uintptr(unsafe.Pointer(&output)))
	if ok == 0 {
		return nil, errors.New("Windows не смог защитить данные входа")
	}
	defer kernel32.NewProc("LocalFree").Call(uintptr(unsafe.Pointer(output.Data)))
	return append([]byte(nil), unsafe.Slice(output.Data, output.Size)...), nil
}
func protectLocal(data []byte, root string) ([]byte, error)   { return dpapi(data, true) }
func unprotectLocal(data []byte, root string) ([]byte, error) { return dpapi(data, false) }
