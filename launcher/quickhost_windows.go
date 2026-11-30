//go:build windows

package main

import (
	"context"
	"fmt"
	"os/exec"
	"strconv"
	"time"
)

func prepareHostUI(ctx context.Context, s Settings) error {
	if hostManager.Running() {
		return fmt.Errorf("Сначала останови сервер")
	}
	if e := ensureHostPrerequisites(ctx, s); e != nil {
		return e
	}
	port, e := strconv.Atoi(s.Port)
	if e != nil || port < 1 || port > 65535 {
		return fmt.Errorf("Порт: 1–65535")
	}
	return prepareNativeHost(ctx, s.HostDir, serverArchive, cacheRoot(s, appDir), port, s.HostFriends, func(m string) { post(result{Text: m}) })
}
func showCredentials(root string, c LocalCredential) {
	password, e := hostPassword(root)
	if e != nil {
		return
	}
	post(result{Credentials: "Ник: " + c.Nickname + "\r\nЛичный токен (ввести в игре): " + c.Token + "\r\nПароль сервера (в лаунчере): " + password})
}
func preparePlayClient(ctx context.Context, s Settings) error {
	post(result{Text: "1 из 3 · Готовлю игру. Нужные файлы скачаются автоматически…"})
	if e := download(ctx, clientURL, clientSHA, clientFile, func(m string) { post(result{Text: m}) }); e != nil {
		return e
	}
	if ready(s) == nil {
		return nil
	}
	if e := startDetached(exec.Command(clientFile)); e != nil {
		return e
	}
	post(result{Text: "Первый запуск: в открывшемся open.mp выбери свою GTA и дождись установки. Я продолжу автоматически.\r\nПапка игры: " + s.Game})
	timeout, cancel := context.WithTimeout(ctx, 15*time.Minute)
	defer cancel()
	if e := waitPrepared(timeout, time.Second, func() bool { return ready(s) == nil }); e != nil {
		return fmt.Errorf("Настройка игры не завершена: %w. Нажми «Играть», чтобы продолжить", e)
	}
	// Require several consecutive checks after setup, so partially written PE files
	// do not immediately trigger a launch.
	stable := 0
	return waitPrepared(timeout, time.Second, func() bool {
		if ready(s) != nil {
			stable = 0
			return false
		}
		stable++
		return stable >= 3
	})
}
func quickHost() { playSelected(true) }
func playSelected(own bool) {
	if validateGame(settings().Game) != nil {
		command(chooseID)
		if validateGame(settings().Game) != nil {
			return
		}
	}
	s := settings()
	var invitation Invitation
	if own {
		if !accountNameRE.MatchString(s.Name) {
			errorBox(fmt.Errorf("Ник: 3–24 латинских буквы, цифры или _. Например Survivor"))
			return
		}
	} else {
		var e error
		invitation, e = parseInvitation(text(invitationField))
		if e != nil {
			errorBox(e)
			return
		}
		if e = saveInvitation(appDir, invitation); e != nil {
			errorBox(fmt.Errorf("Не удалось запомнить приглашение: %w", e))
			return
		}
		s.Host, s.Port, s.Name = invitation.Host, invitation.Port, invitation.Name
	}
	persist()
	hostOperation = own
	startCancelableTask("Готовлю игру…", func(ctx context.Context) (string, string, error) {
		token, password := invitation.Token, invitation.Password
		e := runPlayFlow(ctx, own, playSteps{
			Client: func(ctx context.Context) error { return preparePlayClient(ctx, s) },
			Host: func(ctx context.Context) error {
				post(result{Text: "2 из 3 · Запускаю твой мир и загружаю сохранение…"})
				if !hostManager.Running() {
					if e := prepareHostUI(ctx, s); e != nil {
						return e
					}
				}
				c, e := localAccount(ctx, s.HostDir, s.Name, false)
				if e != nil {
					return e
				}
				token = c.Token
				password, e = hostPassword(s.HostDir)
				if e != nil {
					return e
				}
				if !hostManager.Running() {
					if e = hostManager.Start(ctx, s.HostDir); e != nil {
						return e
					}
				}
				state, e := readWorker(s.HostDir)
				if e != nil || !state.Ready {
					return fmt.Errorf("Мир ещё не готов. Подожди и нажми «Играть»")
				}
				s.Host = "127.0.0.1"
				return nil
			},
			Connect: func(ctx context.Context) error {
				post(result{Text: "3 из 3 · Подключаю к миру. В игре нажми Ctrl+V и Enter для входа."})
				args, e := launchArgs(s, password)
				if e != nil {
					return e
				}
				if e = copyForPlay(ctx, token); e != nil {
					return e
				}
				if e = ctx.Err(); e != nil {
					return e
				}
				cmd := exec.Command(clientFile, args...)
				cmd.Dir = s.Game
				return startDetached(cmd)
			},
		})
		return "Игра запускается. В окне входа нажми Ctrl+V и Enter — личный токен уже скопирован.", "", e
	})
}
