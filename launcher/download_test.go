package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestDownloadResumeAndIgnoredRange(t *testing.T) {
	for _, ignore := range []bool{false, true} {
		t.Run(fmt.Sprint(ignore), func(t *testing.T) {
			data := []byte(strings.Repeat("download", 4000))
			sum := sha256.Sum256(data)
			digest := hex.EncodeToString(sum[:])
			calls := 0
			ts := httptest.NewTLSServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				calls++
				w.Header().Set("ETag", `"v1"`)
				if calls == 1 {
					w.Header().Set("Content-Length", fmt.Sprint(len(data)))
					w.Write(data[:12000])
					return
				}
				if r.Header.Get("Range") != "bytes=12000-" || r.Header.Get("If-Range") != `"v1"` {
					t.Errorf("resume headers: %v", r.Header)
				}
				if ignore {
					w.Write(data)
				} else {
					w.Header().Set("Content-Range", fmt.Sprintf("bytes 12000-%d/%d", len(data)-1, len(data)))
					w.WriteHeader(206)
					w.Write(data[12000:])
				}
			}))
			defer ts.Close()
			old := http.DefaultTransport
			http.DefaultTransport = ts.Client().Transport
			defer func() { http.DefaultTransport = old }()
			file := filepath.Join(t.TempDir(), "client")
			if download(context.Background(), ts.URL, digest, file, func(string) {}) == nil {
				t.Fatal("interruption not detected")
			}
			if e := download(context.Background(), ts.URL, digest, file, func(string) {}); e != nil {
				t.Fatal(e)
			}
			if !hashMatches(file, digest) || calls != 2 {
				t.Fatal("not recovered")
			}
		})
	}
}
func TestInvalidRangeNeverPublishes(t *testing.T) {
	data := []byte("wanted")
	sum := sha256.Sum256(data)
	digest := hex.EncodeToString(sum[:])
	ts := httptest.NewTLSServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Range", "bytes 5-10/11")
		w.WriteHeader(206)
		w.Write(data)
	}))
	defer ts.Close()
	old := http.DefaultTransport
	http.DefaultTransport = ts.Client().Transport
	defer func() { http.DefaultTransport = old }()
	file := filepath.Join(t.TempDir(), "client")
	os.WriteFile(file, []byte("previous"), 0600)
	if download(context.Background(), ts.URL, digest, file, func(string) {}) == nil {
		t.Fatal("invalid range accepted")
	}
	b, _ := os.ReadFile(file)
	if string(b) != "previous" {
		t.Fatal("old version overwritten")
	}
}
func TestLimitedDownloadCancellation(t *testing.T) {
	data := []byte(strings.Repeat("a", 1024))
	sum := sha256.Sum256(data)
	ts := httptest.NewTLSServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write(data) }))
	defer ts.Close()
	old := http.DefaultTransport
	http.DefaultTransport = ts.Client().Transport
	defer func() { http.DefaultTransport = old }()
	ctx, cancel := context.WithTimeout(context.Background(), 50*time.Millisecond)
	defer cancel()
	file := filepath.Join(t.TempDir(), "client")
	if downloadWithLimit(ctx, ts.URL, hex.EncodeToString(sum[:]), file, 1024, func(string) {}) == nil {
		t.Fatal("limit/cancel ignored")
	}
	if _, e := os.Stat(file); !os.IsNotExist(e) {
		t.Fatal("canceled version published")
	}
	if _, e := os.Stat(file + ".partial"); e != nil {
		t.Fatal("resume data lost")
	}
}
