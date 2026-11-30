//go:build !windows

package main

import (
	"os"
	"os/exec"
)

func replaceFile(from, to string) error { return os.Rename(from, to) }

func hideConsole(c *exec.Cmd) {}
