//go:build windows

package main

import (
	"context"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"syscall"
	"time"
)

const updateProgramID = 148

func localApplicationDir() string {
	local := os.Getenv("LOCALAPPDATA")
	if local == "" {
		local, _ = os.UserConfigDir()
	}
	return filepath.Join(local, "ZSCoopLauncher")
}

func officialUpdateSource() UpdateSource {
	var source UpdateSource
	_ = json.Unmarshal(defaultProfile, &source)
	return source
}

func checkLauncherUpdate() {
	startCancelableTask("Проверяем подпись обновления лаунчера…", func(ctx context.Context) (string, string, error) {
		release, raw, sig, err := fetchLauncherRelease(ctx, officialUpdateSource())
		if err != nil {
			return "", "", err
		}
		if !versionGreater(release.Version, launcherVersion) {
			return "Уже установлена актуальная версия лаунчера.", "", nil
		}
		dir := stagedLauncherDir(appDir, release.SHA)
		exe := filepath.Join(dir, "ZS-Launcher.exe")
		if err = download(ctx, release.EXEURL, release.SHA, exe, func(line string) { post(result{Text: line}) }); err != nil {
			return "", "", err
		}
		if err = validPE(exe); err != nil {
			return "", "", err
		}
		if err = atomicWrite(filepath.Join(dir, "launcher-update.json"), raw); err != nil {
			return "", "", err
		}
		if err = atomicWrite(filepath.Join(dir, "launcher-update.json.sig"), sig); err != nil {
			return "", "", err
		}
		post(result{LauncherUpdate: release.SHA})
		return "Лаунчер " + release.Version + " готов к запуску.", "", nil
	})
}
func offerLauncherUpdate(digest string) {
	reply, _, _ := user32.NewProc("MessageBoxW").Call(hwnd, up("Проверенная версия скачана. Открыть её сейчас?\\r\\nТвой мир и настройки будут доступны после перезапуска."), up("Обновление Zombie Survival"), 0x24)
	if reply != 6 {
		return
	}
	exe, err := os.Executable()
	if err != nil {
		errorBox(err)
		return
	}
	nonce, err := randomHex(16)
	if err != nil {
		errorBox(err)
		return
	}
	cmd := exec.Command(exe, "--activate-update", digest, strconv.Itoa(os.Getpid()), nonce)
	hideConsole(cmd)
	if err = startDetached(cmd); err != nil {
		errorBox(err)
		return
	}
	if hostManager.Running() {
		if err := hostManager.KeepRunning(); err != nil {
			errorBox(err)
			return
		}
	}
	closeLauncher()
}

func validUpdateID(value string, n int) bool {
	decoded, err := hex.DecodeString(value)
	return err == nil && len(decoded) == n
}

func runUpdateWorker(digest string, pid int, nonce string) error {
	if !validUpdateID(digest, 32) || !validUpdateID(nonce, 16) || pid <= 0 || pid == os.Getpid() {
		return errors.New("Некорректный запрос обновления")
	}
	dir := stagedLauncherDir(localApplicationDir(), digest)
	raw, err := os.ReadFile(filepath.Join(dir, "launcher-update.json"))
	if err != nil {
		return err
	}
	sig, err := os.ReadFile(filepath.Join(dir, "launcher-update.json.sig"))
	if err != nil {
		return err
	}
	release, err := verifyLauncherRelease(raw, sig, officialUpdateSource().PublicKey)
	if err != nil {
		return err
	}
	exe := filepath.Join(dir, "ZS-Launcher.exe")
	if release.SHA != digest || !versionGreater(release.Version, launcherVersion) || !hashMatches(exe, digest) || validPE(exe) != nil {
		return errors.New("Проверка файла обновления не пройдена")
	}
	if parent, err := syscall.OpenProcess(0x00100000, false, uint32(pid)); err == nil {
		defer syscall.CloseHandle(parent)
		if result, _ := syscall.WaitForSingleObject(parent, 15000); result != 0 {
			return errors.New("Прежний лаунчер ещё работает")
		}
	}
	marker := filepath.Join(dir, "ready-"+nonce)
	defer os.Remove(marker)
	child := exec.Command(exe, "--update-ready", digest, nonce)
	if err = child.Start(); err == nil {
		wait := make(chan error, 1)
		go func() { wait <- child.Wait() }()
		deadline := time.NewTimer(18 * time.Second)
		defer deadline.Stop()
		tick := time.NewTicker(150 * time.Millisecond)
		defer tick.Stop()
	verify:
		for {
			select {
			case <-tick.C:
				if data, err := os.ReadFile(marker); err == nil && string(data) == nonce {
					return nil
				}
			case <-wait:
				break verify
			case <-deadline.C:
				_ = child.Process.Kill()
				select {
				case <-wait:
				case <-time.After(2 * time.Second):
				}
				break verify
			}
		}
	}
	old, err := os.Executable()
	if err != nil {
		return err
	}
	if err = startDetached(exec.Command(old)); err != nil {
		return err
	}
	return fmt.Errorf("Обновлённый лаунчер не подтвердил запуск. Открыта предыдущая версия")
}

func markLauncherReady() {
	if len(os.Args) != 4 || os.Args[1] != "--update-ready" || !validUpdateID(os.Args[2], 32) || !validUpdateID(os.Args[3], 16) {
		return
	}
	dir := stagedLauncherDir(appDir, os.Args[2])
	exe, err := os.Executable()
	if err == nil && filepath.Clean(filepath.Dir(exe)) == filepath.Clean(dir) {
		_ = atomicWrite(filepath.Join(dir, "ready-"+os.Args[3]), []byte(os.Args[3]))
	}
}
