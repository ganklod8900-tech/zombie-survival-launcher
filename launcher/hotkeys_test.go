package main

import (
	"bytes"
	"context"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestHotkeyInstallIdempotentAndForeignLoaderPreserved(t *testing.T) {
	game := t.TempDir()
	ctx := context.Background()
	if e := installHotkeyClient(ctx, game); e != nil {
		t.Fatal(e)
	}
	before := map[string][]byte{}
	for _, name := range hotkeyNames {
		before[name], _ = os.ReadFile(filepath.Join(game, name))
		if len(before[name]) < 2 || string(before[name][:2]) != "MZ" {
			t.Fatal("not a Windows module", name)
		}
	}
	if e := installHotkeyClient(ctx, game); e != nil {
		t.Fatal(e)
	}
	for name, data := range before {
		got, _ := os.ReadFile(filepath.Join(game, name))
		if !bytes.Equal(got, data) {
			t.Fatal("repeat installation changed module")
		}
	}
	foreign := []byte("a different ASI loader")
	os.WriteFile(filepath.Join(game, "dinput8.dll"), foreign, 0600)
	if e := installHotkeyClient(ctx, game); e == nil {
		t.Fatal("foreign loader overwritten")
	}
	got, _ := os.ReadFile(filepath.Join(game, "dinput8.dll"))
	if !bytes.Equal(got, foreign) {
		t.Fatal("foreign loader lost")
	}
}
func TestHotkeyJournalAndEndpointScope(t *testing.T) {
	game := t.TempDir()
	dir := filepath.Join(game, ".zs-hotkeys")
	os.MkdirAll(dir, 0700)
	prior := []byte("previous loader")
	receipt := []byte(`{"files":{}}`)
	journal := hotkeyJournal{Files: map[string]hotkeyPrior{"dinput8.dll": {true, prior}, "ZS-Keys.asi": {}}, Receipt: hotkeyPrior{true, receipt}}
	raw, _ := json.Marshal(journal)
	os.WriteFile(filepath.Join(dir, "pending.json"), raw, 0600)
	os.WriteFile(filepath.Join(game, "dinput8.dll"), []byte("partial loader"), 0600)
	os.WriteFile(filepath.Join(game, "ZS-Keys.asi"), []byte("partial plugin"), 0600)
	if e := recoverHotkeyFiles(game); e != nil {
		t.Fatal(e)
	}
	got, _ := os.ReadFile(filepath.Join(game, "dinput8.dll"))
	if !bytes.Equal(got, prior) {
		t.Fatal("prior loader lost")
	}
	if _, e := os.Stat(filepath.Join(game, "ZS-Keys.asi")); !os.IsNotExist(e) {
		t.Fatal("partial plugin left installed")
	}
	if e := writeHotkeyProfile(context.Background(), game, "127.0.0.1", "7777", KeyBindings{Menu: 'J', Interact: 'E'}, GraphicsSettings{Preset: 2, Effects: 65, Brightness: 110}); e != nil {
		t.Fatal(e)
	}
	got, _ = os.ReadFile(filepath.Join(game, "zs-hotkeys.ini"))
	if !strings.Contains(string(got), "Hosts=127.0.0.1") || !strings.Contains(string(got), "Port=7777") {
		t.Fatal("endpoint scope missing")
	}
	if !strings.Contains(string(got), "Menu=74\nInteract=69\n") {
		t.Fatal("selected key bindings missing")
	}
	if !strings.Contains(string(got), "[graphics]\nPreset=2\nEffects=65\nBrightness=110\n") {
		t.Fatal("selected graphics overrides missing from the client profile")
	}
	if e := writeHotkeyProfile(context.Background(), game, "localhost\nHosts=bad", "7777", KeyBindings{}, GraphicsSettings{}); e == nil {
		t.Fatal("INI injection accepted")
	}
}
