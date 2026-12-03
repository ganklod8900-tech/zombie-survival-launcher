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
	Preset       int  `json:"preset"`
	PostHook     bool `json:"post_hook"`
	WorldHook    bool `json:"world_hook"`
	Shader       bool `json:"shader_drew"`
	Street       bool `json:"street_effects_drew"`
	FPS          int  `json:"sample_fps"`
	P95          int  `json:"p95_frame_ms,omitempty"`
	Landmarks    int  `json:"visible_landmarks,omitempty"`
	Room         int  `json:"room_mode,omitempty"`
	Reason       int  `json:"shader_state"`
	Pipeline     int  `json:"shader_profile"`
	Compare      bool `json:"compare_mode"`
	RouteFPS     int  `json:"route_fps,omitempty"`
	RouteP95     int  `json:"route_p95_ms,omitempty"`
	RouteSeconds int  `json:"route_seconds,omitempty"`
	RouteActive  bool `json:"route_active,omitempty"`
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
	limits := map[string]int{"preset": 3, "post_hook": 1, "world_hook": 1, "shader": 1, "street": 1, "fps": 1000,
		"p95_ms": 100, "reason": 8, "shader_profile": 3, "compare": 1, "landmarks": 8, "room": 5, "route_fps": 1000, "route_p95": 100, "route_s": 620, "route_active": 1}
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
	for _, key := range []string{"preset", "post_hook", "world_hook", "shader", "street", "fps"} {
		if _, ok := values[key]; !ok {
			return nil
		}
	}
	return &graphicsReport{
		Preset: values["preset"], PostHook: values["post_hook"] == 1, WorldHook: values["world_hook"] == 1,
		Shader: values["shader"] == 1, Street: values["street"] == 1, FPS: values["fps"],
		P95: values["p95_ms"], Landmarks: values["landmarks"], Room: values["room"], Reason: values["reason"], Pipeline: values["shader_profile"], Compare: values["compare"] == 1,
		RouteFPS: values["route_fps"], RouteP95: values["route_p95"], RouteSeconds: values["route_s"], RouteActive: values["route_active"] == 1,
	}
}

func graphicsStatusLine(s Settings) string {
	current := s.Graphics.normalized()
	if current.Preset == 3 {
		return "Исходная графика GTA"
	}
	report := readGraphicsReport(s.Game)
	if report == nil || report.Preset != current.Preset {
		return "Отчёт появится после запуска GTA"
	}
	if !report.PostHook {
		return "Клиент не подключил шейдер"
	}
	if report.Compare {
		return "Сравнение A/B · эффекты отключены в GTA"
	}
	if !report.Shader {
		reason := map[int]string{
			2: "точка отрисовки недоступна", 3: "Direct3D не готов",
			4: "шейдер не поддерживается", 5: "размер кадра недоступен",
			6: "кадр не скопирован", 7: "ошибка отрисовки",
		}[report.Reason]
		if reason != "" {
			return "Шейдер · " + reason
		}
	}
	if report.RouteActive {
		return "Идёт замер маршрута · Ctrl+F9 завершает"
	}
	if report.RouteSeconds > 0 {
		return fmt.Sprintf("Маршрут %d с · %d FPS · P95 %d мс", report.RouteSeconds, report.RouteFPS, report.RouteP95)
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
	line := fmt.Sprintf("Шейдер %s · сцена %s · %d FPS", shader, lighting, report.FPS)
	if report.Landmarks > 0 {
		line += fmt.Sprintf(" · объекты %d", report.Landmarks)
	}
	if report.P95 > 0 {
		line += fmt.Sprintf(" · P95 %d мс", report.P95)
	}
	return line
}
