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
	for i := uintptr(0); i < 3; i++ {
		reset.Call()
		call(1, 18, 0, 1, 0, 0, 301)
		if call(1, '1'+i, 0, 1, 0, 0, 302) != 3+i || call(1, '1'+i, 1, 1, 0, 0, 303) != 0 ||
			call(2, 18, 0, 1, 0, 0, 304) != 0 {
			t.Fatal("Alt shortcut repeats or also opens the interaction menu")
		}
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
	remapped, err := dll.FindProc("ZS_TestRemapped@28")
	if err != nil {
		t.Fatal(err)
	}
	reset.Call()
	old, _, _ := remapped.Call(1, 77, 0, 1, 0, 0, 1600)
	menu, _, _ := remapped.Call(1, 74, 0, 1, 0, 0, 1610)
	remapped.Call(1, 69, 0, 1, 0, 0, 1620)
	interact, _, _ := remapped.Call(2, 69, 0, 1, 0, 0, 1700)
	if old != 0 || menu != 1 || interact != 2 {
		t.Fatal("remapped menu and interaction did not replace the default keys")
	}
	decode, err := dll.FindProc("ZS_TestDecodeRussian@0")
	if err != nil {
		t.Fatal(err)
	}
	ok, _, _ := decode.Call()
	if ok != 1 {
		t.Fatal("the actual game module does not decode Cyrillic text")
	}
	animation, err := dll.FindProc("ZS_TestHudAnimation@0")
	if err != nil {
		t.Fatal(err)
	}
	if result, _, _ := animation.Call(); result != 1 {
		t.Fatal("the game module did not interpolate a valid HUD status")
	}
	font, err := dll.FindProc("ZS_TestCyrillicFont@0")
	if err != nil {
		t.Fatal(err)
	}
	ok, _, _ = font.Call()
	if ok != 1 {
		t.Fatal("Windows HUD font is missing Cyrillic glyphs")
	}

	world, err := dll.FindProc("ZS_TestWorldGraphics@0")
	if err != nil {
		t.Fatal(err)
	}
	if ok, _, _ := world.Call(); ok != 1 {
		t.Fatal("the actual game module rejected valid world effect records or accepted invalid coordinates")
	}

	depth, err := dll.FindProc("ZS_TestWorldDepth@0")
	if err != nil {
		t.Fatal(err)
	}
	switch value, _, _ := depth.Call(); value {
	case 0:
		t.Fatal("world graphics did not darken the expected pixel in the D3D9 depth fixture")
	case 1:
		t.Log("D3D9 depth-tested ground effect rendered and read back")
	case 2:
		t.Log("D3D9 device unavailable on this Windows runner; protocol and shader tests continued")
	default:
		t.Fatalf("unexpected graphics test result %d", value)
	}

	shader, err := dll.FindProc("ZS_TestAtmosphere@4")
	if err != nil {
		t.Fatal(err)
	}
	for _, detail := range []uintptr{0, 1} {
		if compiled, _, _ := shader.Call(detail); compiled != 1 {
			t.Fatalf("D3D9 graphics preset %d did not compile or rejected the atmosphere signal", detail)
		}
	}
}
