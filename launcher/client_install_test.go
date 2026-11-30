package main

import (
	"context"
	"os"
	"path/filepath"
	"testing"
)

func TestOfficialClientArchiveInstallation(t *testing.T) {
	archive := os.Getenv("ZS_CLIENT_ARCHIVE")
	if archive == "" {
		t.Skip("set ZS_CLIENT_ARCHIVE for real official client installation")
	}
	game := gameFixture(t)
	original, _ := hashFile(filepath.Join(game, "gta_sa.exe"))
	os.WriteFile(filepath.Join(game, "samp.dll"), []byte("previous client"), 0600)
	if e := installClientArchive(context.Background(), game, archive); e != nil {
		t.Fatal(e)
	}
	files, e := clientAssets()
	if e != nil {
		t.Fatal(e)
	}
	for _, f := range files {
		if !hashMatches(filepath.Join(game, filepath.FromSlash(f.Target)), f.SHA) {
			t.Fatal("client resource mismatch", f.Target)
		}
	}
	after, _ := hashFile(filepath.Join(game, "gta_sa.exe"))
	if original != after {
		t.Fatal("GTA executable changed")
	}
	backups, _ := filepath.Glob(filepath.Join(game, ".zs-client-backup", "*", "samp.dll"))
	if len(backups) != 1 {
		t.Fatal("previous client not preserved")
	}
	b, _ := os.ReadFile(backups[0])
	if string(b) != "previous client" {
		t.Fatal("wrong backup")
	}
	os.WriteFile(filepath.Join(game, "samp.dll"), []byte("damaged"), 0600)
	if e = installClientArchive(context.Background(), game, archive); e != nil {
		t.Fatal(e)
	}
	for _, f := range files {
		if !hashMatches(filepath.Join(game, filepath.FromSlash(f.Target)), f.SHA) {
			t.Fatal("repair failed", f.Target)
		}
	}
	game = gameFixture(t)
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if installClientArchive(ctx, game, archive) == nil {
		t.Fatal("cancelled installation completed")
	}
	if regular(filepath.Join(game, "samp.dll")) {
		t.Fatal("cancelled installation changed game")
	}
}
