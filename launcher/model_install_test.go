package main

import (
	"bytes"
	"context"
	"encoding/json"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"testing"
)

func syntheticGameIMG(t *testing.T) (string, map[string][]byte) {
	t.Helper()
	game := t.TempDir()
	if e := os.MkdirAll(filepath.Join(game, "models"), 0700); e != nil {
		t.Fatal(e)
	}
	header := make([]byte, 2048)
	copy(header, "VER2")
	le.PutUint32(header[4:], uint32(len(infectedNames)))
	data := append([]byte(nil), header...)
	originals := map[string][]byte{}
	for i, name := range infectedNames {
		model, e := infectedModels.ReadFile("assets/infected/" + name)
		if e != nil {
			t.Fatal(e)
		}
		root, parts, e := pedClump(model)
		if e != nil {
			t.Fatal(e)
		}
		// A distinct original geometry revision; all source skeleton/mesh data remain valid.
		for j := range parts {
			if parts[j].kind == 26 {
				parts[j].version--
			}
		}
		root.data = rwEncode(parts...)
		original := rwEncode(root)
		originals[name] = original
		sector := len(data) / 2048
		count := (len(original) + 2047) / 2048
		at := 8 + i*32
		le.PutUint32(data[at:], uint32(sector))
		le.PutUint32(data[at+4:], uint32(count))
		copy(data[at+8:at+32], name)
		padded := make([]byte, count*2048)
		copy(padded, original)
		data = append(data, padded...)
	}
	if e := os.WriteFile(filepath.Join(game, "models", "gta3.img"), data, 0600); e != nil {
		t.Fatal(e)
	}
	return game, originals
}
func readGameModels(t *testing.T, game string) map[string][]byte {
	t.Helper()
	f, e := os.Open(filepath.Join(game, "models", "gta3.img"))
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	_, slots, e := imgDirectory(f)
	if e != nil {
		t.Fatal(e)
	}
	data := map[string][]byte{}
	for name, slot := range slots {
		data[name], e = imgRead(f, slot)
		if e != nil {
			t.Fatal(e)
		}
	}
	return data
}
func TestOriginalInfectedModelsRebindInstallRestore(t *testing.T) {
	game, originals := syntheticGameIMG(t)
	ctx := context.Background()
	if err := prepareSurvivalModels(ctx, game); err != nil {
		t.Fatalf("compatible model set not installed: %v", err)
	}
	installed := readGameModels(t, game)
	for _, name := range infectedNames {
		if bytes.Equal(installed[name], originals[name]) {
			t.Fatal("model not replaced", name)
		}
		_, origParts, _ := pedClump(originals[name])
		_, newParts, e := pedClump(installed[name])
		if e != nil {
			t.Fatal(e)
		}
		oldFrames, _ := rwFind(origParts, 14)
		newFrames, _ := rwFind(newParts, 14)
		if !bytes.Equal(oldFrames.data, newFrames.data) {
			t.Fatal("source animation skeleton changed")
		}
		_, og, on, _ := pedGeometry(origParts)
		oskin, _ := pedSkin(og, on)
		_, ng, nn, _ := pedGeometry(newParts)
		nskin, e := pedSkin(ng, nn)
		if e != nil {
			t.Fatal(e)
		}
		oldAt := 4 + int(oskin.data[1]) + on*20
		newAt := 4 + int(nskin.data[1]) + nn*20
		if !bytes.Equal(oskin.data[oldAt:oldAt+int(oskin.data[0])*64], nskin.data[newAt:newAt+int(nskin.data[0])*64]) {
			t.Fatal("source bind matrices not preserved")
		}
		backup, e := os.ReadFile(filepath.Join(game, ".zs-models", "original", name))
		if e != nil || !bytes.Equal(backup, originals[name]) {
			t.Fatal("original backup lost", e)
		}
	}
	before, _ := os.Stat(filepath.Join(game, "models", "gta3.img"))
	if e := updateSurvivalModels(ctx, game, false); e != nil {
		t.Fatal(e)
	}
	after, _ := os.Stat(filepath.Join(game, "models", "gta3.img"))
	if before.Size() != after.Size() {
		t.Fatal("idempotent install appended again")
	}
	if e := updateSurvivalModels(ctx, game, true); e != nil {
		t.Fatal(e)
	}
	for name, data := range readGameModels(t, game) {
		if !bytes.Equal(data, originals[name]) {
			t.Fatal("restore did not recover original", name)
		}
	}
	if e := updateSurvivalModels(ctx, game, false); e != nil {
		t.Fatal("re-enable", e)
	}
}
func TestInfectedPaintBlendWeightsAndRetargetedBounds(t *testing.T) {
	for _, name := range infectedNames {
		t.Run(name, func(t *testing.T) {
			authored, err := infectedModels.ReadFile("assets/infected/" + name)
			if err != nil {
				t.Fatal(err)
			}
			bound, err := bindPedModel(authored, authored)
			if err != nil {
				t.Fatal(err)
			}
			_, parts, err := pedClump(bound)
			if err != nil {
				t.Fatal(err)
			}
			_, geometry, count, err := pedGeometry(parts)
			if err != nil {
				t.Fatal(err)
			}
			model, err := rwFind(geometry, 1)
			if err != nil {
				t.Fatal(err)
			}
			raw := model.data
			flags := le.Uint16(raw)
			triangles := int(le.Uint32(raw[4:]))
			if flags&8 == 0 || triangles < 6000 || triangles > 9200 {
				t.Fatalf("expected painted geometry in budget, got %d triangles", triangles)
			}
			header := 16 + count*4 + int(raw[2])*count*8 + triangles*8
			if header+24+count*12 > len(raw) {
				t.Fatal("truncated geometry")
			}
			center := readPedVector(raw[header:])
			radius := float64(math.Float32frombits(le.Uint32(raw[header+12:])))
			for i := 0; i < count; i++ {
				point := readPedVector(raw[header+24+i*12:])
				distance := point.sub(center).length()
				if !(distance <= radius) {
					t.Fatalf("vertex %d lies outside the culling sphere", i)
				}
			}
			skin, err := pedSkin(geometry, count)
			if err != nil {
				t.Fatal(err)
			}
			weightsAt := 4 + int(skin.data[1]) + count*4
			blended := 0
			for i := 0; i < count; i++ {
				positive := 0
				for j := 0; j < 4; j++ {
					w := math.Float32frombits(le.Uint32(skin.data[weightsAt+i*16+j*4:]))
					if w > .001 {
						positive++
					}
				}
				if positive > 1 {
					blended++
				}
			}
			if blended < count/8 {
				t.Fatalf("smooth skin weights missing, %d of %d vertices blended", blended, count)
			}
		})
	}
}

func TestIMGTransactionCancellationAndCrashRecovery(t *testing.T) {
	game, _ := syntheticGameIMG(t)
	path := filepath.Join(game, "models", "gta3.img")
	original, _ := os.ReadFile(path)
	f, e := os.OpenFile(path, os.O_RDWR, 0)
	if e != nil {
		t.Fatal(e)
	}
	defer f.Close()
	header, _, e := imgDirectory(f)
	if e != nil {
		t.Fatal(e)
	}
	dir := filepath.Join(game, ".zs-models")
	os.MkdirAll(dir, 0700)
	receipt := []byte(`{"original":{},"installed":{}}`)
	os.WriteFile(filepath.Join(dir, "receipt.json"), receipt, 0600)
	raw, _ := json.Marshal(modelJournal{Header: header, Size: int64(len(original)), Receipt: receipt, HadReceipt: true})
	os.WriteFile(filepath.Join(dir, "pending.json"), raw, 0600)
	f.WriteAt([]byte("BAD!"), 0)
	f.WriteAt([]byte("partly appended"), int64(len(original)))
	os.WriteFile(filepath.Join(dir, "receipt.json"), []byte("partial receipt"), 0600)
	if e := recoverModelJournal(f, filepath.Join(dir, "pending.json")); e != nil {
		t.Fatal(e)
	}
	restored, _ := os.ReadFile(path)
	if !bytes.Equal(restored, original) {
		t.Fatal("crash recovery changed source IMG")
	}
	got, _ := os.ReadFile(filepath.Join(dir, "receipt.json"))
	if !bytes.Equal(got, receipt) {
		t.Fatal("receipt not rolled back")
	}
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if e := updateSurvivalModels(ctx, game, false); e == nil {
		t.Fatal("cancelled installation succeeded")
	}
	got, _ = os.ReadFile(path)
	if !bytes.Equal(got, original) {
		t.Fatal("cancelled install changed source IMG")
	}
}
func TestModelsRespectSubsequentThirdPartyChanges(t *testing.T) {
	game, _ := syntheticGameIMG(t)
	if e := updateSurvivalModels(context.Background(), game, false); e != nil {
		t.Fatal(e)
	}
	path := filepath.Join(game, "models", "gta3.img")
	f, _ := os.OpenFile(path, os.O_RDWR, 0)
	_, slots, e := imgDirectory(f)
	if e != nil {
		t.Fatal(e)
	}
	f.WriteAt([]byte{0x7f}, int64(slots[infectedNames[0]].sector)*2048+20)
	f.Close()
	before, _ := os.ReadFile(path)
	if e := updateSurvivalModels(context.Background(), game, false); e == nil {
		t.Fatal("third-party change overwritten")
	}
	after, _ := os.ReadFile(path)
	if !bytes.Equal(before, after) {
		t.Fatal("failed validation modified IMG")
	}
}
func TestTerrainInstallerOnlyAllowsImmutableChunks(t *testing.T) {
	for _, name := range []string{"scriptfiles/survival.sqlite", "scriptfiles/zs_terrain/36.bin", "scriptfiles/zs_terrain/00.bin/../survival.sqlite", "scriptfiles/zs_terrain/0.bin", "scriptfiles/zs_terrain/aa.bin"} {
		if terrainAssetName(name) {
			t.Fatal(name)
		}
	}
	for _, name := range []string{"scriptfiles/zs_terrain/00.bin", "scriptfiles/zs_terrain/35.bin"} {
		if !terrainAssetName(name) {
			t.Fatal(name)
		}
	}
}
func FuzzPedRebindingRejectsCorruptSources(f *testing.F) {
	model, _ := infectedModels.ReadFile("assets/infected/swmotr3.dff")
	f.Add(model)
	f.Add([]byte("not a DFF"))
	f.Fuzz(func(t *testing.T, source []byte) {
		if len(source) > 2<<20 {
			t.Skip()
		}
		_, _ = bindPedModel(source, model)
	})
}

func TestStockInfectedArchiveIsRepairedWithExistingReceipt(t *testing.T) {
	game, _ := syntheticGameIMG(t)
	path := filepath.Join(game, "models", "gta3.img")
	original, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	ctx := context.Background()
	if err := updateSurvivalModels(ctx, game, false); err != nil {
		t.Fatal(err)
	}
	if err := verifySurvivalModels(game); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(path, original, 0600); err != nil {
		t.Fatal(err)
	}
	if err := verifySurvivalModels(game); err == nil {
		t.Fatal("a restored stock archive passed the active model check")
	}
	if err := updateSurvivalModels(ctx, game, false); err != nil {
		t.Fatal(err)
	}
	if err := verifySurvivalModels(game); err != nil {
		t.Fatal(err)
	}
}

func TestMissingModelIsInsertedAndRestoredAcrossDirectorySector(t *testing.T) {
	game, originals := syntheticGameIMG(t)
	path := filepath.Join(game, "models", "gta3.img")
	image, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	missing := infectedNames[len(infectedNames)-1]
	missingAt := 8 + (len(infectedNames)-1)*32 + 8
	clear(image[missingAt : missingAt+24])
	copy(image[missingAt:missingAt+24], "otherped.dff")
	// A directory of 63 entries fits in one sector. One more entry overlaps
	// the first payload sector, where a live unrelated asset also points.
	for i := len(infectedNames); i < 63; i++ {
		at := 8 + i*32
		copy(image[at:at+8], image[8:16])
		copy(image[at+8:at+32], fmt.Sprintf("unrelated_%d.dff", i))
	}
	le.PutUint32(image[4:8], 63)
	if err = os.WriteFile(path, image, 0600); err != nil {
		t.Fatal(err)
	}
	ctx := context.Background()
	for i := 0; i < 2; i++ {
		if err = prepareSurvivalModels(ctx, game); err != nil {
			t.Fatal(err)
		}
		models := readGameModels(t, game)
		standalone, err := infectedModels.ReadFile("assets/infected/" + missing)
		if err != nil || !bytes.Equal(models[missing], standalone) {
			t.Fatal("the missing slot did not receive the actual bundled DFF", err)
		}
	}
	if err = updateSurvivalModels(ctx, game, true); err != nil {
		t.Fatal(err)
	}
	file, err := os.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer file.Close()
	header, slots, err := imgEntries(file, func(string) bool { return true }, true)
	if err != nil {
		t.Fatal(err)
	}
	if le.Uint32(header[4:8]) != 63 {
		t.Fatal("restore failed to remove the added model")
	}
	if _, exists := slots[missing]; exists {
		t.Fatal("added slot survived restore")
	}
	for name, expected := range originals {
		if name == missing {
			name = "otherped.dff"
		}
		if got, err := imgRead(file, slots[name]); err != nil || !bytes.Equal(got, expected) {
			t.Fatalf("%s not preserved: %v", name, err)
		}
	}
	if got, err := imgRead(file, slots["unrelated_62.dff"]); err != nil || !bytes.Equal(got, originals[infectedNames[0]]) {
		t.Fatal("payload overlapping the grown directory was damaged", err)
	}
}

func TestJournalRestoresFirstSectorAfterDirectoryExpansion(t *testing.T) {
	game, _ := syntheticGameIMG(t)
	path := filepath.Join(game, "models", "gta3.img")
	image, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	file, err := os.OpenFile(path, os.O_RDWR, 0)
	if err != nil {
		t.Fatal(err)
	}
	defer file.Close()
	dir := filepath.Join(game, ".zs-models")
	journal := filepath.Join(dir, "pending.json")
	const expandedEnd = 2056
	raw, err := json.Marshal(modelJournal{Header: image[:expandedEnd], Size: int64(len(image))})
	if err != nil {
		t.Fatal(err)
	}
	if err = atomicWrite(journal, raw); err != nil {
		t.Fatal(err)
	}
	if _, err = file.WriteAt([]byte("OVERLAP!"), 2048); err != nil {
		t.Fatal(err)
	}
	if err = recoverModelJournal(file, journal); err != nil {
		t.Fatal(err)
	}
	if got, err := os.ReadFile(path); err != nil || !bytes.Equal(got, image) {
		t.Fatal("journal did not restore first-sector bytes", err)
	}
}

func TestInstallsAuthoredPackWhenAllSourceModelsAreMissing(t *testing.T) {
	game, _ := syntheticGameIMG(t)
	path := filepath.Join(game, "models", "gta3.img")
	image, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	for i := range infectedNames {
		at := 8 + 32*i + 8
		clear(image[at : at+24])
		copy(image[at:at+24], fmt.Sprintf("source_%d.dff", i))
	}
	if err = os.WriteFile(path, image, 0600); err != nil {
		t.Fatal(err)
	}
	if err = prepareSurvivalModels(context.Background(), game); err != nil {
		t.Fatal(err)
	}
	installed := readGameModels(t, game)
	for _, name := range infectedNames {
		authored, err := infectedModels.ReadFile("assets/infected/" + name)
		if err != nil || !bytes.Equal(installed[name], authored) {
			t.Fatalf("%s was not installed from the bundled pack: %v", name, err)
		}
	}
}
