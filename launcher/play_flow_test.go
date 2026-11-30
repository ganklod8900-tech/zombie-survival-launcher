package main

import (
	"context"
	"errors"
	"reflect"
	"testing"
	"time"
)

func TestPlayFlowOwnAndFriend(t *testing.T) {
	for _, own := range []bool{true, false} {
		t.Run(map[bool]string{true: "own", false: "friend"}[own], func(t *testing.T) {
			var calls []string
			record := func(s string) func(context.Context) error {
				return func(context.Context) error { calls = append(calls, s); return nil }
			}
			if e := runPlayFlow(context.Background(), own, playSteps{record("client"), record("host"), record("connect")}); e != nil {
				t.Fatal(e)
			}
			expected := []string{"client", "connect"}
			if own {
				expected = []string{"client", "host", "connect"}
			}
			if !reflect.DeepEqual(calls, expected) {
				t.Fatal(calls)
			}
		})
	}
}
func TestPlayWaitContinuesSameClickAndCanCancel(t *testing.T) {
	ctx, cancel := context.WithTimeout(context.Background(), time.Second)
	defer cancel()
	checks, connected := 0, false
	e := runPlayFlow(ctx, false, playSteps{Client: func(ctx context.Context) error {
		return waitPrepared(ctx, time.Millisecond, func() bool { checks++; return checks >= 3 })
	}, Connect: func(context.Context) error { connected = true; return nil }})
	if e != nil || !connected || checks < 3 {
		t.Fatal("setup did not continue into game", e)
	}
	ctx, cancel = context.WithCancel(context.Background())
	cancel()
	connected = false
	e = runPlayFlow(ctx, true, playSteps{Client: func(context.Context) error { t.Fatal("cancelled setup ran"); return nil }, Connect: func(context.Context) error { connected = true; return nil }})
	if !errors.Is(e, context.Canceled) || connected {
		t.Fatal("cancelled play connected", e)
	}
	ctx, cancel = context.WithTimeout(context.Background(), 5*time.Millisecond)
	defer cancel()
	if e = waitPrepared(ctx, time.Millisecond, func() bool { return false }); !errors.Is(e, context.DeadlineExceeded) {
		t.Fatal(e)
	}
}
func TestPlayDependencyFailureDoesNotLaunchGame(t *testing.T) {
	failed := errors.New("preparation failed")
	connected := false
	e := runPlayFlow(context.Background(), true, playSteps{Client: func(context.Context) error { return nil }, Host: func(context.Context) error { return failed }, Connect: func(context.Context) error { connected = true; return nil }})
	if !errors.Is(e, failed) || connected {
		t.Fatal(e)
	}
}
