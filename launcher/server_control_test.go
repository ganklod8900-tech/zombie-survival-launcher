package main

import (
	"bytes"
	"testing"
)

func TestWindowsOpenMPConsoleUsesUTF16LE(t *testing.T) {
	expected := []byte{'e', 0, 'x', 0, 'i', 0, 't', 0, '\r', 0, '\n', 0}
	if !bytes.Equal(serverConsoleCommand("exit", "windows"), expected) {
		t.Fatal("Windows open.mp would not read the shutdown command")
	}
	if !bytes.Equal(serverConsoleCommand("exit", "linux"), []byte("exit\n")) {
		t.Fatal("Unix protocol changed")
	}
}
