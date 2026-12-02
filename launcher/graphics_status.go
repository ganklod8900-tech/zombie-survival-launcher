package main

import (
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strconv"
	"strings"
)

const graphicsReportName = "zs-graphics-status.txt"

type graphicsReport struct {
	Preset    int  `json:"preset"`
	PostHook  bool `json:"post_hook"`
	WorldHook bool `json:"world_hook"`
	Shader    bool `json:"shader_drew"`
	Street    bool `json:"street_effects_drew"`
	FPS       int  `json:"sample_fps"`
}

func resetGraphicsReport(game string) error {
	file := filepath.Join(game, graphicsReportName)
	if err := noLinkedParents(game, file); err != nil {
		return err
	}
	return atomicWrite(file, nil)
}

func readGraphicsReport(game string) *graphicsReport {
	if game == "" {
		return nil
	}
	file := filepath.Join(game, graphicsReportName)
	if noLinkedParents(game, file) != nil {
		return nil
	}
	f, err := os.Open(file)
	if err != nil {
		return nil
	}
	defer f.Close()
	raw, err := io.ReadAll(io.LimitReader(f, 257))
	if err != nil || len(raw) == 0 || len(raw) > 256 {
		return nil
	}
	limits := map[string]int{"preset": 3, "post_hook": 1, "world_hook": 1, "shader": 1, "street": 1, "fps": 1000}
	values := map[string]int{}
	for _, line := range strings.Split(strings.TrimSpace(string(raw)), "\n") {
		key, value, cut := strings.Cut(line, "=")
		limit, known := limits[key]
		_, duplicate := values[key]
		n, err := strconv.Atoi(value)
		if !cut || !known || duplicate || err != nil || n < 0 || n > limit {
			return nil
		}
		values[key] = n
	}
	if len(values) != len(limits) {
		return nil
	}
	return &graphicsReport{
		Preset: values["preset"], PostHook: values["post_hook"] == 1, WorldHook: values["world_hook"] == 1,
		Shader: values["shader"] == 1, Street: values["street"] == 1, FPS: values["fps"],
	}
}

func graphicsStatusLine(s Settings) string {
	current := s.Graphics.normalized()
	if current.Preset == 3 {
		return "Исходная графика GTA"
	}
	if current.Preset == 0 {
		return "Лёгкая · без экранного шейдера"
	}
	report := readGraphicsReport(s.Game)
	if report == nil || report.Preset != current.Preset {
		return "Отчёт появится после запуска GTA"
	}
	if !report.PostHook {
		return "Клиент не подключил шейдер"
	}
	if report.FPS == 0 {
		return "Ожидаю первый замер в игре"
	}
	shader, lighting := "—", "—"
	if report.Shader {
		shader = "да"
	}
	if report.Street {
		lighting = "да"
	}
	return fmt.Sprintf("Шейдер %s · сцена %s · %d FPS", shader, lighting, report.FPS)
}
