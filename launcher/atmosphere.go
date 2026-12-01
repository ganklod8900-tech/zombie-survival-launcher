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
func updateSurvivalAtmosphere(game string, restore bool) error {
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
	desired, ok := wastelandTimecycle(original)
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
	if !bytes.Equal(current, original) && !bytes.Equal(current, desired) {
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
