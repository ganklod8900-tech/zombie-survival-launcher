package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func sampleInvitation() Invitation {
	return Invitation{Version: 1, Host: "26.10.20.30", Port: "7777", Name: "Friend_One", Password: "PRIVATE_PASS", Token: strings.Repeat("a1", 32)}
}
func TestInvitationRoundtripEncryptedStorage(t *testing.T) {
	i := sampleInvitation()
	code, e := encodeInvitation(i)
	if e != nil {
		t.Fatal(e)
	}
	got, e := parseInvitation(" \n" + code + "\n")
	if e != nil || got != i {
		t.Fatal("round trip", e)
	}
	root := t.TempDir()
	if e = saveInvitation(root, i); e != nil {
		t.Fatal(e)
	}
	raw, _ := os.ReadFile(filepath.Join(root, ".zs-connection.dat"))
	if strings.Contains(string(raw), i.Token) || strings.Contains(string(raw), i.Password) {
		t.Fatal("plaintext connection saved")
	}
	got, e = loadInvitation(root)
	if e != nil || got != i {
		t.Fatal("saved connection", e)
	}
	if e = saveSettings(filepath.Join(root, "settings.json"), defaults()); e != nil {
		t.Fatal(e)
	}
	b, _ := os.ReadFile(filepath.Join(root, "settings.json"))
	if strings.Contains(string(b), i.Token) || strings.Contains(string(b), i.Password) {
		t.Fatal("private invitation in settings")
	}
}
func TestRejectBrokenAndUnsafeInvitations(t *testing.T) {
	for _, code := range []string{"", "not an invite", "ZS1:bad", "ZS1:" + strings.Repeat("x", 5000)} {
		if _, e := parseInvitation(code); e == nil {
			t.Fatal("bad invite accepted")
		}
	}
	for _, change := range []func(*Invitation){func(i *Invitation) { i.Host = "-host & calc.exe" }, func(i *Invitation) { i.Port = "7777 --evil" }, func(i *Invitation) { i.Token = "short" }, func(i *Invitation) { i.Name = "Bad Nick" }, func(i *Invitation) { i.Password = "bad\npassword" }, func(i *Invitation) { i.Version = 2 }} {
		i := sampleInvitation()
		change(&i)
		if _, e := encodeInvitation(i); e == nil {
			t.Fatal("unsafe invite accepted")
		}
	}
}
