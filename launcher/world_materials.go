package main

import (
	"bytes"
	"context"
	"encoding/json"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

// Edit selected PC texture dictionaries in the player's own game. Alpha,
// compressed texel indices, UVs and unsupported encodings are preserved.
const maxWorldDictionaries = 72

func textureVariation(dictionary, texture string) uint32 {
	var hash uint32 = 2166136261
	for _, value := range dictionary + "/" + texture {
		hash = (hash ^ uint32(value)) * 16777619
	}
	return hash
}

func worldDictionary(name string) bool {
	if !strings.HasSuffix(name, ".txd") || strings.ContainsAny(name, "/\\:") {
		return false
	}
	return matchesTexture(name, "road", "freeway", "tarmac", "dock", "port", "wharf", "sawmill", "warehouse",
		"hospital", "vegstrip", "vgsn", "stormdrain", "sw_", "cs_", "des_", "lawn", "vege",
		"countr", "ce_", "law", "lahills", "sfw", "sfn", "sfse", "vgse", "vgsw", "vegas", "carpark", "retail",
		"gang", "eastls", "lae", "las", "ganton", "grove", "store", "strip", "neon", "shop")
}

func matchesTexture(name string, markers ...string) bool {
	for _, marker := range markers {
		if strings.Contains(name, marker) {
			return true
		}
	}
	return false
}

func surfacePalette(dictionary, name string) (kind int) {
	if matchesTexture(name, "lod", "alpha", "logo", "font", "detail", "shadow", "sky", "traffic", "water") {
		return 0
	}
	switch {
	case matchesTexture(name, "glass", "glazing"):
		return 8
	case matchesTexture(name, "window", "shopfront", "storefront"):
		return 7
	case matchesTexture(name, "sign", "billboard", "neon", "marking", "roadline"):
		return 6
	case matchesTexture(name, "road", "tarmac", "asphalt", "freeway", "junction", "pavement", "sidewalk"):
		return 1
	case matchesTexture(name, "metal", "barrier", "steel", "corrug", "girder", "container", "shutter", "rust"):
		return 2
	case matchesTexture(name, "wood", "plank", "bark", "timber", "board"):
		return 3
	case matchesTexture(name, "concrete", "cement", "brick", "plaster", "wall"):
		return 4
	case matchesTexture(name, "dirt", "gravel", "scrub", "sand", "grass", "mountain"):
		if matchesTexture(dictionary, "des", "cs_", "sw_", "veg") {
			return 5
		}
	}
	return 0
}

func materialTone(kind, w, h, x, y, r, g, b int, seed uint32) (int, int, int) {
	u, v := float64(x)/float64(w), float64(y)/float64(h)
	shade := 0.0
	if w >= 8 && h >= 8 {
		noise := uint32(x*5953+y*3671+kind*104729) ^ seed
		noise ^= noise << 13
		noise ^= noise >> 17
		shade = float64(noise%13) - 6
		switch kind {
		case 1:
			phase := float64(seed&255) * (.9 / 255)
			seam := .30 + phase*.37 + .13*math.Sin(v*13+phase) + .026*math.Sin(v*48)
			gate := math.Sin(v*7+phase) + .45*math.Sin(v*21)
			if math.Abs(u-seam) < .006+.45/float64(w) && gate > -.16 {
				shade -= 31
			}
			branch := seam + (v-.42)*.89
			if v < .58 && v > .32 && math.Abs(u-branch) < .008 {
				shade -= 17
			}
			// A broad repair patch retains stock lane markings at the surface.
			dx, dy := (u-.24-phase*.25)*4.6, (v-.67)*5.4
			d := dx*dx + dy*dy + .095*math.Sin(u*81+v*43)
			if d < .78 {
				shade -= (1 - d) * 17
			}
			if r > 154 && g > 130 && (r-b > 44 || g-b < 33) {
				shade += 7
			}
		case 2:
			shade += 12*math.Sin(u*41+math.Sin(v*18)) + 7*math.Sin(v*35)
		case 3:
			shade += 14 * math.Sin(u*61+2*math.Sin(v*9))
		case 4:
			shade += 11 * math.Sin(u*19) * math.Sin(v*27)
			if u > .17 && u < .82 {
				shade -= 19 * math.Pow((math.Sin(u*73)+1)*.5, 7) * v
			}
			if v > .73 {
				shade -= (v - .73) * 42
			}
		case 5:
			shade += 9 * math.Sin((u-v)*28)
		case 6:
			shade += 11*math.Sin(u*19+v*27) - 9*v
		case 7:
			// Dark openings sit behind irregular strips of sun-bleached board.
			plank := math.Mod(v*4+.15*u, 1)
			if u > .06 && u < .96 && plank > .14 && plank < .78 {
				shade += 28 + 9*math.Sin(v*215+math.Sin(u*7))
				r, g, b = (r+210)/3, (g+168)/3, (b+119)/3
			} else {
				r, g, b = r/3, g/3, b/3
			}
		case 8:
			// Preserve the alpha channel and add weathering only to glass colour.
			runoff := (math.Sin(u*113+float64(seed%31)) + 1) * .5
			shade += math.Pow(runoff, 9)*17*v - 5*(1-v)

		}
	}
	warm := [][3]float64{{}, {.81, .84, .87}, {.97, .83, .71}, {.95, .86, .74}, {.88, .86, .79}, {1.0, .91, .77}, {.78, .74, .67}, {.91, .85, .75}, {.89, .95, 1.03}}
	channel := func(value int, factor float64) int {
		return int(math.Max(0, math.Min(255, float64(value)*factor+shade)))
	}
	return channel(r, warm[kind][0]), channel(g, warm[kind][1]), channel(b, warm[kind][2])
}

func color565(rgb uint16, kind, w, h, x, y int, seed uint32) uint16 {
	r, g, b := materialTone(kind, w, h, x, y, int(rgb>>11)*255/31, (int(rgb>>5)&63)*255/63, (int(rgb)&31)*255/31, seed)
	return uint16(((r*31+127)/255)<<11 | ((g*63+127)/255)<<5 | ((b*31 + 127) / 255))
}

func ageMip(pixels []byte, format uint32, kind, w, h int, seed uint32) bool {
	switch format {
	case 0x31545844, 0x33545844, 0x35545844: // DXT1/3/5
		block, offset := 8, 0
		if format != 0x31545844 {
			block, offset = 16, 8
		}
		bw, bh := (w+3)/4, (h+3)/4
		if len(pixels) != bw*bh*block {
			return false
		}
		for y := 0; y < bh; y++ {
			for x := 0; x < bw; x++ {
				at := (y*bw+x)*block + offset
				left, right := le.Uint16(pixels[at:]), le.Uint16(pixels[at+2:])
				a, b := color565(left, kind, bw, bh, x, y, seed), color565(right, kind, bw, bh, x, y, seed)
				// BC1 switches its alpha/palette interpretation on endpoint order.
				if block == 8 && (left > right) != (a > b) {
					continue
				}
				le.PutUint16(pixels[at:], a)
				le.PutUint16(pixels[at+2:], b)
			}
		}
	case 21, 22: // A8R8G8B8 and X8R8G8B8
		if len(pixels) != w*h*4 {
			return false
		}
		for y := 0; y < h; y++ {
			for x := 0; x < w; x++ {
				at := (y*w + x) * 4
				r, g, b := materialTone(kind, w, h, x, y, int(pixels[at+2]), int(pixels[at+1]), int(pixels[at]), seed)
				pixels[at], pixels[at+1], pixels[at+2] = byte(b), byte(g), byte(r)
			}
		}
	default:
		return false
	}
	return true
}

func ageNativeTexture(data []byte, dictionary string) bool {
	if len(data) < 88 || le.Uint32(data) != 9 || data[87]&6 != 0 {
		return false
	}
	texture := strings.ToLower(string(bytes.TrimRight(data[8:40], "\x00")))
	kind := surfacePalette(dictionary, texture)
	if kind == 0 || le.Uint32(data[72:])&0x6000 != 0 {
		return false
	}
	w, h := int(le.Uint16(data[80:])), int(le.Uint16(data[82:]))
	mips, format := int(data[85]), le.Uint32(data[76:])
	if w < 16 || w > 1024 || h < 16 || h > 1024 || mips < 1 || mips > 11 {
		return false
	}
	// Translucent windows need their original silhouette and lighting.
	if kind == 7 && (data[87]&1 != 0 || (format != 0x31545844 && format != 22)) {
		return false
	}
	updated := append([]byte(nil), data...)
	seed := textureVariation(dictionary, texture)
	at := 88
	for i := 0; i < mips; i++ {
		if at+4 > len(data) {
			return false
		}
		size := uint64(le.Uint32(data[at:]))
		at += 4
		if size > uint64(len(data)-at) {
			return false
		}
		end := at + int(size)
		if !ageMip(updated[at:end], format, kind, max(1, w>>i), max(1, h>>i), seed) {
			return false
		}
		at = end
	}
	copy(data, updated)
	return true
}

func agedDictionary(data []byte, name string) ([]byte, bool) {
	roots, err := rwParts(data)
	if err != nil || len(roots) != 1 || roots[0].kind != 22 {
		return nil, false
	}
	parts, err := rwParts(roots[0].data)
	if err != nil {
		return nil, false
	}
	changed := false
	for i, entry := range parts {
		if entry.kind != 21 {
			continue
		}
		children, err := rwParts(entry.data)
		if err != nil || len(children) == 0 || children[0].kind != 1 || !ageNativeTexture(children[0].data, name) {
			continue
		}
		parts[i].data = rwEncode(children...)
		changed = true
	}
	if !changed {
		return nil, false
	}
	roots[0].data = rwEncode(parts...)
	return rwEncode(roots...), true
}

func updateWorldMaterials(ctx context.Context, game string, restore bool) error {
	dir := filepath.Join(game, ".zs-models")
	receiptPath := filepath.Join(dir, "receipt.json")
	img := filepath.Join(game, "models", "gta3.img")
	for _, path := range []string{img, receiptPath, filepath.Join(dir, "pending.json"), filepath.Join(dir, "original")} {
		if err := noLinkedParents(game, path); err != nil {
			return err
		}
	}
	if err := os.MkdirAll(filepath.Join(dir, "original"), 0700); err != nil {
		return err
	}
	lock, err := lockIMGUpdates(game, dir)
	if err != nil {
		return err
	}
	defer lock.Close()
	file, err := os.OpenFile(img, os.O_RDWR, 0)
	if err != nil {
		return err
	}
	defer file.Close()
	if err = recoverModelJournal(file, filepath.Join(dir, "pending.json")); err != nil {
		return err
	}
	_, slots, err := imgEntries(file, worldDictionary, false)
	if err != nil {
		return err
	}
	receipt := modelReceipt{Original: map[string]string{}, Installed: map[string]string{}}
	stored, err := os.ReadFile(receiptPath)
	if err == nil {
		if json.Unmarshal(stored, &receipt) != nil || receipt.Original == nil || receipt.Installed == nil {
			return fmt.Errorf("Повреждена запись установки материалов")
		}
	} else if !os.IsNotExist(err) {
		return err
	}
	names := make([]string, 0, len(slots))
	for name := range slots {
		names = append(names, name)
	}
	// Reprocess already tracked entries first, then prioritize road assets.
	priority := func(name string) int {
		if receipt.Original[name] != "" {
			return 0
		}
		if matchesTexture(name, "grove", "ganton", "laeroad", "eastls", "lae", "dock", "wharf", "sawmill", "vegstrip", "vegas", "neon") {
			return 1
		}
		if matchesTexture(name, "road", "tarmac", "freeway", "store", "shop", "retail") {
			return 2
		}
		return 3
	}
	sort.Slice(names, func(i, j int) bool {
		a, b := priority(names[i]), priority(names[j])
		if a != b {
			return a < b
		}
		return names[i] < names[j]
	})
	desired := map[string][]byte{}
	count := 0
	for _, name := range names {
		if err = ctx.Err(); err != nil {
			return err
		}
		oldHash := receipt.Original[name]
		if restore && receipt.Installed[name] == "" {
			continue
		}
		if !restore && count >= maxWorldDictionaries && oldHash == "" {
			continue
		}
		current, readErr := imgRead(file, slots[name])
		if readErr != nil {
			if oldHash != "" {
				return readErr
			}
			continue
		}
		backup := filepath.Join(dir, "original", name)
		if err = noLinkedParents(game, backup); err != nil {
			return err
		}
		original := current
		if oldHash != "" {
			original, err = os.ReadFile(backup)
			if err != nil || modelHash(original) != oldHash {
				return fmt.Errorf("Повреждена резервная текстура %s", name)
			}
			hash := modelHash(current)
			if hash != oldHash && hash != receipt.Installed[name] {
				return fmt.Errorf("Другой мод изменил %s. Материалы этой игры сохранены.", name)
			}
		}
		var target []byte
		if restore {
			target = original
		} else {
			var ok bool
			target, ok = agedDictionary(original, name)
			if !ok {
				continue
			}
		}
		count++
		if oldHash == "" {
			if cached, e := os.ReadFile(backup); e == nil && !bytes.Equal(cached, original) {
				return fmt.Errorf("Резервная текстура %s отличается от установленной", name)
			} else if os.IsNotExist(e) {
				if e = atomicWrite(backup, original); e != nil {
					return e
				}
			} else if e != nil {
				return e
			}
			receipt.Original[name] = modelHash(original)
		}
		if !bytes.Equal(current, target) {
			desired[name] = target
		}
		if restore {
			delete(receipt.Installed, name)
		} else {
			receipt.Installed[name] = modelHash(target)
		}
	}
	if len(desired) == 0 {
		return nil
	}
	return applyModelEntries(ctx, file, dir, desired, receipt)
}

// Count installed street dictionaries by reading the archive used by GTA.
func verifyWorldMaterials(game string) (int, error) {
	raw, err := os.ReadFile(filepath.Join(game, ".zs-models", "receipt.json"))
	if os.IsNotExist(err) {
		return 0, nil
	}
	if err != nil {
		return 0, err
	}
	var receipt modelReceipt
	if err := json.Unmarshal(raw, &receipt); err != nil {
		return 0, err
	}
	file, err := os.Open(filepath.Join(game, "models", "gta3.img"))
	if err != nil {
		return 0, err
	}
	defer file.Close()
	selected := func(name string) bool {
		return worldDictionary(name) && receipt.Installed[name] != ""
	}
	_, slots, err := imgEntries(file, selected, true)
	if err != nil {
		return 0, err
	}
	verified := 0
	for name, expected := range receipt.Installed {
		if !selected(name) {
			continue
		}
		slot, ok := slots[name]
		if !ok {
			return 0, fmt.Errorf("в архиве GTA отсутствует %s", name)
		}
		entry, err := imgRead(file, slot)
		if err != nil {
			return 0, err
		}
		if modelHash(entry) != expected {
			return 0, fmt.Errorf("контрольная сумма материалов %s изменилась", name)
		}
		verified++
	}
	return verified, nil
}
