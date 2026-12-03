//go:build windows

package main

import (
	"context"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"sort"
	"strconv"
	"strings"
	"syscall"
	"time"
)

var panel, installField, cacheField, speedField, serverField, autoField, newsField, hostStatusField uintptr
var accountField, friendsField, credentialsField uintptr
var toolField, portSettingsField, menuKeyField, interactKeyField uintptr
var settingsTabs [6][]uintptr
var settingsPage int
var keepRunningField, savesList, settingsNotice, useEmbeddedField, settingsCancel uintptr
var worldBackups []string
var graphicsField, effectsField, brightnessField, stockMaterialsField uintptr
var graphicsOptions [7]uintptr
var preferences Settings
var hostManager HostController
var lastCode = "idle"

const (
	modelToggleID     = 138
	quickHostID       = 122
	accountID         = 123
	resetTokenID      = 124
	prepareID         = 125
	panelID           = 110
	applyID           = 111
	cleanID           = 112
	diagID            = 113
	newsID            = 114
	startID           = 115
	stopID            = 116
	backupID          = 117
	restoreID         = 118
	installBrowseID   = 119
	cacheBrowseID     = 120
	hostBrowseID      = 121
	filesOpenID       = 143
	exportSaveID      = 144
	restoreSelectedID = 145
	registerInvitesID = 146
	tabFirstID        = 150
)

func hideConsole(c *exec.Cmd) { c.SysProcAttr = &syscall.SysProcAttr{HideWindow: true} }
func openPanel()              { openPanelTab(0) }
func openPanelTab(first int) {
	if panel != 0 {
		showSettingsPage(first)
		user32.NewProc("SetForegroundWindow").Call(panel)
		return
	}
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	panel, _, _ = createWindow.Call(0, up("ZSCoopLauncherWindow"), up("Настройки · Zombie Survival"), 0x00CA0000, 120, 50, uintptr(px(900)), uintptr(px(550)), hwnd, 0, instance, 0)
	if panel == 0 {
		errorBox(fmt.Errorf("Не удалось открыть настройки"))
		return
	}
	darkTitleBar(panel)
	settingsTabs = [6][]uintptr{}
	page := -1
	ctl := func(class, caption string, style uint32, x, y, w, h, id int) uintptr {
		control := controlAt(panel, class, caption, style, x, y, w, h, id)
		if page >= 0 {
			settingsTabs[page] = append(settingsTabs[page], control)
		}
		return control
	}
	lab := func(s string, x, y, w int) { ctl("STATIC", s, 0, x, y, w, 48, 0) }
	edit := func(s string, x, y, w int) uintptr { return ctl("EDIT", s, 0x00810080, x, y, w, 30, 0) }
	btn := func(s string, x, y, w, id int) { buttons = append(buttons, ctl("BUTTON", s, 0x10000, x, y, w, 38, id)) }
	check := func(s string, x, y, w int, checked bool) uintptr {
		h := ctl("BUTTON", s, 0x10003, x, y, w, 28, 0)
		if checked {
			sendMessage.Call(h, 0xF1, 1, 0)
		}
		return h
	}
	combo := func(x, y, w int, labels []string, selected int) uintptr {
		h := ctl("COMBOBOX", "", 0x00210003, x, y, w, 158, 0)
		for _, item := range labels {
			sendMessage.Call(h, 0x143, 0, up(item))
		}
		sendMessage.Call(h, 0x14E, uintptr(selected), 0)
		return h
	}
	keyIndex := func(value int, options []int) int {
		for i, option := range options {
			if value == option {
				return i
			}
		}
		return 0
	}
	for i, name := range []string{"Игра", "Графика", "Сервер", "Сохранения", "Файлы", "Диагностика"} {
		btn(name, 18+i*143, 18, 135, tabFirstID+i)
	}
	btn("Сохранить настройки", 20, 450, 245, applyID)
	settingsNotice = ctl("STATIC", "", 0, 282, 452, 417, 47, 0)
	settingsCancel = ctl("BUTTON", "Отменить", 0x10000, 714, 450, 131, 38, cancelPlayID)
	showControl(settingsCancel, false)
	page = 0
	lab("Классическая GTA San Andreas", 20, 85, 350)
	btn("Выбрать GTA…", 20, 124, 245, chooseID)
	btn("Восстановить интерфейс", 278, 124, 260, clientID)
	lab("Клавиша планшета", 20, 192, 220)
	menuKeyField = combo(20, 220, 220, []string{"M", "J", "K"}, keyIndex(preferences.Keys.Menu, menuKeyChoices[:]))
	lab("Действие рядом", 278, 192, 220)
	interactKeyField = combo(278, 220, 220, []string{"Alt", "E", "U"}, keyIndex(preferences.Keys.Interact, interactKeyChoices[:]))
	lab("Современный HUD включается после установки клиентского модуля.", 20, 283, 830)
	btn("Включить ссылки приглашений", 20, 341, 300, registerInvitesID)
	page = 1
	graphics := preferences.Graphics.normalized()
	lab("Профиль графики", 20, 85, 230)
	graphicsField = combo(20, 113, 230, []string{"Лёгкий", "Средний", "Высокий", "Исходная графика GTA"}, graphics.Preset)
	lab("Сила эффектов (0–100)", 279, 85, 250)
	effectsField = edit(strconv.Itoa(graphics.Effects), 279, 113, 195)
	lab("Яркость (90–115)", 540, 85, 230)
	brightnessField = edit(strconv.Itoa(graphics.Brightness), 540, 113, 195)
	lab("На лёгком профиле проще дальние модели. На среднем и высоком больше деталей и эффектов.", 20, 157, 835)
	stockMaterialsField = check("Материалы мира «Пустошь»", 20, 200, 420, !graphics.StockMaterials)
	for i, label := range []string{"Цветокоррекция", "Свечение", "Сглаживание", "Мягкие тени", "Дальние ориентиры", "Хвойные группы", "Небо и облака"} {
		graphicsOptions[i] = check(label, 20+(i%3)*280, 234+(i/3)*33, 270, graphics.Disabled&(1<<i) == 0)
	}
	lab(graphicsStatusLine(settings())+"  ·  Ctrl+F9 — замер, Ctrl+F10 — сравнение", 20, 340, 845)
	modelLabel := "Вернуть исходные модели GTA"
	if preferences.ClassicModels {
		modelLabel = "Включить модели заражённых"
	}
	btn(modelLabel, 20, 376, 335, modelToggleID)
	page = 2
	lab("Сервер Zombie Survival · до 10 игроков", 20, 85, 700)
	friendsField = check("Разрешить подключения друзей из LAN / VPN", 20, 114, 630, preferences.HostFriends)
	keepRunningField = check("Останавливать пустой мир после выхода из GTA", 20, 150, 650, !preferences.KeepWorldOpen)
	lab("Порт UDP", 714, 85, 130)
	portSettingsField = edit(settings().Port, 714, 117, 131)
	hostStatusField = ctl("EDIT", "", 0x00800844, 20, 190, 825, 57, 0)
	lab("Ник игрока", 20, 260, 240)
	accountField = edit(settings().Name, 20, 286, 230)
	btn("Показать данные игрока", 266, 281, 276, accountID)
	btn("Сбросить токен", 554, 281, 250, resetTokenID)
	credentialsField = ctl("EDIT", "", 0x00A00844, 20, 335, 825, 72, 0)
	page = 3
	lab("Резервные копии текущего мира", 20, 85, 825)
	savesList = combo(20, 115, 825, nil, 0)
	btn("Создать копию", 20, 167, 245, backupID)
	btn("Экспортировать копию…", 280, 167, 270, exportSaveID)
	btn("Восстановить выбранную", 563, 167, 282, restoreSelectedID)
	btn("Импортировать сохранение…", 20, 220, 365, restoreID)
	lab("Перед восстановлением лаунчер остановит мир, а прежнюю базу оставит в резервной копии.", 20, 291, 825)
	page = 4
	lab("Папка своего мира", 20, 81, 820)
	serverField = edit(preferences.HostDir, 20, 107, 680)
	btn("Выбрать…", 714, 103, 131, hostBrowseID)
	lab("Папка загрузки компонентов", 20, 155, 820)
	cacheField = edit(cacheRoot(preferences, appDir), 20, 181, 680)
	btn("Выбрать…", 714, 177, 131, cacheBrowseID)
	lab("Папка для установки GTA из ZIP", 20, 229, 820)
	installField = edit(preferences.InstallDir, 20, 255, 680)
	btn("Выбрать…", 714, 251, 131, installBrowseID)
	lab("Лимит загрузки, МБ/с (0 — без лимита)", 20, 312, 365)
	speedField = edit(strconv.Itoa(preferences.LimitMiB), 390, 306, 70)
	useEmbeddedField = check("Использовать встроенный пакет мода", 495, 307, 350, preferences.UseEmbeddedMod)
	btn("Обновить мод", 20, 361, 213, updateID)
	btn("Проверить файлы", 248, 361, 225, checkID)
	btn("Обновить лаунчер", 495, 361, 205, updateProgramID)
	btn("Очистить кэш", 714, 361, 131, cleanID)
	btn("Экспортировать сервер…", 580, 404, 265, serverID)
	page = 5
	lab("Лаунчер v"+launcherVersion+" для Windows", 20, 90, 805)
	autoField = check("Проверять состояние сервера автоматически", 20, 130, 660, preferences.AutoStatus)
	btn("Экспортировать диагностику…", 20, 186, 330, diagID)
	btn("Открыть журнал сервера", 367, 186, 270, journalHomeID)
	btn("Открыть папку лаунчера", 20, 240, 330, folderID)
	btn("Новости проекта", 367, 240, 270, newsID)
	lab("Диагностика содержит версии, проверки файлов и коды операций. Пароли и личные токены исключены.", 20, 308, 820)
	refreshHostLabel()
	showSettingsPage(first)
	user32.NewProc("ShowWindow").Call(panel, 1)
}

func refreshBackups() {
	if savesList == 0 {
		return
	}
	worldBackups, _ = filepath.Glob(filepath.Join(preferences.HostDir, "scriptfiles", "backups", "survival-*.sqlite"))
	sort.Sort(sort.Reverse(sort.StringSlice(worldBackups)))
	sendMessage.Call(savesList, 0x14B, 0, 0)
	for _, file := range worldBackups {
		label := filepath.Base(file)
		if info, err := os.Stat(file); err == nil {
			label = info.ModTime().Local().Format("02.01.2006  15:04:05") + " · " + label
		}
		sendMessage.Call(savesList, 0x143, 0, up(label))
	}
	sendMessage.Call(savesList, 0x14E, 0, 0)
	if len(worldBackups) == 0 {
		sendMessage.Call(savesList, 0x143, 0, up("Копий пока нет"))
		sendMessage.Call(savesList, 0x14E, 0, 0)
	}
}
func showSettingsPage(page int) {
	settingsPage = page
	for i, controls := range settingsTabs {
		for _, control := range controls {
			showControl(control, i == page)
		}
		tab, _, _ := user32.NewProc("GetDlgItem").Call(panel, uintptr(tabFirstID+i))
		user32.NewProc("InvalidateRect").Call(tab, 0, 1)
	}
	if page == 3 {
		refreshBackups()
	}
}
func refreshHostLabel() {
	s := "Сервер лаунчера остановлен. Копии сохраняются в scriptfiles/backups."
	hostManager.mu.Lock()
	last := hostManager.last
	hostManager.mu.Unlock()
	if last != nil {
		s = "Сервер завершился с ошибкой. Проверь log.txt в выбранной папке сервера."
	}
	if hostManager.Running() {
		s = "Сервер запущен через лаунчер. Перед выходом останови его здесь."
	}
	if hostStatusField != 0 {
		setText.Call(hostStatusField, up(s))
	}
}
func panelSettings() error {
	s := settings()
	s.Port = strings.TrimSpace(text(portSettingsField))
	if e := validateEndpoint(Settings{Host: "127.0.0.1", Port: s.Port, Name: s.Name}, ""); e != nil {
		return e
	}
	setText.Call(portField, up(s.Port))
	s.InstallDir = strings.TrimSpace(text(installField))
	s.CacheDir = strings.TrimSpace(text(cacheField))
	s.HostDir = strings.TrimSpace(text(serverField))
	if s.HostDir == "" {
		s.HostDir = filepath.Join(appDir, "Host")
	}
	if hostManager.Running() && s.HostDir != preferences.HostDir {
		return fmt.Errorf("Сначала останови текущий сервер")
	}
	checkedFriends, _, _ := sendMessage.Call(friendsField, 0xF0, 0, 0)
	s.HostFriends = checkedFriends == 1
	keep, _, _ := sendMessage.Call(keepRunningField, 0xF0, 0, 0)
	s.KeepWorldOpen = keep != 1
	embedded, _, _ := sendMessage.Call(useEmbeddedField, 0xF0, 0, 0)
	s.UseEmbeddedMod = embedded == 1
	n, e := strconv.Atoi(strings.TrimSpace(text(speedField)))
	if e != nil || n < 0 || n > 128 {
		return fmt.Errorf("Лимит загрузки: целое число от 0 до 128 МБ/с")
	}
	s.LimitMiB = n
	menu, _, _ := sendMessage.Call(menuKeyField, 0x147, 0, 0)
	use, _, _ := sendMessage.Call(interactKeyField, 0x147, 0, 0)
	if menu < uintptr(len(menuKeyChoices)) && use < uintptr(len(interactKeyChoices)) {
		s.Keys = KeyBindings{Menu: menuKeyChoices[menu], Interact: interactKeyChoices[use]}
	}
	preset, _, _ := sendMessage.Call(graphicsField, 0x147, 0, 0)
	if preset > 3 {
		return fmt.Errorf("Выбери графический пресет")
	}
	effects, effectsErr := strconv.Atoi(strings.TrimSpace(text(effectsField)))
	brightness, brightnessErr := strconv.Atoi(strings.TrimSpace(text(brightnessField)))
	if effectsErr != nil || effects < 0 || effects > 100 || brightnessErr != nil || brightness < 90 || brightness > 115 {
		return fmt.Errorf("Сила эффектов должна быть от 0 до 100, яркость от 90 до 115")
	}
	checkedWorld, _, _ := sendMessage.Call(stockMaterialsField, 0xF0, 0, 0)
	disabled := 0
	for i, control := range graphicsOptions {
		enabled, _, _ := sendMessage.Call(control, 0xF0, 0, 0)
		if enabled != 1 {
			disabled |= 1 << i
		}
	}
	s.Graphics = GraphicsSettings{Preset: int(preset), Effects: effects, Brightness: brightness, StockMaterials: checkedWorld != 1, Disabled: disabled}
	checked, _, _ := sendMessage.Call(autoField, 0xF0, 0, 0)
	s.AutoStatus = checked == 1
	if e = prepareCache(cacheRoot(s, appDir), appDir); e != nil {
		return e
	}
	if e = saveSettings(stateFile, s); e != nil {
		return e
	}
	preferences = s
	hostManager.SetRoot(s.HostDir)
	worldProbeSerial++
	worldProbeBusy = false
	currentWorld = homeWorld{}
	probeStatus()
	clientFile = filepath.Join(cacheRoot(s, appDir), "openmp", "omp-launcher.exe")
	downloadLimit.Store(int64(n) << 20)
	return nil
}
func panelCommand(id int) bool {
	if id >= tabFirstID && id < tabFirstID+len(settingsTabs) {
		showSettingsPage(id - tabFirstID)
		return true
	}
	switch id {
	case updateProgramID:
		checkLauncherUpdate()
	case registerInvitesID:
		if err := registerInviteLinks(); err != nil {
			errorBox(err)
		} else {
			setText.Call(settingsNotice, up("Ссылки приглашений открываются в этом EXE."))
		}
	case exportSaveID, restoreSelectedID:
		index, _, _ := sendMessage.Call(savesList, 0x147, 0, 0)
		if index >= uintptr(len(worldBackups)) {
			errorBox(fmt.Errorf("Выбери резервную копию мира"))
			return true
		}
		source := worldBackups[index]
		if id == restoreSelectedID {
			restoreWorldUI(source)
			return true
		}
		destination := pickExt("Экспорт резервной копии", "SQLite\x00*.sqlite\x00", true, "sqlite")
		if destination == "" {
			return true
		}
		if strings.EqualFold(filepath.Clean(destination), filepath.Clean(savePath(preferences.HostDir))) {
			errorBox(fmt.Errorf("Выбери путь вне базы текущего мира"))
			return true
		}
		startTask("Проверяем и экспортируем копию…", func() (string, string, error) {
			ctx, cancel := context.WithTimeout(rootContext, 25*time.Second)
			defer cancel()
			return "Резервная копия экспортирована.", "", exportSaveCopy(ctx, source, destination)
		})
	case modelToggleID:
		if gameProcessRunning() {
			errorBox(fmt.Errorf("Закрой GTA перед заменой моделей"))
			return true
		}
		s := settings()
		restore := !s.ClassicModels
		startTask("Меняю модели…", func() (string, string, error) {
			if e := updateSurvivalModels(rootContext, s.Game, restore); e != nil {
				return "", "", e
			}
			s.ClassicModels = restore
			s.ModelChoiceVersion = 1
			if e := saveSettings(stateFile, s); e != nil {
				return "", "", e
			}
			preferences = s
			return "Модели изменены. Переоткрой настройки для обратного переключения.", "", nil
		})
	case panelID:
		openPanel()
	case quickHostID:
		quickHost()
	case accountID, resetTokenID:
		if e := panelSettings(); e != nil {
			errorBox(e)
			return true
		}
		root, name := preferences.HostDir, strings.TrimSpace(text(accountField))
		startTask("Готовлю данные игрока…", func() (string, string, error) {
			c, e := localAccount(rootContext, root, name, id == resetTokenID)
			if e == nil {
				showCredentials(root, c)
			}
			return "Данные входа показаны в панели.", "", e
		})
	case installBrowseID, cacheBrowseID, hostBrowseID:
		p := pickFolder()
		if p != "" {
			h := installField
			if id == cacheBrowseID {
				h = cacheField
			}
			if id == hostBrowseID {
				h = serverField
			}
			setText.Call(h, up(p))
		}
	case applyID:
		if e := panelSettings(); e != nil {
			errorBox(e)
		} else {
			setText.Call(settingsNotice, up("Настройки сохранены."))
		}
	case cleanID:
		if e := clearCache(cacheRoot(preferences, appDir)); e != nil {
			errorBox(e)
		} else {
			status("Кэш очищен. GTA, сервер и сохранения сохранены.")
		}
	case diagID:
		file := pick("Экспорт диагностики без паролей и токенов", "ZIP\x00*.zip\x00", true)
		if file != "" {
			if filepath.Ext(file) == "" {
				file += ".zip"
			}
			if e := exportDiagnostics(file, settings(), appDir, updateSource, hostManager.Running(), lastCode); e != nil {
				errorBox(e)
			} else {
				status("Отчёт сохранён: версии, результаты проверок и код операции.")
			}
		}
	case newsID:
		startTask("Загружаю новости…", func() (string, string, error) {
			s, e := latestNews(rootContext, false)
			if e == nil {
				post(result{News: s})
			}
			return "Новости обновлены.", "", e
		})
	case prepareID, startID, stopID, backupID, restoreID:
		if e := panelSettings(); e != nil {
			errorBox(e)
			return true
		}
		root := preferences.HostDir
		s := settings()
		if id == restoreID {
			file := pick("Выбери резервную копию SQLite", "SQLite\x00*.sqlite;*.db\x00Все файлы\x00*.*\x00", false)
			if file != "" {
				restoreWorldUI(file)
			}
			return true
		}
		hostOperation = true
		startTask("Выполняю операцию сервера…", func() (string, string, error) {
			var e error
			message := ""
			switch id {
			case prepareID, startID:
				e = prepareHostUI(rootContext, s)
				if e == nil && id == startID {
					e = hostManager.Start(rootContext, root)
				}
				message = "Сервер подготовлен. Добавь игроков и нажми «Запустить»."
				if id == startID {
					message = "Сервер запущен. Доступность проверяется отдельно по UDP."
				}
			case stopID:
				e = hostManager.Stop(rootContext)
				message = "Сервер остановлен, сохранения и резервная копия записаны."
			case backupID:
				e = hostManager.Manage(rootContext, root, "backup", "")
				message = "Создана резервная копия в scriptfiles/backups."
			}
			return message, "", e
		})
	default:
		return false
	}
	return true
}

func toolCommand() {
	n, _, _ := sendMessage.Call(toolField, 0x147, 0, 0)
	ids := []int{chooseID, zipID, installerID, checkID, clientID, updateID, serverID, folderID, newsID}
	if int(n) >= 0 && int(n) < len(ids) {
		command(ids[n])
	}
}

func restoreWorldUI(file string) {
	info, err := os.Stat(file)
	if err != nil {
		errorBox(err)
		return
	}
	reply, _, _ := user32.NewProc("MessageBoxW").Call(panel, up("Восстановить копию от "+info.ModTime().Local().Format("02.01.2006 в 15:04")+"?\r\nМир будет остановлен. Текущее сохранение останется в резервной копии."), up("Миры и сохранения"), 0x24)
	if reply != 6 {
		return
	}
	root := preferences.HostDir
	startTask("Останавливаем мир и проверяем копию…", func() (string, string, error) {
		if hostManager.Running() {
			if err := hostManager.Stop(rootContext); err != nil {
				return "", "", err
			}
		}
		return "Мир восстановлен. Прежняя база сохранена отдельно.", "", hostManager.Manage(rootContext, root, "restore", file)
	})
}
