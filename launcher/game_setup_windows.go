//go:build windows

package main

import (
	"context"
	"fmt"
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

var gameReady bool

func ensureGameChosen(own bool) bool {
	if validateGame(settings().Game) == nil {
		gameReady = true
		return true
	}
	if dir := detectedGame(); dir != "" {
		setInstalledGame(dir)
		return true
	}
	dir := pickFolder()
	if dir == "" {
		return false
	}
	return setInstalledGame(dir)
}

func chooseOrInstallGame() {
	if dir := pickFolder(); dir != "" {
		setInstalledGame(dir)
		updatePlayLabel()
	}
}

func importGameForCurrentAction() {
	own := preferences.PlayMode != "friend"
	archive := pick("Выбери ZIP со своей классической GTA", "Архив ZIP\x00*.zip\x00", false)
	if archive == "" {
		return
	}
	if !strings.EqualFold(filepath.Ext(archive), ".zip") {
		errorBox(fmt.Errorf("Выбери файл в формате ZIP"))
		return
	}
	parent := preferences.InstallDir
	if parent == "" {
		parent = filepath.Join(appDir, "Games")
	}
	if own || strings.TrimSpace(text(invitationField)) != "" {
		pendingPlay = &own
	}
	startCancelableTask("Устанавливаем GTA из выбранного ZIP…", func(ctx context.Context) (string, string, error) {
		dir, err := installGame(ctx, archive, filepath.Join(parent, "ZS-Coop-Games"), func(line string) { post(result{Text: line}) })
		return "GTA установлена. Можно запускать игру.", dir, err
	})
}

func setInstalledGame(dir string) bool {
	if err := validateGame(dir); err != nil {
		if panel != 0 {
			errorBox(err)
		} else {
			presentLaunchIssue(launchIssue{title: "Папка GTA не подошла", reason: err.Error(), code: "game_folder", action: retryLaunchAction})
		}
		return false
	}
	setText.Call(gameField, up(dir))
	gameReady = true
	persist()
	refreshHome()
	status("GTA найдена. Лаунчер подготовит остальные компоненты при запуске.")
	return true
}
