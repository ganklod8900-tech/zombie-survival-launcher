package main

import (
	"context"
	"errors"
	"reflect"
	"strings"
	"testing"
)

func TestConnectionGateRejectsWrongWorldAndDLOnly(t *testing.T) {
	expected := sessionInstance(strings.Repeat("a", 64))
	ok := ServerInfo{Instance: expected, AllowedClients: "0.3.7, 0.3.DL", State: "ready"}
	if e := validateLiveWorld(ok, expected); e != nil {
		t.Fatal(e)
	}
	wrong := ok
	wrong.Instance = sessionInstance(strings.Repeat("b", 64))
	if validateLiveWorld(wrong, expected) == nil {
		t.Fatal("foreign endpoint accepted")
	}
	wrong = ok
	wrong.AllowedClients = "0.3.DL"
	if validateLiveWorld(wrong, expected) == nil {
		t.Fatal("DL-only server accepted for 0.3.7 client")
	}
	wrong = ok
	wrong.Instance = ""
	if validateLiveWorld(wrong, expected) == nil {
		t.Fatal("legacy server accepted without route confirmation")
	}
	wrong = ok
	wrong.State = "storage_error"
	if validateLiveWorld(wrong, expected) == nil {
		t.Fatal("unhealthy world accepted")
	}
}
func TestAlreadyRunningOldWorldIsRepairedBeforeConnecting(t *testing.T) {
	var calls []string
	checks := 0
	steps := worldChecks{Running: func() bool { return true }, Current: func() error { return nil }, Stop: func(context.Context) error { calls = append(calls, "stop"); return nil }, Prepare: func(context.Context) error { calls = append(calls, "prepare"); return nil }, Start: func(context.Context) error { calls = append(calls, "start"); return nil }, Verify: func(context.Context) error {
		checks++
		calls = append(calls, "verify")
		if checks == 1 {
			return errors.New("live server is DL only")
		}
		return nil
	}, Progress: func(string) {}}
	connected := false
	e := runPlayFlow(context.Background(), true, playSteps{Client: func(context.Context) error { return nil }, Host: func(ctx context.Context) error { return ensureVerifiedWorld(ctx, steps) }, Connect: func(context.Context) error { connected = true; calls = append(calls, "connect"); return nil }})
	if e != nil || !connected {
		t.Fatal(e)
	}
	if !reflect.DeepEqual(calls, []string{"verify", "stop", "prepare", "start", "verify", "connect"}) {
		t.Fatal(calls)
	}
}
func TestUnverifiedServerNeverLaunchesGTA(t *testing.T) {
	for _, stopFails := range []bool{false, true} {
		connected, prepared := false, false
		steps := worldChecks{Running: func() bool { return true }, Current: func() error { return errors.New("old") }, Stop: func(context.Context) error {
			if stopFails {
				return errors.New("cannot stop safely")
			}
			return nil
		}, Prepare: func(context.Context) error { prepared = true; return nil }, Start: func(context.Context) error { return nil }, Verify: func(context.Context) error { return errors.New("another process owns the port") }, Progress: func(string) {}}
		e := runPlayFlow(context.Background(), true, playSteps{Client: func(context.Context) error { return nil }, Host: func(ctx context.Context) error { return ensureVerifiedWorld(ctx, steps) }, Connect: func(context.Context) error { connected = true; return nil }})
		if e == nil || connected {
			t.Fatal("GTA launched against rejected endpoint")
		}
		if stopFails && prepared {
			t.Fatal("files changed while old server still running")
		}
	}
}
func TestHealthyRunningWorldIsReused(t *testing.T) {
	unexpected := func(context.Context) error { t.Fatal("healthy world restarted"); return nil }
	e := ensureVerifiedWorld(context.Background(), worldChecks{Running: func() bool { return true }, Current: func() error { return nil }, Stop: unexpected, Prepare: unexpected, Start: unexpected, Verify: func(context.Context) error { return nil }, Progress: func(string) {}})
	if e != nil {
		t.Fatal(e)
	}
}
