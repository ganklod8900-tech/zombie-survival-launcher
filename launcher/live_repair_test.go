package main

import (
	"context"
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func startDLOnlyFixture(t *testing.T, ctx context.Context, root, port string, h *HostController) {
	t.Helper()
	file := filepath.Join(root, "config.json")
	b, e := os.ReadFile(file)
	if e != nil {
		t.Fatal(e)
	}
	var c map[string]any
	if e = json.Unmarshal(b, &c); e != nil {
		t.Fatal(e)
	}
	n := c["network"].(map[string]any)
	n["allow_037_clients"] = false
	c["artwork"] = map[string]any{"enable": true}
	b, _ = json.Marshal(c)
	if e = atomicWrite(file, b); e != nil {
		t.Fatal(e)
	}
	if e = h.Start(ctx, root); e != nil {
		t.Fatal(e)
	}
	state, e := readWorker(root)
	if e != nil {
		t.Fatal(e)
	}
	var info ServerInfo
	timeout, cancel := context.WithTimeout(ctx, 5*time.Second)
	defer cancel()
	if e = waitPrepared(timeout, 100*time.Millisecond, func() bool { info, e = queryServer(timeout, "127.0.0.1", port); return e == nil && info.Instance != "" }); e != nil {
		t.Fatal("live server metadata", e)
	}
	if info.AllowedClients != "0.3.DL" {
		t.Fatal("fixture did not reproduce user's protocol rejection", info.AllowedClients)
	}
	if info.Instance != sessionInstance(state.Session) {
		t.Fatal("Go/Pawn session hashes disagree")
	}
	if validateLiveWorld(info, sessionInstance(state.Session)) == nil {
		t.Fatal("live DL-only server was considered usable")
	}
	e = ensureVerifiedWorld(ctx, worldChecks{Running: h.Running, Current: func() error { return nil }, Stop: h.Stop, Prepare: func(ctx context.Context) error { return configureHost(root, mustPort(port), false) }, Start: func(ctx context.Context) error { return h.Start(ctx, root) }, Verify: func(ctx context.Context) error { return verifyManagedEndpoint(ctx, root, port) }, Progress: func(string) {}})
	if e != nil {
		t.Fatal("automatic live compatibility repair failed", e)
	}
	if e = verifyManagedEndpoint(ctx, root, port); e != nil {
		t.Fatal("repaired world not confirmed", e)
	}
}
func mustPort(port string) int {
	n := 0
	for _, r := range port {
		n = n*10 + int(r-'0')
	}
	return n
}
