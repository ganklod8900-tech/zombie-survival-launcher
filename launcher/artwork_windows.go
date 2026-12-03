//go:build windows

package main

import (
	"bytes"
	"embed"
	"image/jpeg"
	"runtime"
	"unsafe"
)

//go:embed assets/launcher/*.jpg
var launcherArt embed.FS

type sceneBitmap struct {
	width, height int
	pixels        []byte
}

var artworkCache = make(map[string]sceneBitmap)

func artworkKey() string {
	switch {
	case preferences.LauncherScene == "docks", preferences.LauncherScene == "grove", preferences.LauncherScene == "forest", preferences.LauncherScene == "desert":
		return preferences.LauncherScene
	case currentWorld.location == "Убежище Гроув":
		return "grove"
	case currentWorld.location == "Энджел-Пайн":
		return "forest"
	case currentWorld.location == "Форпост Вегаса", currentWorld.location == "Военный бункер":
		return "desert"
	default:
		return "docks"
	}
}

func loadScene(key string) sceneBitmap {
	if image, ok := artworkCache[key]; ok {
		return image
	}
	var out sceneBitmap
	data, err := launcherArt.ReadFile("assets/launcher/" + key + ".jpg")
	if err != nil {
		return out
	}
	image, err := jpeg.Decode(bytes.NewReader(data))
	if err != nil {
		return out
	}
	size := image.Bounds()
	out.width, out.height = size.Dx(), size.Dy()
	out.pixels = make([]byte, out.width*out.height*4)
	for y := 0; y < out.height; y++ {
		for x := 0; x < out.width; x++ {
			r, g, b, _ := image.At(x, y).RGBA()
			offset := 4 * (y*out.width + x)
			out.pixels[offset], out.pixels[offset+1], out.pixels[offset+2] = byte(b>>8), byte(g>>8), byte(r>>8)
		}
	}
	artworkCache[key] = out
	return out
}

type bitmapInfoHeader struct {
	Size                             uint32
	Width, Height                    int32
	Planes, BitCount                 uint16
	Compression, ImageSize           uint32
	PixelsPerMeterX, PixelsPerMeterY int32
	Colors, ImportantColors          uint32
}

func drawArtwork(dc uintptr, bounds nativeRect) {
	key := artworkKey()
	if mainScale < .92 {
		key += "-compact"
	}
	image := loadScene(key)
	if len(image.pixels) == 0 {
		return
	}
	info := bitmapInfoHeader{Size: 40, Width: int32(image.width), Height: -int32(image.height), Planes: 1, BitCount: 32}
	gdi32.NewProc("SetStretchBltMode").Call(dc, 4)
	gdi32.NewProc("StretchDIBits").Call(dc, integer(bounds.Left), integer(bounds.Top), integer(bounds.Right-bounds.Left), integer(bounds.Bottom-bounds.Top), 0, 0, uintptr(image.width), uintptr(image.height), uintptr(unsafe.Pointer(&image.pixels[0])), uintptr(unsafe.Pointer(&info)), 0, 0x00cc0020)
	runtime.KeepAlive(image.pixels)
}
