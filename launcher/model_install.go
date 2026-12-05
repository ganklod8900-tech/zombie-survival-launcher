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
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

//go:embed assets/infected/*.dff
var infectedModels embed.FS
var infectedNames = []string{"swmotr3.dff", "wmoprea.dff", "swmotr5.dff", "wmoice.dff", "wmosci.dff", "wmyconb.dff", "cwmofr.dff"}

func prepareSurvivalModels(ctx context.Context, game string) error {
	if err := ctx.Err(); err != nil {
		return err
	}
	if err := updateSurvivalModels(ctx, game, false); err != nil {
		return err
	}
	return verifySurvivalModels(game)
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
	Added     map[string]bool                      `json:"added,omitempty"`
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
func infectedModelName(name string) bool {
	for _, wanted := range infectedNames {
		if name == wanted {
			return true
		}
	}
	return false
}

func imgDirectory(file *os.File) ([]byte, map[string]imgSlot, error) {
	header, slots, err := imgEntries(file, infectedModelName, true)
	if err == nil && len(slots) != len(infectedNames) {
		missing := make([]string, 0, len(infectedNames)-len(slots))
		for _, name := range infectedNames {
			if _, found := slots[name]; !found {
				missing = append(missing, name)
			}
		}
		err = fmt.Errorf("В models/gta3.img не найдены записи: %s", strings.Join(missing, ", "))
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

func applyModelEntries(ctx context.Context, file *os.File, dir string, models map[string][]byte, receipt modelReceipt) error {
	return applyIMGChanges(ctx, file, dir, models, nil, receipt)
}

func applyIMGChanges(ctx context.Context, file *os.File, dir string, models map[string][]byte, remove map[string]bool, receipt modelReceipt) (err error) {
	header, slots, e := imgEntries(file, func(name string) bool { _, want := models[name]; return want }, true)
	if e != nil {
		return e
	}
	if !imgChangesAllowed(models, slots, receipt.Added) {
		return errors.New("Неполный комплект записей IMG")
	}
	names := make([]string, 0, len(models))
	for name := range models {
		names = append(names, name)
	}
	sort.Strings(names)
	updated, e := rewriteIMGDirectory(header, names, slots, remove)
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
	backup := header
	if len(updated) > len(header) {
		// A larger directory can use some of the first file's sector. Journal
		// every overwritten byte, not just the old directory.
		bytesToSave := min(int64(len(updated)), info.Size())
		backup = make([]byte, bytesToSave)
		if _, e = file.ReadAt(backup, 0); e != nil {
			return e
		}
	}
	raw, _ := json.Marshal(modelJournal{Header: backup, Size: info.Size(), Receipt: priorReceipt, HadReceipt: readErr == nil})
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
	next := (info.Size() + 2047) / 2048
	if len(updated) > len(header) {
		if e = relocateIMGPrefix(ctx, file, updated, info.Size(), &next); e != nil {
			return e
		}
	}
	offsets := make(map[string]int, len(models))
	for at := 8; at < len(updated); at += 32 {
		name := strings.ToLower(string(bytes.TrimRight(updated[at+8:at+32], "\x00")))
		if _, wanted := models[name]; wanted {
			offsets[name] = at
		}
	}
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
		at := offsets[name]
		if slot, exists := slots[name]; exists {
			if current, readErr := imgRead(file, slot); readErr == nil {
				sector, sizes := le.Uint32(header[slot.at:]), le.Uint32(header[slot.at+4:])
				if nextSector := le.Uint32(updated[at:]); nextSector != sector {
					sector = nextSector
				}
				cached[modelHash(current)] = cachedIMGEntry{sector, sizes}
			}
		}
		target := cached[targetHash]
		if !reusableIMGEntry(file, updated, info.Size(), target, data) {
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
func imgChangesAllowed(models map[string][]byte, slots map[string]imgSlot, added map[string]bool) bool {
	for name := range models {
		if _, exists := slots[name]; !exists && (!added[name] || !infectedModelName(name)) {
			return false
		}
	}
	return true
}

func rewriteIMGDirectory(header []byte, names []string, slots map[string]imgSlot, remove map[string]bool) ([]byte, error) {
	updated := append([]byte(nil), header[:8]...)
	for at := 8; at < len(header); at += 32 {
		name := strings.ToLower(string(bytes.TrimRight(header[at+8:at+32], "\x00")))
		if !remove[name] {
			updated = append(updated, header[at:at+32]...)
		}
	}
	for _, name := range names {
		if _, exists := slots[name]; exists {
			continue
		}
		at := len(updated)
		updated = append(updated, make([]byte, 32)...)
		copy(updated[at+8:at+32], name)
	}
	count := (len(updated) - 8) / 32
	if count < 1 || count > 40000 {
		return nil, errors.New("Каталог IMG слишком велик для новых моделей")
	}
	le.PutUint32(updated[4:], uint32(count))
	return updated, nil
}

// Only existing entries in the sector claimed by a growing directory move.
func relocateIMGPrefix(ctx context.Context, file *os.File, header []byte, oldSize int64, next *int64) error {
	relocated := map[cachedIMGEntry]uint32{}
	for at := 8; at < len(header); at += 32 {
		sector := le.Uint32(header[at:])
		sizes := le.Uint32(header[at+4:])
		if sector == 0 && sizes == 0 {
			continue
		} // newly allocated entry
		start := int64(sector) * 2048
		if start >= int64(len(header)) {
			continue
		}
		sectors := int64(max(sizes&0xffff, sizes>>16))
		if start == 0 || sectors == 0 || start+sectors*2048 > oldSize || *next+sectors > int64(^uint32(0)) {
			return errors.New("Повреждена запись под расширяемым каталогом IMG")
		}
		key := cachedIMGEntry{sector, sizes}
		destination, exists := relocated[key]
		if !exists {
			destination = uint32(*next)
			if _, err := file.Seek(*next*2048, io.SeekStart); err != nil {
				return err
			}
			reader := io.NewSectionReader(file, start, sectors*2048)
			if _, err := io.Copy(file, contextReader{ctx, reader}); err != nil {
				return err
			}
			*next += sectors
			relocated[key] = destination
		}
		le.PutUint32(header[at:], destination)
	}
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
	_, slots, e := imgEntries(file, infectedModelName, true)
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
	if receipt.Added == nil {
		receipt.Added = map[string]bool{}
	}

	originals := map[string][]byte{}
	desired := map[string][]byte{}
	remove := map[string]bool{}
	changed := false
	for _, name := range infectedNames {
		if e = ctx.Err(); e != nil {
			return e
		}
		slot, exists := slots[name]
		if restore && !exists {
			continue
		}
		var data []byte
		if exists {
			data, e = imgRead(file, slot)
			if e != nil {
				return fmt.Errorf("%s: %w", name, e)
			}
			if expected := receipt.Installed[name]; expected != "" && modelHash(data) != expected && modelHash(data) != receipt.Original[name] {
				return fmt.Errorf("%s изменён другим модом после установки ZS; автоматическая замена остановлена", name)
			}
		}
		if restore && receipt.Added[name] {
			remove[name] = true
			delete(receipt.Added, name)
			delete(receipt.Installed, name)
			changed = true
			continue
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
		} else if exists && !receipt.Added[name] {
			if restore {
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
			if originals[name] == nil {
				continue
			}
			desired[name] = originals[name]
		} else {
			authored, readErr := infectedModels.ReadFile("assets/infected/" + name)
			if readErr != nil {
				return readErr
			}
			if originals[name] != nil {
				desired[name], e = bindPedModel(originals[name], authored)
				if e != nil {
					return fmt.Errorf("%s: %w", name, e)
				}
			} else {
				// Full authored DFF, including its pedestrian rig and vertex colors.
				desired[name] = authored
			}
			if !exists {
				receipt.Added[name] = true
			}
		}
		changed = changed || !bytes.Equal(desired[name], data)
	}
	if !changed {
		return nil
	}
	// Validate all entries and their backups before writing to the archive.
	for name, data := range desired {
		if original := originals[name]; original != nil {
			originalPath := filepath.Join(dir, "original", name)
			if _, e = os.Stat(originalPath); os.IsNotExist(e) {
				if e = atomicWrite(originalPath, original); e != nil {
					return e
				}
			}
		}
		if restore {
			delete(receipt.Installed, name)
		} else {
			receipt.Installed[name] = modelHash(data)
		}
	}
	return applyIMGChanges(ctx, file, dir, desired, remove, receipt)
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
