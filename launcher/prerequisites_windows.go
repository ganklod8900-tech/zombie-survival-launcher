//go:build windows

package main

import (
	"context"
	"fmt"
	"path/filepath"
	"syscall"
	"time"
)

// Both the launcher and open.mp use x86, including on 64-bit Windows.
func ensureHostPrerequisites(ctx context.Context, s Settings) error {
	check := func() bool {
		for _, name := range []string{"MSVCP140.dll", "VCRUNTIME140.dll"} {
			dll, e := syscall.LoadDLL(name)
			if e != nil {
				return false
			}
			dll.Release()
		}
		return true
	}
	if check() {
		return nil
	}
	file := filepath.Join(cacheRoot(s, appDir), "server-runtime", "VC_redist.x86.exe")
	const source = "https://download.visualstudio.microsoft.com/download/pr/78d061c5-9ef3-42ab-98ed-3309d1095dc4/7B0117E6E20E9E349029C000A8A2715A52CF37C15B6BB697B2908E8BC7066CDF/VC_redist.x86.exe"
	const hash = "7b0117e6e20e9e349029c000a8a2715a52cf37c15b6bb697b2908e8bc7066cdf"
	if e := download(ctx, source, hash, file, func(m string) { post(result{Text: m}) }); e != nil {
		return e
	}
	code, _, _ := shell32.NewProc("ShellExecuteW").Call(hwnd, up("runas"), up(file), up("/install /passive /norestart"), 0, 1)
	if code <= 32 {
		return fmt.Errorf("Не удалось открыть официальный установщик Microsoft Visual C++ x86 (код %d). Запусти его из папки кэша", code)
	}
	post(result{Text: "Разреши установку Microsoft Visual C++ в окне Windows. После завершения запуск продолжится автоматически."})
	timeout, cancel := context.WithTimeout(ctx, 10*time.Minute)
	defer cancel()
	if e := waitPrepared(timeout, time.Second, check); e != nil {
		return fmt.Errorf("Установка Microsoft Visual C++ не завершена: %w", e)
	}
	return nil
}
