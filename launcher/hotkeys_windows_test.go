//go:build windows

package main

import (
	"os"
	"path/filepath"
	"syscall"
	"testing"
)

func TestWindowsActualKeyBridgePolicy(t *testing.T) {
	dir := t.TempDir()
	raw, e := hotkeyFiles.ReadFile("assets/hotkeys/ZS-Keys.asi")
	if e != nil {
		t.Fatal(e)
	}
	path := filepath.Join(dir, "ZS-Keys.asi")
	if e = os.WriteFile(path, raw, 0600); e != nil {
		t.Fatal(e)
	}
	dll, e := syscall.LoadDLL(path)
	if e != nil {
		t.Fatal(e)
	}
	defer dll.Release()
	reset, e := dll.FindProc("ZS_TestReset@0")
	if e != nil {
		t.Fatal(e)
	}
	key, e := dll.FindProc("ZS_TestKey@28")
	if e != nil {
		t.Fatal(e)
	}
	call := func(event, vk, repeat, active, blocked, mods, at uintptr) uintptr {
		result, _, _ := key.Call(event, vk, repeat, active, blocked, mods, at)
		return result
	}
	reset.Call()
	if call(1, 77, 0, 1, 0, 0, 100) != 1 || call(1, 77, 1, 1, 0, 0, 120) != 0 || call(2, 77, 0, 1, 0, 0, 150) != 0 {
		t.Fatal("M press/repeat/release")
	}
	reset.Call()
	if call(1, 18, 0, 1, 0, 0, 200) != 0 || call(2, 18, 0, 1, 0, 0, 300) != 2 {
		t.Fatal("Alt tap")
	}
	reset.Call()
	call(1, 18, 0, 1, 0, 0, 310)
	call(1, 87, 1, 1, 0, 0, 320)
	if call(2, 18, 0, 1, 0, 0, 350) != 2 {
		t.Fatal("walking prevented a simple Alt tap")
	}
	reset.Call()
	call(1, 18, 0, 1, 0, 0, 400)
	call(1, 9, 0, 1, 0, 1, 450)
	if call(2, 18, 0, 1, 0, 0, 500) != 0 {
		t.Fatal("Alt+Tab triggered interaction")
	}
	reset.Call()
	call(1, 18, 0, 1, 0, 0, 500)
	call(3, 0, 0, 0, 0, 0, 550)
	if call(2, 18, 0, 1, 0, 0, 600) != 0 {
		t.Fatal("focus return triggered interaction")
	}
	for _, vk := range []uintptr{77, 18} {
		reset.Call()
		if call(1, vk, 0, 1, 1, 0, 700) != 0 || call(2, vk, 0, 1, 1, 0, 750) != 0 {
			t.Fatal("chat/dialog consumed a key")
		}
	}
	reset.Call()
	call(1, 18, 0, 1, 0, 0, 800)
	if call(2, 18, 0, 1, 0, 0, 1400) != 0 {
		t.Fatal("held Alt triggered an action")
	}
	reset.Call()
	if call(1, 77, 0, 0, 0, 0, 1500) != 0 {
		t.Fatal("unconfigured or inactive server got a command")
	}
}
