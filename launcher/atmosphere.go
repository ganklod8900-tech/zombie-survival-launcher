package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"math"
	"os"
	"path/filepath"
	"strconv"
	"strings"
)

// Transform the user's classic SA 52-column timecycle, never redistribute it.
// Unsupported layouts are left intact; server weather still supplies the fog.
func wastelandTimecycle(raw []byte) ([]byte, bool) {
	lines := strings.Split(string(raw), "\n")
	rows := 0
	for i, line := range lines {
		text := strings.TrimSpace(line)
		if text == "" || strings.HasPrefix(text, "//") {
			continue
		}
		parts := strings.SplitN(text, "//", 2)
		fields := strings.Fields(parts[0])
		if len(fields) != 52 {
			return nil, false
		}
		values := make([]float64, 52)
		for j, f := range fields {
			n, e := strconv.ParseFloat(f, 64)
			if e != nil || math.IsNaN(n) || math.IsInf(n, 0) {
				return nil, false
			}
			values[j] = n
		}
		for j := 0; j <= 18; j += 3 {
			r, g, b := values[j], values[j+1], values[j+2]
			if r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255 {
				return nil, false
			}
			gray := r*.2126 + g*.7152 + b*.0722
			for k, component := range []float64{r, g, b} {
				v := (gray*.8 + component*.2) * .78
				if v < 12 {
					v = 12
				}
				if k == 0 {
					v *= .93
				}
				fields[j+k] = strconv.Itoa(int(v + .5))
			}
		}
		if values[27] > 360 {
			fields[27] = "360"
		}
		if values[28] > 85 {
			fields[28] = "85"
		}
		// Gentle cold colour grade; preserve the original night/day intensity.
		for _, start := range []int{40, 44} {
			if values[start] > 32 {
				fields[start] = "32"
			}
			fields[start+1] = "100"
			fields[start+2] = "110"
			fields[start+3] = "106"
		}
		lines[i] = strings.Join(fields, "\t")
		if len(parts) > 1 {
			lines[i] += " //" + parts[1]
		}
		rows++
	}
	if rows < 128 {
		return nil, false
	}
	return []byte(strings.Join(lines, "\n")), true
}

const (
	disableColour = 1 << iota
	disableBloom
	disableEdges
	disableContact
	disableArchitecture
	disableVegetation
	disableSky
)

type GraphicsSettings struct {
	StockMaterials bool `json:"stock_materials,omitempty"`
	Disabled       int  `json:"disabled_effects,omitempty"`
	Preset         int  `json:"preset"`
	Effects        int  `json:"effects"`
	Brightness     int  `json:"brightness"`
}

func (g GraphicsSettings) normalized() GraphicsSettings {
	g.Disabled &= disableColour | disableBloom | disableEdges | disableContact | disableArchitecture | disableVegetation | disableSky
	if g.Preset < 0 || g.Preset > 3 {
		g.Preset = 0
	}
	if g.Effects < 0 || g.Effects > 100 {
		g.Effects = 100
	}
	if g.Brightness < 90 || g.Brightness > 115 {
		g.Brightness = 100
	}
	return g
}

func updateSurvivalAtmosphere(game string, restore bool) error {
	return installTimecycle(game, restore, wastelandTimecycle)
}

// World-weather visibility stays identical across graphics presets. Only the
// timecycle palette is graded here, independently of the optional D3D9 pass.
func blackoutTimecycle(original []byte, graphics GraphicsSettings) ([]byte, bool) {
	legacy, ok := wastelandTimecycle(original)
	if !ok {
		return nil, false
	}
	source, grade := strings.Split(string(original), "\n"), strings.Split(string(legacy), "\n")
	weatherRow := 0
	for i, line := range source {
		parts := strings.SplitN(line, "//", 2)
		fields := strings.Fields(parts[0])
		if len(fields) != 52 {
			continue
		}
		styled := strings.Fields(strings.SplitN(grade[i], "//", 2)[0])
		weight := 0.58
		if graphics.Preset == 0 {
			weight = 0.47
		}
		// The classic 52-field format stores eight time bands per weather.
		band := weatherRow % 8
		weather := weatherRow / 8
		weatherRow++
		for j := 0; j < 21; j++ {
			before, _ := strconv.ParseFloat(fields[j], 64)
			after, _ := strconv.ParseFloat(styled[j], 64)
			light := before*(1-weight) + after*weight
			if graphics.Disabled&disableSky == 0 && j >= 9 && j < 15 {
				phase := [][3]float64{{.80, .91, 1.06}, {.88, .95, 1.02}, {1.13, 1.03, .94},
					{.95, 1, 1.08}, {.97, 1.01, 1.08}, {1.15, 1.03, .91}, {1.10, .95, 1.02}, {.82, .89, .99}}
				light *= phase[band][j%3]
				if weather == 8 || weather == 16 {
					light *= [3]float64{.91, .94, 1.02}[j%3]
				}
			}
			if j < 9 && graphics.Preset == 0 {
				light *= float64(graphics.Brightness) / 100
			}
			fields[j] = strconv.Itoa(int(math.Min(255, light) + .5))
		}
		if graphics.Preset == 2 && graphics.Effects > 0 {
			amount := float64(graphics.Effects) / 100
			// These are native world, projected light and pole shadow strengths.
			for _, col := range []int{24, 25, 26} {
				value, _ := strconv.ParseFloat(fields[col], 64)
				if value >= 0 && value <= 255 {
					fields[col] = strconv.Itoa(int(math.Min(255, value*(1+0.18*amount)) + .5))
				}
			}
		}
		source[i] = strings.Join(fields, "\t")
		if len(parts) > 1 {
			source[i] += " //" + parts[1]
		}
	}
	return []byte(strings.Join(source, "\n")), true
}

func applyGraphicsAtmosphere(game string, graphics GraphicsSettings) error {
	graphics = graphics.normalized()
	return installTimecycle(game, graphics.Preset == 3 || graphics.Disabled&disableColour != 0, func(original []byte) ([]byte, bool) {
		return blackoutTimecycle(original, graphics)
	})
}

func installTimecycle(game string, restore bool, transform func([]byte) ([]byte, bool)) error {
	target := filepath.Join(game, "data", "timecyc.dat")
	backup := filepath.Join(game, ".zs-models", "timecyc.original.dat")
	receiptPath := filepath.Join(game, ".zs-models", "timecyc.json")
	for _, path := range []string{target, backup, receiptPath} {
		if e := noLinkedParents(game, path); e != nil {
			return e
		}
	}
	current, e := os.ReadFile(target)
	if os.IsNotExist(e) {
		return nil
	}
	if e != nil {
		return e
	}
	if len(current) > 2<<20 {
		return errors.New("Файл timecyc.dat слишком велик")
	}
	original, e := os.ReadFile(backup)
	if os.IsNotExist(e) {
		if restore {
			return nil
		}
		original = current
	} else if e != nil {
		return e
	}
	desired, ok := transform(original)
	if !ok {
		return nil
	}
	var receipt struct{ Original, Installed string }
	stored, e := os.ReadFile(receiptPath)
	if e == nil {
		if json.Unmarshal(stored, &receipt) != nil || receipt.Original != modelHash(original) {
			return errors.New("Повреждена резервная цветокоррекция")
		}
	} else if !os.IsNotExist(e) {
		return e
	}
	// Also recognise the two complete states after an interrupted atomic replace.
	if !bytes.Equal(current, original) && !bytes.Equal(current, desired) && receipt.Installed != modelHash(current) {
		return errors.New("timecyc.dat изменён другим модом; автоматическая замена остановлена")
	}
	if restore {
		return atomicWrite(target, original)
	}
	if bytes.Equal(current, desired) {
		return nil
	}
	if e = atomicWrite(backup, original); e != nil {
		return e
	}
	receipt.Original = modelHash(original)
	receipt.Installed = modelHash(desired)
	stored, _ = json.Marshal(receipt)
	if e = atomicWrite(receiptPath, stored); e != nil {
		return e
	}
	return atomicWrite(target, desired)
}
