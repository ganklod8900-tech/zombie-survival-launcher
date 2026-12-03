package main

import (
	"bytes"
	"context"
	"embed"
	"encoding/json"
	"errors"
	"fmt"
	"net"
	"os"
	"path/filepath"
	"sort"
	"strconv"
	"strings"
)

//go:embed assets/hotkeys/ZS-Keys.asi assets/hotkeys/dinput8.dll assets/hotkeys/LICENSES.txt
var hotkeyFiles embed.FS
var hotkeyNames = []string{"dinput8.dll", "ZS-Keys.asi"}

type hotkeyReceipt struct {
	Files map[string]string `json:"files"`
}
type hotkeyPrior struct {
	Exists bool
	Data   []byte
}
type hotkeyJournal struct {
	Files   map[string]hotkeyPrior
	Receipt hotkeyPrior
}

func hotkeyPriorFile(path string) (hotkeyPrior, error) {
	b, e := os.ReadFile(path)
	if os.IsNotExist(e) {
		return hotkeyPrior{}, nil
	}
	return hotkeyPrior{e == nil, b}, e
}
func restoreHotkeyFile(path string, p hotkeyPrior) error {
	if p.Exists {
		return atomicWrite(path, p.Data)
	}
	e := os.Remove(path)
	if os.IsNotExist(e) {
		return nil
	}
	return e
}
func recoverHotkeyFiles(game string) error {
	path := filepath.Join(game, ".zs-hotkeys", "pending.json")
	raw, e := os.ReadFile(path)
	if os.IsNotExist(e) {
		return nil
	}
	if e != nil {
		return e
	}
	var journal hotkeyJournal
	if len(raw) > 10<<20 || json.Unmarshal(raw, &journal) != nil || len(journal.Files) != 2 {
		return errors.New("Повреждён журнал установки клавиш")
	}
	for _, name := range hotkeyNames {
		prior, ok := journal.Files[name]
		if !ok {
			return errors.New("Неполный журнал клавиш")
		}
		target := filepath.Join(game, name)
		if e = noLinkedParents(game, target); e != nil {
			return e
		}
		if e = restoreHotkeyFile(target, prior); e != nil {
			return e
		}
	}
	if e = restoreHotkeyFile(filepath.Join(game, ".zs-hotkeys", "receipt.json"), journal.Receipt); e != nil {
		return e
	}
	return os.Remove(path)
}
func installHotkeyClient(ctx context.Context, game string) (err error) {
	dir := filepath.Join(game, ".zs-hotkeys")
	for _, name := range []string{"pending.json", "receipt.json"} {
		if e := noLinkedParents(game, filepath.Join(dir, name)); e != nil {
			return e
		}
	}
	if e := recoverHotkeyFiles(game); e != nil {
		return e
	}
	receiptPath := filepath.Join(dir, "receipt.json")
	priorReceipt, e := hotkeyPriorFile(receiptPath)
	if e != nil {
		return e
	}
	receipt := hotkeyReceipt{Files: map[string]string{}}
	if priorReceipt.Exists && (json.Unmarshal(priorReceipt.Data, &receipt) != nil || receipt.Files == nil) {
		return errors.New("Повреждена запись установки клавиш")
	}
	journal := hotkeyJournal{Files: map[string]hotkeyPrior{}, Receipt: priorReceipt}
	desired := map[string][]byte{}
	same := true
	for _, name := range hotkeyNames {
		if e = ctx.Err(); e != nil {
			return e
		}
		target := filepath.Join(game, name)
		if e = noLinkedParents(game, target); e != nil {
			return e
		}
		prior, e := hotkeyPriorFile(target)
		if e != nil {
			return e
		}
		journal.Files[name] = prior
		data, e := hotkeyFiles.ReadFile("assets/hotkeys/" + name)
		if e != nil {
			return e
		}
		desired[name] = data
		if prior.Exists && !bytes.Equal(prior.Data, data) && receipt.Files[name] != modelHash(prior.Data) {
			return fmt.Errorf("%s принадлежит другому моду. Файл сохранён; для клавиш M/Alt выбери чистую копию GTA", name)
		}
		if !prior.Exists || !bytes.Equal(prior.Data, data) {
			same = false
		}
		receipt.Files[name] = modelHash(data)
	}

	licensePath := filepath.Join(dir, "LICENSES.txt")
	if e = noLinkedParents(game, licensePath); e != nil {
		return e
	}
	license, e := hotkeyFiles.ReadFile("assets/hotkeys/LICENSES.txt")
	if e != nil {
		return e
	}
	existing, _ := os.ReadFile(licensePath)
	if !bytes.Equal(existing, license) {
		if e = atomicWrite(licensePath, license); e != nil {
			return e
		}
	}
	if same {
		raw, _ := json.Marshal(receipt)
		if !bytes.Equal(priorReceipt.Data, raw) {
			return atomicWrite(receiptPath, raw)
		}
		return nil
	}
	if e = os.MkdirAll(dir, 0700); e != nil {
		return e
	}
	raw, _ := json.Marshal(journal)
	journalPath := filepath.Join(dir, "pending.json")
	if e = atomicWrite(journalPath, raw); e != nil {
		return e
	}
	committed := false
	defer func() {
		if !committed {
			if e := recoverHotkeyFiles(game); e != nil {
				err = fmt.Errorf("%v; rollback: %w", err, e)
			}
		}
	}()
	for _, name := range hotkeyNames {
		if e = ctx.Err(); e != nil {
			return e
		}
		if e = atomicWrite(filepath.Join(game, name), desired[name]); e != nil {
			return e
		}
	}
	raw, _ = json.Marshal(receipt)
	if e = atomicWrite(receiptPath, raw); e != nil {
		return e
	}
	if e = os.Remove(journalPath); e != nil {
		return e
	}
	committed = true
	return nil
}

type KeyBindings struct {
	Menu     int `json:"menu"`
	Interact int `json:"interact"`
}

var menuKeyChoices = [...]int{'M', 'J', 'K'}
var interactKeyChoices = [...]int{18, 'E', 'U'}

func chooseKey(request int, choices []int) int {
	for _, key := range choices {
		if request == key {
			return key
		}
	}
	return choices[0]
}

func writeHotkeyProfile(ctx context.Context, game, host, port string, bindings KeyBindings, graphics GraphicsSettings) error {
	if strings.ContainsAny(host, "\r\n;=[]") || len(host) > 253 {
		return errors.New("Некорректный адрес для игровых клавиш")
	}
	n, e := strconv.Atoi(port)
	if e != nil || n < 1 || n > 65535 {
		return errors.New("Некорректный порт для игровых клавиш")
	}
	hosts := map[string]bool{host: true}
	if net.ParseIP(host) == nil {
		addresses, e := net.DefaultResolver.LookupIPAddr(ctx, host)
		if e != nil {
			return e
		}
		for _, address := range addresses {
			if v4 := address.IP.To4(); v4 != nil {
				hosts[v4.String()] = true
			}
		}
	}
	values := []string{}
	for value := range hosts {
		values = append(values, value)
	}
	sort.Strings(values)
	list := strings.Join(values, ";")
	if len(list) > 900 {
		return errors.New("Слишком много адресов сервера")
	}
	path := filepath.Join(game, "zs-hotkeys.ini")
	if e = noLinkedParents(game, path); e != nil {
		return e
	}
	graphics = graphics.normalized()
	world := 1
	if graphics.StockMaterials || graphics.Preset == 3 {
		world = 0
	}
	return atomicWrite(path, []byte(fmt.Sprintf("[keys]\nHosts=%s\nPort=%d\nMenu=%d\nInteract=%d\n[graphics]\nPreset=%d\nEffects=%d\nBrightness=%d\nWorld=%d\nDisabled=%d\n", list, n,
		chooseKey(bindings.Menu, menuKeyChoices[:]), chooseKey(bindings.Interact, interactKeyChoices[:]), graphics.Preset, graphics.Effects, graphics.Brightness, world, graphics.Disabled)))
}
