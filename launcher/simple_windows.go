//go:build windows

package main

import (
	"context"
	"fmt"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

const (
	ownModeID    = 130
	friendModeID = 131
	cancelPlayID = 132
	inviteID     = 133
	makeInviteID = 134
	exitID       = 135
	toolRunID    = 136
	stopHomeID   = 137
)

var invitationField, modeTitle, modeHint, ownModeButton, friendModeButton, cancelButton, gameSummary uintptr
var worldDetail, worldStage, stopHomeButton uintptr
var worldProbeSerial uint64
var worldProbeBusy bool
var currentWorld homeWorld
var ownControls, friendControls []uintptr
var operationCancel context.CancelFunc
var closePending, closingServer bool

func buildMainScreen(s Settings) {
	title := control("STATIC", "ZOMBIE SURVIVAL", 0, 40, 54, 790, 55, 0)
	sendMessage.Call(title, 0x30, heroFont, 1)
	serverStatusField = control("STATIC", "Загрузка сведений о мире…", 0, 43, 119, 800, 26, 0)
	gameSummary = control("STATIC", "", 0x8000, 43, 160, 615, 25, 0)
	button("Установить / выбрать GTA", 667, 151, 238, 36, chooseID)
	gameField = field(s.Game, 0, 0, 1, false)
	hostField = field(s.Host, 0, 0, 1, false)
	portField = field(s.Port, 0, 0, 1, false)
	passwordField = field("", 0, 0, 1, true)
	for _, h := range []uintptr{gameField, hostField, portField, passwordField} {
		showControl(h, false)
	}
	ownModeButton = control("BUTTON", "МОЙ МИР", 0x10000, 55, 222, 405, 45, ownModeID)
	friendModeButton = control("BUTTON", "У ДРУГА", 0x10000, 474, 222, 405, 45, friendModeID)
	buttons = append(buttons, ownModeButton, friendModeButton)
	modeTitle = control("STATIC", "", 0, 55, 281, 824, 25, 0)
	worldDetail = control("STATIC", "", 0, 55, 307, 824, 24, 0)
	sendMessage.Call(modeTitle, 0x30, headerFont, 1)
	nickLabel := control("STATIC", "Твой ник", 0, 55, 353, 140, 25, 0)
	nameField = field(s.Name, 200, 348, 330, false)
	sendMessage.Call(nameField, 0xC5, 24, 0)
	ownControls = []uintptr{nickLabel, nameField}
	inviteLabel := control("STATIC", "Код приглашения ZS1:", 0, 55, 334, 824, 25, 0)
	invitationField = field("", 55, 360, 824, true)
	sendMessage.Call(invitationField, 0xC5, 4096, 0)
	friendControls = []uintptr{inviteLabel, invitationField}
	if i, e := loadInvitation(appDir); e == nil {
		if code, e := encodeInvitation(i); e == nil {
			setText.Call(invitationField, up(code))
		}
	}
	playButton = control("BUTTON", "ИГРАТЬ", 0x10001, 55, 402, 824, 60, playID)
	buttons = append(buttons, playButton)
	sendMessage.Call(playButton, 0x30, headerFont, 1)
	modeHint = control("STATIC", "", 0, 55, 482, 824, 30, 0)
	stopHomeButton = control("BUTTON", "Сохранить и остановить мир", 0x10000, 55, 517, 365, 34, stopHomeID)
	buttons = append(buttons, stopHomeButton)
	showControl(stopHomeButton, false)
	worldStage = control("STATIC", "", 0, 55, 584, 824, 26, 0)
	statusField = control("EDIT", "Лаунчер подготовит клиент и подключение при запуске.", 0x00800844, 40, 615, 860, 68, 0)
	cancelButton = control("BUTTON", "Отменить загрузку", 0x10000, 40, 694, 230, 32, cancelPlayID)
	showControl(cancelButton, false)
	button("Пригласить друга", 40, 738, 255, 36, inviteID)
	button("Настройки", 309, 738, 180, 36, panelID)
	button("Помощь", 503, 738, 150, 36, helpID)
	button("Закрыть лаунчер", 667, 738, 233, 36, exitID)
	setPlayMode(s.PlayMode == "friend")
	showStage(0)
}

func setPlayMode(friend bool) {
	preferences.PlayMode = "own"
	if friend {
		preferences.PlayMode = "friend"
	}
	ownChecked, friendChecked := uintptr(1), uintptr(0)
	if friend {
		ownChecked, friendChecked = 0, 1
	}
	sendMessage.Call(ownModeButton, 0xF1, ownChecked, 0)
	sendMessage.Call(friendModeButton, 0xF1, friendChecked, 0)
	for _, h := range ownControls {
		showControl(h, !friend)
	}
	for _, h := range friendControls {
		showControl(h, friend)
	}
	worldProbeSerial++
	worldProbeBusy = false
	currentWorld = homeWorld{}
	refreshWorldCard()
	updatePlayLabel()
	probeStatus()
	user32.NewProc("InvalidateRect").Call(hwnd, 0, 1)
	for _, h := range []uintptr{ownModeButton, friendModeButton} {
		user32.NewProc("InvalidateRect").Call(h, 0, 1)
	}
	persist()
}
func showControl(h uintptr, visible bool) {
	n := uintptr(0)
	if visible {
		n = 1
	}
	user32.NewProc("ShowWindow").Call(h, n)
}
func refreshHome() {
	label := "GTA ещё не выбрана — укажи её один раз при запуске."
	if s := settings(); s.Game != "" {
		label = "GTA: " + s.Game
	}
	setText.Call(gameSummary, up(label))
}
func refreshWorldCard() {
	friend := preferences.PlayMode == "friend"
	title, detail := "Новый мир", "Хозяин может пригласить до 9 друзей"
	hint := "Сохранения хранятся на этом компьютере."
	if friend {
		title = "Мир друга"
		detail = invitationSummary(text(invitationField))
		hint = "Приглашение сохранится для следующего входа."
	} else if currentWorld.exists || hostManager.Running() {
		title = "Твой мир"
		detail = currentWorld.chapter
		if currentWorld.location != "" {
			if detail != "" {
				detail += "   |   "
			}
			detail += "Последний выход · " + currentWorld.location
		}
		if detail == "" {
			detail = "Сохранение найдено"
		}
	}
	setText.Call(modeTitle, up(title))
	setText.Call(worldDetail, up(detail))
	setText.Call(modeHint, up(hint))
	showControl(stopHomeButton, hostManager.Running())
}

func probeWorldCard() {
	if worldProbeBusy || busy {
		return
	}
	s := settings()
	code := text(invitationField)
	friend := s.PlayMode == "friend"
	serial := worldProbeSerial
	running := hostManager.Running()
	worldProbeBusy = true
	tasks.Add(1)
	go func() {
		defer tasks.Done()
		ctx, cancel := context.WithTimeout(rootContext, 3*time.Second)
		defer cancel()
		r := result{WorldSerial: serial, World: new(homeWorld)}
		if friend {
			if i, err := parseInvitation(code); err == nil {
				r.ServerStatus = "Мир друга · сервер не отвечает"
				if info, err := queryServer(ctx, i.Host, i.Port); err == nil {
					r.ServerStatus = presenceText(info)
				}
			}
		} else {
			*r.World = readHomeWorld(ctx, s.HostDir, s.Name)
			r.ServerStatus = "Локальный сервер остановлен"
			if running {
				r.ServerStatus = "Локальный сервер запущен"
				if info, err := queryServer(ctx, "127.0.0.1", s.Port); err == nil {
					r.ServerStatus = presenceText(info)
				}
			}
		}
		post(r)
	}()
}
func presenceText(info ServerInfo) string {
	if info.Humans >= 0 && info.HumanLimit > 0 {
		return fmt.Sprintf("Сервер в сети  ·  %d / %d игроков", info.Humans, info.HumanLimit)
	}
	return "Сервер в сети"
}

func startCancelableTask(initial string, fn func(context.Context) (string, string, error)) {
	if busy {
		return
	}
	ctx, cancel := context.WithCancel(rootContext)
	operationCancel = cancel
	startTask(initial, func() (string, string, error) { defer cancel(); return fn(ctx) })
}
func requestClose() {
	if busy {
		closePending = true
		if operationCancel != nil {
			operationCancel()
		}
		status("Завершаю подготовку и сохраняю мир…")
		return
	}
	if hostManager.Running() {
		closePending = true
		closingServer = true
		hostOperation = true
		startTask("Сохраняю мир и завершаю сервер…", func() (string, string, error) {
			e := hostManager.Stop(rootContext)
			return "Мир сохранён.", "", e
		})
		return
	}
	cancel()
	user32.NewProc("DestroyWindow").Call(hwnd)
}
func copyClipboard(value string) error {
	ok, _, _ := user32.NewProc("OpenClipboard").Call(hwnd)
	if ok == 0 {
		return fmt.Errorf("Не удалось скопировать вход. Закрой программу, удерживающую буфер обмена, и нажми «Играть» ещё раз")
	}
	defer user32.NewProc("CloseClipboard").Call()
	data, e := syscall.UTF16FromString(value)
	if e != nil {
		return e
	}
	memory, _, _ := kernel32.NewProc("GlobalAlloc").Call(0x42, uintptr(len(data)*2))
	if memory == 0 {
		return fmt.Errorf("Не удалось выделить память для буфера обмена")
	}
	transferred := false
	defer func() {
		if !transferred {
			kernel32.NewProc("GlobalFree").Call(memory)
		}
	}()
	pointer, _, _ := kernel32.NewProc("GlobalLock").Call(memory)
	if pointer == 0 {
		return fmt.Errorf("Не удалось открыть буфер обмена")
	}
	copy(unsafe.Slice((*uint16)(unsafe.Pointer(pointer)), len(data)), data)
	kernel32.NewProc("GlobalUnlock").Call(memory)
	if ok, _, _ := user32.NewProc("EmptyClipboard").Call(); ok == 0 {
		return fmt.Errorf("Не удалось очистить буфер обмена")
	}
	if ok, _, _ := user32.NewProc("SetClipboardData").Call(13, memory); ok == 0 {
		return fmt.Errorf("Не удалось скопировать данные входа")
	}
	transferred = true
	return nil
}
func copyForPlay(ctx context.Context, token string) error {
	ack := make(chan error, 1)
	post(result{Clipboard: token, CopyAck: ack})
	select {
	case e := <-ack:
		return e
	case <-ctx.Done():
		return ctx.Err()
	}
}
func handleSimpleCommand(id int) bool {
	switch id {
	case ownModeID:
		setPlayMode(false)
	case friendModeID:
		setPlayMode(true)
	case playID:
		playSelected(preferences.PlayMode != "friend")
	case inviteID:
		openInviteWindow()
	case makeInviteID:
		makeInvitation()
	case exitID:
		requestClose()
	case stopHomeID:
		if hostManager.Running() {
			startTask("Сохраняю мир и останавливаю сервер…", func() (string, string, error) {
				err := hostManager.Stop(rootContext)
				return "Мир сохранён. Сервер выключен.", "", err
			})
		}
	case toolRunID:
		toolCommand()
	default:
		return false
	}
	return true
}
func invitationSummary(code string) string {
	i, e := parseInvitation(strings.TrimSpace(code))
	if e != nil {
		return "Вставь приглашение от друга и нажми «Играть»."
	}
	return "Мир друга · игрок " + i.Name
}

func forgetWindowButtons(h uintptr) {
	kept := buttons[:0]
	for _, b := range buttons {
		parent, _, _ := user32.NewProc("GetParent").Call(b)
		if parent != h {
			kept = append(kept, b)
		}
	}
	buttons = kept
}
