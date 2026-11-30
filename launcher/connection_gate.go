package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"net"
	"strconv"
	"strings"
	"time"
)

func sessionInstance(session string) string {
	hash := sha256.Sum256([]byte(session + "route"))
	return strings.ToUpper(hex.EncodeToString(hash[:]))
}
func accepts037(info ServerInfo) bool {
	for _, version := range strings.Split(info.AllowedClients, ",") {
		if strings.TrimSpace(version) == "0.3.7" {
			return true
		}
	}
	return false
}
func validateLiveWorld(info ServerInfo, expected string) error {
	if expected == "" || !strings.EqualFold(info.Instance, expected) {
		return errors.New("На выбранном порту отвечает другой или старый сервер. Свой мир не подтверждён")
	}
	if !accepts037(info) {
		return errors.New("Работающий сервер не принимает клиент 0.3.7-R5. Требуется перезапуск с исправленной настройкой")
	}
	if info.State != "ready" {
		return errors.New("Свой мир ещё не готов или обнаружена ошибка сохранений")
	}
	return nil
}
func checkLocalPort(port string) error {
	n, e := strconv.Atoi(port)
	if e != nil || n < 1 || n > 65535 {
		return errors.New("Неверный порт своего мира")
	}
	c, e := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: n})
	if e != nil {
		return fmt.Errorf("Порт %s занят. Закрой другой сервер или измени порт в «Настройках»: %w", port, e)
	}
	return c.Close()
}

type worldChecks struct {
	Running  func() bool
	Current  func() error
	Stop     func(context.Context) error
	Prepare  func(context.Context) error
	Start    func(context.Context) error
	Verify   func(context.Context) error
	Progress func(string)
}

// Reusing a process is allowed only after checking the live server. Repair once,
// then fail closed instead of launching GTA against an unverified endpoint.
func ensureVerifiedWorld(ctx context.Context, steps worldChecks) error {
	if e := ctx.Err(); e != nil {
		return e
	}
	if steps.Running() {
		if e := steps.Current(); e == nil {
			if e = steps.Verify(ctx); e == nil {
				return nil
			}
		}
		if e := ctx.Err(); e != nil {
			return e
		}
		steps.Progress("Обновляю уже запущенный мир: сохраняю и перезапускаю сервер…")
		if e := steps.Stop(ctx); e != nil {
			return fmt.Errorf("Не удалось штатно остановить прежний сервер: %w", e)
		}
	}
	if e := ctx.Err(); e != nil {
		return e
	}
	if e := steps.Prepare(ctx); e != nil {
		return e
	}
	if e := ctx.Err(); e != nil {
		return e
	}
	if e := steps.Start(ctx); e != nil {
		return e
	}
	if e := steps.Verify(ctx); e != nil {
		return fmt.Errorf("Подключение не запущено: %w", e)
	}
	return nil
}
func verifyManagedEndpoint(ctx context.Context, root, port string) error {
	state, e := readWorker(root)
	if e != nil || !state.Ready {
		return errors.New("Сервер ещё не подтвердил готовность")
	}
	expected := sessionInstance(state.Session)
	timeout, cancel := context.WithTimeout(ctx, 8*time.Second)
	defer cancel()
	var last error
	for {
		info, e := queryServer(timeout, "127.0.0.1", port)
		if e == nil {
			last = validateLiveWorld(info, expected)
			if last == nil {
				return nil
			}
		} else {
			last = fmt.Errorf("Сервер на порту %s не подтвердил параметры подключения: %w", port, e)
		}
		select {
		case <-timeout.Done():
			if ctx.Err() != nil {
				return ctx.Err()
			}
			return last
		case <-time.After(200 * time.Millisecond):
		}
	}
}
