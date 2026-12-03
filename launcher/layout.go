package main

import "math"

const homeWindowWidth = 1000
const homeWindowHeight = 710

func fitLayout(dpi, width, height int) float64 {
	scale := float64(dpi) / 96
	if width <= 0 || height <= 0 {
		return scale
	}
	return math.Min(scale, math.Min(float64(width-24)/homeWindowWidth, float64(height-16)/homeWindowHeight))
}
