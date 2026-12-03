package main

import (
	"archive/zip"
	"crypto/ed25519"
	"crypto/rand"
	"crypto/sha256"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"flag"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
)

func main() {
	keygen := flag.Bool("keygen", false, "create publisher-private.key and publisher-public.key (do not upload private key)")
	keyfile := flag.String("key", "publisher-private.key", "private key path")
	version := flag.String("version", "1.0.0", "release version")
	exe := flag.String("launcher-exe", "", "optional Windows launcher to include in a separate signed manifest")
	bundle := flag.String("bundle", "assets/server.zip", "our server ZIP")
	url := flag.String("base-url", "", "HTTPS URL of release assets directory")
	out := flag.String("out", "release", "output folder")
	flag.Parse()
	fail := func(e error) { fmt.Fprintln(os.Stderr, e); os.Exit(1) }
	if *keygen {
		pub, key, e := ed25519.GenerateKey(rand.Reader)
		if e != nil {
			fail(e)
		}
		for name, data := range map[string][]byte{*keyfile: []byte(base64.StdEncoding.EncodeToString(key)), filepath.Join(filepath.Dir(*keyfile), "publisher-public.key"): []byte(base64.StdEncoding.EncodeToString(pub))} {
			f, e := os.OpenFile(name, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
			if e != nil {
				fail(e)
			}
			_, e = f.Write(data)
			f.Close()
			if e != nil {
				fail(e)
			}
		}
		fmt.Println("Keys created. Keep the private key OFF the download server.")
		return
	}
	if !strings.HasPrefix(*url, "https://") {
		fail(fmt.Errorf("--base-url must be HTTPS"))
	}
	archive, archiveErr := zip.OpenReader(*bundle)
	if archiveErr != nil {
		fail(fmt.Errorf("bundle must be our server ZIP: %w", archiveErr))
	}
	for _, entry := range archive.File {
		name := strings.ToLower(strings.ReplaceAll(entry.Name, "\\", "/"))
		for _, part := range strings.Split(name, "/") {
			if part == "backups" || part == "before-restore" || part == "publisher-private.key" {
				archive.Close()
				fail(fmt.Errorf("private data must not be published: %s", entry.Name))
			}
		}
		if strings.HasSuffix(name, ".sqlite") || strings.HasSuffix(name, ".db") || strings.HasSuffix(name, "-wal") || strings.HasSuffix(name, "-shm") {
			archive.Close()
			fail(fmt.Errorf("database must not be published: %s", entry.Name))
		}
		if strings.HasSuffix(name, "config.json") && !entry.FileInfo().IsDir() {
			reader, err := entry.Open()
			if err != nil {
				archive.Close()
				fail(err)
			}
			data, err := io.ReadAll(io.LimitReader(reader, 65537))
			reader.Close()
			if err != nil {
				archive.Close()
				fail(err)
			}
			var settings map[string]any
			if json.Unmarshal(data, &settings) == nil {
				if password, ok := settings["password"].(string); ok && password != "" {
					archive.Close()
					fail(fmt.Errorf("remove connection password from public config"))
				}
			}
		}
	}
	archive.Close()
	b, e := os.ReadFile(*bundle)
	if e != nil {
		fail(e)
	}
	keyBytes, e := os.ReadFile(*keyfile)
	if e != nil {
		fail(e)
	}
	key, e := base64.StdEncoding.DecodeString(strings.TrimSpace(string(keyBytes)))
	if e != nil || len(key) != ed25519.PrivateKeySize {
		fail(fmt.Errorf("invalid private key"))
	}
	sum := sha256.Sum256(b)
	manifest := struct {
		MinimumLauncher string `json:"minimum_launcher"`
		Schema          int    `json:"schema"`
		Version         string `json:"version"`
		URL             string `json:"server_url"`
		SHA             string `json:"server_sha256"`
	}{"0.22.0", 1, *version, strings.TrimSuffix(*url, "/") + "/zs-server.zip", hex.EncodeToString(sum[:])}
	raw, e := json.MarshalIndent(manifest, "", "  ")
	if e != nil {
		fail(e)
	}
	raw = append(raw, '\n')
	sig := base64.StdEncoding.EncodeToString(ed25519.Sign(key, raw))
	if e = os.MkdirAll(*out, 0755); e != nil {
		fail(e)
	}
	for name, data := range map[string][]byte{"manifest.json": raw, "manifest.json.sig": []byte(sig), "zs-server.zip": b} {
		if e = os.WriteFile(filepath.Join(*out, name), data, 0644); e != nil {
			fail(e)
		}
	}
	if *exe != "" {
		file, e := os.Open(*exe)
		if e != nil {
			fail(e)
		}
		hash := sha256.New()
		if _, e = io.Copy(hash, file); e != nil {
			file.Close()
			fail(e)
		}
		if e = file.Close(); e != nil {
			fail(e)
		}
		launcher := struct {
			Version string `json:"version"`
			URL     string `json:"launcher_url"`
			SHA     string `json:"launcher_sha256"`
		}{*version, strings.TrimSuffix(*url, "/") + "/ZS-Launcher.exe", hex.EncodeToString(hash.Sum(nil))}
		body, e := json.MarshalIndent(launcher, "", "  ")
		if e != nil {
			fail(e)
		}
		body = append(body, '\n')
		for name, data := range map[string][]byte{"launcher-update.json": body, "launcher-update.json.sig": []byte(base64.StdEncoding.EncodeToString(ed25519.Sign(key, body)))} {
			if e = os.WriteFile(filepath.Join(*out, name), data, 0644); e != nil {
				fail(e)
			}
		}
	}
	fmt.Println("Signed release manifests prepared in", *out)
}
