package main

import (
	"bytes"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func sampleTimecycle() []byte {
	row := strings.TrimSpace(strings.Repeat("100 ", 52))
	return []byte("// Classic SA layout\n" + strings.Repeat(row+"\n", 184))
}
func TestTimecycleInstallRestoreAndUnknownLayouts(t *testing.T) {
	game := t.TempDir()
	os.MkdirAll(filepath.Join(game, "data"), 0700)
	path := filepath.Join(game, "data", "timecyc.dat")
	original := sampleTimecycle()
	os.WriteFile(path, original, 0600)
	if e := updateSurvivalAtmosphere(game, false); e != nil {
		t.Fatal(e)
	}
	first, _ := os.ReadFile(path)
	if bytes.Equal(first, original) {
		t.Fatal("no colour grade")
	}
	if e := updateSurvivalAtmosphere(game, false); e != nil {
		t.Fatal(e)
	}
	second, _ := os.ReadFile(path)
	if !bytes.Equal(first, second) {
		t.Fatal("grade applied twice")
	}
	if e := updateSurvivalAtmosphere(game, true); e != nil {
		t.Fatal(e)
	}
	restored, _ := os.ReadFile(path)
	if !bytes.Equal(restored, original) {
		t.Fatal("original lighting lost")
	}
	os.WriteFile(path, []byte("a different mod layout"), 0600)
	if e := updateSurvivalAtmosphere(game, false); e == nil {
		t.Fatal("third-party changes overwritten")
	}
	if _, ok := wastelandTimecycle([]byte("unknown layout")); ok {
		t.Fatal("unknown layout accepted")
	}
}

func TestBlackoutTimecycleUpgradesLegacyWithoutChangingFog(t *testing.T) {
	game := t.TempDir()
	if err := os.Mkdir(filepath.Join(game, "data"), 0700); err != nil {
		t.Fatal(err)
	}
	path := filepath.Join(game, "data", "timecyc.dat")
	original := sampleTimecycle()
	if err := os.WriteFile(path, original, 0600); err != nil {
		t.Fatal(err)
	}
	if err := updateSurvivalAtmosphere(game, false); err != nil {
		t.Fatal(err)
	}
	if err := applyGraphicsAtmosphere(game, GraphicsSettings{Preset: 2, Effects: 100, Brightness: 100}); err != nil {
		t.Fatal(err)
	}
	applied, err := os.ReadFile(path)
	if err != nil || bytes.Equal(applied, original) {
		t.Fatalf("new grade missing: %v", err)
	}
	row := strings.Fields(strings.Split(string(applied), "\n")[1])
	if row[24] != "118" {
		t.Fatal("high preset does not set native shadow strength")
	}
	if row[27] != "100" || row[28] != "100" {
		t.Fatal("graphics preset altered the original visibility distance")
	}
	if err := applyGraphicsAtmosphere(game, GraphicsSettings{Preset: 3}); err != nil {
		t.Fatal(err)
	}
	restored, err := os.ReadFile(path)
	if err != nil || !bytes.Equal(restored, original) {
		t.Fatalf("the original timecycle failed to round-trip: %v", err)
	}
}
