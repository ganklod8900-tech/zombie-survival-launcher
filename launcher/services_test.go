package main

import (
	"archive/zip"
	"os"
	"path/filepath"
	"strings"
	"testing"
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
