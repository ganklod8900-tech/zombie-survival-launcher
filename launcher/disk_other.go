//go:build !windows

package main

func checkFreeSpace(string, uint64) error { return nil }
