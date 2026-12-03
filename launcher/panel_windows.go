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
var settingsHeading, graphicDescription, graphicsReportLabel, sceneField, saveWorldLabel, backupMeta, diagnosticPreview uintptr
var graphAdvanced []uintptr
var graphicsExpanded bool
var settingsChanged bool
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

const (
	graphicsPresetFirstID = 180
	graphicsAdvancedID    = 184
	backupVerifyID        = 185
	backupsComboID        = 186
	diagnosticPreviewID   = 187
)

var settingsCategories = [...]string{"Игра", "Графика", "Мой сервер", "Сохранения", "Файлы", "Диагностика"}
var settingsTitles = [...]string{"Игра и управление", "Графика и фон", "Мой сервер", "Миры и сохранения", "Файлы и обновления", "Диагностика"}

func hideConsole(c *exec.Cmd) { c.SysProcAttr = &syscall.SysProcAttr{HideWindow: true} }
func openPanel()              { openPanelTab(0) }
func openPanelTab(first int) {
	if panel != 0 {
		showSettingsPage(first)
		user32.NewProc("SetForegroundWindow").Call(panel)
		return
	}
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	panel, _, _ = createWindow.Call(0, up("ZSCoopLauncherWindow"), up("Настройки · Zombie Survival"), 0x00CA0000, integer(-2147483648), 0, uintptr(px(992)), uintptr(px(644)), hwnd, 0, instance, 0)
	if panel == 0 {
		errorBox(fmt.Errorf("Не удалось открыть настройки"))
		return
	}
	darkTitleBar(panel)
	settingsTabs = [6][]uintptr{}
	settingsChanged = false
	graphicsExpanded = false
	graphAdvanced = nil
	page := -1
	ctl := func(class, caption string, style uint32, x, y, w, h, id int) uintptr {
		if page >= 0 {
			x = 203 + x*87/100
			w = w * 87 / 100
			y -= 6
		}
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
	for i, name := range settingsCategories {
		btn(name, 22, 100+i*50, 158, tabFirstID+i)
	}
	brand := ctl("STATIC", "Настройки", 0, 23, 31, 158, 36, 0)
	sendMessage.Call(brand, 0x30, fontStatus, 1)
	settingsHeading = ctl("STATIC", "", 0, 220, 28, 738, 43, 0)
	sendMessage.Call(settingsHeading, 0x30, headerFont, 1)
	btn("Сохранить настройки", 220, 553, 227, applyID)
	settingsNotice = ctl("STATIC", "", 0, 468, 545, 367, 60, 0)
	settingsCancel = ctl("BUTTON", "Отменить", 0x10000, 843, 553, 113, 38, cancelPlayID)
	showControl(settingsCancel, false)
	page = 0
	gamePath := settings().Game
	if gamePath == "" {
		gamePath = "Папка GTA ещё не выбрана"
	}
	lab(gamePath, 20, 85, 824)
	btn("Выбрать GTA…", 20, 124, 245, chooseID)
	btn("Восстановить интерфейс", 278, 124, 260, clientID)
	lab("Клавиша планшета", 20, 192, 220)
	menuKeyField = combo(20, 220, 220, []string{"M", "J", "K"}, keyIndex(preferences.Keys.Menu, menuKeyChoices[:]))
	lab("Действие рядом", 278, 192, 220)
	interactKeyField = combo(278, 220, 220, []string{"Alt", "E", "U"}, keyIndex(preferences.Keys.Interact, interactKeyChoices[:]))
	lab("Современный HUD включается после установки клиентского модуля.", 20, 283, 830)
	btn("Включить ссылки приглашений", 20, 341, 320, registerInvitesID)
	btn("Установить свою GTA из ZIP…", 20, 394, 320, zipID)
	btn("Открыть свой установщик…", 350, 394, 320, installerID)
	page = 1
	graphics := preferences.Graphics.normalized()
	for i, label := range []string{"Лёгкий", "Средний", "Высокий", "Исходный"} {
		btn(label, 20+209*i, 85, 198, graphicsPresetFirstID+i)
	}
	graphicsField = combo(20, 110, 150, []string{"Лёгкий", "Средний", "Высокий", "Исходный"}, graphics.Preset)
	graphicDescription = ctl("STATIC", "", 0, 20, 140, 821, 48, 0)
	btn("Отдельные эффекты…", 20, 182, 241, graphicsAdvancedID)
	lab("Фон лаунчера", 280, 182, 240)
	selectedScene := 0
	for i, scene := range []string{"", "docks", "grove", "forest", "desert"} {
		if scene == preferences.LauncherScene {
			selectedScene = i
		}
	}
	sceneField = combo(490, 181, 353, []string{"По месту сохранения", "Доки", "Гроув", "Лесной лагерь", "Пустынная вышка"}, selectedScene)
	beforeAdvanced := len(settingsTabs[1])
	lab("Сила эффектов (0–100)", 20, 239, 250)
	effectsField = edit(strconv.Itoa(graphics.Effects), 20, 265, 192)
	lab("Яркость (90–115)", 286, 239, 240)
	brightnessField = edit(strconv.Itoa(graphics.Brightness), 286, 265, 192)
	stockMaterialsField = check("Материалы мира «Пустошь»", 20, 310, 418, !graphics.StockMaterials)
	for i, label := range []string{"Цветокоррекция", "Свечение", "Сглаживание", "Мягкие тени", "Дальние ориентиры", "Хвойные группы", "Небо и облака"} {
		graphicsOptions[i] = check(label, 20+(i%3)*280, 346+(i/3)*32, 270, graphics.Disabled&(1<<i) == 0)
	}
	graphAdvanced = append(graphAdvanced, settingsTabs[1][beforeAdvanced:]...)
	graphicsReportLabel = ctl("STATIC", "", 0, 20, 450, 822, 46, 0)
	modelLabel := "Вернуть исходные модели GTA"
	if preferences.ClassicModels {
		modelLabel = "Включить модели заражённых"
	}
	btn(modelLabel, 20, 496, 398, modelToggleID)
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
	saveWorldLabel = ctl("STATIC", "", 0, 20, 83, 825, 53, 0)
	lab("Резервная копия", 20, 150, 820)
	savesList = ctl("COMBOBOX", "", 0x00210003, 20, 176, 825, 178, backupsComboID)
	backupMeta = ctl("STATIC", "", 0, 20, 217, 823, 43, 0)
	btn("Создать копию", 20, 276, 245, backupID)
	btn("Экспортировать копию…", 280, 276, 270, exportSaveID)
	btn("Восстановить выбранную", 563, 276, 282, restoreSelectedID)
	btn("Импортировать копию…", 20, 331, 336, restoreID)
	btn("Проверить выбранную", 380, 331, 285, backupVerifyID)
	lab("Перед восстановлением текущий мир сохранится отдельной копией.", 20, 395, 825)
	page = 4
	lab("Лаунчер v"+launcherVersion+" · Клиент open.mp 0.3.7-R5", 20, 76, 820)
	lab("Папка своего мира", 20, 114, 820)
	serverField = edit(preferences.HostDir, 20, 141, 680)
	btn("Выбрать…", 714, 137, 131, hostBrowseID)
	lab("Папка загрузки компонентов", 20, 189, 820)
	cacheField = edit(cacheRoot(preferences, appDir), 20, 215, 680)
	btn("Выбрать…", 714, 211, 131, cacheBrowseID)
	lab("Папка для установки GTA из ZIP", 20, 263, 820)
	installField = edit(preferences.InstallDir, 20, 289, 680)
	btn("Выбрать…", 714, 285, 131, installBrowseID)
	lab("Лимит загрузки, МБ/с (0 — без лимита)", 20, 346, 365)
	speedField = edit(strconv.Itoa(preferences.LimitMiB), 390, 340, 70)
	useEmbeddedField = check("Использовать встроенный пакет мода", 495, 341, 350, preferences.UseEmbeddedMod)
	btn("Обновить мод", 20, 395, 213, updateID)
	btn("Проверить файлы", 248, 395, 225, checkID)
	btn("Обновить лаунчер", 495, 395, 205, updateProgramID)
	btn("Очистить кэш", 714, 395, 131, cleanID)
	btn("Экспортировать сервер…", 580, 438, 265, serverID)
	page = 5
	lab("Лаунчер v"+launcherVersion+" для Windows", 20, 90, 805)
	autoField = check("Проверять состояние сервера автоматически", 20, 130, 660, preferences.AutoStatus)
	btn("Показать отчёт", 20, 186, 330, diagnosticPreviewID)
	btn("Открыть журнал сервера", 367, 186, 270, journalHomeID)
	btn("Открыть папку лаунчера", 20, 240, 330, folderID)
	btn("Новости проекта", 367, 240, 270, newsID)
	diagnosticPreview = ctl("EDIT", "Отчёт содержит версии, состояние компонентов и коды операций.", 0x00A00844, 20, 308, 825, 136, 0)
	btn("Сохранить отчёт в ZIP…", 20, 465, 365, diagID)
	refreshHostLabel()
	showSettingsPage(first)
	settingsChanged = false
	user32.NewProc("ShowWindow").Call(panel, 1)
}

func selectedBackup() string {
	index, _, _ := sendMessage.Call(savesList, 0x147, 0, 0)
	if index >= uintptr(len(worldBackups)) {
		return ""
	}
	return worldBackups[index]
}

func refreshBackups() {
	if savesList == 0 {
		return
	}
	selected := selectedBackup()
	worldBackups, _ = filepath.Glob(filepath.Join(preferences.HostDir, "scriptfiles", "backups", "survival-*.sqlite"))
	sort.Sort(sort.Reverse(sort.StringSlice(worldBackups)))
	sendMessage.Call(savesList, 0x14B, 0, 0)
	index := 0
	for i, file := range worldBackups {
		label := filepath.Base(file)
		if info, err := os.Stat(file); err == nil {
			label = info.ModTime().Local().Format("02.01.2006 15:04:05")
		}
		if file == selected {
			index = i
		}
		sendMessage.Call(savesList, 0x143, 0, up(label))
	}
	if len(worldBackups) == 0 {
		sendMessage.Call(savesList, 0x143, 0, up("Резервных копий пока нет"))
	}
	sendMessage.Call(savesList, 0x14E, uintptr(index), 0)
	world := currentWorld
	if preferences.PlayMode == "friend" {
		ctx, cancel := context.WithTimeout(rootContext, 200*time.Millisecond)
		world = readHomeWorld(ctx, preferences.HostDir, preferences.Name)
		cancel()
	}
	title := world.location
	if title == "" {
		title = "Локальный мир"
	}
	if world.saved != "" {
		title += " · " + world.saved
	}
	setText.Call(saveWorldLabel, up(title))
	describeBackupSelection()
}

func describeBackupSelection() {
	sel := selectedBackup()
	if sel == "" {
		setText.Call(backupMeta, up("Создай первую копию перед сменой настроек мира."))
		return
	}
	info, err := os.Stat(sel)
	if err != nil {
		setText.Call(backupMeta, up("Файл копии отсутствует."))
		return
	}
	kind := "Резервная копия"
	if label, err := os.ReadFile(sel + ".source"); err == nil {
		switch string(label) {
		case "manual":
			kind = "Ручная копия"
		case "auto":
			kind = "Автоматическая копия"
		}
	}
	setText.Call(backupMeta, up(fmt.Sprintf("%s · %.1f МБ · SQLite", kind, float64(info.Size())/(1<<20))))
}

func showSettingsPage(page int) {
	settingsPage = page
	setText.Call(settingsHeading, up(settingsTitles[page]))
	for i, controls := range settingsTabs {
		for _, control := range controls {
			showControl(control, i == page)
		}
		tab, _, _ := user32.NewProc("GetDlgItem").Call(panel, uintptr(tabFirstID+i))
		user32.NewProc("InvalidateRect").Call(tab, 0, 1)
	}
	showControl(graphicsField, false)
	if page == 1 {
		for _, control := range graphAdvanced {
			showControl(control, graphicsExpanded)
		}
		reportY := 250
		if graphicsExpanded {
			reportY = 444
		}
		moveControl(graphicsReportLabel, 220, reportY, 714, 46)
		h, _, _ := user32.NewProc("GetDlgItem").Call(panel, modelToggleID)
		moveControl(h, 220, reportY+46, 346, 38)
		refreshGraphicsDescription()
	}
	if page == 3 {
		refreshBackups()
	}
}

func refreshGraphicsDescription() {
	selected, _, _ := sendMessage.Call(graphicsField, 0x147, 0, 0)
	descriptions := []string{"Упрощённые дальние модели и меньше атмосферных эффектов.", "Больше деталей районов, мягкий свет и погодные эффекты.", "Максимум деталей, плотнее атмосфера и больше источников света.", "Исходная графика GTA. Параметры применятся при следующем запуске."}
	if selected < uintptr(len(descriptions)) {
		setText.Call(graphicDescription, up(descriptions[selected]))
	}
	s := settings()
	if selected != uintptr(s.Graphics.normalized().Preset) {
		setText.Call(graphicsReportLabel, up("Новый профиль применится после сохранения и следующего запуска GTA."))
	} else {
		setText.Call(graphicsReportLabel, up(graphicsStatusLine(s)+" · Ctrl+F9 — замер, Ctrl+F10 — сравнение"))
	}
	for i := range descriptions {
		h, _, _ := user32.NewProc("GetDlgItem").Call(panel, uintptr(graphicsPresetFirstID+i))
		user32.NewProc("InvalidateRect").Call(h, 0, 1)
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
	if i, _, _ := sendMessage.Call(sceneField, 0x147, 0, 0); i < 5 {
		s.LauncherScene = []string{"", "docks", "grove", "forest", "desert"}[i]
	}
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
	settingsChanged = false
	repaintWorldScene()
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
	if id >= graphicsPresetFirstID && id < graphicsAdvancedID {
		sendMessage.Call(graphicsField, 0x14E, uintptr(id-graphicsPresetFirstID), 0)
		settingsChanged = true
		refreshGraphicsDescription()
		return true
	}
	switch id {
	case graphicsAdvancedID:
		graphicsExpanded = !graphicsExpanded
		showSettingsPage(1)
	case backupVerifyID:
		file := selectedBackup()
		if file != "" {
			startTask("Проверяем целостность копии…", func() (string, string, error) {
				ctx, cancel := context.WithTimeout(rootContext, 25*time.Second)
				defer cancel()
				return "Копия прошла проверку SQLite.", "", checkSave(ctx, file)
			})
		}
	case diagnosticPreviewID:
		s, base, source, running, code := settings(), appDir, updateSource, hostManager.Running(), lastCode
		startTask("Собираем отчёт…", func() (string, string, error) {
			data, err := buildDiagnostics(s, base, source, running, code)
			if err == nil {
				post(result{DiagnosticPreview: string(data)})
			}
			return "Отчёт готов к просмотру.", "", err
		})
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
