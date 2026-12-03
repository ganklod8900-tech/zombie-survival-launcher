package main

import (
	"errors"
	"net"
	"net/url"
	"strings"
)

func joinTarget(input, name, password string) (Invitation, error) {
	input = strings.TrimSpace(input)
	if strings.HasPrefix(input, "ZS1:") {
		return parseInvitation(input)
	}
	if input == "" || len(input) > 280 {
		return Invitation{}, errors.New("Вставь личное приглашение ZS1 или введи адрес сервера, например 192.168.1.20:7777")
	}
	if strings.HasPrefix(strings.ToLower(input), "zsurvival://") {
		u, err := url.Parse(input)
		if err != nil || u.Host != "join" || u.User != nil || u.Path != "" || u.Fragment != "" || len(u.Query()) != 1 {
			return Invitation{}, errors.New("Повреждена ссылка на мир")
		}
		addresses := u.Query()["address"]
		if len(addresses) != 1 {
			return Invitation{}, errors.New("В ссылке должен быть один адрес сервера")
		}
		input = addresses[0]
	}
	host, port := input, "7777"
	if strings.Contains(input, ":") {
		var err error
		host, port, err = net.SplitHostPort(input)
		if err != nil {
			return Invitation{}, errors.New("Введи адрес с портом, например 192.168.1.20:7777")
		}
	}
	if err := validateEndpoint(Settings{Host: host, Port: port, Name: name}, password); err != nil {
		return Invitation{}, err
	}
	return Invitation{Host: host, Port: port, Name: name, Password: password}, nil
}

func rememberAddress(history []string, address string) []string {
	recent := []string{address}
	for _, old := range history {
		if !strings.EqualFold(address, old) && len(recent) < 5 {
			recent = append(recent, old)
		}
	}
	return recent
}
