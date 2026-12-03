//go:build windows

package main

import (
	"math"
	"syscall"
	"unsafe"
)

var backgroundBrush, cardBrush, editBrush, accentBrush uintptr
var smallFont, heroFont, fontStatus uintptr
var themedButtons = map[uintptr]bool{}
var themeReady bool
var mainScale = 1.0
var playStage int
var progressShown, progressGoal float64
var progressMotion bool

func setStageProgress(goal float64) {
	progressGoal = math.Min(5, math.Max(0, goal))
	if !progressMotion || goal == 0 {
		progressShown = progressGoal
		repaintStageProgress()
		return
	}
	user32.NewProc("SetTimer").Call(hwnd, 3, 20, 0)
}
func animateStageProgress() {
	gap := progressGoal - progressShown
	if math.Abs(gap) < 0.025 {
		progressShown = progressGoal
		user32.NewProc("KillTimer").Call(hwnd, 3)
	} else {
		progressShown += gap * 0.24
	}
	repaintStageProgress()
}
func repaintStageProgress() {
	r := nativeRect{int32(px(606)), int32(px(498)), int32(px(902)), int32(px(503))}
	user32.NewProc("InvalidateRect").Call(hwnd, uintptr(unsafe.Pointer(&r)), 0)
}

func px(v int) int { return int(float64(v)*mainScale + 0.5) }
func configureWindowDPI() {
	proc := user32.NewProc("SetProcessDPIAware")
	if proc.Find() == nil {
		proc.Call()
	}
}
func fitLauncher() {
	if dpi := user32.NewProc("GetDpiForSystem"); dpi.Find() == nil {
		value, _, _ := dpi.Call()
		if value >= 96 {
			mainScale = float64(value) / 96
		}
	}
	var area nativeRect
	ok, _, _ := user32.NewProc("SystemParametersInfoW").Call(0x30, 0, uintptr(unsafe.Pointer(&area)), 0)
	if ok != 0 {
		h := float64(area.Bottom-area.Top-35) / 815
		w := float64(area.Right-area.Left-30) / 966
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
	colorBackground = 0x191614
	colorCard       = 0x24201E
	colorEdit       = 0x312C29
	colorText       = 0xEAEFF4
	colorMuted      = 0xB4B6B9
	colorAccent     = 0x5CBCF4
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
	smallFont = font(int32(px(14)), 500)
	heroFont = font(int32(px(38)), 700)
	fontStatus = font(int32(px(20)), 600)
	themeReady = true
	darkTitleBar(hwnd)
	var animate int32
	ok, _, _ := user32.NewProc("SystemParametersInfoW").Call(0x1042, 0, uintptr(unsafe.Pointer(&animate)), 0)
	progressMotion = ok != 0 && animate != 0
}

func darkTitleBar(window uintptr) {
	yes := int32(1)
	syscall.NewLazyDLL("dwmapi.dll").NewProc("DwmSetWindowAttribute").Call(window, 20, uintptr(unsafe.Pointer(&yes)), 4)
}
func closeTheme() {
	for _, h := range []uintptr{backgroundBrush, cardBrush, editBrush, accentBrush, smallFont, heroFont, fontStatus} {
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
	drawDockScene(dc)
	fill(dc, nativeRect{26, 151, 555, 662}, cardBrush)
	fill(dc, nativeRect{581, 151, 912, 662}, cardBrush)
	fill(dc, nativeRect{26, 151, 555, 153}, accentBrush)
	fill(dc, nativeRect{581, 151, 912, 153}, accentBrush)
	drawLabel(dc, "ПОДКЛЮЧЕНИЕ", nativeRect{606, 173, 898, 200}, colorAccent, smallFont, 0)
	for i := 0; i < 5; i++ {
		x := int32(606 + i*59)
		fill(dc, nativeRect{x, 498, x + 55, 502}, editBrush)
		fraction := math.Min(1, math.Max(0, progressShown-float64(i)))
		if fraction > 0 {
			fill(dc, nativeRect{x, 498, x + int32(55*fraction), 502}, accentBrush)
		}
	}
}

func sceneRect(dc uintptr, color uintptr, r nativeRect) {
	b := brush(color)
	fill(dc, r, b)
	gdi32.NewProc("DeleteObject").Call(b)
}

func scenePolygon(dc uintptr, color uintptr, vertices ...point) {
	b := brush(color)
	oldBrush, _, _ := gdi32.NewProc("SelectObject").Call(dc, b)
	pen, _, _ := gdi32.NewProc("GetStockObject").Call(8)
	oldPen, _, _ := gdi32.NewProc("SelectObject").Call(dc, pen)
	gdi32.NewProc("Polygon").Call(dc, uintptr(unsafe.Pointer(&vertices[0])), uintptr(len(vertices)))
	gdi32.NewProc("SelectObject").Call(dc, oldPen)
	gdi32.NewProc("SelectObject").Call(dc, oldBrush)
	gdi32.NewProc("DeleteObject").Call(b)
}

func drawDockScene(dc uintptr) {
	// Original dock silhouette. Dark water and a signal light frame the controls.
	for y := int32(0); y < 160; y += 4 {
		b, g, r := uintptr(30+y/10), uintptr(27+y/8), uintptr(24+y/5)
		sceneRect(dc, b<<16|g<<8|r, nativeRect{0, y, 950, y + 4})
	}
	scenePolygon(dc, 0x2D2529, point{462, 129}, point{561, 102}, point{620, 106}, point{698, 72}, point{808, 111}, point{878, 96}, point{950, 110}, point{950, 164}, point{462, 164})
	scenePolygon(dc, 0x201D1C, point{512, 130}, point{587, 121}, point{604, 90}, point{675, 90}, point{675, 127}, point{774, 130}, point{800, 111}, point{886, 111}, point{919, 101}, point{950, 110}, point{950, 162}, point{512, 162})
	for _, crane := range []struct{ x, top, reach int32 }{{710, 41, 105}, {861, 66, 72}} {
		x, y, end := crane.x, crane.top, crane.x+crane.reach
		scenePolygon(dc, 0x141314, point{x - 6, 144}, point{x + 3, y + 2}, point{x + 12, y + 2}, point{x + 21, 144}, point{x + 12, 144}, point{x + 7, y + 29}, point{x + 2, 144})
		scenePolygon(dc, 0x141314, point{x - 33, y + 21}, point{x + 5, y - 2}, point{end, y + 26}, point{end, y + 32}, point{x + 5, y + 9}, point{x - 31, y + 27})
		sceneRect(dc, 0x141314, nativeRect{end - 4, y + 30, end - 2, y + 64})
		sceneRect(dc, 0x3B7398, nativeRect{end - 5, y + 64, end + 3, y + 67})
		sceneRect(dc, colorAccent, nativeRect{x + 3, y - 3, x + 9, y + 1})
	}
	for _, window := range []nativeRect{{618, 102, 634, 106}, {644, 102, 661, 106}, {817, 125, 832, 129}, {848, 125, 858, 129}, {912, 120, 927, 124}} {
		sceneRect(dc, 0x406D92, window)
	}
	sceneRect(dc, 0x221F1E, nativeRect{0, 149, 950, 158})
}

func drawThemedButton(d *drawInfo) {
	if !themedButtons[d.Window] {
		return
	}
	selected := d.Window == playButton || (d.Window == ownModeButton && preferences.PlayMode != "friend") || (d.Window == friendModeButton && preferences.PlayMode == "friend")
	if panel != 0 {
		tab, _, _ := user32.NewProc("GetDlgItem").Call(panel, uintptr(tabFirstID+settingsPage))
		selected = selected || d.Window == tab
	}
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
		if l != 0 && (l == titleLabel || l == subtitleLabel) {
			gdi32.NewProc("SetTextColor").Call(w, colorText)
			gdi32.NewProc("SetBkMode").Call(w, 1)
			hollow, _, _ := gdi32.NewProc("GetStockObject").Call(5)
			return hollow, true
		}
		gdi32.NewProc("SetTextColor").Call(w, colorText)
		gdi32.NewProc("SetBkColor").Call(w, colorBackground)
		if msg == 0x133 || l == statusField || l == nameField || l == invitationField || l == passwordField || msg == 0x134 {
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
