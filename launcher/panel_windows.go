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
var panelButtonsStart int
var preferences Settings
var hostManager HostController
var lastCode = "idle"

const (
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
	panel, _, _ = createWindow.Call(0, up("ZSCoopLauncherWindow"), up("Настройки, новости и сервер — v"+launcherVersion), 0x00CA0000, 120, 0, 900, 780, hwnd, 0, instance, 0)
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
	btn("Новости GitHub", 20, 233, 240, newsID)
	btn("Инструкция", 275, 233, 210, helpID)
	newsField = ctl("EDIT", "", 0x00A00844, 500, 233, 360, 44, 0)
	lab("Папка своего сервера — установка и запуск без Python", 280)
	serverField = edit(preferences.HostDir, 305, 700)
	btn("Выбрать…", 735, 305, 125, hostBrowseID)
	friendsField = ctl("BUTTON", "Друзья: LAN/VPN (порт из главного окна)", 0x10003, 20, 345, 600, 28, 0)
	if preferences.HostFriends {
		sendMessage.Call(friendsField, 0xF1, 1, 0)
	}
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
	credentialsField = ctl("EDIT", "", 0x00A00844, 20, 501, 840, 92, 0)
	hostStatusField = ctl("EDIT", "", 0x00800844, 20, 610, 840, 65, 0)
	refreshHostLabel()
	lab("Добавление игроков, сброс токена и восстановление — при остановленном сервере.", 694)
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
	clientFile = filepath.Join(cacheRoot(s, appDir), "openmp", "omp-launcher.exe")
	downloadLimit.Store(int64(n) << 20)
	return nil
}
func panelCommand(id int) bool {
	switch id {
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
				e = prepareHostUI(s)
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
