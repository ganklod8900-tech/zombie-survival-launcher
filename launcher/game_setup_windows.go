//go:build windows

package main

import (
	"context"
	"os"
	"path/filepath"
	"strings"

	"golang.org/x/sys/windows/registry"
)

var pendingPlay *bool

func detectedGame() string {
	candidates := []string{}
	if key, e := registry.OpenKey(registry.CURRENT_USER, `Software\SAMP`, registry.QUERY_VALUE); e == nil {
		if value, _, e := key.GetStringValue("gta_sa_exe"); e == nil {
			candidates = append(candidates, filepath.Dir(strings.Trim(value, "\"")))
		}
		key.Close()
	}
	for _, drive := range []string{"C:", "D:"} {
		for _, p := range []string{`\Games\GTA San Andreas`, `\Games\GTA SA`, `\Program Files (x86)\Steam\steamapps\common\Grand Theft Auto San Andreas`} {
			candidates = append(candidates, drive+p)
		}
	}
	if exe, e := os.Executable(); e == nil {
		candidates = append(candidates, filepath.Dir(exe), filepath.Join(filepath.Dir(exe), "GTA San Andreas"))
	}
	for _, dir := range candidates {
		if validateGame(dir) == nil {
			return dir
		}
	}
	return ""
}
func ensureGameChosen(own bool) bool {
	if validateGame(settings().Game) == nil {
		return true
	}
	if dir := detectedGame(); dir != "" {
		setText.Call(gameField, up(dir))
		persist()
		return true
	}
	pendingPlay = &own
	chooseOrInstallGame()
	if busy {
		return false
	}
	pendingPlay = nil
	return validateGame(settings().Game) == nil
}
func chooseOrInstallGame() {
	reply, _, _ := user32.NewProc("MessageBoxW").Call(hwnd, up("Для мода нужна классическая GTA San Andreas. Например, C:\\Games\\GTA San Andreas.\r\n\r\nДа — выбрать папку установленной игры.\r\nНет — выбрать свою копию в ZIP или установщик."), up("Подготовка GTA San Andreas"), 0x23)
	if reply == 6 {
		dir := pickFolder()
		if dir != "" {
			setInstalledGame(dir)
		}
		return
	}
	if reply != 7 {
		return
	}
	file := pick("Выбери ZIP со своей GTA или установщик", "GTA / архив / установщик\x00gta_sa.exe;*.zip;*.exe\x00", false)
	if file == "" {
		return
	}
	if strings.EqualFold(filepath.Ext(file), ".zip") {
		parent := preferences.InstallDir
		if parent == "" {
			parent = filepath.Join(appDir, "Games")
		}
		startCancelableTask("Устанавливаю твою GTA из архива…", func(ctx context.Context) (string, string, error) {
			dir, e := installGame(ctx, file, filepath.Join(parent, "ZS-Coop-Games"), func(m string) { post(result{Text: m}) })
			return "GTA установлена. Подготовка клиента продолжится автоматически.", dir, e
		})
		return
	}
	if strings.EqualFold(filepath.Base(file), "gta_sa.exe") {
		setInstalledGame(filepath.Dir(file))
		return
	}
	if e := validateInstaller(file); e != nil {
		errorBox(e)
		return
	}
	if e := shell(file); e != nil {
		errorBox(e)
	} else {
		status("Открыт твой установщик GTA. Заверши его, затем нажми «Играть» и укажи установленную игру.")
	}
}

func setInstalledGame(dir string) {
	if err := validateGame(dir); err != nil {
		errorBox(err)
		return
	}
	setText.Call(gameField, up(dir))
	persist()
	refreshHome()
	status("GTA найдена. Лаунчер подготовит остальные компоненты при запуске.")
}
