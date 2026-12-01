package main

import (
	"bytes"
	"context"
	"encoding/json"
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
	if e := updateSurvivalModels(ctx, game, false); e != nil {
		t.Fatal(e)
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
