package main

import (
	"context"
	"encoding/hex"
	"encoding/json"
	"errors"
	"io"
	"path/filepath"
	"strings"
)

type launcherRelease struct {
	Version string `json:"version"`
	EXEURL  string `json:"launcher_url"`
	SHA     string `json:"launcher_sha256"`
}

func verifyLauncherRelease(raw, sig []byte, key string) (launcherRelease, error) {
	var release launcherRelease
	if err := verifyPublisherSignature(raw, sig, key); err != nil {
		return release, err
	}
	decoder := json.NewDecoder(strings.NewReader(string(raw)))
	decoder.DisallowUnknownFields()
	if err := decoder.Decode(&release); err != nil {
		return release, err
	}
	if err := decoder.Decode(new(any)); err != io.EOF {
		return release, errors.New("Лишние данные в манифесте лаунчера")
	}
	digest, err := hex.DecodeString(release.SHA)
	if err != nil || len(digest) != 32 || release.SHA != strings.ToLower(release.SHA) || !launcherMeetsMinimum(release.Version, release.Version) || !strings.HasPrefix(release.EXEURL, "https://") {
		return release, errors.New("Неверный манифест лаунчера")
	}
	return release, nil
}
func fetchLauncherRelease(ctx context.Context, source UpdateSource) (launcherRelease, []byte, []byte, error) {
	if !strings.HasSuffix(source.URL, "/manifest.json") {
		return launcherRelease{}, nil, nil, errors.New("Источник не публикует отдельные обновления лаунчера")
	}
	link := strings.TrimSuffix(source.URL, "/manifest.json") + "/launcher-update.json"
	raw, err := fetchSmall(ctx, link, 16<<10)
	if err != nil {
		return launcherRelease{}, nil, nil, err
	}
	sig, err := fetchSmall(ctx, link+".sig", 256)
	if err != nil {
		return launcherRelease{}, nil, nil, err
	}
	release, err := verifyLauncherRelease(raw, sig, source.PublicKey)
	return release, raw, sig, err
}
func stagedLauncherDir(base, hash string) string {
	return filepath.Join(base, "LauncherVersions", hash)
}
