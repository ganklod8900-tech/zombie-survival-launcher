//go:build windows

package main

import (
	"context"
	"path/filepath"
	"time"
)

// Only enabled in the dedicated Windows screenshot build.
func prepareUICaptureSave() error {
	base := localApplicationDir()
	s := defaults()
	s.LauncherScene = "grove"
	s.HostDir = filepath.Join(base, "Host")
	s.Game = filepath.Join(base, "Game")
	for _, file := range []string{"gta_sa.exe", "data/gta.dat", "models/gta3.img"} {
		if err := atomicWrite(filepath.Join(s.Game, filepath.FromSlash(file)), []byte("MZ")); err != nil {
			return err
		}
	}
	ctx, cancel := context.WithTimeout(context.Background(), 15*time.Second)
	defer cancel()
	if err := initializeSave(ctx, s.HostDir); err != nil {
		return err
	}
	if _, err := backupSaveKind(ctx, savePath(s.HostDir), filepath.Join(s.HostDir, "scriptfiles", "backups"), "manual"); err != nil {
		return err
	}
	return saveSettings(filepath.Join(base, "settings.json"), s)
}
func captureDownload() {
	startCancelableTask("Подготавливаем клиент open.mp…", func(ctx context.Context) (string, string, error) {
		post(result{Stage: 1, StageLabel: "Скачиваем клиент open.mp", Text: "24,6 из 46,0 МБ · 53% · 4,2 МБ/с · осталось около 5 секунд"})
		post(result{Transfer: true, DownloadPercent: 53})
		<-ctx.Done()
		return "", "", ctx.Err()
	})
}
