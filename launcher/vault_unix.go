//go:build !windows

package main

import (
	"crypto/aes"
	"crypto/cipher"
	"crypto/rand"
	"errors"
	"os"
	"path/filepath"
)

func vaultCipher(root string) (cipher.AEAD, error) {
	file := filepath.Join(root, ".credential.key")
	key, e := os.ReadFile(file)
	if os.IsNotExist(e) {
		key = make([]byte, 32)
		if _, e = rand.Read(key); e != nil {
			return nil, e
		}
		f, e := os.OpenFile(file, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
		if e != nil {
			return nil, e
		}
		_, e = f.Write(key)
		f.Close()
		if e != nil {
			return nil, e
		}
	} else if e != nil {
		return nil, e
	}
	block, e := aes.NewCipher(key)
	if e != nil {
		return nil, e
	}
	return cipher.NewGCM(block)
}
func protectLocal(data []byte, root string) ([]byte, error) {
	c, e := vaultCipher(root)
	if e != nil {
		return nil, e
	}
	nonce := make([]byte, c.NonceSize())
	if _, e = rand.Read(nonce); e != nil {
		return nil, e
	}
	return c.Seal(nonce, nonce, data, nil), nil
}
func unprotectLocal(data []byte, root string) ([]byte, error) {
	c, e := vaultCipher(root)
	if e != nil {
		return nil, e
	}
	if len(data) < c.NonceSize() {
		return nil, errors.New("Неверные данные входа")
	}
	return c.Open(nil, data[:c.NonceSize()], data[c.NonceSize():], nil)
}
