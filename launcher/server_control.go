package main

import (
	"encoding/binary"
	"path/filepath"
	"unicode/utf16"
)

// open.mp sets stdin to _O_U16TEXT on Windows; its supervisor pipe stays UTF-8.
func serverConsoleCommand(command, platform string) []byte {
	if platform != "windows" {
		return []byte(command + "\n")
	}
	units := utf16.Encode([]rune(command + "\r\n"))
	out := make([]byte, 2*len(units))
	for i, v := range units {
		binary.LittleEndian.PutUint16(out[i*2:], v)
	}
	return out
}
func serverControlPath(root, kind string) string {
	return filepath.Join(root, "scriptfiles", "zs-launcher."+kind)
}
