//go:build windows

package main

import (
	"fmt"
	"os/exec"
	"strconv"
)

func prepareHostUI(s Settings) error {
	if hostManager.Running() {
		return fmt.Errorf("Сначала останови сервер")
	}
	if e := ensureHostPrerequisites(s); e != nil {
		return e
	}
	port, e := strconv.Atoi(s.Port)
	if e != nil || port < 1 || port > 65535 {
		return fmt.Errorf("Порт: 1–65535")
	}
	return prepareNativeHost(rootContext, s.HostDir, serverArchive, cacheRoot(s, appDir), port, s.HostFriends, func(m string) { post(result{Text: m}) })
}
func showCredentials(root string, c LocalCredential) {
	password, e := hostPassword(root)
	if e != nil {
		return
	}
	post(result{Credentials: "Ник: " + c.Nickname + "\r\nЛичный токен (ввести в игре): " + c.Token + "\r\nПароль сервера (в лаунчере): " + password})
}
func quickHost() {
	if settings().Game == "" {
		command(chooseID)
		if settings().Game == "" {
			return
		}
	}
	s := settings()
	if e := validateGame(s.Game); e != nil {
		errorBox(e)
		return
	}
	if !accountNameRE.MatchString(s.Name) {
		errorBox(fmt.Errorf("Укажи ник: 3–24 латинских буквы, цифры или _"))
		return
	}
	persist()
	openPanel()
	hostOperation = true
	startTask("Подготавливаю свой сервер и игру…", func() (string, string, error) {
		if e := ensureClient(); e != nil {
			return "", "", e
		}
		if e := ready(s); e != nil {
			return "Выбери ту же GTA в открывшемся open.mp. Затем снова нажми «Свой сервер и играть».", "", startDetached(exec.Command(clientFile))
		}
		if !hostManager.Running() {
			if e := prepareHostUI(s); e != nil {
				return "", "", e
			}
		}
		c, e := localAccount(rootContext, s.HostDir, s.Name, false)
		if e != nil {
			return "", "", e
		}
		if !hostManager.Running() {
			if e = hostManager.Start(rootContext, s.HostDir); e != nil {
				return "", "", e
			}
		}
		showCredentials(s.HostDir, c)
		password, e := hostPassword(s.HostDir)
		if e != nil {
			return "", "", e
		}
		s.Host = "127.0.0.1"
		args, e := launchArgs(s, password)
		if e != nil {
			return "", "", e
		}
		cmd := exec.Command(clientFile, args...)
		cmd.Dir = s.Game
		return "Сервер запущен. Данные входа в панели: скопируй личный токен и введи его в игре.", "", startDetached(cmd)
	})
}
