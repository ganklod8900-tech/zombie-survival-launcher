package main

import (
	"context"
	"crypto/ed25519"
	"crypto/rand"
	"crypto/sha256"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"testing"
)

func TestSignedReleaseAndAtomicCache(t *testing.T) {
	pub, private, _ := ed25519.GenerateKey(rand.Reader)
	key := base64.StdEncoding.EncodeToString(pub)
	payload := []byte("PK-test-server-package")
	sum := sha256.Sum256(payload)
	var raw, sig []byte
	server := httptest.NewTLSServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch r.URL.Path {
		case "/manifest.json":
			w.Write(raw)
		case "/manifest.json.sig":
			w.Write(sig)
		case "/zs-server.zip":
			w.Write(payload)
		default:
			w.WriteHeader(404)
		}
	}))
	defer server.Close()
	old := http.DefaultTransport
	http.DefaultTransport = server.Client().Transport
	defer func() { http.DefaultTransport = old }()
	manifest := Release{1, "1.0.0", server.URL + "/zs-server.zip", hex.EncodeToString(sum[:])}
	raw, _ = json.MarshalIndent(manifest, "", "  ")
	raw = append(raw, '\n')
	sig = []byte(base64.StdEncoding.EncodeToString(ed25519.Sign(private, raw)))
	source := UpdateSource{server.URL + "/manifest.json", key}
	cache := t.TempDir()
	version, e := syncRelease(context.Background(), source, cache, func(string) {})
	if e != nil || version != "1.0.0" {
		t.Fatal(version, e)
	}
	b, e := cachedServer(cache, source)
	if e != nil || string(b) != string(payload) {
		t.Fatal("signed cached bytes changed", e)
	}
	previous, _ := os.ReadFile(filepath.Join(cache, "active.json"))
	raw = append(raw, ' ')
	if _, e = syncRelease(context.Background(), source, cache, func(string) {}); e == nil {
		t.Fatal("unsigned modification accepted")
	}
	after, _ := os.ReadFile(filepath.Join(cache, "active.json"))
	if string(previous) != string(after) {
		t.Fatal("failed release replaced active pointer")
	}
}
func TestReleaseRequiresTrustedKeyAndHTTPS(t *testing.T) {
	pub, private, _ := ed25519.GenerateKey(rand.Reader)
	key := base64.StdEncoding.EncodeToString(pub)
	manifest := Release{1, "1.0.0", "http://example.invalid/zs-server.zip", "0000000000000000000000000000000000000000000000000000000000000000"}
	raw, _ := json.Marshal(manifest)
	sig := []byte(base64.StdEncoding.EncodeToString(ed25519.Sign(private, raw)))
	if _, e := verifyRelease(raw, sig, key); e == nil {
		t.Fatal("HTTP package accepted")
	}
	if _, e := verifyRelease(raw, sig, "bad key"); e == nil {
		t.Fatal("invalid key accepted")
	}
}
