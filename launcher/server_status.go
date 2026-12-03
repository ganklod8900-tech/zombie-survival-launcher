package main

import (
	"bytes"
	"context"
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"net"
	"strconv"
	"strings"
	"time"
)

type ServerInfo struct {
	PasswordRequired bool   `json:"password_required"`
	AllowedClients   string `json:"allowed_clients"`
	Instance         string `json:"instance"`
	Name             string `json:"name"`
	Mode             string `json:"mode"`
	Slots            int    `json:"slots"`
	MaxSlots         int    `json:"max_slots"`
	Humans           int    `json:"humans"`
	HumanLimit       int    `json:"human_limit"`
	NPCs             int    `json:"npcs"`
	Version          string `json:"version"`
	State            string `json:"state"`
	PingMS           int64  `json:"ping_ms"`
}

func textValue(r *bytes.Reader, max int) (string, error) {
	var n uint32
	if e := binary.Read(r, binary.LittleEndian, &n); e != nil {
		return "", e
	}
	if n > uint32(max) || int(n) > r.Len() {
		return "", errors.New("Неверная длина ответа сервера")
	}
	b := make([]byte, n)
	_, e := io.ReadFull(r, b)
	return strings.Map(func(c rune) rune {
		if c < 32 || c == 127 {
			return -1
		}
		return c
	}, string(b)), e
}
func parseInfo(data []byte) (ServerInfo, error) {
	out := ServerInfo{Humans: -1, HumanLimit: -1, NPCs: -1}
	r := bytes.NewReader(data)
	var password byte
	var players, max uint16
	if e := binary.Read(r, binary.LittleEndian, &password); e != nil {
		return out, e
	}
	if e := binary.Read(r, binary.LittleEndian, &players); e != nil {
		return out, e
	}
	if e := binary.Read(r, binary.LittleEndian, &max); e != nil {
		return out, e
	}
	if players > max || max > 1000 {
		return out, errors.New("Неверное число слотов")
	}
	out.PasswordRequired = password != 0
	out.Slots = int(players)
	out.MaxSlots = int(max)
	var e error
	if out.Name, e = textValue(r, 512); e != nil {
		return out, e
	}
	if out.Mode, e = textValue(r, 512); e != nil {
		return out, e
	}
	if _, e = textValue(r, 512); e != nil {
		return out, e
	}
	if r.Len() != 0 {
		return out, errors.New("Лишние данные статуса")
	}
	return out, nil
}
func parseRules(data []byte) (map[string]string, error) {
	r := bytes.NewReader(data)
	var count uint16
	if e := binary.Read(r, binary.LittleEndian, &count); e != nil {
		return nil, e
	}
	if count > 256 {
		return nil, errors.New("Слишком много правил сервера")
	}
	out := map[string]string{}
	for i := 0; i < int(count); i++ {
		nameLen, e := r.ReadByte()
		if e != nil {
			return nil, e
		}
		name := make([]byte, nameLen)
		if _, e = io.ReadFull(r, name); e != nil {
			return nil, e
		}
		valueLen, e := r.ReadByte()
		if e != nil {
			return nil, e
		}
		value := make([]byte, valueLen)
		if _, e = io.ReadFull(r, value); e != nil {
			return nil, e
		}
		out[string(name)] = string(value)
	}
	if r.Len() != 0 {
		return nil, errors.New("Лишние правила")
	}
	return out, nil
}
func queryServer(ctx context.Context, host, port string) (ServerInfo, error) {
	return queryServerData(ctx, host, port, nil)
}

func queryServerData(ctx context.Context, host, port string, roster *[]string) (ServerInfo, error) {
	var out ServerInfo
	n, e := strconv.Atoi(port)
	if e != nil || n < 1 || n > 65535 || strconv.Itoa(n) != port {
		return out, errors.New("Некорректный порт")
	}
	resolve, stop := context.WithTimeout(ctx, 3*time.Second)
	defer stop()
	addresses, e := net.DefaultResolver.LookupIPAddr(resolve, host)
	if e != nil {
		return out, e
	}
	var ip net.IP
	for _, a := range addresses {
		if v := a.IP.To4(); v != nil {
			ip = v
			break
		}
	}
	if ip == nil {
		return out, errors.New("IPv4-адрес не найден")
	}
	connection, e := net.DialUDP("udp4", nil, &net.UDPAddr{IP: ip, Port: n})
	if e != nil {
		return out, e
	}
	defer connection.Close()
	done := context.AfterFunc(ctx, func() { connection.Close() })
	defer done()
	query := func(op byte) ([]byte, time.Duration, error) {
		header := append([]byte("SAMP"), ip...)
		header = append(header, byte(n), byte(n>>8), op)
		connection.SetDeadline(time.Now().Add(time.Second))
		started := time.Now()
		if _, e := connection.Write(header); e != nil {
			return nil, 0, e
		}
		b := make([]byte, 65507)
		read, e := connection.Read(b)
		if e != nil {
			return nil, 0, e
		}
		if read < 11 || !bytes.Equal(b[:11], header) {
			return nil, 0, errors.New("Неверный заголовок ответа")
		}
		return b[11:read], time.Since(started), nil
	}
	raw, latency, e := query('i')
	if e != nil {
		return out, e
	}
	out, e = parseInfo(raw)
	if e != nil {
		return out, e
	}
	out.PingMS = latency.Milliseconds()
	if raw, _, e = query('r'); e == nil {
		if rules, e := parseRules(raw); e == nil {
			a, e1 := strconv.Atoi(rules["coop_humans"])
			b, e2 := strconv.Atoi(rules["coop_human_limit"])
			if e1 == nil && e2 == nil && a >= 0 && b >= a && b <= 1000 {
				out.Humans = a
				out.HumanLimit = b
			}
			if c, e := strconv.Atoi(rules["coop_npcs"]); e == nil && c >= 0 && c <= 1000 {
				out.NPCs = c
			}
			out.AllowedClients = cleanStatus(rules["allowed_clients"])
			out.Instance = cleanStatus(rules["coop_instance"])
			out.Version = cleanStatus(rules["coop_version"])
			out.State = cleanStatus(rules["coop_state"])
		}
	}
	if roster != nil {
		if raw, _, e = query('c'); e == nil {
			*roster = parsePlayerRoster(raw)
		}
	}
	return out, nil
}

func parsePlayerRoster(data []byte) []string {
	r := bytes.NewReader(data)
	var count uint16
	if err := binary.Read(r, binary.LittleEndian, &count); err != nil || count > 100 {
		return nil
	}
	players := make([]string, 0, count)
	for i := 0; i < int(count); i++ {
		length, err := r.ReadByte()
		if err != nil || length == 0 || length > 24 || int(length)+4 > r.Len() {
			return nil
		}
		name := make([]byte, length)
		if _, err = io.ReadFull(r, name); err != nil {
			return nil
		}
		if _, err = r.Seek(4, io.SeekCurrent); err != nil {
			return nil
		}
		players = append(players, string(name))
	}
	if r.Len() != 0 {
		return nil
	}
	return players
}
func statusText(s ServerInfo) string {
	if s.State == "storage_error" {
		return "Сервер доступен, но обнаружена ошибка хранилища. Хосту нужно проверить сохранения."
	}
	if s.Humans >= 0 {
		return fmt.Sprintf("Сервер доступен · игроков %d/%d · NPC %d · %d мс · %s", s.Humans, s.HumanLimit, s.NPCs, s.PingMS, s.Version)
	}
	return fmt.Sprintf("Сервер доступен · слотов %d/%d (люди/NPC не разделены) · %d мс", s.Slots, s.MaxSlots, s.PingMS)
}

func cleanStatus(s string) string {
	r := []rune(strings.Map(func(c rune) rune {
		if c < 32 || c == 127 {
			return -1
		}
		return c
	}, s))
	if len(r) > 64 {
		r = r[:64]
	}
	return string(r)
}
