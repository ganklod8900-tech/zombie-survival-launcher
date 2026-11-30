//go:build windows

package main

import (
	"context"
	"golang.org/x/sys/windows/registry"
	"os"
	"path/filepath"
	"strings"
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
	file := pick("Выбери gta_sa.exe, свой ZIP с GTA или установщик", "GTA / архив / установщик\x00gta_sa.exe;*.zip;*.exe\x00", false)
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
		dir := filepath.Dir(file)
		if e := validateGame(dir); e != nil {
			errorBox(e)
			return
		}
		setText.Call(gameField, up(dir))
		persist()
		refreshHome()
		status("GTA выбрана. Нажми «Играть».")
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
