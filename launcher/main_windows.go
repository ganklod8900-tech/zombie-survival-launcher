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
var busy bool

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
	Text, Game string
	Done       bool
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
	v, _, _ := createWindow.Call(0, up(class), up(label), uintptr(style|0x50000000), uintptr(x), uintptr(y), uintptr(w), uintptr(h), hwnd, uintptr(id), 0, 0)
	sendMessage.Call(v, 0x30, bodyFont, 1)
	return v
}
func label(s string, x, y, w int) { control("STATIC", s, 0, x, y, w, 24, 0) }
func button(s string, x, y, w, h, id int) {
	v := control("BUTTON", s, 0x10000, x, y, w, h, id)
	buttons = append(buttons, v)
}
func field(s string, x, y, w int, password bool) uintptr {
	style := uint32(0x00810080)
	if password {
		style |= 0x20
	}
	return control("EDIT", s, style, x, y, w, 30, 0)
}
func settings() Settings {
	return Settings{Game: strings.TrimSpace(text(gameField)), Host: strings.TrimSpace(text(hostField)), Port: strings.TrimSpace(text(portField)), Name: strings.TrimSpace(text(nameField))}
}
func persist() {
	if e := saveSettings(stateFile, settings()); e != nil {
		errorBox(e)
	}
}
func post(r result) {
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
		post(result{message, game, true})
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
	info := browseInfo{Owner: hwnd, DisplayName: &b[0], Title: ptr("Куда установить отдельную копию GTA? Рекомендуется короткий путь: C:\\Games"), Flags: 0x51}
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
	for _, f := range []string{filepath.Join(s.Game, "samp.dll"), filepath.Join(os.Getenv("LOCALAPPDATA"), "mp.open.launcher", "omp", "omp-client.dll")} {
		if _, e := os.Stat(f); e != nil {
			return fmt.Errorf("Клиент ещё не подготовлен. Нажми «Установить клиент open.mp», выбери в нём эту папку GTA и дождись загрузки компонентов")
		}
	}
	return nil
}
func command(id int) {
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
		parent := pickFolder()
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
		if e := ready(s); e != nil {
			errorBox(e)
			return
		}
		persist()
		status("GTA и компоненты клиента найдены. Введи ник аккаунта и адрес сервера, затем нажми «Играть».")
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
			e := exec.Command(clientFile).Start()
			return "Открылся официальный open.mp. Выбери в нём ту же GTA, дождись установки компонентов и вернись сюда.", "", e
		})
	case playID:
		s := settings()
		password := text(passwordField)
		args, e := launchArgs(s, password)
		if e != nil {
			errorBox(e)
			return
		}
		if e = ready(s); e != nil {
			errorBox(e)
			return
		}
		persist()
		startTask("Проверяю клиент и запускаю подключение…", func() (string, string, error) {
			if e := ensureClient(); e != nil {
				return "", "", e
			}
			cmd := exec.Command(clientFile, args...)
			cmd.Dir = s.Game
			e := cmd.Start()
			return "Запрос запуска отправлен open.mp. В игре введи личный токен аккаунта. Сервер должен быть запущен у хоста.", "", e
		})
	case updateID:
		if updateSource.URL == "" {
			status("Источник обновлений ещё не опубликован. Владелец должен задать updates_url и updates_key в server.json.")
			return
		}
		startTask("Проверяю подписанное обновление…", func() (string, string, error) {
			version, e := syncRelease(rootContext, updateSource, filepath.Join(appDir, "releases"), func(s string) { post(result{Text: s}) })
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
			bundle, e = cachedServer(filepath.Join(appDir, "releases"), updateSource)
			if e != nil {
				errorBox(fmt.Errorf("Сначала обнови файлы мода: %w", e))
				return
			}
		}
		if e := os.WriteFile(file, bundle, 0600); e != nil {
			errorBox(e)
		} else {
			status("Комплект сервера сохранён. Распакуй ZIP и следуй README_RU.md: нужен Python 3.11+, аккаунты создаёт хост.")
		}
	case folderID:
		if e := shell(appDir); e != nil {
			errorBox(e)
		}
	case helpID:
		user32.NewProc("MessageBoxW").Call(hwnd, up("1. Выбери свою чистую GTA SA или установи её из локального ZIP/установщика.\n2. Подготовь клиент через официальный open.mp, выбрав ту же папку GTA.\n3. Укажи адрес, порт и ник, созданный хостом.\n4. Пароль сервера введи здесь, личный токен — в игре.\n\nМод работает на сервере. Старые одиночные Lua-моды не устанавливаются. GTA и её лицензия в комплект не входят.\n\nЛаунчер не изменяет gta_sa.exe и не запускает сервер автоматически."), up("Как начать играть"), 0x40)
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
				status(r.Text)
				if r.Game != "" {
					setText.Call(gameField, up(r.Game))
					persist()
				}
				if r.Done {
					busy = false
					for _, b := range buttons {
						user32.NewProc("EnableWindow").Call(b, 1)
					}
				}
			default:
				return 0
			}
		}
	case 0x10:
		cancel()
		user32.NewProc("DestroyWindow").Call(h)
		return 0
	case 2:
		user32.NewProc("PostQuitMessage").Call(0)
		return 0
	}
	v, _, _ := user32.NewProc("DefWindowProcW").Call(h, uintptr(msg), w, l)
	return v
}
func main() {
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
	hwnd, _, _ = createWindow.Call(0, uintptr(unsafe.Pointer(cls.Name)), up("Zombie Survival v0.2.1 — лаунчер кооператива"), 0x00CA0000, 100, 60, 880, 700, 0, 0, instance, 0)
	bodyFont, _, _ = gdi32.NewProc("CreateFontW").Call(integer(-17), 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	defer gdi32.NewProc("DeleteObject").Call(bodyFont)
	headerFont, _, _ = gdi32.NewProc("CreateFontW").Call(integer(-26), 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	defer gdi32.NewProc("DeleteObject").Call(headerFont)
	title := control("STATIC", "ZOMBIE SURVIVAL · CO-OP", 0, 24, 20, 810, 36, 0)
	sendMessage.Call(title, 0x30, headerFont, 1)
	label("До 10 игроков · общие зомби · прогресс и машины хранятся на сервере", 24, 61, 810)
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

	label("Папка классической GTA San Andreas", 24, 96, 700)
	gameField = field(s.Game, 24, 121, 650, false)
	button("Выбрать GTA", 688, 120, 145, 32, chooseID)
	button("Установить GTA из ZIP", 24, 165, 260, 38, zipID)
	button("Открыть установщик GTA", 296, 165, 270, 38, installerID)
	button("Проверить готовность", 578, 165, 255, 38, checkID)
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
	button("ИГРАТЬ — ПОДКЛЮЧИТЬСЯ К СЕРВЕРУ", 24, 430, 809, 46, playID)
	statusField = control("EDIT", "Начни с выбора своей GTA SA. Файлы игры не входят в комплект.", 0x00800844, 24, 493, 809, 75, 0)
	button("Сохранить комплект сервера…", 24, 590, 330, 36, serverID)
	button("Папка лаунчера", 366, 590, 220, 36, folderID)
	button("Как начать", 598, 590, 235, 36, helpID)
	user32.NewProc("ShowWindow").Call(hwnd, 1)
	user32.NewProc("UpdateWindow").Call(hwnd)
	var m message
	for {
		v, _, _ := user32.NewProc("GetMessageW").Call(uintptr(unsafe.Pointer(&m)), 0, 0, 0)
		if int32(v) <= 0 {
			break
		}
		user32.NewProc("TranslateMessage").Call(uintptr(unsafe.Pointer(&m)))
		user32.NewProc("DispatchMessageW").Call(uintptr(unsafe.Pointer(&m)))
	}
	cancel()
	tasks.Wait()
}
