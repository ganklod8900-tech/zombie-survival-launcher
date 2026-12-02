package main

import (
	"bufio"
	"context"
	"crypto/sha256"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"testing"
	"time"
)

func TestMain(m *testing.M) {
	if len(os.Args) == 4 && os.Args[1] == "--signal-server" {
		pid, _ := strconv.Atoi(os.Args[3])
		os.Exit(runServerSignal(os.Args[2], pid))
	}
	if os.Getenv("ZS_FAKE_SERVER") == "1" && filepath.Base(os.Args[0]) == "omp-server" {
		fmt.Println("ZS READY: fixture")
		s := bufio.NewScanner(os.Stdin)
		for s.Scan() {
			if s.Text() == "exit" {
				break
			}
		}
		os.WriteFile("saved", []byte("committed"), 0600)
		os.Exit(0)
	}
	os.Exit(m.Run())
}
func TestNativeWorkerEntry(t *testing.T) {
	if os.Getenv("ZS_WORKER_TEST") == "1" {
		os.Exit(runNativeWorker(os.Getenv("ZS_ROOT"), os.Getenv("ZS_SESSION")))
	}
}
func nativeFixture(t *testing.T) string {
	t.Helper()
	root := t.TempDir()
	os.MkdirAll(filepath.Join(root, "gamemodes"), 0700)
	os.WriteFile(filepath.Join(root, "gamemodes/zs.amx"), []byte("fixture"), 0600)
	os.WriteFile(filepath.Join(root, "config.json"), []byte(`{"network":{"port":7777,"bind":"127.0.0.1"}}`), 0600)
	if e := initializeSave(context.Background(), root); e != nil {
		t.Fatal(e)
	}
	return root
}
func TestNativeSaveAccountsBackupRestore(t *testing.T) {
	ctx := context.Background()
	root := nativeFixture(t)
	a, e := localAccount(ctx, root, "Survivor", false)
	if e != nil {
		t.Fatal(e)
	}
	same, e := localAccount(ctx, root, "survivor", false)
	if e != nil || same.Token != a.Token {
		t.Fatal("credential recovery failed", e)
	}
	b, _ := os.ReadFile(filepath.Join(root, ".zs-credentials.dat"))
	if strings.Contains(string(b), a.Token) {
		t.Fatal("plaintext vault")
	}
	db, e := openSave(ctx, savePath(root), false)
	if e != nil {
		t.Fatal(e)
	}
	var salt, hash string
	db.QueryRow("SELECT salt,token_hash FROM accounts WHERE name='Survivor'").Scan(&salt, &hash)
	digest := fmt.Sprintf("%X", sha256.Sum256([]byte(a.Token+salt)))
	if digest != hash {
		t.Fatal("Pawn hash mismatch")
	}
	db.Exec("UPDATE characters SET cash=1234 WHERE account_id=1")
	backup, e := backupSave(ctx, savePath(root), filepath.Join(root, "copies"))
	if e != nil {
		t.Fatal(e)
	}
	db.Exec("UPDATE characters SET cash=9999 WHERE account_id=1")
	db.Close()
	if e = restoreSave(ctx, root, backup); e != nil {
		t.Fatal(e)
	}
	db, _ = openSave(ctx, savePath(root), true)
	var cash int
	db.QueryRow("SELECT cash FROM characters WHERE account_id=1").Scan(&cash)
	db.Close()
	if cash != 1234 {
		t.Fatal("restore value", cash)
	}
	newer, e := localAccount(ctx, root, "Survivor", true)
	if e != nil || newer.Token == a.Token {
		t.Fatal("reset failed", e)
	}
	for i := 1; i < 10; i++ {
		if _, e = localAccount(ctx, root, fmt.Sprintf("Player_%d", i), false); e != nil {
			t.Fatal(e)
		}
	}
	if _, e = localAccount(ctx, root, "Player_11", false); e == nil {
		t.Fatal("eleventh account accepted")
	}
	lock, e := acquireHostLock(savePath(root))
	if e != nil {
		t.Fatal(e)
	}
	if _, e = localAccount(ctx, root, "Survivor", true); e == nil {
		t.Fatal("live reset accepted")
	}
	lock.Close()
	os.Remove(filepath.Join(root, ".zs-credentials.dat"))
	if _, e = localAccount(ctx, root, "Survivor", false); e == nil {
		t.Fatal("existing credential silently replaced")
	}
}
func TestLivingWorldMigrationAndRestore(t *testing.T) {
	ctx := context.Background()
	root := nativeFixture(t)
	for _, name := range []string{"Host_Player", "Guest_Player"} {
		if _, err := localAccount(ctx, root, name, false); err != nil {
			t.Fatal(err)
		}
	}
	execSave := func(query string) {
		t.Helper()
		db, err := openSave(ctx, savePath(root), false)
		if err != nil {
			t.Fatal(err)
		}
		defer db.Close()
		if _, err = db.Exec(query); err != nil {
			t.Fatal(err)
		}
	}
	execSave("DROP TABLE vehicle_role_keys; DROP TABLE vehicle_fieldwork; DROP TABLE vehicle_spares; DROP TABLE vehicle_fleets; DROP TABLE vehicle_expeditions; DROP TABLE trace_vehicle_spares; UPDATE characters SET cash=1234;")
	for i := 0; i < 2; i++ {
		if err := initializeSave(ctx, root); err != nil {
			t.Fatal(err)
		}
	}
	copies, err := filepath.Glob(filepath.Join(root, "scriptfiles", "before-migration", "*.sqlite"))
	if err != nil || len(copies) != 1 {
		t.Fatalf("want one pre-migration backup, got %v: %v", copies, err)
	}
	if err := grantLocalWorldEditor(ctx, root, "Host_Player"); err != nil {
		t.Fatal(err)
	}
	execSave("UPDATE lws_camps SET tier=2 WHERE id=0;")
	backup, err := backupSave(ctx, savePath(root), filepath.Join(root, "copies"))
	if err != nil {
		t.Fatal(err)
	}
	execSave("UPDATE lws_camps SET tier=3 WHERE id=0; DROP TABLE lws_meta; CREATE TABLE lws_meta(id INTEGER PRIMARY KEY, version INTEGER NOT NULL); INSERT INTO lws_meta VALUES(1,2);")
	if initializeSave(ctx, root) == nil {
		t.Fatal("future living extension accepted")
	}
	execSave("UPDATE lws_meta SET version=1;")
	if err := restoreSave(ctx, root, backup); err != nil {
		t.Fatal(err)
	}
	db, err := openSave(ctx, savePath(root), true)
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	var tier, cash, editors int
	var editor string
	err = db.QueryRow("SELECT (SELECT tier FROM lws_camps WHERE id=0), (SELECT MIN(cash) FROM characters), (SELECT COUNT(*) FROM lws_editors), (SELECT name FROM lws_editors JOIN accounts ON accounts.id=account_id)").Scan(&tier, &cash, &editors, &editor)
	if err != nil || tier != 2 || cash != 1234 || editors != 1 || editor != "Host_Player" {
		t.Fatalf("restored tier=%d cash=%d editors=%d editor=%q: %v", tier, cash, editors, editor, err)
	}
}

func TestNativeFutureAndInterruptedRestore(t *testing.T) {
	ctx := context.Background()
	root := nativeFixture(t)
	db, _ := openSave(ctx, savePath(root), false)
	db.Exec("PRAGMA user_version=99")
	db.Close()
	if initializeSave(ctx, root) == nil {
		t.Fatal("future database accepted")
	}
	root = nativeFixture(t)

	// The recovery marker lives next to the database, as used by restoreSave.
	os.WriteFile(filepath.Join(root, "scriptfiles", "restore.pending"), []byte("pending"), 0600)
	if initializeSave(ctx, root) == nil {
		t.Fatal("interrupted restore accepted")
	}
}
func TestHostControllerNativeLifecycle(t *testing.T) {
	if runtime.GOOS == "windows" {
		t.Skip("Unix fixture executable")
	}
	t.Setenv("PATH", "")
	root := nativeFixture(t)
	self, _ := os.Executable()
	b, _ := os.ReadFile(self)
	os.WriteFile(filepath.Join(root, "omp-server"), b, 0700)
	h := HostController{workerCommand: func(root, session string) *exec.Cmd {
		c := exec.Command(self, "-test.run=^TestNativeWorkerEntry$")
		c.Env = append(os.Environ(), "ZS_WORKER_TEST=1", "ZS_ROOT="+root, "ZS_SESSION="+session, "ZS_FAKE_SERVER=1")
		return c
	}}
	ctx, cancel := context.WithTimeout(context.Background(), 15*time.Second)
	defer cancel()
	if e := h.Start(ctx, root); e != nil {
		t.Fatal(e)
	}
	t.Cleanup(func() {
		if h.Running() {
			h.Stop(context.Background())
		}
	})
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
	if b, e := os.ReadFile(filepath.Join(root, "saved")); e != nil || string(b) != "committed" {
		t.Fatal("final save missing", e)
	}
	if e := h.Start(ctx, root); e != nil {
		t.Fatal(e)
	}
	h.mu.Lock()
	h.input.Close()
	done := h.done
	h.mu.Unlock()
	select {
	case <-done:
	case <-ctx.Done():
		t.Fatal("EOF did not stop server")
	}
	if h.Running() {
		t.Fatal("still running")
	}
}
func TestNativeMigrations(t *testing.T) {
	for version := 1; version <= 4; version++ {
		t.Run(fmt.Sprint(version), func(t *testing.T) {
			root := t.TempDir()
			ctx := context.Background()
			db, e := openSave(ctx, savePath(root), false)
			if e != nil {
				t.Fatal(e)
			}
			schema, e := os.ReadFile(filepath.Join("..", "server", "tests", "fixtures", fmt.Sprintf("schema_v%d.sql", version)))
			if e != nil {
				t.Fatal(e)
			}
			if _, e = db.Exec(string(schema)); e != nil {
				t.Fatal(e)
			}
			db.Close()
			if e = initializeSave(ctx, root); e != nil {
				t.Fatal(e)
			}
			if e = checkSave(ctx, savePath(root)); e != nil {
				t.Fatal(e)
			}
			copies, _ := filepath.Glob(filepath.Join(root, "scriptfiles", "before-migration", "*.sqlite"))
			if len(copies) != 1 {
				t.Fatal("pre-migration backup missing")
			}
		})
	}
}
func TestNativeRealServer(t *testing.T) {
	runtimeRoot := os.Getenv("ZS_NATIVE_RUNTIME")
	if runtimeRoot == "" {
		t.Skip("set ZS_NATIVE_RUNTIME for actual open.mp test")
	}
	t.Setenv("TMPDIR", "/dev/shm")
	root := nativeFixture(t)
	ctx, cancel := context.WithTimeout(context.Background(), 45*time.Second)
	defer cancel()
	terrainDir := filepath.Join(root, "scriptfiles", "zs_terrain")
	if e := os.MkdirAll(terrainDir, 0700); e != nil {
		t.Fatal(e)
	}
	for i := 0; i < 36; i++ {
		name := fmt.Sprintf("%02d.bin", i)
		data, e := os.ReadFile(filepath.Join("..", "server", "scriptfiles", "zs_terrain", name))
		if e != nil {
			t.Fatal(e)
		}
		if e = os.WriteFile(filepath.Join(terrainDir, name), data, 0600); e != nil {
			t.Fatal(e)
		}
	}
	b, e := os.ReadFile(filepath.Join("..", "server", "config.json"))
	if e != nil {
		t.Fatal(e)
	}
	os.WriteFile(filepath.Join(root, "config.json"), b, 0600)
	b, e = os.ReadFile(filepath.Join("..", "server", "gamemodes", "zs.amx"))
	if e != nil {
		t.Fatal(e)
	}
	os.WriteFile(filepath.Join(root, "gamemodes", "zs.amx"), b, 0600)
	b, _ = os.ReadFile(filepath.Join("..", "server", "schema.sql"))
	os.WriteFile(filepath.Join(root, "schema.sql"), b, 0600)
	filepath.WalkDir(filepath.Join(runtimeRoot, "components"), func(path string, d os.DirEntry, err error) error {
		if err != nil {
			return err
		}
		rel, _ := filepath.Rel(runtimeRoot, path)
		target := filepath.Join(root, rel)
		if d.IsDir() {
			return os.MkdirAll(target, 0700)
		}
		b, e := os.ReadFile(path)
		if e != nil {
			return e
		}
		return os.WriteFile(target, b, 0700)
	})
	for _, dir := range []string{"models", "npcmodes", "filterscripts"} {
		os.MkdirAll(filepath.Join(root, dir), 0700)
	}
	wrapper := "#!/bin/sh\nexport LD_LIBRARY_PATH=/workspace/zs-multiplayer/vendor/compat/lib32:/workspace/zs-multiplayer/vendor/compat/usr/lib32\nexec /workspace/zs-multiplayer/vendor/compat/usr/bin/qemu-i386-static -L /workspace/zs-multiplayer/vendor/compat " + runtimeRoot + "/omp-server < /dev/null\n"
	os.WriteFile(filepath.Join(root, "omp-server"), []byte(wrapper), 0700)
	if e = configureHost(root, 27991, false); e != nil {
		t.Fatal(e)
	}
	if _, e = localAccount(ctx, root, "Native_Host", false); e != nil {
		t.Fatal(e)
	}
	self, _ := os.Executable()
	h := HostController{workerCommand: func(root, session string) *exec.Cmd {
		c := exec.Command(self, "-test.run=^TestNativeWorkerEntry$")
		c.Env = append(os.Environ(), "ZS_WORKER_TEST=1", "ZS_ROOT="+root, "ZS_SESSION="+session)
		return c
	}}
	startDLOnlyFixture(t, ctx, root, "27991", &h)
	t.Cleanup(func() {
		if h.Running() {
			h.Stop(context.Background())
		}
	})
	if e = h.Manage(ctx, root, "backup", ""); e != nil {
		t.Fatal(e)
	}
	if e = h.Stop(ctx); e != nil {
		t.Fatal(e)
	}
	if e = checkSave(ctx, savePath(root)); e != nil {
		t.Fatal(e)
	}
	log, _ := os.ReadFile(filepath.Join(root, "log.txt"))
	if !strings.Contains(string(log), "ZS SHUTDOWN: checkpoint complete") {
		t.Fatal("console-independent shutdown did not checkpoint")
	}
}
func TestNativeLiveWALSnapshot(t *testing.T) {
	root := nativeFixture(t)
	ctx := context.Background()
	localAccount(ctx, root, "Snapshot", false)
	db, _ := openSave(ctx, savePath(root), false)
	defer db.Close()
	tx, e := db.BeginTx(ctx, nil)
	if e != nil {
		t.Fatal(e)
	}
	defer tx.Rollback()
	tx.Exec("UPDATE characters SET cash=98765")
	file, e := backupSave(ctx, savePath(root), filepath.Join(root, "copies"))
	if e != nil {
		t.Fatal(e)
	}
	snapshot, e := openSave(ctx, file, true)
	if e != nil {
		t.Fatal(e)
	}
	defer snapshot.Close()
	var cash int
	snapshot.QueryRow("SELECT cash FROM characters").Scan(&cash)
	if cash != 500 {
		t.Fatal("uncommitted data in backup", cash)
	}
}

func TestHomeWorldUsesSavedCharacterAndCampaign(t *testing.T) {
	ctx := context.Background()
	root := t.TempDir()
	if got := readHomeWorld(ctx, root, "Host_Player"); got.exists {
		t.Fatal("missing world shown as existing")
	}
	if err := initializeSave(ctx, root); err != nil {
		t.Fatal(err)
	}
	if _, err := localAccount(ctx, root, "Host_Player", false); err != nil {
		t.Fatal(err)
	}
	db, err := openSave(ctx, savePath(root), false)
	if err != nil {
		t.Fatal(err)
	}
	_, err = db.Exec("UPDATE characters SET world=603; UPDATE lws_story SET phase=2;")
	db.Close()
	if err != nil {
		t.Fatal(err)
	}
	got := readHomeWorld(ctx, root, "Host_Player")
	if !got.exists || got.location != "Военный бункер" || !strings.Contains(got.chapter, "Глава 3 из 6") {
		t.Fatalf("unexpected world summary: %+v", got)
	}
}
