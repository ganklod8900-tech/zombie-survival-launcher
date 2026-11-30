//go:build windows

package main

import (
	"context"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"syscall"
	"unsafe"
)

type shellExecuteInfo struct {
	Size, Mask                        uint32
	Window                            uintptr
	Verb, File, Parameters, Directory *uint16
	Show                              int32
	Instance                          uintptr
	IDList                            uintptr
	Class                             *uint16
	ClassKey                          uintptr
	HotKey                            uint32
	Icon                              uintptr
	Process                           syscall.Handle
}

func runWindowsInstaller(ctx context.Context, file string, args []string, elevate bool) error {
	if e := ctx.Err(); e != nil {
		return e
	}
	quoted := make([]string, len(args))
	for i, a := range args {
		quoted[i] = syscall.EscapeArg(a)
	}
	verb := "open"
	if elevate {
		verb = "runas"
	}
	info := shellExecuteInfo{Mask: 0x40 | 0x100, Window: hwnd, Verb: ptr(verb), File: ptr(file), Parameters: ptr(strings.Join(quoted, " ")), Show: 1}
	info.Size = uint32(unsafe.Sizeof(info))
	ok, _, e := shell32.NewProc("ShellExecuteExW").Call(uintptr(unsafe.Pointer(&info)))
	if ok == 0 {
		return fmt.Errorf("Установка компонента Windows не запущена: %w", e)
	}
	if info.Process == 0 {
		return fmt.Errorf("Не удалось получить состояние установщика")
	}
	defer syscall.CloseHandle(info.Process)
	for {
		result, err := syscall.WaitForSingleObject(info.Process, 250)
		if err != nil {
			return err
		}
		if result == 0 {
			var code uint32
			if err = syscall.GetExitCodeProcess(info.Process, &code); err != nil {
				return err
			}
			if code == 0 || code == 3010 || code == 1638 {
				return nil
			}
			return fmt.Errorf("Установщик завершился с кодом %d", code)
		}
		if err = ctx.Err(); err != nil {
			return err
		}
	}
}
func ensureDirectX(ctx context.Context, s Settings) error {
	check := func() bool {
		for _, file := range []string{"d3dx9_25.dll", filepath.Join(s.Game, "d3dx9_25.dll")} {
			dll, e := syscall.LoadDLL(file)
			if e == nil {
				dll.Release()
				return true
			}
		}
		return false
	}
	if check() {
		return nil
	}
	const source = "https://download.microsoft.com/download/8/4/A/84A35BF1-DAFE-4AE8-82AF-AD2AE20B6B14/directx_Jun2010_redist.exe"
	const hash = "053f76dcbb28802e23341b6a787e3b0791c0fa5c8d4d011b1044172dbf89c73b"
	cache := filepath.Join(cacheRoot(s, appDir), "server-runtime")
	file := filepath.Join(cache, "directx_Jun2010_redist.exe")
	progress := func(m string) { post(result{Text: m}) }
	progress("Устанавливаю DirectX 9 для игры…")
	if e := download(ctx, source, hash, file, progress); e != nil {
		return e
	}
	extract := filepath.Join(cache, "directx-extracted")
	if e := os.MkdirAll(extract, 0700); e != nil {
		return e
	}
	command := exec.CommandContext(ctx, file, "/Q", "/T:"+extract)
	hideConsole(command)
	if e := command.Run(); e != nil {
		return fmt.Errorf("Не удалось распаковать официальный DirectX: %w", e)
	}
	setup := filepath.Join(extract, "DXSETUP.exe")
	if !regular(setup) {
		return fmt.Errorf("В пакете DirectX не найден DXSETUP.exe")
	}
	progress("Разреши установку DirectX в запросе Windows. После установки запуск продолжится сам.")
	if e := runWindowsInstaller(ctx, setup, []string{"/silent"}, true); e != nil {
		return e
	}
	if !check() {
		return fmt.Errorf("DirectX установлен, но Windows ещё не загрузила d3dx9_25.dll. Перезапусти Windows и повтори «Играть»")
	}
	return nil
}
