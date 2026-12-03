//go:build windows

package main

import (
	"fmt"
	"strings"
	"syscall"
	"unsafe"
)

func clearLaunchIssue() {
	if activeIssue.title == "" {
		return
	}
	activeIssue = launchIssue{}
	showIssueDetails = false
	for _, control := range []uintptr{issueActionButton, issueDetailsButton, copyIssueButton} {
		showControl(control, false)
	}
	status("")
	user32.NewProc("InvalidateRect").Call(hwnd, 0, 0)
}

func presentLaunchIssue(issue launchIssue) {
	activeIssue, showIssueDetails = issue, false
	renderLaunchIssue()
	refreshWorldCard()
	switch issue.action {
	case editAddressAction:
		user32.NewProc("SetFocus").Call(invitationField)
	case editPasswordAction:
		manualPassword = true
		refreshWorldCard()
		user32.NewProc("SetFocus").Call(passwordField)
	case editNicknameAction:
		user32.NewProc("SetFocus").Call(nameField)
	}
}

func renderLaunchIssue() {
	line := activeIssue.title + "\r\n" + activeIssue.reason
	action := map[int]string{retryLaunchAction: "Повторить", checkIDValue: "Восстановить", openLogAction: "Открыть журнал", filesAction: "Открыть файлы", editAddressAction: "Исправить адрес", editPasswordAction: "Ввести пароль", editNicknameAction: "Изменить ник", portSettingsAction: "Настроить порт", usePortAction: "Сменить порт"}[activeIssue.action]
	if showIssueDetails {
		line = issueReport()
	}
	status(line)
	setText.Call(issueActionButton, up(action))
	details := "Подробнее"
	if showIssueDetails {
		details = "Свернуть"
	}
	setText.Call(issueDetailsButton, up(details))
	setText.Call(copyIssueButton, up("Скопировать"))
	showControl(issueActionButton, action != "")
	showControl(issueDetailsButton, true)
	showControl(copyIssueButton, showIssueDetails)
	user32.NewProc("InvalidateRect").Call(hwnd, 0, 0)
}

func issueReport() string {
	return fmt.Sprintf("Zombie Survival %s · %s\r\nКод %s · %s", launcherVersion, activeIssue.title, activeIssue.code, text(worldStage))
}

func runIssueAction() {
	action, port := activeIssue.action, activeIssue.port
	clearLaunchIssue()
	refreshWorldCard()
	switch action {
	case retryLaunchAction:
		playSelected(preferences.PlayMode != "friend")
	case checkIDValue:
		command(clientID)
	case openLogAction:
		handleSimpleCommand(journalHomeID)
	case filesAction:
		openPanelTab(4)
	case editAddressAction:
		user32.NewProc("SetFocus").Call(invitationField)
	case editPasswordAction:
		manualPassword = true
		refreshWorldCard()
		user32.NewProc("SetFocus").Call(passwordField)
	case editNicknameAction:
		user32.NewProc("SetFocus").Call(nameField)
	case portSettingsAction:
		openPanelTab(2)
	case usePortAction:
		setText.Call(portField, up(port))
		playSelected(true)
	}
}

func pasteConnection() {
	ok, _, _ := user32.NewProc("OpenClipboard").Call(hwnd)
	if ok == 0 {
		status("Буфер обмена занят. Повтори вставку.")
		return
	}
	defer user32.NewProc("CloseClipboard").Call()
	memory, _, _ := user32.NewProc("GetClipboardData").Call(13)
	if memory == 0 {
		status("Скопируй адрес сервера или приглашение.")
		return
	}
	size, _, _ := kernel32.NewProc("GlobalSize").Call(memory)
	if size < 2 || size > 8194 {
		status("Скопированный адрес слишком длинный.")
		return
	}
	pointer, _, _ := kernel32.NewProc("GlobalLock").Call(memory)
	if pointer == 0 {
		return
	}
	value := syscall.UTF16ToString(unsafe.Slice((*uint16)(unsafe.Pointer(pointer)), size/2))
	kernel32.NewProc("GlobalUnlock").Call(memory)
	if value = strings.TrimSpace(value); value != "" {
		setText.Call(invitationField, up(value))
		probeStatus()
	}
}
