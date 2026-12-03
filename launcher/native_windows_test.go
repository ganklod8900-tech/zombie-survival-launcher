//go:build windows

package main

import (
	"bufio"
	"context"
	"encoding/json"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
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
	t.Run("PawnCampsHUDAndPersistence", func(t *testing.T) {
		probe := t.TempDir()
		if e := installGameBundle(probe, serverArchive); e != nil {
			t.Fatal(e)
		}
		if e := installRuntimeZip(probe, archive); e != nil {
			t.Fatal(e)
		}
		for _, dir := range []string{"models", "npcmodes", "filterscripts", "scriptfiles"} {
			if e := os.MkdirAll(filepath.Join(probe, dir), 0700); e != nil {
				t.Fatal(e)
			}
		}
		for _, check := range []struct{ flag, expected string }{
			{"selftest.flag", "SELFTEST COMPLETE healthy=1"},
			{"livingtest.flag", "LIVING SELFTEST COMPLETE healthy=1"},
			{"livingrestart.flag", "LIVING RESTART COMPLETE healthy=1"},
			{"nightrecover.flag", "NIGHT RECOVERY COMPLETE healthy=1"},
			{"fieldcars.flag", "FIELD CARS COMPLETE healthy=1"},
			{"fieldcarsrestart.flag", "FIELD CARS RESTART COMPLETE healthy=1"},
		} {
			// Keep the living fixtures together, with their own independent save.
			if check.flag == "livingtest.flag" || check.flag == "fieldcars.flag" {
				for _, suffix := range []string{"", "-wal", "-shm"} {
					if e := os.Remove(savePath(probe) + suffix); e != nil && !os.IsNotExist(e) {
						t.Fatal(e)
					}
				}
			}
			flag := filepath.Join(probe, "scriptfiles", check.flag)
			if e := os.WriteFile(flag, nil, 0600); e != nil {
				t.Fatal(e)
			}
			cmd := exec.CommandContext(ctx, filepath.Join(probe, "omp-server.exe"))
			cmd.Dir = probe
			configureServerProcess(cmd)
			out, e := cmd.CombinedOutput()
			if e != nil || !strings.Contains(string(out), check.expected) || strings.Contains(string(out), "SELFTEST FAIL") {
				t.Fatalf("native Pawn %s: %v\n%s", check.flag, e, out)
			}
			if e := os.Remove(flag); e != nil {
				t.Fatal(e)
			}
		}
	})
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
	startDLOnlyFixture(t, ctx, root, "27993", &h)
	if e := h.Stop(ctx); e != nil {
		t.Fatal(e)
	}
	for pass := 0; pass < 2; pass++ {
		if e := h.Start(ctx, root); e != nil {
			log, _ := os.ReadFile(filepath.Join(root, "log.txt"))
			t.Fatalf("startup: %v\n%s", e, log)
		}
		if e := verifyManagedEndpoint(ctx, root, "27993"); e != nil {
			t.Fatal(e)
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
	t.Run("KeepWorldAfterLauncherCloses", func(t *testing.T) {
		if err := h.Start(ctx, root); err != nil {
			t.Fatal(err)
		}
		t.Cleanup(func() { _ = h.Stop(ctx) })
		if err := h.KeepRunning(); err != nil {
			t.Fatal(err)
		}
		h.mu.Lock()
		input := h.input
		h.mu.Unlock()
		if err := input.Close(); err != nil {
			t.Fatal(err)
		}
		if err := waitPrepared(ctx, 100*time.Millisecond, func() bool {
			state, err := readWorker(root)
			return err == nil && state.Detached
		}); err != nil {
			t.Fatal(err)
		}
		var reopened HostController
		reopened.SetRoot(root)
		if !reopened.Running() {
			t.Fatal("reopened launcher did not find the same world")
		}
		if err := verifyManagedEndpoint(ctx, root, "27993"); err != nil {
			t.Fatal(err)
		}
		if err := reopened.Stop(ctx); err != nil {
			t.Fatal(err)
		}
		if reopened.Running() {
			t.Fatal("adopted world is still running after save and stop")
		}
		if err := checkSave(ctx, savePath(root)); err != nil {
			t.Fatal(err)
		}
	})
	// Reproduce the old Windows supervisor: ASCII stdin does not stop _O_U16TEXT.
	raw := exec.Command(filepath.Join(root, "omp-server.exe"))
	raw.Dir = root
	configureServerProcess(raw)
	input, _ := raw.StdinPipe()
	stream, _ := raw.StdoutPipe()
	if e := raw.Start(); e != nil {
		t.Fatal(e)
	}
	exited := make(chan error, 1)
	legacyLock, e := acquireHostLock(savePath(root))
	if e != nil {
		t.Fatal(e)
	}
	go func() { err := raw.Wait(); legacyLock.Close(); exited <- err }()
	defer input.Close()
	t.Cleanup(func() {
		if raw.ProcessState == nil {
			_ = raw.Process.Kill()
		}
	})
	ready := make(chan struct{})
	go func() {
		scanner := bufio.NewScanner(stream)
		for scanner.Scan() {
			if strings.Contains(scanner.Text(), "ZS READY:") {
				close(ready)
				return
			}
		}
	}()
	select {
	case <-ready:
	case e := <-exited:
		t.Fatal("legacy startup", e)
	case <-time.After(15 * time.Second):
		t.Fatal("legacy startup timed out")
	}
	input.Write([]byte("exit\n"))
	select {
	case <-exited:
		t.Fatal("old ASCII command unexpectedly stopped Windows server")
	case <-time.After(300 * time.Millisecond):
	}
	stateBytes, _ := json.Marshal(workerState{Session: strings.Repeat("c", 64), PID: os.Getpid(), Ready: true, At: time.Now().Unix()})
	if e := atomicWrite(workerStatePath(root), stateBytes); e != nil {
		t.Fatal(e)
	}
	var attached HostController
	attached.SetRoot(root)
	if e := attached.Stop(ctx); e != nil {
		t.Fatal("old server recovery", e)
	}
	select {
	case e := <-exited:
		if e != nil {
			t.Fatal(e)
		}
	case <-time.After(15 * time.Second):
		t.Fatal("old server did not stop gracefully")
	}
	if e := checkSave(ctx, savePath(root)); e != nil {
		t.Fatal(e)
	}

}

func TestWindowsAutomaticClientAndDirectX(t *testing.T) {
	if os.Getenv("ZS_WINDOWS_RUNTIME") != "1" {
		t.Skip("Windows online component test")
	}
	ctx, cancel := context.WithTimeout(context.Background(), 4*time.Minute)
	defer cancel()
	previousContext, previousDir := rootContext, appDir
	rootContext = ctx
	appDir = t.TempDir()
	defer func() { rootContext = previousContext; appDir = previousDir }()
	s := defaults()
	s.Game = gameFixture(t)
	if e := ensureDirectX(ctx, s); e != nil {
		t.Fatal(e)
	}
	if e := ensureNativeClient(ctx, s, appDir, appDir, func(string) {}); e != nil {
		t.Fatal(e)
	}
	if !nativeClientReady(s.Game, appDir) {
		t.Fatal("client not fully installed")
	}
}
