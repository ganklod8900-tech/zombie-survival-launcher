package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestBundleRecoversInterruptedSwitch(t *testing.T) {
	root := t.TempDir()
	stage := filepath.Join(root, ".zs-bundle-stage")
	target := filepath.Join(root, "gamemodes", "zs.amx")
	newFile := filepath.Join(root, "gamemodes", "new.txt")
	database := filepath.Join(root, "scriptfiles", "survival.sqlite")
	if err := atomicWrite(target, []byte("half installed")); err != nil {
		t.Fatal(err)
	}
	if err := atomicWrite(newFile, []byte("stale")); err != nil {
		t.Fatal(err)
	}
	if err := atomicWrite(database, []byte("player data")); err != nil {
		t.Fatal(err)
	}
	if err := atomicWrite(filepath.Join(stage, "original", "gamemodes", "zs.amx"), []byte("previous")); err != nil {
		t.Fatal(err)
	}
	journal, _ := json.Marshal([]bundleFileChange{{"gamemodes/zs.amx", true}, {"gamemodes/new.txt", false}})
	if err := atomicWrite(filepath.Join(stage, "journal.json"), journal); err != nil {
		t.Fatal(err)
	}
	if err := applyBundleFiles(root, map[string][]byte{"gamemodes/zs.amx": []byte("verified")}); err != nil {
		t.Fatal(err)
	}
	if data, err := os.ReadFile(target); err != nil || string(data) != "verified" {
		t.Fatalf("new mode: %q %v", data, err)
	}
	if _, err := os.Stat(newFile); !os.IsNotExist(err) {
		t.Fatalf("partial file: %v", err)
	}
	if data, err := os.ReadFile(database); err != nil || string(data) != "player data" {
		t.Fatalf("save: %q %v", data, err)
	}
}
