//go:build !windows

package main

import "os/exec"

func configureServerProcess(c *exec.Cmd) { hideConsole(c) }
