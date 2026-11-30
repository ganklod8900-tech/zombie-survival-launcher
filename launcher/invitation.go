package main

import (
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"net"
	"os"
	"path/filepath"
	"strings"
)

// Invitations carry one player's credentials. They must never enter settings,
// diagnostics or public profiles. Local copies use the platform credential vault.
type Invitation struct {
	Version  int    `json:"v"`
	Host     string `json:"host"`
	Port     string `json:"port"`
	Name     string `json:"name"`
	Password string `json:"password"`
	Token    string `json:"token"`
}

func (i Invitation) validate() error {
	if i.Version != 1 {
		return errors.New("Это приглашение другой версии. Попроси новое у хоста")
	}
	if e := validateEndpoint(Settings{Host: i.Host, Port: i.Port, Name: i.Name}, i.Password); e != nil {
		return errors.New("Приглашение содержит неверный адрес или ник")
	}
	token, e := hex.DecodeString(i.Token)
	if e != nil || len(token) != 32 {
		return errors.New("В приглашении нет личного токена игрока")
	}
	if len(i.Password) > 128 {
		return errors.New("Неверный пароль в приглашении")
	}
	return nil
}
func encodeInvitation(i Invitation) (string, error) {
	if e := i.validate(); e != nil {
		return "", e
	}
	b, e := json.Marshal(i)
	return "ZS1:" + base64.RawURLEncoding.EncodeToString(b), e
}
func parseInvitation(code string) (Invitation, error) {
	var i Invitation
	code = strings.TrimSpace(code)
	if len(code) > 4096 || !strings.HasPrefix(code, "ZS1:") {
		return i, errors.New("Вставь приглашение от хоста целиком: оно начинается с ZS1:")
	}
	b, e := base64.RawURLEncoding.DecodeString(code[4:])
	if e != nil {
		return i, errors.New("Приглашение повреждено. Скопируй код целиком")
	}
	if json.Unmarshal(b, &i) != nil {
		return i, errors.New("Приглашение повреждено. Попроси хоста прислать его заново")
	}
	return i, i.validate()
}
func saveInvitation(root string, i Invitation) error {
	if e := i.validate(); e != nil {
		return e
	}
	b, e := json.Marshal(i)
	if e != nil {
		return e
	}
	b, e = protectLocal(b, root)
	if e != nil {
		return e
	}
	return atomicWrite(filepath.Join(root, ".zs-connection.dat"), b)
}
func loadInvitation(root string) (Invitation, error) {
	var i Invitation
	b, e := os.ReadFile(filepath.Join(root, ".zs-connection.dat"))
	if e != nil {
		return i, e
	}
	b, e = unprotectLocal(b, root)
	if e != nil {
		return i, errors.New("Вставь приглашение заново под текущей учётной записью Windows")
	}
	if e = json.Unmarshal(b, &i); e != nil {
		return i, e
	}
	return i, i.validate()
}

func suggestedLANAddress() string {
	addresses, e := net.InterfaceAddrs()
	if e != nil {
		return ""
	}
	fallback := ""
	for _, address := range addresses {
		ip, _, e := net.ParseCIDR(address.String())
		if e != nil {
			continue
		}
		ip = ip.To4()
		if ip == nil || ip.IsLoopback() || ip.IsLinkLocalUnicast() {
			continue
		}
		// Radmin/Hamachi commonly use these virtual network ranges.
		if ip[0] == 26 || ip[0] == 25 {
			return ip.String()
		}
		if fallback == "" && ip.IsPrivate() {
			fallback = ip.String()
		}
	}
	return fallback
}
