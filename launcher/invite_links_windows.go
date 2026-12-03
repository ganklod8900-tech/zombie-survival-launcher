//go:build windows

package main

import (
	"errors"
	"os"
	"strings"
	"syscall"
	"unsafe"

	"golang.org/x/sys/windows/registry"
)

const invitationMessage = 0x5A534A31

type inviteMessageData struct {
	Kind uintptr
	Size uint32
	Data uintptr
}

func registerInviteLinks() error {
	exe, err := os.Executable()
	if err != nil {
		return err
	}
	const scheme = `Software\Classes\zsurvival`
	key, _, err := registry.CreateKey(registry.CURRENT_USER, scheme, registry.SET_VALUE)
	if err != nil {
		return err
	}
	defer key.Close()
	if err = key.SetStringValue("", "URL:Zombie Survival"); err != nil {
		return err
	}
	if err = key.SetStringValue("URL Protocol", ""); err != nil {
		return err
	}
	command, _, err := registry.CreateKey(registry.CURRENT_USER, scheme+`\shell\open\command`, registry.SET_VALUE)
	if err != nil {
		return err
	}
	defer command.Close()
	return command.SetStringValue("", `"`+exe+`" "%1"`)
}

func cliInvitation() string {
	if len(os.Args) == 2 && strings.HasPrefix(strings.ToLower(os.Args[1]), "zsurvival://") {
		return os.Args[1]
	}
	return ""
}

func forwardInvitation(link string) error {
	window, _, _ := user32.NewProc("FindWindowW").Call(up("ZSCoopLauncherWindow"), up("Zombie Survival"))
	if window == 0 {
		return errors.New("Окно лаунчера ещё открывается. Повтори вход через несколько секунд")
	}
	chars, err := syscall.UTF16FromString(link)
	if err != nil || len(chars) > 281 {
		return errors.New("Ссылка на мир повреждена")
	}
	data := inviteMessageData{invitationMessage, uint32(len(chars) * 2), uintptr(unsafe.Pointer(&chars[0]))}
	var result uintptr
	ok, _, _ := user32.NewProc("SendMessageTimeoutW").Call(window, 0x4a, 0, uintptr(unsafe.Pointer(&data)), 2, 2000, uintptr(unsafe.Pointer(&result)))
	if ok == 0 || result == 0 {
		return errors.New("Лаунчер занят или ссылка повреждена. Повтори вход позже")
	}
	user32.NewProc("SetForegroundWindow").Call(window)
	return nil
}

func applyInviteLink(link string) bool {
	if !strings.HasPrefix(strings.ToLower(link), "zsurvival://") {
		return false
	}
	target, err := joinTarget(link, "Survivor", "")
	if err != nil {
		status(err.Error())
		return false
	}
	setPlayMode(true)
	setText.Call(invitationField, up(target.Host+":"+target.Port))
	setText.Call(passwordField, up(""))
	probeStatus()
	return true
}

func readInviteMessage(pointer uintptr) bool {
	if pointer == 0 || busy {
		return false
	}
	message := (*inviteMessageData)(unsafe.Pointer(pointer))
	if message.Kind != invitationMessage || message.Data == 0 || message.Size < 2 || message.Size > 562 || message.Size%2 != 0 {
		return false
	}
	text := syscall.UTF16ToString(unsafe.Slice((*uint16)(unsafe.Pointer(message.Data)), message.Size/2))
	return applyInviteLink(text)
}
