//go:build windows

package main

import (
	"context"
	"fmt"
	"net"
	"net/url"
	"strings"
)

var inviteWindow, inviteName, inviteAddress, inviteOutput, inviteStatus, inviteVisibility uintptr

const copyJoinLinkID = 147
const copyRawAddressID = 188

func openInviteWindow() {
	if inviteWindow != 0 {
		user32.NewProc("SetForegroundWindow").Call(inviteWindow)
		return
	}
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	inviteWindow, _, _ = createWindow.Call(0, up("ZSCoopLauncherWindow"), up("Пригласить друга"), 0x00CA0000, integer(-2147483648), 0, uintptr(px(716)), uintptr(px(580)), hwnd, 0, instance, 0)
	if inviteWindow == 0 {
		errorBox(fmt.Errorf("Не удалось открыть приглашение"))
		return
	}
	darkTitleBar(inviteWindow)
	ctl := func(class, label string, style uint32, x, y, w, h, id int) uintptr {
		return controlAt(inviteWindow, class, label, style, x, y, w, h, id)
	}
	header := ctl("STATIC", "Пригласить друга", 0, 28, 23, 640, 43, 0)
	sendMessage.Call(header, 0x30, headerFont, 1)
	inviteVisibility = ctl("STATIC", "", 0, 31, 78, 643, 56, 0)
	ctl("STATIC", "Адрес, который получит друг", 0, 31, 145, 633, 24, 0)
	address := preferences.InviteHost
	if address == "" {
		address = suggestedLANAddress()
	}
	inviteAddress = ctl("EDIT", address, 0x00810080, 31, 173, 638, 34, 0)
	buttons = append(buttons, ctl("BUTTON", "Скопировать адрес", 0x10000, 31, 222, 308, 38, copyRawAddressID))
	buttons = append(buttons, ctl("BUTTON", "Скопировать ссылку", 0x10000, 355, 222, 314, 38, copyJoinLinkID))
	ctl("STATIC", "Ник друга для личного приглашения", 0, 31, 281, 638, 24, 0)
	inviteName = ctl("EDIT", "", 0x00810080, 31, 309, 638, 34, 0)
	sendMessage.Call(inviteName, 0xC5, 24, 0)
	buttons = append(buttons, ctl("BUTTON", "Создать личное приглашение", 0x10001, 31, 360, 638, 42, makeInviteID))
	inviteOutput = ctl("STATIC", "Личное приглашение даёт доступ одному игроку.", 0, 31, 414, 638, 32, 0)
	inviteStatus = ctl("STATIC", "", 0, 31, 453, 638, 72, 0)
	refreshInviteAddress()
	user32.NewProc("ShowWindow").Call(inviteWindow, 1)
}

func refreshInviteAddress() {
	if inviteVisibility == 0 || inviteWindow == 0 {
		return
	}
	input := strings.TrimSpace(text(inviteAddress))
	network := inviteAddressKind(input)
	state := "Свой мир остановлен"
	if hostManager.Running() {
		state = "Свой мир запущен"
	}
	setText.Call(inviteVisibility, up(state+" · UDP "+settings().Port+"\r\n"+network))
}

func inviteAddressKind(address string) string {
	ip := net.ParseIP(address)
	switch {
	case address == "":
		return "Выбери адрес сети, к которой подключится друг."
	case strings.EqualFold(address, "localhost"), ip != nil && (ip.IsLoopback() || ip.IsUnspecified()):
		return "Этот адрес доступен только на твоём компьютере."
	case ip != nil && ip.IsPrivate():
		return "Локальная сеть · друг должен быть в той же сети."
	case ip != nil && ip.To4() != nil && (ip.To4()[0] == 25 || ip.To4()[0] == 26):
		return "Возможный адрес VPN · проверь его в своём VPN-клиенте."
	default:
		return "Внешний адрес · доступность из интернета не проверена."
	}
}

func makeInvitation() {
	name, address := strings.TrimSpace(text(inviteName)), strings.TrimSpace(text(inviteAddress))
	s := settings()
	if !accountNameRE.MatchString(s.Name) {
		errorBox(fmt.Errorf("Сначала укажи свой ник в режиме «Мой мир»"))
		return
	}
	if e := validateEndpoint(Settings{Host: address, Port: s.Port, Name: name}, ""); e != nil {
		errorBox(e)
		return
	}
	if address == "127.0.0.1" || strings.EqualFold(address, "localhost") || address == "0.0.0.0" {
		errorBox(fmt.Errorf("Укажи свой адрес из VPN или локальной сети: адрес 127.0.0.1 не подойдёт другу"))
		return
	}
	if strings.EqualFold(name, s.Name) {
		errorBox(fmt.Errorf("Укажи ник друга, отличный от твоего"))
		return
	}
	if hostManager.Running() {
		vault, _ := loadVault(s.HostDir)
		if _, exists := vault[strings.ToLower(name)]; !exists || !hostAllowsFriends(s.HostDir) {
			reply, _, _ := user32.NewProc("MessageBoxW").Call(inviteWindow, up("Чтобы выдать этот доступ, мир сохранится и перезапустится. Подключённые игроки временно выйдут. Продолжить?"), up("Приглашение в работающий мир"), 0x24)
			if reply != 6 {
				return
			}
		}
	}
	s.HostFriends = true
	s.InviteHost = address
	preferences = s
	persist()
	if friendsField != 0 {
		sendMessage.Call(friendsField, 0xF1, 1, 0)
	}
	hostOperation = true
	startCancelableTask("Готовлю приглашение и сохраняю мир…", func(ctx context.Context) (string, string, error) {
		// Existing friends can be invited again without disconnecting anyone.
		credential, e := localAccount(ctx, s.HostDir, name, false)
		running := hostManager.Running()
		if e != nil || !running {
			if running {
				if e = hostManager.Stop(ctx); e != nil {
					return "", "", e
				}
			}
			if e = prepareHostUI(ctx, s); e != nil {
				return "", "", e
			}
			if _, e = localAccount(ctx, s.HostDir, s.Name, false); e != nil {
				return "", "", e
			}
			credential, e = localAccount(ctx, s.HostDir, name, false)
			if e != nil {
				return "", "", e
			}
			if e = hostManager.Start(ctx, s.HostDir); e != nil {
				return "", "", e
			}
		} else {
			// A running private-only world must reopen its bind address for friends.
			if !hostAllowsFriends(s.HostDir) {
				if e = hostManager.Stop(ctx); e != nil {
					return "", "", e
				}
				if e = prepareHostUI(ctx, s); e != nil {
					return "", "", e
				}
				if e = hostManager.Start(ctx, s.HostDir); e != nil {
					return "", "", e
				}
			}
		}
		password, e := hostPassword(s.HostDir)
		if e != nil {
			return "", "", e
		}
		code, e := encodeInvitation(Invitation{Version: 1, Host: address, Port: s.Port, Name: credential.Nickname, Password: password, Token: credential.Token})
		if e != nil {
			return "", "", e
		}
		post(result{InviteCode: code})
		if e = copyForPlay(ctx, code); e != nil {
			return "", "", e
		}
		return "Приглашение скопировано. Отправь другу: он вставит код в режиме «У друга» и нажмёт «Подключиться».", "", nil
	})
}

func copyJoinLink(link bool) {
	address := strings.TrimSpace(text(inviteAddress))
	s := settings()
	if err := validateEndpoint(Settings{Host: address, Port: s.Port, Name: "Survivor"}, ""); err != nil {
		errorBox(err)
		return
	}
	if address == "127.0.0.1" || address == "0.0.0.0" || strings.EqualFold(address, "localhost") {
		errorBox(fmt.Errorf("Укажи LAN, VPN или внешний адрес сервера"))
		return
	}
	value := net.JoinHostPort(address, s.Port)
	if link {
		value = "zsurvival://join?address=" + url.QueryEscape(value)
	}
	if err := copyClipboard(value); err != nil {
		errorBox(err)
		return
	}
	notice := "Адрес скопирован."
	if link {
		notice = "Ссылка скопирована."
	}
	setText.Call(inviteStatus, up(notice+" Для первого входа другу может понадобиться личное приглашение."))
}
