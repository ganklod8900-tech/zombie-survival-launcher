//go:build windows

package main

import (
	"context"
	"fmt"
	"net"
	"net/url"
	"strings"
)

var inviteWindow, inviteName, inviteAddress, inviteOutput uintptr

const copyJoinLinkID = 147

func openInviteWindow() {
	if inviteWindow != 0 {
		user32.NewProc("SetForegroundWindow").Call(inviteWindow)
		return
	}
	instance, _, _ := kernel32.NewProc("GetModuleHandleW").Call(0)
	inviteWindow, _, _ = createWindow.Call(0, up("ZSCoopLauncherWindow"), up("Пригласить друга в мой мир"), 0x00CA0000, 150, 100, uintptr(px(720)), uintptr(px(540)), hwnd, 0, instance, 0)
	darkTitleBar(inviteWindow)
	ctl := func(class, label string, style uint32, x, y, w, h, id int) uintptr {
		return controlAt(inviteWindow, class, label, style, x, y, w, h, id)
	}
	ctl("STATIC", "Одно приглашение — для одного друга", 0, 24, 20, 660, 30, 0)
	ctl("STATIC", "Ник друга (латиница, цифры, _)", 0, 24, 65, 660, 24, 0)
	inviteName = ctl("EDIT", "", 0x00810080, 24, 93, 660, 30, 0)
	sendMessage.Call(inviteName, 0xC5, 24, 0)
	ctl("STATIC", "Адрес для друга в LAN, VPN или интернете", 0, 24, 143, 660, 24, 0)
	address := preferences.InviteHost
	if address == "" {
		address = suggestedLANAddress()
	}
	inviteAddress = ctl("EDIT", address, 0x00810080, 24, 171, 660, 30, 0)
	ctl("STATIC", "Адрес LAN или VPN доступен друзьям в той же сети. Доступ из интернета не проверен.\r\nПри добавлении нового игрока мир может кратко перезапуститься.", 0, 24, 218, 660, 52, 0)
	makeButton := ctl("BUTTON", "Создать и скопировать приглашение", 0x10001, 24, 286, 660, 44, makeInviteID)
	buttons = append(buttons, makeButton)
	ctl("STATIC", "Приглашение личное: отправь его только этому другу.", 0, 24, 350, 660, 24, 0)
	inviteOutput = ctl("EDIT", "Здесь появится готовый код. Он также скопируется автоматически.", 0x00A00844, 24, 383, 660, 90, 0)
	buttons = append(buttons, ctl("BUTTON", "Скопировать ссылку с адресом", 0x10000, 24, 475, 660, 32, copyJoinLinkID))
	user32.NewProc("ShowWindow").Call(inviteWindow, 1)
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

func copyJoinLink() {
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
	link := "zsurvival://join?address=" + url.QueryEscape(net.JoinHostPort(address, s.Port))
	if err := copyClipboard(link); err != nil {
		errorBox(err)
		return
	}
	setText.Call(inviteOutput, up("Ссылка скопирована. Она передаёт только адрес. Для первого входа отправь другу также личное приглашение."))
}
