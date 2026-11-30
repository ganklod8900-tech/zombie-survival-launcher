package main

import (
	"context"
	"time"
)

// Every dependency completes before the next stage. A prepared client continues
// the same click; remote play never prepares or starts a local server.
type playSteps struct {
	Client  func(context.Context) error
	Host    func(context.Context) error
	Connect func(context.Context) error
}

func runPlayFlow(ctx context.Context, own bool, steps playSteps) error {
	stages := []func(context.Context) error{steps.Client}
	if own {
		stages = append(stages, steps.Host)
	}
	stages = append(stages, steps.Connect)
	for _, stage := range stages {
		if e := ctx.Err(); e != nil {
			return e
		}
		if e := stage(ctx); e != nil {
			return e
		}
	}
	return nil
}
func waitPrepared(ctx context.Context, interval time.Duration, ready func() bool) error {
	if ready() {
		return nil
	}
	tick := time.NewTicker(interval)
	defer tick.Stop()
	for {
		select {
		case <-ctx.Done():
			return ctx.Err()
		case <-tick.C:
			if ready() {
				return nil
			}
		}
	}
}
