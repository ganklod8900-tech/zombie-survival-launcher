//go:build windows

package main

import (
	"context"
	"fmt"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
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
	bundle := serverArchive
	if !s.UseEmbeddedMod {
		release, cached, err := cachedServerRelease(filepath.Join(cacheRoot(s, appDir), "releases"), updateSource)
		if err == nil && !versionGreater(release.Version, launcherVersion) && !versionGreater(launcherVersion, release.Version) {
			bundle = cached
		}
	}
	return prepareNativeHost(ctx, s.HostDir, bundle, cacheRoot(s, appDir), port, s.HostFriends, func(m string) { post(result{Text: m}) })
}
func showCredentials(root string, c LocalCredential) {
	password, e := hostPassword(root)
	if e != nil {
		return
	}
	post(result{Credentials: "Ник: " + c.Nickname + "\r\nЛичный токен (ввести в игре): " + c.Token + "\r\nПароль сервера (в лаунчере): " + password})
}

const modelFallbackNotice = "Архив GTA оставлен как есть: исходные записи для новых моделей отсутствуют."

func preparePlayClient(ctx context.Context, s Settings) (string, error) {
	post(result{Stage: 1, Text: "Проверяем клиент, файлы игры и обновления…"})
	if e := download(ctx, clientURL, clientSHA, clientFile, func(m string) { post(result{Text: m}) }); e != nil {
		return "", e
	}
	if e := ensureHostPrerequisites(ctx, s); e != nil {
		return "", e
	}
	if e := ensureDirectX(ctx, s); e != nil {
		return "", e
	}
	if gameProcessRunning() {
		return "", fmt.Errorf("Закрой GTA перед установкой или восстановлением клиента, затем нажми «Играть»")
	}
	if e := ensureNativeClient(ctx, s, os.Getenv("LOCALAPPDATA"), cacheRoot(s, appDir), func(m string) { post(result{Text: m}) }); e != nil {
		return "", e
	}
	if e := installHotkeyClient(ctx, s.Game); e != nil {
		return "", e
	}

	notice := ""
	if !s.ClassicModels {
		post(result{Text: "Проверяем модели заражённых…"})
		installed, e := prepareOptionalSurvivalModels(ctx, s.Game)
		if e != nil {
			return "", e
		}
		if installed {
			post(result{Text: "Модели заражённых проверены: 7 из 7 в архиве выбранной GTA."})
		} else {
			notice = modelFallbackNotice
			recordDiagnostic("infected_models_missing")
			post(result{Text: notice})
		}
	}
	// The material installer also edits gta3.img. Keep that archive intact for
	// this run if its model layout did not match our add-on.
	if notice == "" {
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
	}
	if e := applyGraphicsAtmosphere(s.Game, s.Graphics); e != nil {
		post(result{Text: "Использую исходную цветокоррекцию. " + e.Error()})
	}
	return notice, ctx.Err()
}
func withClientNotice(message, notice string) string {
	if notice == "" {
		return message
	}
	return message + "\r\n" + notice
}
func quickHost() { playSelected(true) }
func playSelected(own bool) {
	if focusGame(settings().Game) {
		status("GTA уже запущена.")
		return
	}
	if startingGame {
		status("Клиент уже запускает GTA.")
		return
	}
	clearLaunchIssue()
	s := settings()
	var invitation Invitation
	passwordInput := text(passwordField)
	if own {
		if !accountNameRE.MatchString(s.Name) {
			presentLaunchIssue(launchIssue{title: "Проверь ник", reason: "Подойдут 3–24 латинские буквы, цифры или _. Например Survivor.", code: "nickname", action: editNicknameAction})
			return
		}
		if port, err := strconv.Atoi(s.Port); err != nil || port < 1 || port > 65535 {
			presentLaunchIssue(launchIssue{title: "Проверь порт", reason: "Выбери порт UDP от 1 до 65535.", code: "port", action: portSettingsAction})
			return
		}
		if !hostManager.Running() && checkLocalPort(s.Port) != nil {
			listener, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				errorBox(err)
				return
			}
			port := strconv.Itoa(listener.LocalAddr().(*net.UDPAddr).Port)
			listener.Close()
			presentLaunchIssue(launchIssue{title: "Порт уже занят", reason: "Порт " + s.Port + " недоступен. Можно запустить мир на порту " + port + ".", code: "port_busy", action: usePortAction, port: port})
			return
		}
	} else {
		var err error
		invitation, err = joinTarget(text(invitationField), s.Name, passwordInput)
		if err != nil {
			presentLaunchIssue(launchIssue{title: "Проверь приглашение или адрес", reason: err.Error(), code: "friend_address", action: editAddressAction})
			return
		}
		if invitation.Token != "" {
			if err = saveInvitation(appDir, invitation); err != nil {
				errorBox(fmt.Errorf("Не удалось запомнить приглашение: %w", err))
				return
			}
		}
		s.Host, s.Port, s.Name = invitation.Host, invitation.Port, invitation.Name
	}
	if !ensureGameChosen(own) {
		return
	}
	s.Game = settings().Game
	persist()
	hostOperation = own
	startCancelableTask("Готовлю игру…", func(ctx context.Context) (string, string, error) {
		token, password := invitation.Token, invitation.Password
		var serverName string
		if !own {
			post(result{Stage: 1, StageLabel: "Проверяем адрес друга", Text: "Проверяем доступность и версию сервера…"})
			info, err := queryServer(ctx, s.Host, s.Port)
			if err != nil {
				return "", "", launchIssue{title: "Сервер друга не отвечает", reason: "Проверь " + net.JoinHostPort(s.Host, s.Port) + " и повтори вход.", code: "friend_offline", action: retryLaunchAction, cause: err}
			}
			serverName = info.Name
			if err = checkFriendServer(info, password); err != nil {
				return "", "", err
			}
		}
		var clientNotice string
		e := runPlayFlow(ctx, own, playSteps{
			Client: func(ctx context.Context) error {
				var err error
				clientNotice, err = preparePlayClient(ctx, s)
				return err
			},
			Host: func(ctx context.Context) error {
				post(result{Stage: 2, Text: "Подготавливаем мир и проверяем сохранение…"})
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
					Start: func(ctx context.Context) error {
						post(result{Stage: 3, Text: "Запускаем локальный open.mp…"})
						return hostManager.Start(ctx, s.HostDir)
					},
					Verify: func(ctx context.Context) error {
						post(result{Stage: 4, Text: "Проверяем готовность твоего мира…"})
						return verifyManagedEndpoint(ctx, s.HostDir, s.Port)
					},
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
					info, err := queryServer(ctx, s.Host, s.Port)
					if err != nil {
						return launchIssue{title: "Сервер друга перестал отвечать", reason: "Проверь адрес мира и повтори вход.", code: "friend_offline", action: retryLaunchAction, cause: err}
					}
					if err = checkFriendServer(info, password); err != nil {
						return err
					}
				} else if e := verifyManagedEndpoint(ctx, s.HostDir, s.Port); e != nil {
					return e
				}
				post(result{Stage: 5, Text: "Запускаем GTA и передаём адрес сервера…"})
				if e := writeHotkeyProfile(ctx, s.Game, s.Host, s.Port, s.Keys, s.Graphics); e != nil {
					return e
				}
				args, e := launchArgs(s, password)
				if e != nil {
					return e
				}
				if token != "" {
					if e = copyForPlay(ctx, token); e != nil {
						return e
					}
				}
				if e = ctx.Err(); e != nil {
					return e
				}
				if e := resetGraphicsReport(s.Game); e != nil {
					recordDiagnostic("graphics_report_init_" + diagnosticCode(e))
				}
				cmd := exec.Command(clientFile, args...)
				cmd.Dir = s.Game
				if err := startDetached(cmd); err != nil {
					return err
				}
				launched := result{GameStarting: true, OwnGame: own, Connection: gameConnection{Host: s.Host, Port: s.Port, Player: s.Name, ServerName: serverName}}
				if !own {
					launched.Address = net.JoinHostPort(s.Host, s.Port)
				}
				post(launched)
				return nil
			},
		})
		message := "Запускаем GTA. Используем адрес проверенного сервера."
		if token != "" {
			message = "В окне входа GTA нажми Ctrl+V и Enter. Личный токен уже в буфере обмена."
		}
		return withClientNotice(message, clientNotice), "", e
	})
}

func checkFriendServer(info ServerInfo, password string) error {
	if info.State != "" && info.State != "ready" {
		return launchIssue{title: "Мир друга ещё не готов", reason: "Попроси друга проверить сохранения, затем повтори вход.", code: "world_pending", action: retryLaunchAction}
	}
	if !accepts037(info) {
		reported := strings.TrimSpace(info.AllowedClients)
		if reported == "" {
			reported = "сервер не сообщил"
		}
		return launchIssue{title: "Версии не совпали", reason: fmt.Sprintf("Клиент 0.3.7-R5 · сервер %s. Сверь версию с другом.", reported), code: "protocol", action: filesAction}
	}
	if info.HumanLimit > 0 && info.Humans >= info.HumanLimit {
		return launchIssue{title: "Свободных мест нет", reason: fmt.Sprintf("%d из %d игроков. Повтори вход, когда освободится место.", info.Humans, info.HumanLimit), code: "world_full", action: retryLaunchAction}
	}
	if info.PasswordRequired && password == "" {
		return launchIssue{title: "Сервер просит пароль", reason: "Введи пароль под адресом или вставь личное приглашение.", code: "password", action: editPasswordAction}
	}
	return nil
}
