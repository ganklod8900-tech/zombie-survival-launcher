//go:build windows

package main

import (
	"context"
	"fmt"
	"net"
	"os"
	"path/filepath"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

const (
	ownModeID        = 130
	friendModeID     = 131
	cancelPlayID     = 132
	inviteID         = 133
	makeInviteID     = 134
	exitID           = 135
	stopHomeID       = 137
	savesHomeID      = 139
	historyHomeID    = 141
	journalHomeID    = 142
	pasteInviteID    = 160
	showPasswordID   = 161
	importFromHomeID = 162
	issueActionID    = 163
	issueDetailsID   = 164
	copyIssueID      = 165
)

var invitationField, modeTitle, modeHint, ownModeButton, friendModeButton, cancelButton, gameSummary uintptr
var worldDetail, worldStage, stopHomeButton, inviteHomeButton, historyField, titleLabel, subtitleLabel uintptr
var nameLabel, nameHint, passwordLabel, showPasswordButton, importHomeButton, saveHomeButton, journalButton uintptr
var issueActionButton, issueDetailsButton, copyIssueButton uintptr
var activeIssue launchIssue
var showIssueDetails, manualPassword bool
var observedGame, startingGame, ownGame, joinedGame bool
var startDeadline time.Time
var pendingAddress string
var rosterProbeAt time.Time
var homeLayoutFriend bool
var homeActionY = 430
var homeLayoutReady bool
var activeConnection gameConnection
var worldProbeSerial uint64
var worldProbeBusy bool
var currentWorld homeWorld
var shownServer *ServerInfo
var friendControls []uintptr
var operationCancel context.CancelFunc
var closePending, closingServer bool

func buildMainScreen(s Settings) {
	titleLabel = control("STATIC", "ZOMBIE SURVIVAL", 0, 88, 24, 340, 37, 0)
	sendMessage.Call(titleLabel, 0x30, brandFont, 1)
	subtitleLabel = control("STATIC", "Сан-Андреас после эвакуации", 0, 90, 64, 335, 25, 0)
	sendMessage.Call(subtitleLabel, 0x30, smallFont, 1)
	gameField = field(s.Game, 0, 0, 1, false)
	hostField = field(s.Host, 0, 0, 1, false)
	portField = field(s.Port, 0, 0, 1, false)
	for _, h := range []uintptr{gameField, hostField, portField} {
		showControl(h, false)
	}
	ownModeButton = button("Мой мир", 508, 35, 132, 40, ownModeID)
	friendModeButton = button("У друга", 648, 35, 128, 40, friendModeID)
	button("Настройки", 801, 35, 151, 40, panelID)
	modeTitle = control("STATIC", "", 0x8000, 53, 128, 542, 46, 0)
	sendMessage.Call(modeTitle, 0x30, heroFont, 1)
	worldDetail = control("STATIC", "", 0, 55, 181, 540, 51, 0)
	inviteLabel := control("STATIC", "Приглашение или адрес", 0, 55, 234, 360, 24, 0)
	invitationField = homeField("", 55, 260, 405, false, 170)
	sendMessage.Call(invitationField, 0xC5, 4096, 0)
	sendMessage.Call(invitationField, 0x1501, 1, up("Например, 192.168.1.20:7777"))
	paste := button("Вставить", 474, 260, 121, 36, pasteInviteID)
	friendControls = []uintptr{inviteLabel, invitationField, paste}
	nameLabel = control("STATIC", "Ник игрока", 0, 55, 239, 250, 25, 0)
	nameField = homeField(s.Name, 55, 266, 252, false, 171)
	sendMessage.Call(nameField, 0xC5, 24, 0)
	nameHint = control("STATIC", "3–24 латинские буквы, цифры или _", 0, 55, 312, 490, 24, 0)
	sendMessage.Call(nameHint, 0x30, smallFont, 1)
	passwordLabel = control("STATIC", "Пароль сервера", 0, 323, 305, 272, 24, 140)
	passwordField = homeField("", 323, 333, 272, true, 172)
	sendMessage.Call(passwordField, 0xC5, 128, 0)
	showPasswordButton = button("Ввести пароль…", 323, 333, 272, 36, showPasswordID)
	historyField = control("COMBOBOX", "", 0x00210003, 55, 384, 540, 185, historyHomeID)
	refreshServerHistory()
	playButton = control("BUTTON", "", 0x10001, 55, 430, 540, 53, playID)
	buttons = append(buttons, playButton)
	importHomeButton = button("Установить из своего ZIP…", 55, 495, 255, 35, importFromHomeID)
	inviteHomeButton = button("Пригласить друга", 55, 495, 255, 35, inviteID)
	stopHomeButton = button("Остановить мир", 323, 495, 272, 35, stopHomeID)
	saveHomeButton = button("Миры и сохранения", 323, 495, 272, 35, savesHomeID)
	worldStage = control("STATIC", "", 0, 55, 497, 404, 25, 0)
	cancelButton = control("BUTTON", "Отменить", 0x10000, 474, 492, 121, 32, cancelPlayID)
	statusField = control("EDIT", "", 0x00A00844, 55, 556, 540, 64, 173)
	sendMessage.Call(statusField, 0x30, smallFont, 1)
	issueActionButton = button("Повторить", 55, 624, 153, 28, issueActionID)
	issueDetailsButton = button("Подробнее", 219, 624, 147, 28, issueDetailsID)
	copyIssueButton = button("Скопировать", 377, 624, 146, 28, copyIssueID)
	serverStatusField = control("STATIC", "", 0, 666, 471, 258, 43, 0)
	sendMessage.Call(serverStatusField, 0x30, fontStatus, 1)
	modeHint = control("STATIC", "", 0, 666, 521, 258, 42, 0)
	sendMessage.Call(modeHint, 0x30, smallFont, 1)
	gameSummary = control("STATIC", "", 0x8000, 666, 575, 258, 27, 0)
	sendMessage.Call(gameSummary, 0x30, smallFont, 1)
	journalButton = button("Журнал", 666, 615, 121, 31, journalHomeID)
	button("Помощь", 804, 615, 121, 31, helpID)

	if i, e := loadInvitation(appDir); e == nil {
		if code, e := encodeInvitation(i); e == nil {
			setText.Call(invitationField, up(code))
			maskInviteField()
		}
	}
	showControl(cancelButton, false)
	for _, h := range []uintptr{issueActionButton, issueDetailsButton, copyIssueButton} {
		showControl(h, false)
	}
	status("")
	setPlayMode(s.PlayMode == "friend")
	showStage(0)
	user32.NewProc("SetFocus").Call(playButton)
}

func homeField(value string, x, y, w int, password bool, id int) uintptr {
	style := uint32(0x00810080)
	if password {
		style |= 0x20
	}
	return control("EDIT", value, style, x, y, w, 36, id)
}

func maskInviteField() {
	mask := uintptr(0)
	if strings.HasPrefix(strings.TrimSpace(text(invitationField)), "ZS1:") {
		mask = '•'
	}
	if current, _, _ := sendMessage.Call(invitationField, 0xD2, 0, 0); current != mask {
		sendMessage.Call(invitationField, 0xCC, mask, 0)
		user32.NewProc("InvalidateRect").Call(invitationField, 0, 1)
	}
}

func refreshServerHistory() {
	sendMessage.Call(historyField, 0x14B, 0, 0)
	sendMessage.Call(historyField, 0x143, 0, up("Недавние серверы"))
	for _, address := range preferences.RecentServers {
		label := address
		if meta := preferences.ServerHistory[strings.ToLower(address)]; !meta.LastLaunch.IsZero() {
			if meta.Name != "" && !strings.EqualFold(meta.Name, address) {
				label = meta.Name + " · " + address
			}
			label += " · " + meta.LastLaunch.Local().Format("02.01 15:04")
		}
		sendMessage.Call(historyField, 0x143, 0, up(label))
	}
	sendMessage.Call(historyField, 0x14E, 0, 0)
}

func setPlayMode(friend bool) {
	preferences.PlayMode = "own"
	if friend {
		preferences.PlayMode = "friend"
	}
	manualPassword = false
	status("")
	shownServer = nil
	clearLaunchIssue()
	worldProbeSerial++
	worldProbeBusy = false
	currentWorld = homeWorld{}
	probeStatus()
	refreshWorldCard()
	updatePlayLabel()
	for _, h := range []uintptr{hwnd, ownModeButton, friendModeButton} {
		user32.NewProc("InvalidateRect").Call(h, 0, 1)
	}
	persist()
}
func showControl(h uintptr, visible bool) {
	if h == 0 {
		return
	}
	n := uintptr(0)
	if visible {
		n = 1
	}
	user32.NewProc("ShowWindow").Call(h, n)
}

func moveControl(h uintptr, x, y, w, height int) {
	user32.NewProc("MoveWindow").Call(h, uintptr(px(x)), uintptr(px(y)), uintptr(px(w)), uintptr(px(height)), 1)
}

func refreshHome() {
	label := "Требуется классическая GTA SA"
	if gameReady {
		label = "GTA · " + filepath.Base(preferences.Game)
	}
	setText.Call(gameSummary, up(label))
}
func refreshWorldCard() {
	if worldDetail == 0 {
		return
	}
	friend := preferences.PlayMode == "friend"
	title, detail := "Новое выживание", "Первый вход в локальный мир."
	presence, meta := "Мир остановлен", "Кооператив до 10 игроков"
	running := hostManager.Running()
	inv, private := parseInvitation(text(invitationField))
	personal := private == nil
	nickY, nickLabelY, hintY := 266, 239, 312
	if friend {
		title, detail = "Подключение к другу", "Пример адреса · 192.168.1.20:7777"
		presence, meta = "Нужен адрес сервера", ""
		if personal {
			detail = "Приглашение для " + inv.Name + " · " + net.JoinHostPort(inv.Host, inv.Port)
		} else if inv, err := joinTarget(text(invitationField), settings().Name, ""); err == nil {
			detail = net.JoinHostPort(inv.Host, inv.Port)
		}
		if strings.TrimSpace(text(invitationField)) != "" {
			presence = "Проверяем сервер…"
		}
		if shownServer != nil {
			presence, meta = describeServer(*shownServer)
			if shownServer.Name != "" {
				title = shownServer.Name
			}
			if joinedGame && !ownGame {
				presence = "Подключено"
			}
		}
		nickY, nickLabelY, hintY = 333, 305, 371
	} else {
		if currentWorld.exists {
			title = "Продолжить выживание"
			if currentWorld.location != "" {
				title = currentWorld.location
			}
			detail = currentWorld.chapter
			if currentWorld.saved != "" {
				if detail != "" {
					detail += "\r\n"
				}
				detail += "Последняя копия · " + currentWorld.saved
			}
			if detail == "" {
				detail = "Мир сохранён на этом компьютере."
			}
		}
		if running {
			presence = "Локальный сервер запущен"
		}
		if shownServer != nil {
			presence, meta = describeServer(*shownServer)
		}
		if joinedGame && ownGame {
			presence = "Подключено"
		}
	}
	if observedGame && joinedGame == false {
		presence = "GTA открыта"
	}
	if !homeLayoutReady || homeLayoutFriend != friend {
		homeLayoutFriend = friend
		homeLayoutReady = true
		moveControl(nameLabel, 55, nickLabelY, 252, 25)
		moveControl(nameField, 55, nickY, 252, 36)
		moveControl(nameHint, 55, hintY, 540, 24)
	}
	for _, h := range friendControls {
		showControl(h, friend)
	}
	showControl(nameLabel, !friend || !personal)
	showControl(nameField, !friend || !personal)
	showControl(nameHint, !friend)
	hasHistory := friend && len(preferences.RecentServers) > 0
	showControl(historyField, hasHistory)
	actionY := 357
	if friend {
		actionY = 404
	}
	if hasHistory {
		actionY = 430
	}
	arrangeSessionActions(actionY)
	needPassword := friend && !personal && (manualPassword || shownServer != nil && shownServer.PasswordRequired)
	showControl(passwordLabel, needPassword)
	showControl(passwordField, needPassword)
	showControl(showPasswordButton, friend && !personal && !needPassword && (shownServer == nil || shownServer.Name == ""))
	actionRow := !busy && activeIssue.title == ""
	showControl(importHomeButton, actionRow && !gameReady)
	showControl(inviteHomeButton, actionRow && !friend && gameReady)
	showControl(stopHomeButton, actionRow && !friend && running)
	showControl(saveHomeButton, actionRow && !friend && !running && (gameReady || currentWorld.exists))
	showControl(worldStage, busy)
	setText.Call(modeTitle, up(title))
	setText.Call(worldDetail, up(detail))
	setText.Call(serverStatusField, up(presence))
	setText.Call(modeHint, up(meta))
	refreshHome()
	repaintWorldScene()
}

func arrangeSessionActions(y int) {
	if y == homeActionY {
		return
	}
	homeActionY = y
	moveControl(playButton, 55, y, 540, 53)
	for _, button := range []uintptr{importHomeButton, inviteHomeButton} {
		moveControl(button, 55, y+65, 255, 35)
	}
	for _, button := range []uintptr{saveHomeButton, stopHomeButton} {
		moveControl(button, 323, y+65, 272, 35)
	}
	moveControl(worldStage, 55, y+67, 404, 25)
	moveControl(cancelButton, 474, y+62, 121, 32)
	moveControl(statusField, 55, y+126, 540, 64)
	moveControl(issueActionButton, 55, y+194, 153, 28)
	moveControl(issueDetailsButton, 219, y+194, 147, 28)
	moveControl(copyIssueButton, 377, y+194, 146, 28)
	user32.NewProc("InvalidateRect").Call(hwnd, 0, 0)
}

func describeServer(info ServerInfo) (string, string) {
	if info.Name == "" {
		return "Сервер не отвечает", "Проверь адрес и попробуй ещё раз."
	}
	if info.State != "" && info.State != "ready" {
		return "Мир ещё не готов", "Сервер ответил. Хост может проверить сохранения."
	}
	label := "Сервер в сети"
	if info.Humans >= 0 && info.HumanLimit > 0 {
		label = fmt.Sprintf("%d из %d игроков", info.Humans, info.HumanLimit)
	}
	if info.HumanLimit > 0 && info.Humans >= info.HumanLimit {
		label = "Свободных мест нет"
	}
	meta := fmt.Sprintf("Задержка %d мс", info.PingMS)
	if info.Version != "" {
		meta = "Версия " + info.Version + " · " + meta
	}
	return label, meta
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
			if i, err := joinTarget(code, s.Name, ""); err == nil {
				r.Server = new(ServerInfo)
				if info, err := queryServer(ctx, i.Host, i.Port); err == nil {
					*r.Server = info
				}
			}
		} else {
			*r.World = readHomeWorld(ctx, s.HostDir, s.Name)
			if running {
				if info, err := queryServer(ctx, "127.0.0.1", s.Port); err == nil {
					r.Server = &info
				}
			}
		}
		post(r)
	}()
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
		wasStarting := startingGame
		startingGame, observedGame = false, true
		if wasStarting {
			refreshWorldCard()
		}
		probeGameRoster()
		if pendingAddress != "" {
			preferences.RecentServers = rememberAddress(preferences.RecentServers, pendingAddress)
			if preferences.ServerHistory == nil {
				preferences.ServerHistory = make(map[string]recentServer)
			}
			preferences.ServerHistory[strings.ToLower(pendingAddress)] = recentServer{Name: menuServerName(activeConnection.ServerName), LastLaunch: time.Now()}
			for key := range preferences.ServerHistory {
				found := false
				for _, address := range preferences.RecentServers {
					if strings.EqualFold(key, address) {
						found = true
						break
					}
				}
				if !found {
					delete(preferences.ServerHistory, key)
				}
			}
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
			presentLaunchIssue(launchIssue{title: "GTA не открылась", reason: "Проверь компоненты клиента и повтори запуск.", code: "game_start_timeout", action: checkIDValue})
		}
		return
	}
	if busy {
		return
	}
	autoStop := ownGame && !preferences.KeepWorldOpen && hostManager.Running()
	observedGame, ownGame, joinedGame = false, false, false
	activeConnection = gameConnection{}
	refreshWorldCard()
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
	case copyJoinLinkID, copyRawAddressID:
		copyJoinLink(id == copyJoinLinkID)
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
	case pasteInviteID:
		pasteConnection()
	case showPasswordID:
		manualPassword = true
		refreshWorldCard()
		user32.NewProc("SetFocus").Call(passwordField)
	case importFromHomeID:
		importGameForCurrentAction()
	case issueActionID:
		runIssueAction()
	case issueDetailsID:
		showIssueDetails = !showIssueDetails
		renderLaunchIssue()
	case copyIssueID:
		if err := copyClipboard(issueReport()); err == nil {
			setText.Call(copyIssueButton, up("Скопировано"))
		}
	case 136:
		toolCommand()
	default:
		return false
	}
	return true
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

func menuServerName(name string) string { return cleanStatus(name) }

func probeGameRoster() {
	if joinedGame || activeConnection.Host == "" || time.Since(rosterProbeAt) < 5*time.Second {
		return
	}
	rosterProbeAt = time.Now()
	target := activeConnection
	tasks.Add(1)
	go func() {
		defer tasks.Done()
		ctx, cancel := context.WithTimeout(rootContext, 3500*time.Millisecond)
		defer cancel()
		var players []string
		if _, err := queryServerData(ctx, target.Host, target.Port, &players); err != nil {
			return
		}
		for _, name := range players {
			if strings.EqualFold(name, target.Player) {
				post(result{RosterMatch: true, Connection: target})
				return
			}
		}
	}()
}
