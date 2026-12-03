//go:build windows

package main

import (
	"context"
	"fmt"
	"net"
	"os"
	"path/filepath"
	"syscall"
	"time"
	"unsafe"
)

const (
	passwordLabelID = 140
	ownModeID       = 130
	friendModeID    = 131
	cancelPlayID    = 132
	inviteID        = 133
	makeInviteID    = 134
	exitID          = 135
	toolRunID       = 136
	stopHomeID      = 137
	savesHomeID     = 139
	repairHomeID    = 140
	historyHomeID   = 141
	journalHomeID   = 142
)

var invitationField, modeTitle, modeHint, ownModeButton, friendModeButton, cancelButton, gameSummary uintptr
var worldDetail, worldStage, stopHomeButton, inviteHomeButton, historyField, journalButton, titleLabel, subtitleLabel uintptr
var observedGame, startingGame, ownGame bool
var startDeadline time.Time
var pendingAddress string
var worldProbeSerial uint64
var worldProbeBusy bool
var currentWorld homeWorld
var friendControls []uintptr
var operationCancel context.CancelFunc
var closePending, closingServer bool

func buildMainScreen(s Settings) {
	titleLabel = control("STATIC", "ZOMBIE SURVIVAL", 0, 38, 42, 494, 58, 0)
	sendMessage.Call(titleLabel, 0x30, heroFont, 1)
	subtitleLabel = control("STATIC", "Сан-Андреас после эвакуации", 0, 42, 103, 474, 30, 0)
	sendMessage.Call(subtitleLabel, 0x30, bodyFont, 1)
	gameField = field(s.Game, 0, 0, 1, false)
	hostField = field(s.Host, 0, 0, 1, false)
	portField = field(s.Port, 0, 0, 1, false)
	for _, h := range []uintptr{gameField, hostField, portField} {
		showControl(h, false)
	}
	ownModeButton = button("Мой мир", 40, 172, 244, 43, ownModeID)
	friendModeButton = button("У друга", 296, 172, 244, 43, friendModeID)
	modeTitle = control("STATIC", "", 0, 45, 245, 490, 35, 0)
	sendMessage.Call(modeTitle, 0x30, headerFont, 1)
	worldDetail = control("STATIC", "", 0, 45, 286, 490, 49, 0)
	control("STATIC", "Ник игрока", 0, 45, 338, 485, 23, 0)
	nameField = field(s.Name, 45, 363, 490, false)
	sendMessage.Call(nameField, 0xC5, 24, 0)
	inviteLabel := control("STATIC", "Приглашение или адрес сервера", 0, 45, 403, 490, 23, 0)
	invitationField = field("", 45, 430, 490, false)
	sendMessage.Call(invitationField, 0xC5, 4096, 0)
	passwordLabel := control("STATIC", "Пароль сервера, если нужен", 0, 45, 466, 235, 23, passwordLabelID)
	passwordField = field("", 45, 490, 235, true)
	sendMessage.Call(passwordField, 0xC5, 128, 0)
	sendMessage.Call(passwordField, 0x1501, 1, up("Пароль сервера"))
	historyField = control("COMBOBOX", "", 0x00210003, 292, 490, 243, 180, historyHomeID)
	refreshServerHistory()
	friendControls = []uintptr{inviteLabel, invitationField, passwordLabel, passwordField, historyField}
	if i, e := loadInvitation(appDir); e == nil {
		if code, e := encodeInvitation(i); e == nil {
			setText.Call(invitationField, up(code))
		}
	}
	playButton = control("BUTTON", "Играть", 0x10001, 45, 535, 490, 61, playID)
	buttons = append(buttons, playButton)
	inviteHomeButton = button("Пригласить друга", 45, 610, 237, 38, inviteID)
	stopHomeButton = button("Остановить мир", 295, 610, 240, 38, stopHomeID)
	serverStatusField = control("STATIC", "", 0, 606, 215, 292, 50, 0)
	sendMessage.Call(serverStatusField, 0x30, fontStatus, 1)
	gameSummary = control("STATIC", "", 0x8000, 606, 301, 292, 28, 0)
	button("Выбрать GTA", 606, 338, 292, 37, chooseID)
	modeHint = control("STATIC", "", 0, 606, 391, 292, 63, 0)
	worldStage = control("STATIC", "", 0, 606, 469, 292, 29, 0)
	statusField = control("EDIT", "Для первого входа в сервер понадобится личный токен. Лаунчер скопирует его при запуске.", 0x00800844, 606, 509, 292, 88, 0)
	cancelButton = control("BUTTON", "Отменить", 0x10000, 606, 610, 140, 38, cancelPlayID)
	journalButton = button("Журнал сервера", 755, 610, 143, 38, journalHomeID)
	showControl(cancelButton, false)
	button("Миры и сохранения", 40, 683, 245, 42, savesHomeID)
	button("Настройки", 296, 683, 211, 42, panelID)
	button("Помощь", 519, 683, 162, 42, helpID)
	button("Выход", 693, 683, 205, 42, exitID)
	setPlayMode(s.PlayMode == "friend")
	showStage(0)
}

func refreshServerHistory() {
	sendMessage.Call(historyField, 0x14B, 0, 0)
	sendMessage.Call(historyField, 0x143, 0, up("Недавние серверы"))
	for _, address := range preferences.RecentServers {
		sendMessage.Call(historyField, 0x143, 0, up(address))
	}
	sendMessage.Call(historyField, 0x14E, 0, 0)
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
	label := "Требуется классическая GTA SA"
	if s := settings(); s.Game != "" {
		label = filepath.Base(s.Game)
	}
	setText.Call(gameSummary, up(label))
}
func refreshWorldCard() {
	friend := preferences.PlayMode == "friend"
	title, detail := "Мой мир", "Начни новое выживание на своём компьютере."
	hint := "Для друзей есть отдельное приглашение. Поддерживается до 10 игроков."
	if friend {
		title = "Мир друга"
		detail = invitationSummary(text(invitationField))
		hint = "Для личного приглашения пароль и ник подставляются автоматически."
	} else if currentWorld.exists || hostManager.Running() {
		detail = currentWorld.chapter
		if currentWorld.location != "" {
			if detail != "" {
				detail += " · "
			}
			detail += currentWorld.location
		}
		if detail == "" {
			detail = "Продолжи выживание с сохранения."
		}
		if currentWorld.saved != "" {
			hint = "База мира обновлена " + currentWorld.saved
		}
	}
	setText.Call(modeTitle, up(title))
	setText.Call(worldDetail, up(detail))
	setText.Call(modeHint, up(hint))
	showControl(inviteHomeButton, !friend)
	showControl(stopHomeButton, !friend && hostManager.Running())
}
func probeWorldCard() {
	if worldProbeBusy || busy {
		return
	}
	s := settings()
	code := text(invitationField)
	password := text(passwordField)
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
			r.ServerStatus = "Нужен адрес мира"
			if i, err := joinTarget(code, s.Name, password); err == nil {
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
		label := fmt.Sprintf("%d из %d игроков", info.Humans, info.HumanLimit)
		if info.Version != "" {
			label += "\r\nВерсия " + info.Version
		}
		return label
	}
	return "Сервер в сети"
}

func startCancelableTask(initial string, fn func(context.Context) (string, string, error)) {
	if busy {
		return
	}
	ctx, cancel := context.WithCancel(rootContext)
	ctx = withDownloadProgress(ctx, func(percent int) {
		post(result{Transfer: true, DownloadPercent: percent})
	})
	operationCancel = cancel
	startTask(initial, func() (string, string, error) { defer cancel(); return fn(ctx) })
}
func requestClose() {
	if busy {
		closePending = true
		if operationCancel != nil {
			operationCancel()
		}
		status("Завершаем текущую операцию…")
		return
	}
	if hostManager.Running() {
		reply, _, _ := user32.NewProc("MessageBoxW").Call(hwnd,
			up("Остановить мир с сохранением?\r\n\r\nДа — сохранить и остановить.\r\nНет — оставить мир запущенным.\r\nОтмена — вернуться в лаунчер."),
			up("Выход из Zombie Survival"), 0x23)
		switch reply {
		case 6:
			closePending = true
			closingServer = true
			stopMyWorld()
		case 7:
			if err := hostManager.KeepRunning(); err != nil {
				errorBox(err)
				return
			}
			closeLauncher()
		}
		return
	}
	closeLauncher()
}
func closeLauncher() {
	cancel()
	user32.NewProc("DestroyWindow").Call(hwnd)
}
func stopMyWorld() {
	startTask("Сохраняем мир и останавливаем сервер…", func() (string, string, error) {
		err := hostManager.Stop(rootContext)
		return "Мир сохранён. Сервер остановлен.", "", err
	})
}
func monitorGame() {
	if !startingGame && !observedGame {
		return
	}
	if preferences.Game != "" && findGameProcess(preferences.Game) {
		startingGame, observedGame = false, true
		if pendingAddress != "" {
			preferences.RecentServers = rememberAddress(preferences.RecentServers, pendingAddress)
			pendingAddress = ""
			refreshServerHistory()
			persist()
		}
		return
	}
	if !observedGame {
		if time.Now().After(startDeadline) {
			startingGame = false
			pendingAddress = ""
			status("GTA не появилась. Если клиент показал ошибку, проверь файлы и повтори запуск.")
		}
		return
	}
	if busy {
		return
	}
	autoStop := ownGame && !preferences.KeepWorldOpen && hostManager.Running()
	observedGame, ownGame = false, false
	if !autoStop {
		return
	}
	port, root := preferences.Port, preferences.HostDir
	startTask("Проверяем, остались ли игроки в мире…", func() (string, string, error) {
		ctx, cancel := context.WithTimeout(rootContext, 8*time.Second)
		defer cancel()
		worker, err := readWorker(root)
		if err != nil {
			return "Мир оставлен запущенным. Можно остановить его вручную.", "", nil
		}
		for {
			info, err := queryServer(ctx, "127.0.0.1", port)
			if err != nil || validateLiveWorld(info, sessionInstance(worker.Session)) != nil || info.Humans > 1 || info.Humans < 0 {
				return "Мир остался запущенным. Его можно остановить вручную.", "", nil
			}
			if info.Humans == 0 {
				break
			}
			select {
			case <-ctx.Done():
				return "В мире остался игрок. Сервер продолжает работать.", "", nil
			case <-time.After(800 * time.Millisecond):
			}
		}
		post(result{Text: "Игроков нет. Сохраняем мир…"})
		err = hostManager.Stop(rootContext)
		return "Мир сохранён. Сервер остановлен.", "", err
	})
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
	case copyJoinLinkID:
		copyJoinLink()
	case exitID:
		requestClose()
	case stopHomeID:
		if hostManager.Running() {
			stopMyWorld()
		}
	case savesHomeID:
		openPanelTab(3)
	case journalHomeID:
		file := filepath.Join(preferences.HostDir, "log.txt")
		if _, err := os.Stat(file); err != nil {
			status("Журнал появится после запуска локального сервера.")
		} else if err = shell(file); err != nil {
			errorBox(err)
		}
	case toolRunID:
		toolCommand()
	default:
		return false
	}
	return true
}
func invitationSummary(code string) string {
	i, e := joinTarget(code, settings().Name, text(passwordField))
	if e != nil {
		return "Вставь приглашение друга или введи IP и порт."
	}
	if i.Token != "" {
		return "Личное приглашение для " + i.Name
	}
	return net.JoinHostPort(i.Host, i.Port)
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
