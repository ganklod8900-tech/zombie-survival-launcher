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
	"sort"
	"strings"
)

//go:embed assets/infected/*.dff
var infectedModels embed.FS
var infectedNames = []string{"swmotr3.dff", "wmoprea.dff", "swmotr5.dff", "wmoice.dff", "wmosci.dff", "wmyconb.dff", "cwmofr.dff"}

var errMissingInfectedModels = errors.New("в models/gta3.img отсутствуют исходные модели для замены")

// Model upgrades can be skipped on a readable archive with an incomplete set.
// A broken directory, failed write, or incomplete transaction is still an error.
func prepareOptionalSurvivalModels(ctx context.Context, game string) (bool, error) {
	if err := ctx.Err(); err != nil {
		return false, err
	}
	if err := updateSurvivalModels(ctx, game, false); err != nil {
		if errors.Is(err, errMissingInfectedModels) {
			return false, ctx.Err()
		}
		return false, err
	}
	if err := verifySurvivalModels(game); err != nil {
		return false, fmt.Errorf("Не удалось проверить модели заражённых в выбранной GTA: %w", err)
	}
	return true, ctx.Err()
}

type imgSlot struct {
	at      int
	sector  uint32
	sectors uint32
}
type cachedIMGEntry struct {
	Sector uint32 `json:"sector"`
	Sizes  uint32 `json:"sizes"`
}

type modelReceipt struct {
	Original  map[string]string                    `json:"original"`
	Installed map[string]string                    `json:"installed"`
	Cached    map[string]map[string]cachedIMGEntry `json:"cached,omitempty"`
}
type modelJournal struct {
	Header     []byte `json:"header"`
	Size       int64  `json:"size"`
	Receipt    []byte `json:"receipt"`
	HadReceipt bool   `json:"had_receipt"`
}

func modelHash(data []byte) string { sum := sha256.Sum256(data); return hex.EncodeToString(sum[:]) }
func imgDirectory(file *os.File) ([]byte, map[string]imgSlot, error) {
	header, slots, err := imgEntries(file, func(name string) bool {
		for _, wanted := range infectedNames {
			if name == wanted {
				return true
			}
		}
		return false
	}, true)
	if err == nil && len(slots) != len(infectedNames) {
		missing := make([]string, 0, len(infectedNames)-len(slots))
		for _, name := range infectedNames {
			if _, found := slots[name]; !found {
				missing = append(missing, name)
			}
		}
		err = fmt.Errorf("%w: %s", errMissingInfectedModels, strings.Join(missing, ", "))
	}
	return header, slots, err
}

func imgEntries(file *os.File, selected func(string) bool, strict bool) ([]byte, map[string]imgSlot, error) {
	head := make([]byte, 8)
	if _, err := file.ReadAt(head, 0); err != nil {
		return nil, nil, err
	}
	if string(head[:4]) != "VER2" {
		return nil, nil, errors.New("Требуется обычный models/gta3.img формата VER2")
	}
	count := int(le.Uint32(head[4:]))
	if count < 1 || count > 40000 {
		return nil, nil, errors.New("Некорректный каталог IMG")
	}
	raw := make([]byte, 8+count*32)
	if _, err := file.ReadAt(raw, 0); err != nil {
		return nil, nil, err
	}
	info, err := file.Stat()
	if err != nil {
		return nil, nil, err
	}
	slots := map[string]imgSlot{}
	for i := 0; i < count; i++ {
		at := 8 + i*32
		name := strings.ToLower(string(bytes.TrimRight(raw[at+8:at+32], "\x00")))
		if !selected(name) {
			continue
		}
		if _, exists := slots[name]; exists {
			return nil, nil, fmt.Errorf("Повтор записи IMG: %s", name)
		}
		sector := le.Uint32(raw[at:])
		size := uint32(le.Uint16(raw[at+4:]))
		if archiveSize := uint32(le.Uint16(raw[at+6:])); archiveSize > size {
			size = archiveSize
		}
		if size < 1 || size > 2048 || int64(sector)*2048 < int64(len(raw)) || (int64(sector)+int64(size))*2048 > info.Size() {
			if strict {
				return nil, nil, fmt.Errorf("Некорректная запись IMG: %s", name)
			}
			continue
		}
		slots[name] = imgSlot{at, sector, size}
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
func lockIMGUpdates(game, dir string) (*os.File, error) {
	if err := noLinkedParents(game, filepath.Join(dir, "img.server.lock")); err != nil {
		return nil, err
	}
	lock, err := acquireHostLock(filepath.Join(dir, "img.img"))
	if err != nil {
		return nil, fmt.Errorf("Файлы GTA уже используются другой установкой: %w", err)
	}
	return lock, nil
}

func reusableIMGEntry(file *os.File, header []byte, fileSize int64, entry cachedIMGEntry, expected []byte) bool {
	sectors := max(entry.Sizes&0xffff, entry.Sizes>>16)
	if sectors < 1 || sectors > 2048 || int64(entry.Sector)*2048 < int64(len(header)) ||
		(int64(entry.Sector)+int64(sectors))*2048 > fileSize {
		return false
	}
	existing, err := imgRead(file, imgSlot{sector: entry.Sector, sectors: sectors})
	return err == nil && bytes.Equal(existing, expected)
}

func applyModelEntries(ctx context.Context, file *os.File, dir string, models map[string][]byte, receipt modelReceipt) (err error) {
	header, slots, e := imgEntries(file, func(name string) bool { _, ok := models[name]; return ok }, true)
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
	if len(slots) != len(models) {
		return errors.New("Неполный комплект записей IMG")
	}
	names := make([]string, 0, len(models))
	for name := range models {
		names = append(names, name)
	}
	sort.Strings(names)
	if receipt.Cached == nil {
		receipt.Cached = map[string]map[string]cachedIMGEntry{}
	}
	for _, name := range names {
		if e = ctx.Err(); e != nil {
			return e
		}
		data := models[name]
		targetHash := modelHash(data)
		cached := receipt.Cached[name]
		if cached == nil {
			cached = map[string]cachedIMGEntry{}
		}
		at := slots[name].at
		if current, err := imgRead(file, slots[name]); err == nil {
			cached[modelHash(current)] = cachedIMGEntry{le.Uint32(header[at:]), le.Uint32(header[at+4:])}
		}
		target := cached[targetHash]
		if !reusableIMGEntry(file, header, info.Size(), target, data) {
			count := (len(data) + 2047) / 2048
			if count < 1 || count > 2048 || next+int64(count) > int64(^uint32(0)) {
				return errors.New("Модель или текстура слишком велика")
			}
			padded := make([]byte, count*2048)
			copy(padded, data)
			if _, e = file.WriteAt(padded, next*2048); e != nil {
				return e
			}
			target = cachedIMGEntry{uint32(next), uint32(count)}
			next += int64(count)
		}
		cached[targetHash] = target
		// Retain the original and one installed revision per archive entry.
		keep := targetHash
		if targetHash == receipt.Original[name] {
			for hash := range cached {
				if hash != targetHash {
					keep = hash
					break
				}
			}
		}
		for hash := range cached {
			if hash != receipt.Original[name] && hash != keep {
				delete(cached, hash)
			}
		}
		receipt.Cached[name] = cached
		le.PutUint32(updated[at:], target.Sector)
		le.PutUint32(updated[at+4:], target.Sizes)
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
	lock, e := lockIMGUpdates(game, dir)
	if e != nil {
		return e
	}
	defer lock.Close()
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
		if expected := receipt.Installed[name]; expected != "" && modelHash(data) != expected && modelHash(data) != receipt.Original[name] {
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
				// Receipt may already contain only the independent texture pack.
				desired[name] = data
				continue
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
		if restore && receipt.Original[name] == "" {
			continue
		}
		originalPath := filepath.Join(dir, "original", name)
		if _, e := os.Stat(originalPath); os.IsNotExist(e) {
			if e = atomicWrite(originalPath, originals[name]); e != nil {
				return e
			}
		}
		receipt.Installed[name] = modelHash(desired[name])
	}
	if restore {
		for _, name := range infectedNames {
			delete(receipt.Installed, name)
		}
	}
	return applyModelEntries(ctx, file, dir, desired, receipt)
}

// Verify the entries GTA will actually read from the selected installation.
func verifySurvivalModels(game string) error {
	dir := filepath.Join(game, ".zs-models")
	img := filepath.Join(game, "models", "gta3.img")
	file, err := os.Open(img)
	if err != nil {
		return err
	}
	defer file.Close()
	_, slots, err := imgDirectory(file)
	if err != nil {
		return err
	}
	raw, err := os.ReadFile(filepath.Join(dir, "receipt.json"))
	if err != nil {
		return err
	}
	var receipt modelReceipt
	if err := json.Unmarshal(raw, &receipt); err != nil {
		return err
	}
	for _, name := range infectedNames {
		model, err := imgRead(file, slots[name])
		if err != nil {
			return err
		}
		digest := modelHash(model)
		if digest != receipt.Installed[name] || digest == receipt.Original[name] {
			return fmt.Errorf("Модель заражённого %s отсутствует в активном архиве GTA", name)
		}
	}
	return nil
}
