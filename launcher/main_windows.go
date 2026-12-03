//go:build windows

package main

import (
	"context"
	_ "embed"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"time"
	"unicode/utf16"
	"unsafe"
)

//go:embed assets/server.zip
var serverArchive []byte

//go:embed server.json
var defaultProfile []byte
var user32 = syscall.NewLazyDLL("user32.dll")
var kernel32 = syscall.NewLazyDLL("kernel32.dll")
var gdi32 = syscall.NewLazyDLL("gdi32.dll")
var dialog32 = syscall.NewLazyDLL("comdlg32.dll")
var shell32 = syscall.NewLazyDLL("shell32.dll")
var createWindow = user32.NewProc("CreateWindowExW")
var sendMessage = user32.NewProc("SendMessageW")
var setText = user32.NewProc("SetWindowTextW")
var hwnd, gameField, hostField, portField, nameField, passwordField, statusField, bodyFont, headerFont uintptr
var buttons []uintptr
var stateFile, appDir, clientFile string
var updateSource UpdateSource

const updateID = 109

var rootContext context.Context
var cancel context.CancelFunc
var tasks sync.WaitGroup
var hostOperation bool
var busy bool
var serverStatusField uintptr
var playButton uintptr
var readyLauncherUpdate string

const wmResult = 0x8001
const chooseID = 100
const zipID = 101
const installerID = 102
const checkID = 103
const clientID = 104
const playID = 105
const serverID = 106
const folderID = 107
const helpID = 108

type result struct {
	Text, Game, News, ServerStatus, Code string
	Credentials                          string
	Clipboard                            string
	CopyAck                              chan error
	InviteCode                           string
	DiagnosticPreview                    string
	Done                                 bool
	World                                *homeWorld
	WorldSerial                          uint64
	Stage                                int
	StageLabel                           string
	Issue                                error
	Server                               *ServerInfo
	Connection                           gameConnection
	RosterMatch                          bool
	GameStarting, OwnGame                bool
	Address                              string
	LauncherUpdate                       string
	Transfer                             bool
	DownloadPercent                      int
}

var messages = make(chan result, 128)

type point struct{ X, Y int32 }
type message struct {
	H       uintptr
	Message uint32
	W, L    uintptr
	Time    uint32
	Point   point
	Private uint32
}
type windowClass struct {
	Size, Style                        uint32
	Proc                               uintptr
	ClassExtra, WindowExtra            int32
	Instance, Icon, Cursor, Background uintptr
	Menu, Name                         *uint16
	SmallIcon                          uintptr
}
type openFileName struct {
	Size                      uint32
	Owner, Instance           uintptr
	Filter, CustomFilter      *uint16
	MaxCustom, FilterIndex    uint32
	File                      *uint16
	MaxFile                   uint32
	FileTitle                 *uint16
	MaxFileTitle              uint32
	InitialDir, Title         *uint16
	Flags                     uint32
	FileOffset, FileExtension uint16
	DefExt                    *uint16
	Custom, Hook              uintptr
	Template                  *uint16
	Reserved                  uintptr
	Reserved2, FlagsEx        uint32
}

func ptr(s string) *uint16    { p, _ := syscall.UTF16PtrFromString(s); return p }
func up(s string) uintptr     { return uintptr(unsafe.Pointer(ptr(s))) }
func integer(v int32) uintptr { return uintptr(v) }
func text(h uintptr) string {
	n, _, _ := user32.NewProc("GetWindowTextLengthW").Call(h)
	b := make([]uint16, n+1)
	user32.NewProc("GetWindowTextW").Call(h, uintptr(unsafe.Pointer(&b[0])), uintptr(len(b)))
	return syscall.UTF16ToString(b)
}
func status(s string) {
	setText.Call(statusField, up(s))
	showControl(statusField, s != "")
	if settingsNotice != 0 && busy {
		setText.Call(settingsNotice, up(s))
	}
	if inviteStatus != 0 && busy {
		setText.Call(inviteStatus, up(s))
	}
}
func errorBox(e error) {
	if statusField != 0 {
		if panel != 0 && settingsNotice != 0 {
			setText.Call(settingsNotice, up(e.Error()))
			return
		}
		if inviteWindow != 0 && inviteStatus != 0 {
			setText.Call(inviteStatus, up(e.Error()))
			return
		}
		presentLaunchIssue(launcherIssue(e, 0))
		return
	}
	user32.NewProc("MessageBoxW").Call(hwnd, up(e.Error()), up("Zombie Survival"), 0x10)
}
func control(class, label string, style uint32, x, y, w, h, id int) uintptr {
	return controlAt(hwnd, class, label, style, x, y, w, h, id)
}
func controlAt(parent uintptr, class, label string, style uint32, x, y, w, h, id int) uintptr {
	v, _, _ := createWindow.Call(0, up(class), up(label), uintptr(style|0x50000000), uintptr(px(x)), uintptr(px(y)), uintptr(px(w)), uintptr(px(h)), parent, uintptr(id), 0, 0)
	sendMessage.Call(v, 0x30, bodyFont, 1)
	if themeReady && parent == hwnd && class == "STATIC" && y >= 105 && y < 659 {
		cardControls[v] = true
	}
	if themeReady && class == "BUTTON" && style&0xF != 3 {
		themeButton(v)
	}
	return v
}
func label(s string, x, y, w int) { control("STATIC", s, 0, x, y, w, 24, 0) }
func button(s string, x, y, w, h, id int) uintptr {
	v := control("BUTTON", s, 0x10000, x, y, w, h, id)
	buttons = append(buttons, v)
	return v
}
func field(s string, x, y, w int, password bool) uintptr {
	style := uint32(0x00810080)
	if password {
		style |= 0x20
	}
	return control("EDIT", s, style, x, y, w, 30, 0)
}
func settings() Settings {
	s := preferences
	s.Game = strings.TrimSpace(text(gameField))
	s.Host = strings.TrimSpace(text(hostField))
	s.Port = strings.TrimSpace(text(portField))
	s.Name = strings.TrimSpace(text(nameField))
	return s
}
func persist() {
	preferences = settings()
	if e := saveSettings(stateFile, preferences); e != nil {
		errorBox(e)
	}
}
func post(r result) {
	if r.Done || r.ServerStatus != "" || r.CopyAck != nil || r.World != nil || r.Stage > 0 || r.GameStarting || r.LauncherUpdate != "" || r.RosterMatch {
		select {
		case messages <- r:
		case <-rootContext.Done():
			return
		}
		user32.NewProc("PostMessageW").Call(hwnd, wmResult, 0, 0)
		return
	}
	select {
	case messages <- r:
	default:
	}
	user32.NewProc("PostMessageW").Call(hwnd, wmResult, 0, 0)
}
func startTask(initial string, fn func() (string, string, error)) {
	if busy {
		return
	}
	clearLaunchIssue()
	busy = true
	showStage(0)
	refreshWorldCard()
	setText.Call(playButton, up("ПОДГОТОВКА…"))
	showControl(cancelButton, operationCancel != nil)
	if settingsCancel != 0 {
		showControl(settingsCancel, operationCancel != nil)
	}
	for _, h := range []uintptr{nameField, invitationField} {
		user32.NewProc("EnableWindow").Call(h, 0)
	}
	status(initial)
	for _, b := range buttons {
		user32.NewProc("EnableWindow").Call(b, 0)
	}
	tasks.Add(1)
	go func() {
		defer tasks.Done()
		message, game, e := fn()
		if e != nil {
			message = "Не получилось: " + e.Error()
			if errors.Is(e, context.Canceled) {
				message = "Подготовка отменена. Нажми «Играть», когда будешь готов."
			}
		}
		code := diagnosticCode(e)
		recordDiagnostic(code)
		post(result{Text: message, Game: game, Done: true, Code: code, Issue: e})
	}()
}

type browseInfo struct {
	Owner, Root        uintptr
	DisplayName, Title *uint16
	Flags              uint32
	Callback, Param    uintptr
	Image              int32
}

func pickFolder() string {
	b := make([]uint16, 260)
	info := browseInfo{Owner: hwnd, DisplayName: &b[0], Title: ptr("Выбери папку. Рекомендуется короткий путь: C:\\Games"), Flags: 0x51}
	pidl, _, _ := shell32.NewProc("SHBrowseForFolderW").Call(uintptr(unsafe.Pointer(&info)))
	if pidl == 0 {
		return ""
	}
	defer syscall.NewLazyDLL("ole32.dll").NewProc("CoTaskMemFree").Call(pidl)
	ok, _, _ := shell32.NewProc("SHGetPathFromIDListW").Call(pidl, uintptr(unsafe.Pointer(&b[0])))
	if ok == 0 {
		return ""
	}
	return syscall.UTF16ToString(b)
}
func pick(title, filter string, save bool) string { return pickExt(title, filter, save, "zip") }
func pickExt(title, filter string, save bool, extension string) string {
	b := make([]uint16, 32768)
	f := utf16.Encode([]rune(filter))
	f = append(f, 0)
	of := openFileName{Owner: hwnd, Filter: &f[0], File: &b[0], MaxFile: uint32(len(b)), Title: ptr(title), Flags: 0x80000 | 0x800 | 8, FilterIndex: 1}
	of.Size = uint32(unsafe.Sizeof(of))
	call := "GetOpenFileNameW"
	if save {
		call = "GetSaveFileNameW"
		of.Flags |= 2
		of.DefExt = ptr(extension)
	} else {
		of.Flags |= 0x1000
	}
	ok, _, _ := dialog32.NewProc(call).Call(uintptr(unsafe.Pointer(&of)))
	if ok == 0 {
		return ""
	}
	return syscall.UTF16ToString(b)
}
func shell(file string) error {
	code, _, _ := shell32.NewProc("ShellExecuteW").Call(hwnd, up("open"), up(file), 0, 0, 1)
	if code <= 32 {
		return fmt.Errorf("Windows не смог открыть файл (код %d)", code)
	}
	return nil
}
func replaceFile(from, to string) error {
	ok, _, e := kernel32.NewProc("MoveFileExW").Call(up(from), up(to), 9)
	if ok == 0 {
		return e
	}
	return nil
}
func ensureClient() error {
	return download(rootContext, clientURL, clientSHA, clientFile, func(s string) { post(result{Text: s}) })
}
func ready(s Settings) error {
	if e := validateGame(s.Game); e != nil {
		return e
	}
	return clientComponents(s.Game, os.Getenv("LOCALAPPDATA"))
}
func probeStatus() { probeWorldCard() }

func command(id int) {
	if handleSimpleCommand(id) {
		return
	}
	if panelCommand(id) {
		return
	}
	switch id {
	case chooseID:
		chooseOrInstallGame()
	case zipID:
		file := pick("ZIP с твоей полной чистой копией GTA SA", "ZIP-архив\x00*.zip\x00", false)
		if file == "" {
			return
		}
		parent := preferences.InstallDir
		if parent == "" {
			parent = pickFolder()
		}
		if parent == "" {
			return
		}
		startTask("Устанавливаю твою копию GTA в отдельную папку…", func() (string, string, error) {
			dir, e := installGame(rootContext, file, filepath.Join(parent, "ZS-Coop-Games"), func(s string) { post(result{Text: s}) })
			return "GTA установлена. Теперь подготовь клиент open.mp.", dir, e
		})
	case installerID:
		file := pick("Выбери свой локальный установщик GTA SA", "Установщик Windows\x00*.exe\x00", false)
		if file == "" {
			return
		}
		if e := validateInstaller(file); e != nil {
			errorBox(e)
			return
		}
		if e := shell(file); e != nil {
			errorBox(e)
		} else {
			status("Установщик запущен. Заверши его шаги, затем нажми «Выбрать GTA» и укажи установленный gta_sa.exe.")
		}
	case checkID:
		s := settings()
		if e := validateGame(s.Game); e != nil {
			errorBox(e)
			return
		}
		persist()
		startTask("Проверяю и восстанавливаю компоненты лаунчера…", func() (string, string, error) {
			notice, e := preparePlayClient(rootContext, s)
			if e != nil {
				return "", "", e
			}
			if updateSource.URL != "" {
				if _, e := syncRelease(rootContext, updateSource, filepath.Join(cacheRoot(s, appDir), "releases"), func(t string) { post(result{Text: t}) }); e != nil {
					return "", "", e
				}
			}
			return withClientNotice("Клиент и подписанный пакет проверены. Можно играть.", notice), "", nil
		})
	case clientID:
		s := settings()
		if e := validateGame(s.Game); e != nil {
			errorBox(e)
			return
		}
		persist()
		startCancelableTask("Устанавливаю клиент…", func(ctx context.Context) (string, string, error) {
			notice, e := preparePlayClient(ctx, s)
			return withClientNotice("Клиент установлен. Можно играть.", notice), "", e
		})
	case updateID:
		if updateSource.URL == "" {
			status("Источник обновлений ещё не опубликован. Владелец должен задать updates_url и updates_key в server.json.")
			return
		}
		startCancelableTask("Проверяю подписанное обновление…", func(ctx context.Context) (string, string, error) {
			version, e := syncRelease(ctx, updateSource, filepath.Join(cacheRoot(preferences, appDir), "releases"), func(s string) { post(result{Text: s}) })
			if e == nil && versionGreater(version, launcherVersion) {
				return "Мод " + version + " проверен. Для игры с ним открой «Обновить лаунчер». Текущий мир доступен.", "", nil
			}
			return "Пакет мода " + version + " проверен. Локальный мир подключит его при следующем запуске.", "", e
		})
	case serverID:
		file := pick("Сохранить комплект сервера для владельца", "ZIP-архив сервера\x00*.zip\x00", true)
		if file == "" {
			return
		}
		if filepath.Ext(file) == "" {
			file += ".zip"
		} else if !strings.EqualFold(filepath.Ext(file), ".zip") {
			errorBox(fmt.Errorf("Укажи имя с расширением .zip"))
			return
		}
		bundle := serverArchive
		if updateSource.URL != "" {
			var e error
			bundle, e = cachedServer(filepath.Join(cacheRoot(preferences, appDir), "releases"), updateSource)
			if e != nil {
				errorBox(fmt.Errorf("Сначала обнови файлы мода: %w", e))
				return
			}
		}
		if e := os.WriteFile(file, bundle, 0600); e != nil {
			errorBox(e)
		} else {
			status("Комплект сервера сохранён. Для простого запуска используй «Свой сервер и играть» или панель этого лаунчера.")
		}
	case folderID:
		if e := shell(appDir); e != nil {
			errorBox(e)
		}
	case helpID:
		user32.NewProc("MessageBoxW").Call(hwnd, up("МОЙ МИР: нажми «Играть». Лаунчер сам подготовит игру, запустит сервер и подключится. GTA нужно выбрать один раз.\n\nУ ДРУГА: вставь личное приглашение или адрес и нажми «Подключиться». Личное приглашение запомнится.\n\nПри первом запуске выбери свою GTA или ZIP с её копией. Все сетевые компоненты установятся автоматически. Разреши установку Microsoft в запросе Windows, если он появится.\n\nВ игровом окне входа нажми Ctrl+V и Enter: токен уже скопирован.\n\n«Пригласить друга» создаёт персональный код. Для игры через Интернет нужен общий VPN или доступный UDP-порт хоста.\n\nПри выходе можно сохранить и остановить мир или оставить сервер для друзей. Python не нужен. Для первого запуска нужна классическая GTA SA."), up("Как играть"), 0x40)
	}
}
func wndProc(h uintptr, msg uint32, w, l uintptr) uintptr {
	if v, handled := themeMessage(h, msg, w, l); handled {
		return v
	}
	switch msg {
	case 0x4A:
		if h == hwnd && readInviteMessage(l) {
			return 1
		}
		return 0
	case 0x400: // DM_GETDEFID for keyboard activation through IsDialogMessage
		if h == hwnd {
			return uintptr(playID) | (0x534B << 16)
		}
		if h == inviteWindow {
			return uintptr(makeInviteID) | (0x534B << 16)
		}
	case 0x111:
		if allowTestDPI == "1" && h == hwnd && int(w&0xffff) == 189 {
			captureDownload()
			return 0
		}
		if h == panel {
			notification, id := w>>16, int(w&0xffff)
			if id == backupsComboID && notification == 1 {
				describeBackupSelection()
				return 0
			}
			if notification == 0x300 || notification == 1 {
				if l != diagnosticPreview && l != hostStatusField && l != credentialsField {
					settingsChanged = true
				}
			}
			if notification == 0 && l != 0 {
				style, _, _ := user32.NewProc("GetWindowLongW").Call(l, integer(-16))
				if style&0xF == 3 {
					settingsChanged = true
				}
			}
		}
		if h == inviteWindow && l == inviteAddress && w>>16 == 0x300 {
			refreshInviteAddress()
			return 0
		}
		if int(w&0xffff) == historyHomeID {
			if w>>16 == 1 && !busy {
				i, _, _ := sendMessage.Call(historyField, 0x147, 0, 0)
				if i > 0 && i <= uintptr(len(preferences.RecentServers)) {
					setText.Call(invitationField, up(preferences.RecentServers[i-1]))
					setText.Call(passwordField, up(""))
					probeStatus()
				}
			}
			return 0
		}
		if (w>>16)&0xffff == 0x300 && l != 0 && (l == nameField || l == invitationField) {
			if l == invitationField {
				maskInviteField()
				shownServer = nil
			}
			worldProbeSerial++
			worldProbeBusy = false
			if !busy && playButton != 0 {
				clearLaunchIssue()
				refreshWorldCard()
				updatePlayLabel()
				user32.NewProc("SetTimer").Call(hwnd, 4, 420, 0)
			}
			return 0
		}
		if int(w&0xffff) == cancelPlayID {
			if operationCancel != nil {
				operationCancel()
				status("Отменяю подготовку…")
			}
			return 0
		}
		if !busy {
			command(int(w & 0xffff))
		}
		return 0
	case wmResult:
		for {
			select {
			case r := <-messages:
				if r.LauncherUpdate != "" {
					readyLauncherUpdate = r.LauncherUpdate
				}
				if r.GameStarting {
					startingGame, ownGame = true, r.OwnGame
					startDeadline = time.Now().Add(45 * time.Second)
					pendingAddress = r.Address
					activeConnection = r.Connection
					joinedGame = false
					observedGame = false
				}
				if r.RosterMatch && observedGame && r.Connection == activeConnection {
					joinedGame = true
					refreshWorldCard()
				}
				if r.CopyAck != nil {
					r.CopyAck <- copyClipboard(r.Clipboard)
				}
				if r.DiagnosticPreview != "" && diagnosticPreview != 0 {
					setText.Call(diagnosticPreview, up(r.DiagnosticPreview))
				}
				if r.InviteCode != "" && inviteOutput != 0 {
					setText.Call(inviteOutput, up("Личное приглашение создано. Передай его только выбранному другу."))
				}
				if r.Text != "" {
					status(r.Text)
				}
				if r.Code != "" {
					lastCode = r.Code
				}
				if r.Credentials != "" && credentialsField != 0 {
					setText.Call(credentialsField, up(r.Credentials))
				}
				if r.News != "" {
					user32.NewProc("MessageBoxW").Call(hwnd, up(r.News), up("Новости"), 0x40)
				}
				if r.Stage > 0 {
					showStage(r.Stage)
					if r.StageLabel != "" {
						setText.Call(worldStage, up(r.StageLabel))
					}
				}
				if r.Transfer && busy {
					setStageProgress(5 * float64(r.DownloadPercent) / 100)
				}
				if r.World != nil && r.WorldSerial == worldProbeSerial {
					worldProbeBusy = false
					currentWorld = *r.World
					shownServer = r.Server
					refreshWorldCard()
					updatePlayLabel()
				}
				refreshHostLabel()
				if r.Game != "" {
					gameReady = true
					setText.Call(gameField, up(r.Game))
					persist()
				}
				if r.Done {
					busy = false
					if r.Code == "ok" || r.Code == "canceled" {
						showStage(0)
					} else if r.Issue != nil && panel == 0 && inviteWindow == 0 {
						presentLaunchIssue(launcherIssue(r.Issue, playStage))
					}
					refreshWorldCard()
					if panel != 0 && settingsPage == 3 {
						refreshBackups()
					}
					if settingsNotice != 0 {
						setText.Call(settingsNotice, up(r.Text))
					}
					if inviteStatus != 0 {
						setText.Call(inviteStatus, up(r.Text))
						refreshInviteAddress()
					}
					probeStatus()
					hostOperation = false
					operationCancel = nil
					showControl(cancelButton, false)
					if settingsCancel != 0 {
						showControl(settingsCancel, false)
					}
					for _, h := range []uintptr{nameField, invitationField} {
						user32.NewProc("EnableWindow").Call(h, 1)
					}
					updatePlayLabel()
					for _, b := range buttons {
						user32.NewProc("EnableWindow").Call(b, 1)
					}
					if pendingPlay != nil && !closePending {
						own := *pendingPlay
						pendingPlay = nil
						if r.Code == "ok" && r.Game != "" {
							playSelected(own)
						}
					}
					if readyLauncherUpdate != "" && !closePending && r.Code == "ok" {
						digest := readyLauncherUpdate
						readyLauncherUpdate = ""
						offerLauncherUpdate(digest)
					}
					if closePending {
						closePending = false
						if closingServer && r.Code != "ok" {
							closingServer = false
							status(r.Text + "\r\nМир остаётся открыт. Можно повторить «Выйти».")
						} else {
							closingServer = false
							requestClose()
						}
					}
				}
			default:
				return 0
			}
		}
	case 0x113:
		if h != hwnd {
			break
		}
		if w == 4 {
			user32.NewProc("KillTimer").Call(hwnd, 4)
			probeStatus()
			return 0
		}
		if w == 3 {
			animateStageProgress()
			return 0
		}
		if w == 2 {
			monitorGame()
			updatePlayLabel()
			return 0
		}
		refreshHostLabel()
		updatePlayLabel()
		if preferences.AutoStatus {
			probeStatus()
		}
		return 0
	case 0x10:
		if h == inviteWindow {
			if busy {
				return 0
			}
			forgetWindowButtons(h)
			user32.NewProc("DestroyWindow").Call(h)
			inviteWindow = 0
			inviteOutput = 0
			inviteStatus = 0
			inviteVisibility = 0
			return 0
		}
		if h != hwnd {
			if settingsChanged && !busy {
				reply, _, _ := user32.NewProc("MessageBoxW").Call(panel, up("Сохранить изменения в настройках перед выходом?"), up("Настройки"), 0x23)
				if reply == 2 {
					return 0
				}
				if reply == 6 {
					if err := panelSettings(); err != nil {
						errorBox(err)
						return 0
					}
				}
			}
			forgetWindowButtons(h)
			user32.NewProc("DestroyWindow").Call(h)
			panel = 0
			newsField = 0
			hostStatusField = 0
			credentialsField = 0
			friendsField = 0
			savesList = 0
			settingsNotice = 0
			settingsCancel = 0
			diagnosticPreview = 0
			return 0
		}
		requestClose()
		return 0
	case 2:
		if h != hwnd {
			return 0
		}
		user32.NewProc("PostQuitMessage").Call(0)
		return 0
	}
	v, _, _ := user32.NewProc("DefWindowProcW").Call(h, uintptr(msg), w, l)
	return v
}
func main() {
	if allowTestDPI == "1" && len(os.Args) == 2 && os.Args[1] == "--capture-save-fixture" {
		if err := prepareUICaptureSave(); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
		return
	}
	if len(os.Args) == 5 && os.Args[1] == "--activate-update" {
		pid, _ := strconv.Atoi(os.Args[3])
		if err := runUpdateWorker(os.Args[2], pid, os.Args[4]); err != nil {
			errorBox(err)
		}
		return
	}
	if len(os.Args) == 4 && os.Args[1] == "--signal-server" {
		pid, _ := strconv.Atoi(os.Args[3])
		os.Exit(runServerSignal(os.Args[2], pid))
	}
	if len(os.Args) == 4 && os.Args[1] == "--host-worker" {
		os.Exit(runNativeWorker(os.Args[2], os.Args[3]))
	}
	runtime.LockOSThread()
	ole := syscall.NewLazyDLL("ole32.dll")
	co, _, _ := ole.NewProc("CoInitializeEx").Call(0, 2)
	if co == 0 || co == 1 {
		defer ole.NewProc("CoUninitialize").Call()
	}
	rootContext, cancel = context.WithCancel(context.Background())
	defer cancel()
	mutex, _, mutexError := kernel32.NewProc("CreateMutexW").Call(0, 0, up("Local\\ZSCoopLauncher"))
	if mutexError == syscall.Errno(183) {
		syscall.CloseHandle(syscall.Handle(mutex))
		if link := cliInvitation(); link != "" {
			if err := forwardInvitation(link); err != nil {
				errorBox(err)
			}
			return
		}
		if recoverPreviousLauncher() {
			mutex, _, mutexError = kernel32.NewProc("CreateMutexW").Call(0, 0, up("Local\\ZSCoopLauncher"))
		}
		if mutexError == syscall.Errno(183) {
			user32.NewProc("MessageBoxW").Call(0, up("Лаунчер уже открыт. Закрой прежнее окно. Если оно не может остановить старый сервер, запусти новый EXE с теми же правами Windows."), up("Zombie Survival"), 0x40)
			return
		}
	}
	defer syscall.CloseHandle(syscall.Handle(mutex))
	appDir = localApplicationDir()
	if e := os.MkdirAll(appDir, 0700); e != nil {
		errorBox(e)
		return
	}
	stateFile = filepath.Join(appDir, "settings.json")
	clientFile = filepath.Join(appDir, "openmp", "omp-launcher.exe")
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	cursor, _, _ := user32.NewProc("LoadCursorW").Call(0, 32512)
	icon, _, _ := user32.NewProc("LoadIconW").Call(instance, 1)
	cls := windowClass{Icon: icon, SmallIcon: icon, Style: 3, Proc: syscall.NewCallback(wndProc), Instance: instance, Cursor: cursor, Background: 6, Name: ptr("ZSCoopLauncherWindow")}
	cls.Size = uint32(unsafe.Sizeof(cls))
	if v, _, _ := user32.NewProc("RegisterClassExW").Call(uintptr(unsafe.Pointer(&cls))); v == 0 {
		return
	}
	configureWindowDPI()
	fitLauncher()
	hwnd, _, _ = createWindow.Call(0, uintptr(unsafe.Pointer(cls.Name)), up("Zombie Survival"), 0x00CA0000, integer(-2147483648), 0, uintptr(px(homeWindowWidth)), uintptr(px(homeWindowHeight)), 0, 0, instance, 0)
	bodyFont, _, _ = gdi32.NewProc("CreateFontW").Call(integer(-int32(px(17))), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	defer gdi32.NewProc("DeleteObject").Call(bodyFont)
	headerFont, _, _ = gdi32.NewProc("CreateFontW").Call(integer(-int32(px(26))), 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	defer gdi32.NewProc("DeleteObject").Call(headerFont)
	profile := defaultProfile
	if executable, e := os.Executable(); e == nil {
		if external, e := os.ReadFile(filepath.Join(filepath.Dir(executable), "server.json")); e == nil {
			var test UpdateSource
			if e = json.Unmarshal(external, &test); e != nil {
				errorBox(e)
			} else {
				profile = external
			}
		}
	}
	if e := json.Unmarshal(profile, &updateSource); e != nil {
		errorBox(e)
	}
	s := loadSettings(stateFile)
	if _, e := os.Stat(stateFile); os.IsNotExist(e) {
		s = defaults()
		if e = json.Unmarshal(profile, &s); e != nil {
			errorBox(e)
		}
	}

	if s.HostDir == "" {
		s.HostDir = filepath.Join(appDir, "Host")
	}
	hostManager.SetRoot(s.HostDir)
	preferences = s
	if e := prepareCache(cacheRoot(s, appDir), appDir); e != nil {
		errorBox(e)
		preferences.CacheDir = ""
		_ = prepareCache(appDir, appDir)
	}
	clientFile = filepath.Join(cacheRoot(preferences, appDir), "openmp", "omp-launcher.exe")
	if preferences.LimitMiB >= 0 && preferences.LimitMiB <= 128 {
		downloadLimit.Store(int64(preferences.LimitMiB) << 20)
	}
	gameReady = validateGame(s.Game) == nil
	if !gameReady {
		if game := detectedGame(); game != "" {
			s.Game = game
			preferences.Game = game
			gameReady = true
		}
	}
	initTheme()
	defer closeTheme()
	buildMainScreen(s)
	if gameReady && findGameProcess(s.Game) {
		observedGame = true
		refreshWorldCard()
	}
	if link := cliInvitation(); link != "" {
		applyInviteLink(link)
	}

	user32.NewProc("ShowWindow").Call(hwnd, 1)
	user32.NewProc("UpdateWindow").Call(hwnd)
	markLauncherReady()
	user32.NewProc("SetTimer").Call(hwnd, 1, uintptr((10*time.Second)/time.Millisecond), 0)
	user32.NewProc("SetTimer").Call(hwnd, 2, 1200, 0)
	updatePlayLabel()
	probeStatus()
	var m message
	for {
		v, _, _ := user32.NewProc("GetMessageW").Call(uintptr(unsafe.Pointer(&m)), 0, 0, 0)
		if int32(v) <= 0 {
			break
		}
		if inviteWindow != 0 {
			handled, _, _ := user32.NewProc("IsDialogMessageW").Call(inviteWindow, uintptr(unsafe.Pointer(&m)))
			if handled != 0 {
				continue
			}
		}
		if panel != 0 {
			handled, _, _ := user32.NewProc("IsDialogMessageW").Call(panel, uintptr(unsafe.Pointer(&m)))
			if handled != 0 {
				continue
			}
		}
		handled, _, _ := user32.NewProc("IsDialogMessageW").Call(hwnd, uintptr(unsafe.Pointer(&m)))
		if handled != 0 {
			continue
		}
		user32.NewProc("TranslateMessage").Call(uintptr(unsafe.Pointer(&m)))
		user32.NewProc("DispatchMessageW").Call(uintptr(unsafe.Pointer(&m)))
	}
	cancel()
	tasks.Wait()
}

func updatePlayLabel() {
	if busy {
		return
	}
	label := "Играть"
	if currentWorld.exists || hostManager.Running() {
		label = "Войти в мир"
	}
	friend := preferences.PlayMode == "friend"
	if friend {
		label = "Подключиться"
	}
	_, targetErr := joinTarget(text(invitationField), settings().Name, "")
	if !gameReady && (!friend || targetErr == nil) {
		label = "Выбрать папку GTA"
	}
	if observedGame {
		label = "Вернуться в игру"
	} else if startingGame {
		label = "Запускаем GTA…"
	}
	if text(playButton) != label {
		setText.Call(playButton, up(label))
	}
	refreshHome()
}

func showStage(stage int) {
	labels := [...]string{"Подготовка", "Проверяем компоненты", "Готовим сохранение", "Запускаем open.mp", "Проверяем сервер", "Открываем GTA"}
	if stage >= 0 && stage < len(labels) {
		playStage = stage
		setText.Call(worldStage, up(labels[stage]))
		setStageProgress(float64(stage))
	}
}
