package main

import (
	"archive/zip"
	"context"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
)

func TestCacheCleanupDoesNotTouchSaves(t *testing.T) {
	root := t.TempDir()
	if e := prepareCache(root, root); e != nil {
		t.Fatal(e)
	}
	os.MkdirAll(filepath.Join(root, "openmp"), 0700)
	os.WriteFile(filepath.Join(root, "openmp", "client"), []byte("cache"), 0600)
	os.WriteFile(filepath.Join(root, "survival.sqlite"), []byte("save"), 0600)
	if e := clearCache(root); e != nil {
		t.Fatal(e)
	}
	if _, e := os.Stat(filepath.Join(root, "survival.sqlite")); e != nil {
		t.Fatal(e)
	}
	if _, e := os.Stat(filepath.Join(root, "openmp")); !os.IsNotExist(e) {
		t.Fatal("cache remains")
	}
	os.MkdirAll(filepath.Join(root, "openmp"), 0700)
	os.WriteFile(filepath.Join(root, "openmp", "survival.sqlite"), []byte("save"), 0600)
	if clearCache(root) == nil {
		t.Fatal("save-bearing directory deleted")
	}
	unknown := t.TempDir()
	os.Mkdir(filepath.Join(unknown, "openmp"), 0700)
	if prepareCache(unknown, root) == nil {
		t.Fatal("unknown existing files adopted")
	}
}
func TestDiagnosticsContainsOnlyWhitelistedData(t *testing.T) {
	root := t.TempDir()
	s := defaults()
	s.Name = "PRIVATE_NICK"
	s.Game = filepath.Join(root, "PRIVATE_PATH")
	file := filepath.Join(root, "diagnostics.zip")
	if e := exportDiagnostics(file, s, root, UpdateSource{}, false, "check_failed"); e != nil {
		t.Fatal(e)
	}
	z, e := zip.OpenReader(file)
	if e != nil {
		t.Fatal(e)
	}
	defer z.Close()
	if len(z.File) != 1 || z.File[0].Name != "report.json" {
		t.Fatal("unexpected report files")
	}
	r, _ := z.File[0].Open()
	defer r.Close()
	b := make([]byte, 4096)
	n, _ := r.Read(b)
	if strings.Contains(string(b[:n]), "PRIVATE") || !strings.Contains(string(b[:n]), "check_failed") {
		t.Fatal(string(b[:n]))
	}
}
func TestHostControllerGracefulStopAndRestoreGuard(t *testing.T) {
	if runtime.GOOS == "windows" {
		t.Skip("fixture executable name is Unix")
	}
	root := t.TempDir()
	os.Mkdir(filepath.Join(root, "gamemodes"), 0700)
	for _, name := range []string{"config.json", "gamemodes/zs.amx", "omp-server"} {
		os.WriteFile(filepath.Join(root, name), []byte("fixture"), 0600)
	}
	os.WriteFile(filepath.Join(root, "start.py"), []byte("import sys,pathlib\nfor line in sys.stdin:\n if line.strip()=='stop': break\npathlib.Path('saved').write_text('committed')\n"), 0600)
	os.WriteFile(filepath.Join(root, "manage.py"), []byte("import pathlib,sys\npathlib.Path('operation').write_text(sys.argv[1])\n"), 0600)
	var h HostController
	ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancel()
	if e := h.Start(ctx, root); e != nil {
		t.Fatal(e)
	}
	if !h.Running() {
		t.Fatal("not running")
	}
	if h.Manage(ctx, root, "restore", "file") == nil {
		t.Fatal("live restore accepted")
	}
	if e := h.Manage(ctx, root, "backup", ""); e != nil {
		t.Fatal(e)
	}
	if e := h.Stop(ctx); e != nil {
		t.Fatal(e)
	}
	if h.Running() {
		t.Fatal("still running")
	}
	if b, e := os.ReadFile(filepath.Join(root, "saved")); e != nil || string(b) != "committed" {
		t.Fatal("no final save", e)
	}
}
