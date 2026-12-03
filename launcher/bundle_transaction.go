package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

type bundleFileChange struct {
	Name     string `json:"name"`
	Existing bool   `json:"existing"`
}

func restoreInterruptedBundle(root, staging string) error {
	if !regular(filepath.Join(staging, "journal.json")) {
		return nil
	}
	raw, err := os.ReadFile(filepath.Join(staging, "journal.json"))
	if err != nil {
		return err
	}
	var changes []bundleFileChange
	if err = json.Unmarshal(raw, &changes); err != nil {
		return err
	}
	for _, file := range changes {
		if !safeBundlePath(file.Name) {
			return errors.New("Недопустимый файл в журнале обновления")
		}
		target := filepath.Join(root, filepath.FromSlash(file.Name))
		if err = noLinkedParents(root, target); err != nil {
			return err
		}
		if !file.Existing {
			if err = os.Remove(target); err != nil && !os.IsNotExist(err) {
				return err
			}
			continue
		}
		original, err := os.ReadFile(filepath.Join(staging, "original", filepath.FromSlash(file.Name)))
		if err != nil {
			return err
		}
		if err = atomicWrite(target, original); err != nil {
			return err
		}
	}
	return nil
}

// Stage every changed file before publishing any of them. The journal remains
// intact until either the full update commits or every old file is restored.
func applyBundleFiles(root string, files map[string][]byte) error {
	staging := filepath.Join(root, ".zs-bundle-stage")
	if err := noLinkedParents(root, staging); err != nil {
		return err
	}
	if err := restoreInterruptedBundle(root, staging); err != nil {
		return fmt.Errorf("Не удалось восстановить прерванное обновление: %w", err)
	}
	if err := os.RemoveAll(staging); err != nil {
		return err
	}
	var changes []bundleFileChange
	names := make([]string, 0, len(files))
	for name := range files {
		names = append(names, name)
	}
	sort.Strings(names)
	for _, name := range names {
		if !safeBundlePath(name) {
			return errors.New("Недопустимый файл в пакете мода")
		}
		target := filepath.Join(root, filepath.FromSlash(name))
		if err := noLinkedParents(root, target); err != nil {
			return err
		}
		if name == "config.json" && regular(target) {
			continue
		}
		original, err := os.ReadFile(target)
		existing := err == nil
		if existing {
			if bytes.Equal(original, files[name]) {
				continue
			}
			if err = atomicWrite(filepath.Join(staging, "original", filepath.FromSlash(name)), original); err != nil {
				return err
			}
		} else if !os.IsNotExist(err) {
			return err
		}
		if err = atomicWrite(filepath.Join(staging, "next", filepath.FromSlash(name)), files[name]); err != nil {
			return err
		}
		changes = append(changes, bundleFileChange{name, existing})
	}
	if len(changes) == 0 {
		return nil
	}
	raw, err := json.Marshal(changes)
	if err != nil {
		return err
	}
	journal := filepath.Join(staging, "journal.json")
	if err = atomicWrite(journal, raw); err != nil {
		return err
	}
	rollback := func(cause error) error {
		if err := restoreInterruptedBundle(root, staging); err != nil {
			return errors.Join(cause, err)
		}
		if err := os.Remove(journal); err != nil {
			return errors.Join(cause, err)
		}
		_ = os.RemoveAll(staging)
		return cause
	}
	for _, file := range changes {
		target := filepath.Join(root, filepath.FromSlash(file.Name))
		if err = os.MkdirAll(filepath.Dir(target), 0700); err != nil {
			return rollback(err)
		}
		if err = replaceFile(filepath.Join(staging, "next", filepath.FromSlash(file.Name)), target); err != nil {
			return rollback(err)
		}
	}
	if err = os.Remove(journal); err != nil {
		return rollback(err)
	}
	saved := filepath.Join(staging, "original")
	if _, err = os.Stat(saved); err == nil {
		backup := filepath.Join(root, ".code-backup")
		if os.MkdirAll(backup, 0700) == nil {
			_ = os.Rename(saved, filepath.Join(backup, time.Now().UTC().Format("20060102T150405.000000000")))
		}
	}
	return os.RemoveAll(staging)
}

func safeBundlePath(name string) bool {
	canonical, err := safeArchiveName(name)
	return err == nil && canonical == name && !strings.HasPrefix(name, ".") &&
		(!strings.HasPrefix(strings.ToLower(name), "scriptfiles/") || terrainAssetName(name))
}
