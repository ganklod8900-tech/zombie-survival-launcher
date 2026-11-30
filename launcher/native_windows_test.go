//go:build windows

package main

import (
	"context"
	"os"
	"os/exec"
	"path/filepath"
	"testing"
	"time"
)

func TestWindowsRealOpenMPGracefulStop(t *testing.T) {
	if os.Getenv("ZS_WINDOWS_RUNTIME") != "1" {
		t.Skip("set ZS_WINDOWS_RUNTIME=1 to download and run the real Windows server")
	}
	ctx, cancel := context.WithTimeout(context.Background(), 3*time.Minute)
	defer cancel()
	root := t.TempDir()
	archive := filepath.Join(t.TempDir(), "runtime.zip")
	if e := download(ctx, nativeRuntimeURL, nativeRuntimeSHA, archive, func(string) {}); e != nil {
		t.Fatal(e)
	}
	if e := installGameBundle(root, serverArchive); e != nil {
		t.Fatal(e)
	}
	if e := installRuntimeZip(root, archive); e != nil {
		t.Fatal(e)
	}
	for _, dir := range []string{"models", "npcmodes", "filterscripts", "scriptfiles"} {
		os.MkdirAll(filepath.Join(root, dir), 0700)
	}
	if e := initializeSave(ctx, root); e != nil {
		t.Fatal(e)
	}
	if e := configureHost(root, 27993, false); e != nil {
		t.Fatal(e)
	}
	if _, e := localAccount(ctx, root, "Windows_Host", false); e != nil {
		t.Fatal(e)
	}
	self, _ := os.Executable()
	h := HostController{workerCommand: func(root, session string) *exec.Cmd {
		c := exec.Command(self, "-test.run=^TestNativeWorkerEntry$")
		c.Env = append(os.Environ(), "ZS_WORKER_TEST=1", "ZS_ROOT="+root, "ZS_SESSION="+session)
		return c
	}}
	for pass := 0; pass < 2; pass++ {
		if e := h.Start(ctx, root); e != nil {
			log, _ := os.ReadFile(filepath.Join(root, "log.txt"))
			t.Fatalf("startup: %v\n%s", e, log)
		}
		start := time.Now()
		if e := h.Stop(ctx); e != nil {
			log, _ := os.ReadFile(filepath.Join(root, "log.txt"))
			t.Fatalf("shutdown: %v\n%s", e, log)
		}
		if time.Since(start) > 15*time.Second {
			t.Fatal("graceful stop took too long")
		}
		if h.Running() {
			t.Fatal("server still running")
		}
		if e := h.Stop(ctx); e != nil {
			t.Fatal("repeated stop must be harmless", e)
		}
		if e := checkSave(ctx, savePath(root)); e != nil {
			t.Fatal(e)
		}
	}
	copies, _ := filepath.Glob(filepath.Join(root, "scriptfiles", "backups", "*.sqlite"))
	if len(copies) < 4 {
		t.Fatal("launch/final backups missing")
	}
}
