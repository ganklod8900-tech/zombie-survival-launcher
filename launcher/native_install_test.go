package main

import (
	"archive/zip"
	"bytes"
	"os"
	"path/filepath"
	"testing"
)

func nativeZip(t *testing.T, files map[string]string) []byte {
	t.Helper()
	var b bytes.Buffer
	z := zip.NewWriter(&b)
	for name, data := range files {
		f, e := z.Create(name)
		if e != nil {
			t.Fatal(e)
		}
		f.Write([]byte(data))
	}
	z.Close()
	return b.Bytes()
}
func TestNativeBundleProtectsSavesAndConfig(t *testing.T) {
	root := nativeFixture(t)
	before, _ := os.ReadFile(savePath(root))
	cfg, _ := os.ReadFile(filepath.Join(root, "config.json"))
	files := map[string]string{"zs-multiplayer/schema.sql": nativeSchema, "zs-multiplayer/config.json": "replacement", "zs-multiplayer/gamemodes/zs.amx": "new", "zs-multiplayer/scriptfiles/survival.sqlite": "BAD"}
	if e := installGameBundle(root, nativeZip(t, files)); e != nil {
		t.Fatal(e)
	}
	after, _ := os.ReadFile(savePath(root))
	afterCfg, _ := os.ReadFile(filepath.Join(root, "config.json"))
	if !bytes.Equal(before, after) || !bytes.Equal(cfg, afterCfg) {
		t.Fatal("save or config overwritten")
	}
	files["zs-multiplayer/../escape"] = "BAD"
	if installGameBundle(root, nativeZip(t, files)) == nil {
		t.Fatal("traversal accepted")
	}
}
func TestNativeRuntimeWhitelist(t *testing.T) {
	root := t.TempDir()
	os.WriteFile(filepath.Join(root, "config.json"), []byte("keep"), 0600)
	file := filepath.Join(t.TempDir(), "runtime.zip")
	os.WriteFile(file, nativeZip(t, map[string]string{"Server/omp-server.exe": "exe", "Server/components/Pawn.dll": "pawn", "Server/config.json": "BAD", "Server/gamemodes/zs.amx": "BAD"}), 0600)
	if e := installRuntimeZip(root, file); e != nil {
		t.Fatal(e)
	}
	b, _ := os.ReadFile(filepath.Join(root, "config.json"))
	if string(b) != "keep" {
		t.Fatal("runtime overwrote config")
	}
	if regular(filepath.Join(root, "gamemodes/zs.amx")) {
		t.Fatal("runtime overwrote gamemode")
	}
	if !regular(filepath.Join(root, "components/Pawn.dll")) {
		t.Fatal("component missing")
	}
}
