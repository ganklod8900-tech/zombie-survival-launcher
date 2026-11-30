//go:build windows

package main

import (
	"context"
	"fmt"
	"strings"
	"syscall"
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
)

var invitationField, modeTitle, modeHint, ownModeButton, friendModeButton, cancelButton, gameSummary uintptr
var ownControls, friendControls []uintptr
var operationCancel context.CancelFunc
var closePending, closingServer bool

func buildMainScreen(s Settings) {
	title := control("STATIC", "ZOMBIE SURVIVAL", 0, 40, 54, 790, 55, 0)
	sendMessage.Call(title, 0x30, heroFont, 1)
	serverStatusField = control("STATIC", "Твой мир. Твои машины. До 10 друзей.", 0, 43, 119, 800, 28, 0)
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
	modeTitle = control("STATIC", "", 0, 55, 292, 824, 28, 0)
	nickLabel := control("STATIC", "Твой ник", 0, 55, 340, 140, 25, 0)
	nameField = field(s.Name, 200, 335, 330, false)
	sendMessage.Call(nameField, 0xC5, 24, 0)
	ownControls = []uintptr{nickLabel, nameField}
	inviteLabel := control("STATIC", "Приглашение от друга · вставь код ZS1:", 0, 55, 327, 824, 25, 0)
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
	modeHint = control("STATIC", "", 0, 55, 497, 824, 48, 0)
	statusField = control("EDIT", "Нажми «Играть» — клиент, сервер и необходимые компоненты установятся автоматически.", 0x00800844, 40, 615, 860, 72, 0)
	cancelButton = control("BUTTON", "Отменить загрузку", 0x10000, 40, 694, 230, 32, cancelPlayID)
	showControl(cancelButton, false)
	button("Пригласить друга", 40, 738, 255, 36, inviteID)
	button("Настройки", 309, 738, 180, 36, panelID)
	button("Помощь", 503, 738, 150, 36, helpID)
	button("Выйти и сохранить", 667, 738, 233, 36, exitID)
	setPlayMode(s.PlayMode == "friend")
	sendMessage.Call(hwnd, 0x401, playID, 0)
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
	title, hint := "Твой мир запустится сам. Сохранение загрузится автоматически.", "Для игры одному или с друзьями на твоём сервере."
	if friend {
		title = "Подключись к миру друга одним нажатием."
		hint = "Приглашение запомнится. В следующий раз просто нажми «Играть»."
	}
	setText.Call(modeTitle, up(title))
	setText.Call(modeHint, up(hint))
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
