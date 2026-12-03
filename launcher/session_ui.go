package main

import (
	"errors"
	"strings"
	"time"
)

type recentServer struct {
	Name       string    `json:"name,omitempty"`
	LastLaunch time.Time `json:"last_launch"`
}

type gameConnection struct {
	Host, Port, Player, ServerName string
}

type launchIssue struct {
	title, reason, code string
	port                string
	action              int
	cause               error
}

func (i launchIssue) Error() string { return i.reason }
func (i launchIssue) Unwrap() error { return i.cause }

func launcherIssue(err error, stage int) launchIssue {
	var issue launchIssue
	if errors.As(err, &issue) {
		if issue.code == "" {
			issue.code = diagnosticCode(issue.cause)
		}
		return issue
	}
	code := diagnosticCode(err)
	title, action := "Не удалось выполнить действие", 0
	if stage == 1 {
		title, action = "Не удалось подготовить клиент", checkIDValue
	}
	if stage >= 2 && stage <= 4 {
		title, action = "Сервер не подтвердил запуск", openLogAction
	}
	if stage == 5 {
		title, action = "Не удалось открыть GTA", retryLaunchAction
	}
	if code == "download" || code == "network" || code == "network_timeout" {
		title, action = "Проблема с загрузкой", retryLaunchAction
	}
	if code == "integrity" {
		title, action = "Файл не прошёл проверку", checkIDValue
	}
	if strings.Contains(err.Error(), "Недостаточно места") {
		title, action = "Недостаточно места", filesAction
	}
	return launchIssue{title: title, reason: strings.TrimRight(err.Error(), ".") + ".", code: code, action: action, cause: err}
}

const (
	retryLaunchAction = iota + 1
	checkIDValue
	openLogAction
	filesAction
	editAddressAction
	editPasswordAction
	editNicknameAction
	portSettingsAction
	usePortAction
)
