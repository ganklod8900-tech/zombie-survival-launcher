package main

import (
	"bytes"
	"crypto/ed25519"
	"crypto/rand"
	"encoding/base64"
	"strings"
	"testing"
)

func TestJoinTargetAcceptsAddressAndLinks(t *testing.T) {
	for _, tc := range []struct{ input, address, port string }{
		{"192.168.1.20", "192.168.1.20", "7777"},
		{"world.example.net:7788", "world.example.net", "7788"},
		{"zsurvival://join?address=world.example.net%3A7788", "world.example.net", "7788"},
	} {
		target, err := joinTarget(tc.input, "Survivor", "abc")
		if err != nil || target.Host != tc.address || target.Port != tc.port || target.Password != "abc" {
			t.Fatalf("%q: %#v, %v", tc.input, target, err)
		}
	}
	for _, input := range []string{"", "ZS1:invalid", "host:0", "host:77888", "zsurvival://join?address=host&address=other", "zsurvival://join?address=host&password=x", "zsurvival://join?address=host#x", "https://example.net"} {
		if _, err := joinTarget(input, "Survivor", ""); err == nil {
			t.Errorf("accepted invalid address %q", input)
		}
	}
}

func TestRecentServersAvoidDuplicates(t *testing.T) {
	input := []string{"old", "WORLD", "second", "third", "fourth", "fifth"}
	got := rememberAddress(input, "world")
	want := []string{"world", "old", "second", "third", "fourth"}
	for i, address := range want {
		if len(got) != len(want) || got[i] != address {
			t.Fatalf("history = %v; want %v", got, want)
		}
	}
}

func TestLauncherUpdateRequiresAuthenticManifest(t *testing.T) {
	pub, priv, err := ed25519.GenerateKey(rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	key := base64.StdEncoding.EncodeToString(pub)
	raw := []byte(`{"version":"0.28.1","launcher_url":"https://example.net/ZS-Launcher.exe","launcher_sha256":"` + strings.Repeat("a", 64) + `"}`)
	sign := func(data []byte) []byte { return []byte(base64.StdEncoding.EncodeToString(ed25519.Sign(priv, data))) }
	verified, err := verifyLauncherRelease(raw, sign(raw), key)
	if err != nil || verified.Version != "0.28.1" {
		t.Fatalf("signed update: %#v, %v", verified, err)
	}
	tampered := bytes.Replace(raw, []byte("0.28.1"), []byte("0.28.2"), 1)
	if _, err = verifyLauncherRelease(tampered, sign(raw), key); err == nil {
		t.Fatal("accepted tampered manifest")
	}
	wrongScheme := bytes.Replace(raw, []byte("https://"), []byte("http://"), 1)
	if _, err = verifyLauncherRelease(wrongScheme, sign(wrongScheme), key); err == nil {
		t.Fatal("accepted insecure URL")
	}
}
