//go:build windows

package main

import (
	"math"
	"os"
	"strconv"
	"syscall"
	"unsafe"
)

var backgroundBrush, cardBrush, editBrush, accentBrush uintptr
var smallFont, heroFont, fontStatus, brandFont uintptr
var allowTestDPI string
var lastArtwork string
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
	r := nativeRect{int32(px(55)), int32(px(homeActionY + 107)), int32(px(596)), int32(px(homeActionY + 114))}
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
	dpi := 96
	if proc := user32.NewProc("GetDpiForSystem"); proc.Find() == nil {
		if value, _, _ := proc.Call(); value >= 96 {
			dpi = int(value)
		}
	}
	if allowTestDPI == "1" {
		if value, err := strconv.Atoi(os.Getenv("ZS_UI_TEST_DPI")); err == nil && value >= 96 && value <= 192 {
			dpi = value
		}
	}
	var area nativeRect
	ok, _, _ := user32.NewProc("SystemParametersInfoW").Call(0x30, 0, uintptr(unsafe.Pointer(&area)), 0)
	if ok != 0 {
		width, height := int(area.Right-area.Left), int(area.Bottom-area.Top)
		if allowTestDPI == "1" && os.Getenv("ZS_UI_TEST_COMPACT") == "1" {
			width, height = min(width, 850), min(height, 640)
		}
		mainScale = fitLayout(dpi, width, height)
	}
}

var cardControls = map[uintptr]bool{}

const (
	colorBackground = 0x19140F
	colorCard       = 0x1D1814
	colorEdit       = 0x332A23
	colorText       = 0xEFF1F5
	colorMuted      = 0xBBB6AF
	colorAccent     = 0x64BDF2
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
	heroFont = font(int32(px(35)), 700)
	brandFont = font(int32(px(26)), 800)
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
	for _, h := range []uintptr{backgroundBrush, cardBrush, editBrush, accentBrush, smallFont, heroFont, fontStatus, brandFont} {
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
	if h == panel && h != 0 {
		fill(dc, nativeRect{0, 0, int32(px(192)), client.Bottom}, cardBrush)
		sceneRect(dc, 0x46372D, nativeRect{int32(px(192)), 0, int32(px(193)), client.Bottom})
		return
	}
	if h != hwnd {
		return
	}
	oldDC, _, _ := gdi32.NewProc("SaveDC").Call(dc)
	defer gdi32.NewProc("RestoreDC").Call(dc, oldDC)
	gdi32.NewProc("SetMapMode").Call(dc, 8)
	gdi32.NewProc("SetWindowExtEx").Call(dc, 1000, 1000, 0)
	gdi32.NewProc("SetViewportExtEx").Call(dc, uintptr(px(1000)), uintptr(px(1000)), 0)
	drawBrandMark(dc)
	fill(dc, nativeRect{32, 105, 618, 659}, cardBrush)
	fill(dc, nativeRect{640, 105, 950, 659}, cardBrush)
	drawArtwork(dc, nativeRect{640, 105, 950, 455})
	sceneRect(dc, 0x44372B, nativeRect{32, 105, 618, 106})
	sceneRect(dc, 0x44372B, nativeRect{640, 455, 950, 456})
	sceneRect(dc, 0x41372E, nativeRect{666, 566, 924, 567})
	if busy {
		rail := nativeRect{55, int32(homeActionY + 107), 595, int32(homeActionY + 112)}
		fill(dc, rail, editBrush)
		amount := int32(float64(rail.Right-rail.Left) * progressShown / 5)
		if amount > 0 {
			fill(dc, nativeRect{rail.Left, rail.Top, rail.Left + amount, rail.Bottom}, accentBrush)
		}
	}
	if activeIssue.title != "" {
		sceneRect(dc, 0x6B80EA, nativeRect{49, int32(homeActionY + 126), 53, int32(homeActionY + 190)})
		var invalid nativeRect
		switch activeIssue.action {
		case editAddressAction:
			invalid = nativeRect{53, 258, 462, 298}
		case editPasswordAction:
			invalid = nativeRect{321, 331, 597, 371}
		case editNicknameAction:
			y := 264
			if preferences.PlayMode == "friend" {
				y = 331
			}
			invalid = nativeRect{53, int32(y), 309, int32(y + 40)}
		}
		if invalid.Right > 0 {
			line := brush(0x6B80EA)
			user32.NewProc("FrameRect").Call(dc, uintptr(unsafe.Pointer(&invalid)), line)
			gdi32.NewProc("DeleteObject").Call(line)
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

func drawBrandMark(dc uintptr) {
	scenePolygon(dc, colorAccent, point{56, 28}, point{78, 40}, point{78, 65}, point{56, 77}, point{34, 65}, point{34, 40})
	scenePolygon(dc, colorBackground, point{56, 31}, point{75, 42}, point{75, 63}, point{56, 74}, point{37, 63}, point{37, 42})
	drawLabel(dc, "Z", nativeRect{36, 33, 76, 70}, colorAccent, brandFont, 0x25)
}

func repaintWorldScene() {
	key := artworkKey()
	if lastArtwork == key {
		return
	}
	lastArtwork = key
	r := nativeRect{int32(px(640)), int32(px(105)), int32(px(950)), int32(px(456))}
	user32.NewProc("InvalidateRect").Call(hwnd, uintptr(unsafe.Pointer(&r)), 0)
}

func drawThemedButton(d *drawInfo) {
	if !themedButtons[d.Window] {
		return
	}
	selected := d.Window == playButton || (d.Window == ownModeButton && preferences.PlayMode != "friend") || (d.Window == friendModeButton && preferences.PlayMode == "friend")
	if panel != 0 {
		tab, _, _ := user32.NewProc("GetDlgItem").Call(panel, uintptr(tabFirstID+settingsPage))
		selected = selected || d.Window == tab
		if d.ID >= graphicsPresetFirstID && d.ID < graphicsAdvancedID && graphicsField != 0 {
			value, _, _ := sendMessage.Call(graphicsField, 0x147, 0, 0)
			selected = selected || uintptr(d.ID-graphicsPresetFirstID) == value
		}
	}
	bg, fg := editBrush, uintptr(colorText)
	if selected {
		bg, fg = accentBrush, colorBackground
	}
	if d.State&4 != 0 {
		bg, fg = cardBrush, colorMuted
	}
	fill(d.DC, d.Rect, bg)
	if !selected {
		sceneRect(d.DC, 0x45392E, nativeRect{d.Rect.Left, d.Rect.Bottom - 1, d.Rect.Right, d.Rect.Bottom})
	}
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
		parent, _, _ := user32.NewProc("GetParent").Call(l)
		if parent == panel && panel != 0 {
			var bounds nativeRect
			user32.NewProc("GetWindowRect").Call(l, uintptr(unsafe.Pointer(&bounds)))
			pos := point{bounds.Left, bounds.Top}
			user32.NewProc("ScreenToClient").Call(panel, uintptr(unsafe.Pointer(&pos)))
			if int(pos.X) < px(192) {
				gdi32.NewProc("SetBkColor").Call(w, colorCard)
				return cardBrush, true
			}
		}
		return backgroundBrush, true
	}
	return 0, false
}
