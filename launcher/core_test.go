package main

import (
	"archive/zip"
	"context"
	"crypto/sha256"
	"encoding/hex"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
)

func gameFixture(t *testing.T) string {
	t.Helper()
	d := t.TempDir()
	for name, data := range map[string]string{"gta_sa.exe": "MZ-test-fixture", "data/gta.dat": "fixture", "models/gta3.img": "fixture"} {
		p := filepath.Join(d, name)
		os.MkdirAll(filepath.Dir(p), 0755)
		if e := os.WriteFile(p, []byte(data), 0644); e != nil {
			t.Fatal(e)
		}
	}
	return d
}
func zipFixture(t *testing.T, files map[string]string) string {
	t.Helper()
	name := filepath.Join(t.TempDir(), "game.zip")
	f, e := os.Create(name)
	if e != nil {
		t.Fatal(e)
	}
	z := zip.NewWriter(f)
	for n, data := range files {
		w, e := z.Create(n)
		if e != nil {
			t.Fatal(e)
		}
		w.Write([]byte(data))
	}
	z.Close()
	f.Close()
	return name
}
func TestSettingsAtomicAndNoCredentials(t *testing.T) {
	file := filepath.Join(t.TempDir(), "settings.json")
	s := defaults()
	s.Game = "C:\\Games\\GTA SA"
	if e := saveSettings(file, s); e != nil {
		t.Fatal(e)
	}
	s.Name = "Friend_Name"
	if e := saveSettings(file, s); e != nil {
		t.Fatal(e)
	}
	got := loadSettings(file)
	if !reflect.DeepEqual(got, s) {
		t.Fatal(got)
	}
	b, _ := os.ReadFile(file)
	if strings.Contains(string(b), "password") || strings.Contains(string(b), "token") {
		t.Fatal("unexpected credentials")
	}
}
func TestLaunchArgsNotShellCommand(t *testing.T) {
	s := defaults()
	s.Game = gameFixture(t)
	s.Name = "Friend_Name"
	s.Host = "my-server.example.com"
	args, e := launchArgs(s, "a password & symbols")
	if e != nil {
		t.Fatal(e)
	}
	if args[len(args)-1] != "a password & symbols" {
		t.Fatal(args)
	}
	for _, host := range []string{"-h", "host & calc.exe", "127.0.0.1;whoami", "::1", "a..b"} {
		bad := s
		bad.Host = host
		if _, e := launchArgs(bad, ""); e == nil {
			t.Fatal(host)
		}
	}
	s.Port = "7777x"
	if _, e := launchArgs(s, ""); e == nil {
		t.Fatal("invalid port")
	}
}
func TestArchivePathValidation(t *testing.T) {
	for _, name := range []string{"../x", "C:/x", "/x", "a/../../x", "a\\..\\x", "NUL.txt", "a./file", "folder/file ", "file:stream", "a//b"} {
		if _, e := safeArchiveName(name); e == nil {
			t.Fatal(name)
		}
	}
}
func TestGameInstallOwnCopy(t *testing.T) {
	archive := zipFixture(t, map[string]string{"GTA/gta_sa.exe": "MZ-game-fixture", "GTA/data/gta.dat": "data", "GTA/models/gta3.img": "models"})
	versions := filepath.Join(t.TempDir(), "GameVersions")
	dir, e := installGame(context.Background(), archive, versions, func(string) {})
	if e != nil {
		t.Fatal(e)
	}
	if e = validateGame(dir); e != nil {
		t.Fatal(e)
	}
	if _, e = os.Stat(archive); e != nil {
		t.Fatal("source modified")
	}
	entries, _ := os.ReadDir(versions)
	if len(entries) != 1 || strings.HasPrefix(entries[0].Name(), ".install") {
		t.Fatal(entries)
	}
}
func TestTraversalAndPartialInstallNeverPublished(t *testing.T) {
	for _, files := range []map[string]string{{"../outside": "oops"}, {"gta_sa.exe": "MZ", "data/gta.dat": "x", "models/gta3.img": "x", "moonloader/test.lua": "bad"}, {"gta_sa.exe": "not PE", "data/gta.dat": "x", "models/gta3.img": "x"}} {
		archive := zipFixture(t, files)
		versions := filepath.Join(t.TempDir(), "versions")
		if _, e := installGame(context.Background(), archive, versions, func(string) {}); e == nil {
			t.Fatal("invalid install accepted")
		}
		entries, _ := os.ReadDir(versions)
		if len(entries) != 0 {
			t.Fatal("partial installation published")
		}
	}
}
func TestCancelInstall(t *testing.T) {
	archive := zipFixture(t, map[string]string{"gta_sa.exe": "MZ", "data/gta.dat": "x", "models/gta3.img": "x"})
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if _, e := installGame(ctx, archive, t.TempDir(), func(string) {}); e == nil {
		t.Fatal("cancel ignored")
	}
}
func TestVerifiedDownloadAtomic(t *testing.T) {
	data := []byte("MZ-trusted-test-fixture")
	sum := sha256.Sum256(data)
	digest := hex.EncodeToString(sum[:])
	ts := httptest.NewTLSServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write(data) }))
	defer ts.Close()
	old := http.DefaultTransport
	http.DefaultTransport = ts.Client().Transport
	defer func() { http.DefaultTransport = old }()
	file := filepath.Join(t.TempDir(), "client.exe")
	if e := download(context.Background(), ts.URL, digest, file, func(string) {}); e != nil {
		t.Fatal(e)
	}
	b, _ := os.ReadFile(file)
	if string(b) != string(data) {
		t.Fatal("download mismatch")
	}
	if e := download(context.Background(), ts.URL, strings.Repeat("0", 64), file, func(string) {}); e == nil {
		t.Fatal("bad hash accepted")
	}
	b, _ = os.ReadFile(file)
	if string(b) != string(data) {
		t.Fatal("old file overwritten")
	}
	parts, _ := filepath.Glob(filepath.Join(filepath.Dir(file), "*.partial"))
	if len(parts) > 0 {
		t.Fatal(parts)
	}
}

func TestModelChoiceMigration(t *testing.T) {
	file := filepath.Join(t.TempDir(), "settings.json")
	if err := os.WriteFile(file, []byte(`{"classic_models":true,"nickname":"Ranger"}`), 0600); err != nil {
		t.Fatal(err)
	}
	got := loadSettings(file)
	if got.ClassicModels || got.ModelChoiceVersion != 1 || got.Name != "Ranger" {
		t.Fatalf("unexpected migrated settings: %+v", got)
	}
	got.ClassicModels = true
	if err := saveSettings(file, got); err != nil {
		t.Fatal(err)
	}
	if !loadSettings(file).ClassicModels {
		t.Fatal("explicit model choice made after migration was lost")
	}
}
