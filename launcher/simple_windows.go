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
	title := control("STATIC", "ZOMBIE SURVIVAL", 0, 32, 24, 670, 38, 0)
	sendMessage.Call(title, 0x30, headerFont, 1)
	serverStatusField = control("STATIC", "Твой мир. Твои машины. До 10 друзей.", 0, 32, 69, 670, 24, 0)
	gameSummary = control("STATIC", "", 0x8000, 32, 112, 510, 26, 0)
	button("Выбрать GTA…", 550, 105, 150, 36, chooseID)
	// Legacy settings remain available to advanced tools, but never clutter the home screen.
	gameField = field(s.Game, 0, 0, 1, false)
	hostField = field(s.Host, 0, 0, 1, false)
	portField = field(s.Port, 0, 0, 1, false)
	passwordField = field("", 0, 0, 1, true)
	for _, h := range []uintptr{gameField, hostField, portField, passwordField} {
		user32.NewProc("ShowWindow").Call(h, 0)
	}
	ownModeButton = control("BUTTON", "МОЙ МИР", 0x10009|0x1000|0x20000, 32, 163, 326, 44, ownModeID)
	friendModeButton = control("BUTTON", "У ДРУГА", 0x10009|0x1000, 374, 163, 326, 44, friendModeID)
	buttons = append(buttons, ownModeButton, friendModeButton)
	modeTitle = control("STATIC", "", 0, 32, 226, 668, 26, 0)
	nickLabel := control("STATIC", "Твой ник", 0, 32, 274, 120, 26, 0)
	nameField = field(s.Name, 155, 269, 270, false)
	sendMessage.Call(nameField, 0xC5, 24, 0)
	ownControls = []uintptr{nickLabel, nameField}
	inviteLabel := control("STATIC", "Вставь приглашение от друга — начинается с ZS1:", 0, 32, 263, 668, 26, 0)
	invitationField = field("", 32, 292, 668, true)
	sendMessage.Call(invitationField, 0xC5, 4096, 0)
	friendControls = []uintptr{inviteLabel, invitationField}
	if i, e := loadInvitation(appDir); e == nil {
		if code, e := encodeInvitation(i); e == nil {
			setText.Call(invitationField, up(code))
		}
	}
	playButton = control("BUTTON", "ИГРАТЬ", 0x10001, 32, 347, 668, 68, playID)
	buttons = append(buttons, playButton)
	sendMessage.Call(playButton, 0x30, headerFont, 1)
	modeHint = control("STATIC", "", 0, 32, 432, 668, 40, 0)
	statusField = control("EDIT", "Нажми «Играть». Загрузка файлов и запуск сервера выполнятся автоматически.", 0x00800844, 32, 481, 668, 70, 0)
	cancelButton = control("BUTTON", "Отменить подготовку", 0x10000, 32, 564, 240, 32, cancelPlayID)
	user32.NewProc("ShowWindow").Call(cancelButton, 0)
	button("Пригласить друга…", 32, 609, 240, 36, inviteID)
	button("Настройки", 284, 609, 155, 36, panelID)
	button("Помощь", 451, 609, 117, 36, helpID)
	button("Выйти", 580, 609, 120, 36, exitID)
	setPlayMode(s.PlayMode == "friend")
	sendMessage.Call(hwnd, 0x401, playID, 0) // default action for Enter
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
