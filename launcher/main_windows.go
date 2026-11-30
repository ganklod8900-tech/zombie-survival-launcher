//go:build windows

package main

import (
	"context"
	_ "embed"
	"encoding/json"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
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
var probing bool
var playButton uintptr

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
	Done                                 bool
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
func status(s string) { setText.Call(statusField, up(s)) }
func errorBox(e error) {
	user32.NewProc("MessageBoxW").Call(hwnd, up(e.Error()), up("Zombie Survival"), 0x10)
}
func control(class, label string, style uint32, x, y, w, h, id int) uintptr {
	return controlAt(hwnd, class, label, style, x, y, w, h, id)
}
func controlAt(parent uintptr, class, label string, style uint32, x, y, w, h, id int) uintptr {
	v, _, _ := createWindow.Call(0, up(class), up(label), uintptr(style|0x50000000), uintptr(x), uintptr(y), uintptr(w), uintptr(h), parent, uintptr(id), 0, 0)
	sendMessage.Call(v, 0x30, bodyFont, 1)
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
	if r.Done || r.ServerStatus != "" {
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
	busy = true
	status(initial)
	for _, b := range buttons {
		user32.NewProc("EnableWindow").Call(b, 0)
	}
	tasks.Add(1)
	go func() {
		defer tasks.Done()
		message, game, e := fn()
		if e != nil {
			message = "Ошибка: " + e.Error()
		}
		code := diagnosticCode(e)
		recordDiagnostic(code)
		if e != nil {
			message = "[" + code + "] " + message
		}
		post(result{Text: message, Game: game, Done: true, Code: code})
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
func pick(title, filter string, save bool) string {
	b := make([]uint16, 32768)
	f := utf16.Encode([]rune(filter))
	f = append(f, 0)
	of := openFileName{Owner: hwnd, Filter: &f[0], File: &b[0], MaxFile: uint32(len(b)), Title: ptr(title), Flags: 0x80000 | 0x800 | 8, FilterIndex: 1}
	of.Size = uint32(unsafe.Sizeof(of))
	call := "GetOpenFileNameW"
	if save {
		call = "GetSaveFileNameW"
		of.Flags |= 2
		of.DefExt = ptr("zip")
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
func probeStatus() {
	if !preferences.AutoStatus {
		setText.Call(serverStatusField, up("Автопроверка статуса отключена в настройках."))
		return
	}
	if probing || busy {
		return
	}
	s := settings()
	probing = true
	tasks.Add(1)
	go func() {
		defer tasks.Done()
		info, e := queryServer(rootContext, s.Host, s.Port)
		message := "Статус недоступен: нет UDP-ответа (подключение можно попробовать)."
		if e == nil {
			message = statusText(info)
		}
		post(result{ServerStatus: message})
	}()
}

func command(id int) {
	if panelCommand(id) {
		return
	}
	switch id {
	case chooseID:
		file := pick("Выбери gta_sa.exe своей классической GTA SA", "GTA San Andreas\x00gta_sa.exe\x00", false)
		if file != "" {
			dir := filepath.Dir(file)
			if e := validateGame(dir); e != nil {
				errorBox(e)
				return
			}
			setText.Call(gameField, up(dir))
			persist()
			status("Копия GTA выбрана. Следующий шаг — подготовка клиента open.mp.")
		}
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
			if e := ensureClient(); e != nil {
				return "", "", e
			}
			if e := ready(s); e != nil {
				return "Открылся официальный open.mp; выбери ту же GTA и подготовь компоненты.", "", startDetached(exec.Command(clientFile))
			}
			if updateSource.URL != "" {
				if _, e := syncRelease(rootContext, updateSource, filepath.Join(cacheRoot(s, appDir), "releases"), func(t string) { post(result{Text: t}) }); e != nil {
					return "", "", e
				}
			}
			return "Клиент и подписанный пакет проверены. Можно играть.", "", nil
		})
	case clientID:
		if e := validateGame(settings().Game); e != nil {
			errorBox(e)
			return
		}
		persist()
		startTask("Загружаю официальный open.mp 1.7.0 и проверяю SHA-256…", func() (string, string, error) {
			if e := ensureClient(); e != nil {
				return "", "", e
			}
			e := startDetached(exec.Command(clientFile))
			return "Открылся официальный open.mp. Выбери в нём ту же GTA, дождись установки компонентов и вернись сюда.", "", e
		})
	case playID:
		if settings().Game == "" {
			command(chooseID)
			if settings().Game == "" {
				return
			}
		}
		s := settings()
		password := text(passwordField)
		args, e := launchArgs(s, password)
		if e != nil {
			errorBox(e)
			return
		}
		persist()
		startTask("Проверяю клиент и запускаю подключение…", func() (string, string, error) {
			if e := ensureClient(); e != nil {
				return "", "", e
			}
			if e := ready(s); e != nil {
				return "Открылся официальный open.mp. Заверши подготовку и снова нажми «Играть».", "", startDetached(exec.Command(clientFile))
			}
			cmd := exec.Command(clientFile, args...)
			cmd.Dir = s.Game
			e := startDetached(cmd)
			return "Запрос запуска отправлен open.mp. В игре введи личный токен аккаунта. Сервер должен быть запущен у хоста.", "", e
		})
	case updateID:
		if updateSource.URL == "" {
			status("Источник обновлений ещё не опубликован. Владелец должен задать updates_url и updates_key в server.json.")
			return
		}
		startTask("Проверяю подписанное обновление…", func() (string, string, error) {
			version, e := syncRelease(rootContext, updateSource, filepath.Join(cacheRoot(preferences, appDir), "releases"), func(s string) { post(result{Text: s}) })
			return "Пакет сервера мода " + version + " загружен. Его можно экспортировать владельцу сервера.", "", e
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
		user32.NewProc("MessageBoxW").Call(hwnd, up("1. Выбери свою чистую GTA SA или установи её из локального ZIP/установщика.\n2. Подготовь клиент через официальный open.mp, выбрав ту же папку GTA.\n3. Укажи адрес, порт и ник, созданный хостом.\n4. Пароль сервера введи здесь, личный токен — в игре.\n\nМод работает на сервере. Старые одиночные Lua-моды не устанавливаются. GTA и её лицензия в комплект не входят.\n\nСвой сервер: нажми «Свой сервер и играть». Лаунчер скачает сервер open.mp, создаст аккаунт и сохранения. Python не нужен. Токен появится в панели; введи его в игре. Для друзей добавь аккаунты в панели и включи LAN/VPN. Перед закрытием останови сервер в панели."), up("Как начать играть"), 0x40)
	}
}
func wndProc(h uintptr, msg uint32, w, l uintptr) uintptr {
	switch msg {
	case 0x111:
		if !busy {
			command(int(w & 0xffff))
		}
		return 0
	case wmResult:
		for {
			select {
			case r := <-messages:
				if r.Text != "" {
					status(r.Text)
				}
				if r.Code != "" {
					lastCode = r.Code
				}
				if r.Credentials != "" && credentialsField != 0 {
					setText.Call(credentialsField, up(r.Credentials))
				}
				if r.News != "" && newsField != 0 {
					setText.Call(newsField, up(r.News))
				}
				if r.ServerStatus != "" {
					probing = false
					setText.Call(serverStatusField, up(r.ServerStatus))
				}
				refreshHostLabel()
				if r.Game != "" {
					setText.Call(gameField, up(r.Game))
					persist()
				}
				if r.Done {
					busy = false
					hostOperation = false
					updatePlayLabel()
					for _, b := range buttons {
						user32.NewProc("EnableWindow").Call(b, 1)
					}
				}
			default:
				return 0
			}
		}
	case 0x113:
		refreshHostLabel()
		updatePlayLabel()
		probeStatus()
		return 0
	case 0x10:
		if h != hwnd {
			user32.NewProc("DestroyWindow").Call(h)
			buttons = buttons[:panelButtonsStart]
			panel = 0
			newsField = 0
			hostStatusField = 0
			credentialsField = 0
			return 0
		}
		if hostManager.Running() || (busy && hostOperation) {
			errorBox(fmt.Errorf("Сначала останови сервер в панели, чтобы завершить сохранение"))
			return 0
		}
		cancel()
		user32.NewProc("DestroyWindow").Call(h)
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
		user32.NewProc("MessageBoxW").Call(0, up("Лаунчер уже открыт."), up("Zombie Survival"), 0x40)
		return
	}
	defer syscall.CloseHandle(syscall.Handle(mutex))
	local := os.Getenv("LOCALAPPDATA")
	if local == "" {
		local, _ = os.UserConfigDir()
	}
	appDir = filepath.Join(local, "ZSCoopLauncher")
	if e := os.MkdirAll(appDir, 0700); e != nil {
		errorBox(e)
		return
	}
	stateFile = filepath.Join(appDir, "settings.json")
	clientFile = filepath.Join(appDir, "openmp", "omp-launcher.exe")
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	cursor, _, _ := user32.NewProc("LoadCursorW").Call(0, 32512)
	cls := windowClass{Style: 3, Proc: syscall.NewCallback(wndProc), Instance: instance, Cursor: cursor, Background: 6, Name: ptr("ZSCoopLauncherWindow")}
	cls.Size = uint32(unsafe.Sizeof(cls))
	if v, _, _ := user32.NewProc("RegisterClassExW").Call(uintptr(unsafe.Pointer(&cls))); v == 0 {
		return
	}
	hwnd, _, _ = createWindow.Call(0, uintptr(unsafe.Pointer(cls.Name)), up("Zombie Survival v0.7.0 — лаунчер кооператива"), 0x00CA0000, 100, 0, 880, 700, 0, 0, instance, 0)
	bodyFont, _, _ = gdi32.NewProc("CreateFontW").Call(integer(-17), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	defer gdi32.NewProc("DeleteObject").Call(bodyFont)
	headerFont, _, _ = gdi32.NewProc("CreateFontW").Call(integer(-26), 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	defer gdi32.NewProc("DeleteObject").Call(headerFont)
	title := control("STATIC", "ZOMBIE SURVIVAL · CO-OP", 0, 24, 20, 810, 36, 0)
	sendMessage.Call(title, 0x30, headerFont, 1)
	serverStatusField = control("STATIC", "Проверка доступности сервера…", 0, 24, 61, 810, 24, 0)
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
	label("Папка классической GTA San Andreas", 24, 96, 700)
	gameField = field(s.Game, 24, 121, 650, false)
	button("Выбрать GTA", 688, 120, 145, 32, chooseID)
	button("Установить GTA из ZIP", 24, 165, 260, 38, zipID)
	button("Открыть установщик GTA", 296, 165, 270, 38, installerID)
	button("Проверить / восстановить", 578, 165, 255, 38, checkID)
	label("Адрес сервера (IPv4 / DNS)", 24, 223, 390)
	label("Порт", 434, 223, 100)
	label("Ник аккаунта", 550, 223, 280)
	hostField = field(s.Host, 24, 249, 390, false)
	portField = field(s.Port, 434, 249, 96, false)
	nameField = field(s.Name, 550, 249, 283, false)
	label("Пароль подключения к серверу (не сохраняется)", 24, 296, 440)
	passwordField = field("", 24, 323, 390, true)
	label("Личный токен введёшь в игре.", 434, 323, 395)
	button("Установить клиент open.mp", 24, 375, 395, 40, clientID)
	button("Обновить пакет сервера мода", 435, 375, 398, 40, updateID)
	playButton = button("Подключиться к серверу", 24, 430, 395, 46, playID)
	button("Свой сервер и играть", 435, 430, 398, 46, quickHostID)
	statusField = control("EDIT", "Начни с выбора своей GTA SA. Файлы игры не входят в комплект.", 0x00800844, 24, 493, 809, 75, 0)
	button("Сохранить комплект сервера…", 24, 590, 330, 36, serverID)
	button("Папка лаунчера", 366, 590, 220, 36, folderID)
	button("Панель и настройки", 598, 590, 235, 36, panelID)
	user32.NewProc("ShowWindow").Call(hwnd, 1)
	user32.NewProc("UpdateWindow").Call(hwnd)
	user32.NewProc("SetTimer").Call(hwnd, 1, uintptr((10*time.Second)/time.Millisecond), 0)
	updatePlayLabel()
	probeStatus()
	var m message
	for {
		v, _, _ := user32.NewProc("GetMessageW").Call(uintptr(unsafe.Pointer(&m)), 0, 0, 0)
		if int32(v) <= 0 {
			break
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
	s := settings()
	label := "Подключиться к серверу"
	if s.Game == "" {
		label = "Выбрать GTA"
	} else if ready(s) != nil {
		label = "Подготовить клиент"
	}
	setText.Call(playButton, up(label))
}
