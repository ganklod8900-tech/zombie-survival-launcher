//go:build windows

package main

import (
	"fmt"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
)

var panel, installField, cacheField, speedField, serverField, autoField, newsField, hostStatusField uintptr
var accountField, friendsField, credentialsField uintptr
var toolField, portSettingsField, menuKeyField, interactKeyField uintptr
var panelButtonsStart int
var graphicsField, effectsField, brightnessField, stockMaterialsField uintptr
var graphicsOptions [7]uintptr
var preferences Settings
var hostManager HostController
var lastCode = "idle"

const (
	modelToggleID   = 138
	quickHostID     = 122
	accountID       = 123
	resetTokenID    = 124
	prepareID       = 125
	panelID         = 110
	applyID         = 111
	cleanID         = 112
	diagID          = 113
	newsID          = 114
	startID         = 115
	stopID          = 116
	backupID        = 117
	restoreID       = 118
	installBrowseID = 119
	cacheBrowseID   = 120
	hostBrowseID    = 121
)

func hideConsole(c *exec.Cmd) { c.SysProcAttr = &syscall.SysProcAttr{HideWindow: true} }
func openPanel() {
	if panel != 0 {
		user32.NewProc("SetForegroundWindow").Call(panel)
		return
	}
	panelButtonsStart = len(buttons)
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	panel, _, _ = createWindow.Call(0, up("ZSCoopLauncherWindow"), up("Настройки, новости и сервер — v"+launcherVersion), 0x00CA0000, 120, 0, uintptr(px(900)), uintptr(px(850)), hwnd, 0, instance, 0)
	if panel == 0 {
		errorBox(fmt.Errorf("Не удалось открыть панель"))
		return
	}
	ctl := func(class, label string, style uint32, x, y, w, h, id int) uintptr {
		return controlAt(panel, class, label, style, x, y, w, h, id)
	}
	lab := func(s string, y int) { ctl("STATIC", s, 0, 20, y, 840, 24, 0) }
	edit := func(s string, y, w int) uintptr { return ctl("EDIT", s, 0x00810080, 20, y, w, 30, 0) }
	btn := func(s string, x, y, w, id int) { buttons = append(buttons, ctl("BUTTON", s, 0x10000, x, y, w, 32, id)) }
	lab("Установка GTA из ZIP: папка назначения", 16)
	installField = edit(preferences.InstallDir, 40, 700)
	btn("Выбрать…", 735, 40, 125, installBrowseID)
	lab("Кэш загрузок (очистка удаляет только openmp и releases)", 80)
	cacheField = edit(cacheRoot(preferences, appDir), 104, 700)
	btn("Выбрать…", 735, 104, 125, cacheBrowseID)
	ctl("STATIC", "Лимит МБ/с, 0 = без лимита:", 0, 20, 151, 310, 25, 0)
	speedField = ctl("EDIT", strconv.Itoa(preferences.LimitMiB), 0x00810080, 335, 147, 75, 30, 0)
	autoField = ctl("BUTTON", "Статус сервера каждые 10 секунд", 0x10003, 440, 147, 420, 30, 0)
	if preferences.AutoStatus {
		sendMessage.Call(autoField, 0xF1, 1, 0)
	}
	btn("Сохранить настройки", 20, 191, 240, applyID)
	btn("Очистить кэш", 275, 191, 210, cleanID)
	btn("Отчёт диагностики…", 500, 191, 230, diagID)
	toolField = ctl("COMBOBOX", "", 0x00210003, 20, 233, 645, 250, 0)
	for _, item := range []string{"Выбрать GTA", "Установить свою GTA из ZIP", "Открыть свой установщик GTA", "Проверить файлы", "Установить / восстановить клиент", "Скачать пакет мода", "Экспортировать пакет сервера", "Открыть папку лаунчера", "Новости GitHub"} {
		sendMessage.Call(toolField, 0x143, 0, up(item))
	}
	sendMessage.Call(toolField, 0x14E, 0, 0)
	btn("Выполнить", 680, 233, 180, toolRunID)
	lab("Папка своего сервера — установка и запуск без Python", 280)
	serverField = edit(preferences.HostDir, 305, 700)
	btn("Выбрать…", 735, 305, 125, hostBrowseID)
	friendsField = ctl("BUTTON", "Разрешить подключение друзей через LAN/VPN", 0x10003, 20, 345, 590, 28, 0)
	if preferences.HostFriends {
		sendMessage.Call(friendsField, 0xF1, 1, 0)
	}
	ctl("STATIC", "Порт:", 0, 640, 347, 65, 25, 0)
	portSettingsField = ctl("EDIT", settings().Port, 0x00810080, 710, 343, 150, 30, 0)
	btn("Подготовить", 20, 380, 155, prepareID)
	btn("Запустить", 185, 380, 135, startID)
	btn("Остановить", 330, 380, 155, stopID)
	btn("Копия", 495, 380, 135, backupID)
	btn("Восстановить…", 640, 380, 220, restoreID)
	ctl("STATIC", "Ник игрока:", 0, 20, 431, 125, 30, 0)
	accountField = ctl("EDIT", settings().Name, 0x00810080, 145, 427, 235, 30, 0)
	btn("Добавить / показать", 395, 427, 225, accountID)
	btn("Сбросить токен", 635, 427, 225, resetTokenID)
	lab("Данные входа: выдели и скопируй. Передавай другу только его токен.", 474)
	credentialsField = ctl("EDIT", "", 0x00A00844, 20, 501, 840, 64, 0)
	keyCombo := func(x int, labels []string, values []int, value int) uintptr {
		handle := ctl("COMBOBOX", "", 0x00210003, x, 573, 115, 130, 0)
		selected := 0
		for i, label := range labels {
			sendMessage.Call(handle, 0x143, 0, up(label))
			if values[i] == value {
				selected = i
			}
		}
		sendMessage.Call(handle, 0x14E, uintptr(selected), 0)
		return handle
	}
	ctl("STATIC", "Планшет", 0, 20, 575, 100, 26, 0)
	menuKeyField = keyCombo(124, []string{"M", "J", "K"}, menuKeyChoices[:], preferences.Keys.Menu)
	ctl("STATIC", "Действие рядом", 0, 267, 575, 165, 26, 0)
	interactKeyField = keyCombo(447, []string{"Alt", "E", "U"}, interactKeyChoices[:], preferences.Keys.Interact)
	ctl("STATIC", "При следующем запуске", 0, 578, 575, 282, 26, 0)
	hostStatusField = ctl("EDIT", "", 0x00800844, 20, 610, 840, 65, 0)
	refreshHostLabel()
	graphics := preferences.Graphics.normalized()
	ctl("STATIC", "Графика", 0, 20, 684, 83, 22, 0)
	graphicsField = ctl("COMBOBOX", "", 0x00210003, 103, 682, 155, 135, 0)
	for _, label := range []string{"Лёгкая", "Средняя", "Высокая", "Исходная"} {
		sendMessage.Call(graphicsField, 0x143, 0, up(label))
	}
	sendMessage.Call(graphicsField, 0x14E, uintptr(graphics.Preset), 0)
	ctl("STATIC", "Сила эффектов", 0, 273, 684, 120, 24, 0)
	effectsField = ctl("EDIT", strconv.Itoa(graphics.Effects), 0x00812080, 398, 681, 45, 28, 0)
	ctl("STATIC", "Яркость", 0, 458, 684, 73, 24, 0)
	brightnessField = ctl("EDIT", strconv.Itoa(graphics.Brightness), 0x00812080, 533, 681, 45, 28, 0)
	stockMaterialsField = ctl("BUTTON", "Материалы и эффекты мира «Пустошь»", 0x10003, 20, 716, 530, 23, 0)
	if !graphics.StockMaterials {
		sendMessage.Call(stockMaterialsField, 0xF1, 1, 0)
	}
	ctl("STATIC", graphicsStatusLine(settings()), 0, 482, 718, 378, 24, 0)
	for i, label := range []string{"Цветокоррекция", "Свечение", "Сглаживание", "Мягкие тени", "Дальние ориентиры", "Хвойные группы", "Небо и облака"} {
		graphicsOptions[i] = ctl("BUTTON", label, 0x10003, 20+(i%4)*207, 747+(i/4)*28, 204, 25, 0)
		if graphics.Disabled&(1<<i) == 0 {
			sendMessage.Call(graphicsOptions[i], 0xF1, 1, 0)
		}
	}
	modelLabel := "Вернуть вид GTA"
	if preferences.ClassicModels {
		modelLabel = "Включить вид зомби"
	}
	btn(modelLabel, 600, 689, 260, modelToggleID)
	user32.NewProc("ShowWindow").Call(panel, 1)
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
	switch id {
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
			status("Настройки сохранены. Лимит действует на загрузки этого лаунчера.")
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
		file := ""
		if id == restoreID {
			file = pick("Выбери резервную копию SQLite", "SQLite\x00*.sqlite;*.db\x00Все файлы\x00*.*\x00", false)
			if file == "" {
				return true
			}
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
			case restoreID:
				e = hostManager.Manage(rootContext, root, "restore", file)
				message = "Сохранение восстановлено. Предыдущая база оставлена в резервной копии."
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
