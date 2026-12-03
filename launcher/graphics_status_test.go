package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestGraphicsReportUsesRenderedFrames(t *testing.T) {
	s := defaults()
	if s.Graphics.Preset != 1 {
		t.Fatal("new installations should use medium graphics")
	}
	s.Game = t.TempDir()
	if err := resetGraphicsReport(s.Game); err != nil {
		t.Fatal(err)
	}
	if readGraphicsReport(s.Game) != nil {
		t.Fatal("empty report cannot establish that rendering is active")
	}
	path := filepath.Join(s.Game, graphicsReportName)
	report := "preset=1\npost_hook=1\nworld_hook=1\nshader=0\nstreet=1\nfps=59\np95_ms=21\nreason=8\nshader_profile=3\ncompare=0\n"
	if err := os.WriteFile(path, []byte(report), 0600); err != nil {
		t.Fatal(err)
	}
	if got := graphicsStatusLine(s); !strings.Contains(got, "Шейдер —") || !strings.Contains(got, "сцена да · 59 FPS · P95 21 мс") {
		t.Fatal(got)
	}
	route := report + "landmarks=5\nroom=0\nroute_fps=54\nroute_p95=24\nroute_s=42\nroute_active=0\n"
	if err := os.WriteFile(path, []byte(route), 0600); err != nil {
		t.Fatal(err)
	}
	if got := graphicsStatusLine(s); got != "Маршрут 42 с · 54 FPS · P95 24 мс" {
		t.Fatal(got)
	}
	if err := os.WriteFile(path, []byte(report+"fps=2000\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if readGraphicsReport(s.Game) != nil {
		t.Fatal("invalid result was passed into diagnostics")
	}
}
