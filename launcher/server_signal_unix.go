//go:build !windows

package main

import (
	"context"
	"errors"
)

func runServerSignal(root string, pid int) int { return 1 }
func gracefulServerSignal(ctx context.Context, root string, pid int) error {
	return errors.New("Console control fallback is Windows-only")
}

func stopLegacyWorker(ctx context.Context, root string, state workerState) error { return nil }
