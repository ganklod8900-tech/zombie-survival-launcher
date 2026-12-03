package main

import (
	"encoding/binary"
	"testing"
)

func TestLauncherLayoutAtSupportedWindowsDPI(t *testing.T) {
	for _, dpi := range []int{96, 120, 144, 192} {
		if scale := fitLayout(dpi, 3840, 2160); scale != float64(dpi)/96 {
			t.Errorf("%d DPI on large display: %.2f", dpi, scale)
		}
		const w, h = 1024, 720
		scale := fitLayout(dpi, w, h)
		if scale <= 0 || scale*homeWindowWidth > float64(w-24) || scale*homeWindowHeight > float64(h-16) {
			t.Errorf("%d DPI on compact display: %.2f", dpi, scale)
		}
	}
}

func TestPlayerRosterRejectedIfIncomplete(t *testing.T) {
	data := []byte{0, 0, 8, 'S', 'u', 'r', 'v', 'i', 'v', 'o', 'r', 0, 0, 0, 0}
	binary.LittleEndian.PutUint16(data[:2], 1)
	result := parsePlayerRoster(data)
	if len(result) != 1 || result[0] != "Survivor" {
		t.Fatalf("parsed %v", result)
	}
	if parsePlayerRoster(data[:len(data)-1]) != nil {
		t.Fatal("incomplete payload accepted")
	}
	if parsePlayerRoster(append(data, 1)) != nil {
		t.Fatal("trailing bytes accepted")
	}
}
