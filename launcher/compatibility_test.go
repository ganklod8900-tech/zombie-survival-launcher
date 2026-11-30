package main

import (
	"bytes"
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestConfigureHostRepairsExisting037ClientAdmission(t *testing.T) {
	root := nativeFixture(t)
	file := filepath.Join(root, "config.json")
	old := []byte(`{"password":"existing-password","artwork":{"enable":true,"models_path":"custom-models"},"network":{"allow_037_clients":false,"use_omp_encryption":true,"bind":"127.0.0.1","port":7777,"stream_radius":245},"name":"My existing world"}`)
	if e := os.WriteFile(file, old, 0600); e != nil {
		t.Fatal(e)
	}
	before, e := os.ReadFile(savePath(root))
	if e != nil {
		t.Fatal(e)
	}
	for _, friends := range []bool{false, true} {
		if e = configureHost(root, 7777, friends); e != nil {
			t.Fatal(e)
		}
		raw, _ := os.ReadFile(file)
		var c struct {
			Password string `json:"password"`
			Name     string `json:"name"`
			Artwork  struct {
				Enable bool   `json:"enable"`
				Models string `json:"models_path"`
			} `json:"artwork"`
			Network struct {
				Allow      bool   `json:"allow_037_clients"`
				Encryption bool   `json:"use_omp_encryption"`
				Radius     int    `json:"stream_radius"`
				Bind       string `json:"bind"`
			} `json:"network"`
		}
		if e = json.Unmarshal(raw, &c); e != nil {
			t.Fatal(e)
		}
		if c.Artwork.Enable {
			t.Fatal("unused 0.3.DL artwork must be disabled for this classic GTA gamemode")
		}
		if !c.Network.Allow {
			t.Fatal("0.3.7-R5 open.mp client would still be rejected")
		}
		if c.Password != "existing-password" || c.Name != "My existing world" || c.Artwork.Enable || c.Artwork.Models != "custom-models" || !c.Network.Encryption || c.Network.Radius != 245 {
			t.Fatal("unrelated configuration changed")
		}
		expectedBind := "127.0.0.1"
		if friends {
			expectedBind = "0.0.0.0"
		}
		if c.Network.Bind != expectedBind {
			t.Fatal("bind changed incorrectly")
		}
	}
	after, e := os.ReadFile(savePath(root))
	if e != nil || !bytes.Equal(before, after) {
		t.Fatal("compatibility repair changed the save database", e)
	}
}
func TestPublishedServerConfigAcceptsOfficialClient(t *testing.T) {
	raw, e := os.ReadFile(filepath.Join("..", "server", "config.json"))
	if e != nil {
		t.Fatal(e)
	}
	var c struct {
		Network struct {
			Allow bool `json:"allow_037_clients"`
		} `json:"network"`
	}
	if e = json.Unmarshal(raw, &c); e != nil || !c.Network.Allow {
		t.Fatal("fresh server restricts the bundled launcher to 0.3.DL", e)
	}
}
