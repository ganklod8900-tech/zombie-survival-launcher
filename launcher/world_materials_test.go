package main

import (
	"bytes"
	"context"
	"os"
	"path/filepath"
	"testing"
)

func testRoadTXD(name string, format uint32, texels []byte) []byte {
	version := uint32(0x1803ffff)
	data := make([]byte, 92+len(texels))
	le.PutUint32(data, 9)
	copy(data[8:], name)
	le.PutUint32(data[76:], format)
	le.PutUint16(data[80:], 16)
	le.PutUint16(data[82:], 16)
	data[85] = 1
	le.PutUint32(data[88:], uint32(len(texels)))
	copy(data[92:], texels)
	texture := rwPart{21, version, rwEncode(rwPart{1, version, data}, rwPart{3, version, nil})}
	return rwEncode(rwPart{22, version, rwEncode(rwPart{1, version, []byte{1, 0, 2, 0}}, texture)})
}

func TestWorldMaterialsPreserveRenderWareAlphaAndBounds(t *testing.T) {
	bc1 := make([]byte, 128)
	for i := 0; i < len(bc1); i += 8 {
		le.PutUint16(bc1[i:], 0xB9C2)
		le.PutUint16(bc1[i+2:], 0x7313)
		le.PutUint32(bc1[i+4:], 0xf3bb8afe)
	}
	original := testRoadTXD("asphalt_old", 0x31545844, bc1)
	edited, ok := agedDictionary(original, "roads_sf.txd")
	if !ok || len(edited) != len(original) || bytes.Equal(edited, original) {
		t.Fatal("road was not modified")
	}
	payload := len(edited) - 12 - len(bc1)
	for i := 0; i < len(bc1); i += 8 {
		at := payload + i
		if !bytes.Equal(original[at+4:at+8], edited[at+4:at+8]) ||
			(le.Uint16(edited[at:]) > le.Uint16(edited[at+2:])) != (le.Uint16(original[at:]) > le.Uint16(original[at+2:])) {
			t.Fatal("BC1 indices or alpha mode changed")
		}
	}
	if _, ok := agedDictionary(testRoadTXD("asphalt_old", 0x31545844, bc1[:96]), "roads_sf.txd"); ok {
		t.Fatal("truncated texture accepted")
	}
	if _, ok := agedDictionary(testRoadTXD("road_shadow", 0x31545844, bc1), "roads_sf.txd"); ok {
		t.Fatal("alpha-only shadow was edited")
	}
}

func TestWorldMaterialsWorkBesideInfectedPackAndRestore(t *testing.T) {
	game, _ := syntheticGameIMG(t)
	path := filepath.Join(game, "models", "gta3.img")
	raw, e := os.ReadFile(path)
	if e != nil {
		t.Fatal(e)
	}
	texels := bytes.Repeat([]byte{90, 125, 160, 250}, 256)
	original := testRoadTXD("road_port", 21, texels)
	name := "roads_sf.txd"
	offset := 8 + len(infectedNames)*32
	le.PutUint32(raw[4:], uint32(len(infectedNames)+1))
	le.PutUint32(raw[offset:], uint32(len(raw)/2048))
	le.PutUint16(raw[offset+4:], 1)
	copy(raw[offset+8:offset+32], name)
	slot := make([]byte, 2048)
	copy(slot, original)
	if err := os.WriteFile(path, append(raw, slot...), 0600); err != nil {
		t.Fatal(err)
	}
	ctx := context.Background()
	if e = updateWorldMaterials(ctx, game, false); e != nil {
		t.Fatal(e)
	}
	if count, err := verifyWorldMaterials(game); err != nil || count != 1 {
		t.Fatalf("installed archive should verify one street dictionary: count=%d, err=%v", count, err)
	}
	readTexture := func() []byte {
		f, e := os.Open(path)
		if e != nil {
			t.Fatal(e)
		}
		defer f.Close()
		_, slots, e := imgEntries(f, worldDictionary, true)
		if e != nil {
			t.Fatal(e)
		}
		data, e := imgRead(f, slots[name])
		if e != nil {
			t.Fatal(e)
		}
		return data
	}
	installed := readTexture()
	if bytes.Equal(installed, original) {
		t.Fatal("world pack was not applied")
	}
	if e = updateSurvivalModels(ctx, game, false); e != nil {
		t.Fatal(e)
	}
	before, _ := os.Stat(path)
	if installedAgain := readTexture(); !bytes.Equal(installedAgain, installed) {
		t.Fatal("ped installation changed the road")
	}
	if e = updateWorldMaterials(ctx, game, false); e != nil {
		t.Fatal(e)
	}
	after, _ := os.Stat(path)
	if before.Size() != after.Size() {
		t.Fatal("repeated launch grew the archive")
	}
	if e = updateSurvivalModels(ctx, game, true); e != nil {
		t.Fatal(e)
	}
	if !bytes.Equal(readTexture(), installed) {
		t.Fatal("restoring peds removed the road pack")
	}
	if e = updateWorldMaterials(ctx, game, true); e != nil {
		t.Fatal(e)
	}
	if !bytes.Equal(readTexture(), original) {
		t.Fatal("disabling materials did not restore the exact TXD")
	}
	before, _ = os.Stat(path)
	if e = updateWorldMaterials(ctx, game, false); e != nil {
		t.Fatal(e)
	}
	if e = updateWorldMaterials(ctx, game, true); e != nil {
		t.Fatal(e)
	}
	after, _ = os.Stat(path)
	if before.Size() != after.Size() {
		t.Fatal("toggling textures duplicated the already backed archive data")
	}
}

func TestPaintedStorefrontPreservesTranslucentWindow(t *testing.T) {
	pixels := bytes.Repeat([]byte{120, 155, 170, 255}, 256)
	painted := testRoadTXD("eastls_storefront", 22, pixels)
	if after, ok := agedDictionary(painted, "eastls_retail.txd"); !ok || bytes.Equal(after, painted) {
		t.Fatal("opaque shopfront didn't acquire the boarded treatment")
	}
	glass := testRoadTXD("eastls_storefront", 21, pixels)
	if _, ok := agedDictionary(glass, "eastls_retail.txd"); ok {
		t.Fatal("potentially transparent storefront was changed")
	}
}

func TestTextureVariantsDoNotRepeatTheSameAsphalt(t *testing.T) {
	texels := bytes.Repeat([]byte{78, 88, 100, 255}, 256)
	first, okA := agedDictionary(testRoadTXD("asphalt_grove", 22, texels), "lae_roads.txd")
	second, okB := agedDictionary(testRoadTXD("asphalt_docks", 22, texels), "roads_sf.txd")
	if !okA || !okB || bytes.Equal(first[len(first)-len(texels)-12:], second[len(second)-len(texels)-12:]) {
		t.Fatal("different textures should get different wear patterns")
	}
}
