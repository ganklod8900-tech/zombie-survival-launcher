//go:build windows

package main

import (
	"syscall"
	"unsafe"
)

var backgroundBrush, cardBrush, editBrush, accentBrush uintptr
var smallFont, heroFont uintptr
var themedButtons = map[uintptr]bool{}
var themeReady bool
var mainScale = 1.0
var playStage int

func px(v int) int { return int(float64(v)*mainScale + 0.5) }
func fitLauncher() {
	var area nativeRect
	ok, _, _ := user32.NewProc("SystemParametersInfoW").Call(0x30, 0, uintptr(unsafe.Pointer(&area)), 0)
	if ok != 0 {
		h := float64(area.Bottom-area.Top-35) / 830
		w := float64(area.Right-area.Left-30) / 950
		if h < mainScale {
			mainScale = h
		}
		if w < mainScale {
			mainScale = w
		}
		if mainScale < 0.6 {
			mainScale = 0.6
		}
	}
}

var cardControls = map[uintptr]bool{}

const (
	colorBackground = 0x171410
	colorCard       = 0x25211B
	colorEdit       = 0x312C24
	colorText       = 0xEDEEE8
	colorMuted      = 0xACA99B
	colorAccent     = 0x77C5EC
)

type nativeRect struct{ Left, Top, Right, Bottom int32 }
type paintInfo struct {
	DC                 uintptr
	Erase              int32
	Paint              nativeRect
	Restore, IncUpdate int32
	Reserved           [32]byte
}
type drawInfo struct {
	Type, ID, ItemID, Action, State uint32
	Window, DC                      uintptr
	Rect                            nativeRect
	Data                            uintptr
}

func brush(color uintptr) uintptr { h, _, _ := gdi32.NewProc("CreateSolidBrush").Call(color); return h }
func font(size, weight int32) uintptr {
	h, _, _ := gdi32.NewProc("CreateFontW").Call(integer(-size), 0, 0, 0, integer(weight), 0, 0, 0, 1, 0, 0, 5, 0, up("Segoe UI"))
	return h
}
func initTheme() {
	backgroundBrush = brush(colorBackground)
	cardBrush = brush(colorCard)
	editBrush = brush(colorEdit)
	accentBrush = brush(colorAccent)
	smallFont = font(14, 400)
	heroFont = font(int32(px(38)), 700)
	themeReady = true
	// Dark title bar on supported Windows versions; failure is harmless on older ones.
	yes := int32(1)
	syscall.NewLazyDLL("dwmapi.dll").NewProc("DwmSetWindowAttribute").Call(hwnd, 20, uintptr(unsafe.Pointer(&yes)), 4)
}
func closeTheme() {
	for _, h := range []uintptr{backgroundBrush, cardBrush, editBrush, accentBrush, smallFont, heroFont} {
		if h != 0 {
			gdi32.NewProc("DeleteObject").Call(h)
		}
	}
}
func themeButton(h uintptr) {
	style, _, _ := user32.NewProc("GetWindowLongW").Call(h, integer(-16))
	style = (style &^ 0xF) | 0xB
	user32.NewProc("SetWindowLongW").Call(h, integer(-16), style)
	themedButtons[h] = true
	syscall.NewLazyDLL("uxtheme.dll").NewProc("SetWindowTheme").Call(h, up(""), up(""))
}
func fill(dc uintptr, r nativeRect, b uintptr) {
	user32.NewProc("FillRect").Call(dc, uintptr(unsafe.Pointer(&r)), b)
}
func drawLabel(dc uintptr, label string, r nativeRect, color uintptr, f uintptr, flags uintptr) {
	old, _, _ := gdi32.NewProc("SelectObject").Call(dc, f)
	defer gdi32.NewProc("SelectObject").Call(dc, old)
	gdi32.NewProc("SetBkMode").Call(dc, 1)
	gdi32.NewProc("SetTextColor").Call(dc, color)
	user32.NewProc("DrawTextW").Call(dc, up(label), ^uintptr(0), uintptr(unsafe.Pointer(&r)), flags)
}
func paintTheme(h uintptr) {
	var p paintInfo
	dc, _, _ := user32.NewProc("BeginPaint").Call(h, uintptr(unsafe.Pointer(&p)))
	defer user32.NewProc("EndPaint").Call(h, uintptr(unsafe.Pointer(&p)))
	drawThemeScene(h, dc)
}
func drawThemeScene(h, dc uintptr) {
	var client nativeRect
	user32.NewProc("GetClientRect").Call(h, uintptr(unsafe.Pointer(&client)))
	fill(dc, client, backgroundBrush)
	if h != hwnd {
		return
	}
	oldDC, _, _ := gdi32.NewProc("SaveDC").Call(dc)
	defer gdi32.NewProc("RestoreDC").Call(dc, oldDC)
	gdi32.NewProc("SetMapMode").Call(dc, 8)
	gdi32.NewProc("SetWindowExtEx").Call(dc, 1000, 1000, 0)
	gdi32.NewProc("SetViewportExtEx").Call(dc, uintptr(px(1000)), uintptr(px(1000)), 0)
	// Soft horizon and abandoned city silhouette, drawn locally without image downloads.
	for y := 0; y < 190; y++ {
		r := nativeRect{0, int32(y), client.Right, int32(y + 1)}
		c := uintptr(0x171410 + uint32((190-y)/22)*0x010100)
		b := brush(c)
		fill(dc, r, b)
		gdi32.NewProc("DeleteObject").Call(b)
	}
	for i := 0; i < 18; i++ {
		x := int32(530 + i*25)
		height := int32(26 + (i*37)%80)
		fill(dc, nativeRect{x, 180 - height, x + 19, 184}, cardBrush)
	}
	fill(dc, nativeRect{28, 198, 906, 570}, cardBrush)
	fill(dc, nativeRect{28, 198, 906, 201}, accentBrush)
	for i := 0; i < 3; i++ {
		x := int32(55 + i*276)
		bar := cardBrush
		if playStage > i {
			bar = accentBrush
		}
		fill(dc, nativeRect{x, 606, x + 268, 610}, bar)
	}
	drawLabel(dc, "САН-АНДРЕАС  /  КАРАНТИННАЯ ЗОНА", nativeRect{40, 22, 650, 43}, colorAccent, smallFont, 0)
	drawLabel(dc, "v"+launcherVersion+"  ·  WINDOWS", nativeRect{690, 24, 900, 45}, colorMuted, smallFont, 2)
}
func drawThemedButton(d *drawInfo) {
	if !themedButtons[d.Window] {
		return
	}
	selected := d.Window == playButton || (d.Window == ownModeButton && preferences.PlayMode != "friend") || (d.Window == friendModeButton && preferences.PlayMode == "friend")
	bg, fg := editBrush, uintptr(colorText)
	if selected {
		bg, fg = accentBrush, colorBackground
	}
	if d.State&4 != 0 {
		bg, fg = cardBrush, colorMuted
	}
	fill(d.DC, d.Rect, bg)
	if d.State&1 != 0 {
		fill(d.DC, nativeRect{d.Rect.Left, d.Rect.Top, d.Rect.Right, d.Rect.Top + 3}, backgroundBrush)
	}
	f := bodyFont
	if d.Window == playButton {
		f = headerFont
	}
	drawLabel(d.DC, text(d.Window), d.Rect, fg, f, 0x25)
	if d.State&0x10 != 0 {
		r := d.Rect
		r.Left += 4
		r.Top += 4
		r.Right -= 4
		r.Bottom -= 4
		user32.NewProc("DrawFocusRect").Call(d.DC, uintptr(unsafe.Pointer(&r)))
	}
}
func themeMessage(h uintptr, msg uint32, w, l uintptr) (uintptr, bool) {
	if !themeReady {
		return 0, false
	}
	switch msg {
	case 0x318:
		drawThemeScene(h, w)
		return 0, true
	case 0xF:
		paintTheme(h)
		return 0, true
	case 0x14:
		return 1, true
	case 0x2B:
		drawThemedButton((*drawInfo)(unsafe.Pointer(l)))
		return 1, true
	case 0x138, 0x133, 0x134, 0x135:
		gdi32.NewProc("SetTextColor").Call(w, colorText)
		gdi32.NewProc("SetBkColor").Call(w, colorBackground)
		if msg == 0x133 || l == statusField || l == nameField || l == invitationField {
			gdi32.NewProc("SetBkColor").Call(w, colorEdit)
			return editBrush, true
		}
		if cardControls[l] {
			gdi32.NewProc("SetBkColor").Call(w, colorCard)
			return cardBrush, true
		}
		return backgroundBrush, true
	}
	return 0, false
}
