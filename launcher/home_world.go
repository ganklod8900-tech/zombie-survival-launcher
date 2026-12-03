package main

import (
	"context"
	"fmt"
	"math"
	"os"
)

var campaignNames = [...]string{
	"Приютить выживших", "Развить поселение", "Обыскать бункер", "Защитить два района",
	"Сопроводить конвой", "Эвакуировать команду", "Кампания завершена",
}

type homeWorld struct {
	exists                   bool
	location, chapter, saved string
}

func readHomeWorld(ctx context.Context, root, nickname string) homeWorld {
	var world homeWorld
	info, err := os.Stat(savePath(root))
	if err != nil {
		return world
	}
	world.exists = true
	world.saved = info.ModTime().Local().Format("02.01 в 15:04")
	db, err := openSave(ctx, savePath(root), true)
	if err != nil {
		return world
	}
	defer db.Close()
	var phase int
	if db.QueryRowContext(ctx, "SELECT phase FROM lws_story WHERE id=1").Scan(&phase) == nil && phase >= 0 && phase < len(campaignNames) {
		world.chapter = campaignNames[phase]
		if phase < 6 {
			world.chapter = fmt.Sprintf("Глава %d из 6 · %s", phase+1, world.chapter)
		}
	}
	var x, y, z float64
	var dimension int
	if db.QueryRowContext(ctx, `SELECT x,y,z,world FROM characters JOIN accounts ON accounts.id=account_id WHERE name=?`, nickname).Scan(&x, &y, &z, &dimension) != nil {
		return world
	}
	raids := [...]string{"Больница", "Супермаркет", "Склад в доках", "Военный бункер"}
	if dimension >= 600 && dimension < 604 {
		world.location = raids[dimension-600]
		return world
	}
	camps := [...]struct {
		x, y, z float64
		name    string
	}{
		{2480, -1668, 13.4, "Убежище Гроув"}, {-2105, -2480, 30.6, "Энджел-Пайн"}, {2025, 1007, 10.8, "Форпост Вегаса"},
	}
	for _, camp := range camps {
		if math.Hypot(x-camp.x, y-camp.y) < 55 && math.Abs(z-camp.z) < 8 {
			world.location = camp.name
			return world
		}
	}
	world.location = fmt.Sprintf("Пустошь · %.0f / %.0f", x, y)
	return world
}
