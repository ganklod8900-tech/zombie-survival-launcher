package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
)

//go:embed assets/infected/*.dff
var infectedModels embed.FS
var infectedNames = []string{"swmotr3.dff", "wmoprea.dff", "swmotr5.dff", "wmoice.dff"}

type imgSlot struct {
	at      int
	sector  uint32
	sectors uint32
}
type modelReceipt struct {
	Original  map[string]string `json:"original"`
	Installed map[string]string `json:"installed"`
}
type modelJournal struct {
	Header     []byte `json:"header"`
	Size       int64  `json:"size"`
	Receipt    []byte `json:"receipt"`
	HadReceipt bool   `json:"had_receipt"`
}

func modelHash(data []byte) string { sum := sha256.Sum256(data); return hex.EncodeToString(sum[:]) }
func imgDirectory(file *os.File) ([]byte, map[string]imgSlot, error) {
	head := make([]byte, 8)
	if _, e := file.ReadAt(head, 0); e != nil {
		return nil, nil, e
	}
	if string(head[:4]) != "VER2" {
		return nil, nil, errors.New("Требуется обычный models/gta3.img формата VER2")
	}
	n := int(le.Uint32(head[4:]))
	if n < 1 || n > 40000 {
		return nil, nil, errors.New("Некорректный каталог IMG")
	}
	raw := make([]byte, 8+n*32)
	if _, e := file.ReadAt(raw, 0); e != nil {
		return nil, nil, e
	}
	info, e := file.Stat()
	if e != nil {
		return nil, nil, e
	}
	slots := map[string]imgSlot{}
	for i := 0; i < n; i++ {
		at := 8 + i*32
		name := string(bytes.TrimRight(raw[at+8:at+32], "\x00"))
		sector := le.Uint32(raw[at:])
		size := le.Uint32(raw[at+4:])
		for _, wanted := range infectedNames {
			if name != wanted {
				continue
			}
			if _, ok := slots[name]; ok {
				return nil, nil, errors.New("Повтор модели в IMG")
			}
			if size < 1 || size > 2048 || int64(sector)*2048 < int64(len(raw)) || (int64(sector)+int64(size))*2048 > info.Size() {
				return nil, nil, errors.New("Некорректная запись модели IMG")
			}
			slots[name] = imgSlot{at, sector, size}
		}
	}
	if len(slots) != len(infectedNames) {
		return nil, nil, errors.New("В GTA отсутствуют исходные модели заражённых: нужна полная классическая версия")
	}
	return raw, slots, nil
}
func imgRead(file *os.File, slot imgSlot) ([]byte, error) {
	raw := make([]byte, int(slot.sectors)*2048)
	_, e := file.ReadAt(raw, int64(slot.sector)*2048)
	if e != nil {
		return nil, e
	}
	if len(raw) < 12 {
		return nil, errors.New("Пустая модель")
	}
	size := int(le.Uint32(raw[4:])) + 12
	if size < 12 || size > len(raw) {
		return nil, errors.New("Повреждённая модель")
	}
	return raw[:size], nil
}
func recoverModelJournal(file *os.File, path string) error {
	raw, e := os.ReadFile(path)
	if os.IsNotExist(e) {
		return nil
	}
	if e != nil {
		return e
	}
	var j modelJournal
	if json.Unmarshal(raw, &j) != nil || len(j.Header) < 8 || string(j.Header[:4]) != "VER2" || len(j.Header) > 1280008 || j.Size < int64(len(j.Header)) {
		return errors.New("Повреждён журнал установки моделей")
	}
	if _, e = file.WriteAt(j.Header, 0); e != nil {
		return e
	}
	if e = file.Truncate(j.Size); e != nil {
		return e
	}
	if e = file.Sync(); e != nil {
		return e
	}
	receiptPath := filepath.Join(filepath.Dir(path), "receipt.json")
	if j.HadReceipt {
		if e = atomicWrite(receiptPath, j.Receipt); e != nil {
			return e
		}
	} else if e = os.Remove(receiptPath); e != nil && !os.IsNotExist(e) {
		return e
	}
	return os.Remove(path)
}
func applyModelEntries(ctx context.Context, file *os.File, dir string, models map[string][]byte, receipt modelReceipt) (err error) {
	header, slots, e := imgDirectory(file)
	if e != nil {
		return e
	}
	info, e := file.Stat()
	if e != nil {
		return e
	}
	journalPath := filepath.Join(dir, "pending.json")
	priorReceipt, readErr := os.ReadFile(filepath.Join(dir, "receipt.json"))
	if readErr != nil && !os.IsNotExist(readErr) {
		return readErr
	}
	raw, _ := json.Marshal(modelJournal{Header: header, Size: info.Size(), Receipt: priorReceipt, HadReceipt: readErr == nil})
	if e = atomicWrite(journalPath, raw); e != nil {
		return e
	}
	committed := false
	defer func() {
		if !committed {
			if e := recoverModelJournal(file, journalPath); e != nil {
				err = fmt.Errorf("%v; rollback: %w", err, e)
			}
		}
	}()
	updated := append([]byte(nil), header...)
	next := (info.Size() + 2047) / 2048
	for _, name := range infectedNames {
		if e = ctx.Err(); e != nil {
			return e
		}
		data, ok := models[name]
		if !ok {
			return errors.New("Неполный комплект моделей")
		}
		count := (len(data) + 2047) / 2048
		if count < 1 || count > 2048 || next+int64(count) > int64(^uint32(0)) {
			return errors.New("Модель слишком велика")
		}
		padded := make([]byte, count*2048)
		copy(padded, data)
		if _, e = file.WriteAt(padded, next*2048); e != nil {
			return e
		}
		at := slots[name].at
		le.PutUint32(updated[at:], uint32(next))
		le.PutUint32(updated[at+4:], uint32(count))
		next += int64(count)
	}
	if e = file.Sync(); e != nil {
		return e
	}
	if e = ctx.Err(); e != nil {
		return e
	}
	if _, e = file.WriteAt(updated, 0); e != nil {
		return e
	}
	if e = file.Sync(); e != nil {
		return e
	}
	raw, _ = json.Marshal(receipt)
	if e = atomicWrite(filepath.Join(dir, "receipt.json"), raw); e != nil {
		return e
	}
	if e = os.Remove(journalPath); e != nil {
		return e
	}
	committed = true
	return nil
}
func updateSurvivalModels(ctx context.Context, game string, restore bool) error {
	img := filepath.Join(game, "models", "gta3.img")
	dir := filepath.Join(game, ".zs-models")
	if restore {
		_, r := os.Lstat(filepath.Join(dir, "receipt.json"))
		_, j := os.Lstat(filepath.Join(dir, "pending.json"))
		if os.IsNotExist(r) && os.IsNotExist(j) {
			return nil
		}
	}
	if e := noLinkedParents(game, img); e != nil {
		return e
	}
	if e := noLinkedParents(game, filepath.Join(dir, "original")); e != nil {
		return e
	}
	if e := os.MkdirAll(filepath.Join(dir, "original"), 0700); e != nil {
		return e
	}
	file, e := os.OpenFile(img, os.O_RDWR, 0)
	if e != nil {
		return e
	}
	defer file.Close()
	for _, name := range []string{"pending.json", "receipt.json"} {
		if e = noLinkedParents(game, filepath.Join(dir, name)); e != nil {
			return e
		}
	}
	if e = recoverModelJournal(file, filepath.Join(dir, "pending.json")); e != nil {
		return e
	}
	_, slots, e := imgDirectory(file)
	if e != nil {
		return e
	}
	receipt := modelReceipt{Original: map[string]string{}, Installed: map[string]string{}}
	raw, e := os.ReadFile(filepath.Join(dir, "receipt.json"))
	if e == nil {
		if json.Unmarshal(raw, &receipt) != nil || receipt.Original == nil || receipt.Installed == nil {
			return errors.New("Повреждена запись установки моделей")
		}
	} else if !os.IsNotExist(e) {
		return e
	}
	originals := map[string][]byte{}
	desired := map[string][]byte{}
	same := true
	for _, name := range infectedNames {
		if e = ctx.Err(); e != nil {
			return e
		}
		data, e := imgRead(file, slots[name])
		if e != nil {
			return fmt.Errorf("%s: %w", name, e)
		}
		if expected := receipt.Installed[name]; expected != "" && modelHash(data) != expected {
			return fmt.Errorf("%s изменён другим модом после установки ZS; сохранены обе версии, автоматическая замена остановлена", name)
		}
		originalPath := filepath.Join(dir, "original", name)
		if e = noLinkedParents(game, originalPath); e != nil {
			return e
		}
		if expected := receipt.Original[name]; expected != "" {
			originals[name], e = os.ReadFile(originalPath)
			if e != nil {
				return e
			}
			if modelHash(originals[name]) != expected {
				return errors.New("Повреждена резервная модель " + name)
			}
		} else {
			if restore {
				return errors.New("Нет резервных моделей ZS для восстановления")
			}
			if _, e = os.Lstat(originalPath); !os.IsNotExist(e) {
				cached, readErr := os.ReadFile(originalPath)
				if readErr != nil || !bytes.Equal(cached, data) {
					return errors.New("Резервная модель не совпадает с исходной: " + originalPath)
				}
			}
			originals[name] = data
			receipt.Original[name] = modelHash(data)
		}
		if restore {
			desired[name] = originals[name]
		} else {
			authored, e := infectedModels.ReadFile("assets/infected/" + name)
			if e != nil {
				return e
			}
			desired[name], e = bindPedModel(originals[name], authored)
			if e != nil {
				return fmt.Errorf("%s: %w", name, e)
			}
		}
		if !bytes.Equal(desired[name], data) {
			same = false
		}
	}
	if same {
		return nil
	}
	// Finish validating all models before writing any source-game entry.
	for _, name := range infectedNames {
		originalPath := filepath.Join(dir, "original", name)
		if _, e := os.Stat(originalPath); os.IsNotExist(e) {
			if e = atomicWrite(originalPath, originals[name]); e != nil {
				return e
			}
		}
		receipt.Installed[name] = modelHash(desired[name])
	}
	if restore {
		receipt.Installed = map[string]string{}
	}
	return applyModelEntries(ctx, file, dir, desired, receipt)
}
