//go:build windows

package main

import (
	"context"
	"fmt"
	"os"
	"os/exec"
	"strconv"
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
	post(result{Stage: 1, Text: "1 из 3 · Готовлю игру. Нужные файлы скачаются автоматически…"})
	if e := download(ctx, clientURL, clientSHA, clientFile, func(m string) { post(result{Text: m}) }); e != nil {
		return e
	}
	if e := ensureHostPrerequisites(ctx, s); e != nil {
		return e
	}
	if e := ensureDirectX(ctx, s); e != nil {
		return e
	}
	if gameProcessRunning() {
		return fmt.Errorf("Закрой GTA перед установкой или восстановлением клиента, затем нажми «Играть»")
	}
	if e := ensureNativeClient(ctx, s, os.Getenv("LOCALAPPDATA"), cacheRoot(s, appDir), func(m string) { post(result{Text: m}) }); e != nil {
		return e
	}
	if e := installHotkeyClient(ctx, s.Game); e != nil {
		return e
	}
	if !s.ClassicModels {
		post(result{Text: "Устанавливаю модели заражённых. Исходные модели сохраняются…"})
		if e := updateSurvivalModels(ctx, s.Game, false); e != nil {
			return e
		}
	}
	stockMaterials := s.Graphics.StockMaterials || s.Graphics.Preset == 3
	if e := updateWorldMaterials(ctx, s.Game, stockMaterials); e != nil {
		recordDiagnostic("materials_" + diagnosticCode(e))
		post(result{Text: "Сохраняю текущие материалы GTA. " + e.Error()})
	} else if !stockMaterials {
		n, e := verifyWorldMaterials(s.Game)
		if e != nil || n == 0 {
			recordDiagnostic("materials_unverified")
			post(result{Text: "Проверка материалов не нашла готового комплекта в архиве выбранной GTA."})
		} else {
			post(result{Text: fmt.Sprintf("Материалы проверены в выбранной GTA: %d словарей текстур.", n)})
		}
	}

	if e := applyGraphicsAtmosphere(s.Game, s.Graphics); e != nil {
		post(result{Text: "Использую исходную цветокоррекцию. " + e.Error()})
	}
	if !s.ClassicModels {
		if e := verifySurvivalModels(s.Game); e != nil {
			return fmt.Errorf("Не удалось проверить модели заражённых в выбранной GTA: %w", e)
		}
		post(result{Text: "Модели заражённых проверены: 7 из 7 в архиве выбранной GTA."})
	}
	return nil
}
func quickHost() { playSelected(true) }
func playSelected(own bool) {
	if !ensureGameChosen(own) {
		return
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
				post(result{Stage: 2, Text: "2 из 3 · Запускаю твой мир и загружаю сохранение…"})
				if e := ensureVerifiedWorld(ctx, worldChecks{
					Running: hostManager.Running,
					Current: func() error { return currentHostConfig(s.HostDir, s.Port) },
					Stop:    hostManager.Stop,
					Prepare: func(ctx context.Context) error {
						if e := checkLocalPort(s.Port); e != nil {
							return e
						}
						if e := prepareHostUI(ctx, s); e != nil {
							return e
						}
						if _, e := localAccount(ctx, s.HostDir, s.Name, false); e != nil {
							return e
						}
						return grantLocalWorldEditor(ctx, s.HostDir, s.Name)
					},
					Start:    func(ctx context.Context) error { return hostManager.Start(ctx, s.HostDir) },
					Verify:   func(ctx context.Context) error { return verifyManagedEndpoint(ctx, s.HostDir, s.Port) },
					Progress: func(m string) { post(result{Text: m}) },
				}); e != nil {
					return e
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

				s.Host = "127.0.0.1"
				return nil
			},
			Connect: func(ctx context.Context) error {
				if !own {
					info, e := queryServer(ctx, s.Host, s.Port)
					if e != nil {
						return fmt.Errorf("Сервер друга не отвечает. Попроси хоста запустить мир: %w", e)
					}
					if !accepts037(info) {
						return fmt.Errorf("Сервер друга не подтверждает поддержку 0.3.7-R5. Хосту нужно обновить лаунчер и перезапустить мир")
					}
				} else if e := verifyManagedEndpoint(ctx, s.HostDir, s.Port); e != nil {
					return e
				}
				post(result{Text: "Сервер проверен: клиент 0.3.7-R5 поддерживается. Подключаю…"})
				post(result{Stage: 3, Text: "3 из 3 · Подключаю к миру. В игре нажми Ctrl+V и Enter для входа."})
				if e := writeHotkeyProfile(ctx, s.Game, s.Host, s.Port, s.Keys, s.Graphics); e != nil {
					return e
				}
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
				if e := resetGraphicsReport(s.Game); e != nil {
					recordDiagnostic("graphics_report_init_" + diagnosticCode(e))
				}
				cmd := exec.Command(clientFile, args...)
				cmd.Dir = s.Game
				return startDetached(cmd)
			},
		})
		return "Сервер проверен: поддержка 0.3.7-R5 подтверждена. Игра запускается. В окне входа нажми Ctrl+V и Enter — личный токен уже скопирован.", "", e
	})
}
