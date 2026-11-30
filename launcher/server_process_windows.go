//go:build windows

package main

import "os/exec"

func configureServerProcess(c *exec.Cmd) { hideConsole(c); c.SysProcAttr.CreationFlags |= 0x10 } // CREATE_NEW_CONSOLE isolates control events.
