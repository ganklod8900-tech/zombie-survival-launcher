package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"sync/atomic"
	"time"
)

const downloadMax int64 = 150 << 20

var downloadLimit atomic.Int64

type downloadProgressKey struct{}

func withDownloadProgress(ctx context.Context, report func(int)) context.Context {
	return context.WithValue(ctx, downloadProgressKey{}, report)
}

type partialMeta struct {
	URL  string `json:"url"`
	SHA  string `json:"sha256"`
	ETag string `json:"etag"`
}

func savePartialMeta(file string, m partialMeta) error {
	b, e := json.Marshal(m)
	if e != nil {
		return e
	}
	tmp, e := os.CreateTemp(filepath.Dir(file), "meta-*.tmp")
	if e != nil {
		return e
	}
	defer os.Remove(tmp.Name())
	_, e = tmp.Write(b)
	if e == nil {
		e = tmp.Sync()
	}
	ce := tmp.Close()
	if e == nil {
		e = ce
	}
	if e != nil {
		return e
	}
	return replaceFile(tmp.Name(), file)
}
func parseRange(value string, offset int64) (int64, int64, error) {
	m := regexp.MustCompile(`^bytes ([0-9]+)-([0-9]+)/([0-9]+)$`).FindStringSubmatch(value)
	if m == nil {
		return 0, 0, errors.New("Неверный Content-Range")
	}
	start, e1 := strconv.ParseInt(m[1], 10, 64)
	end, e2 := strconv.ParseInt(m[2], 10, 64)
	total, e3 := strconv.ParseInt(m[3], 10, 64)
	if e1 != nil || e2 != nil || e3 != nil || start != offset || end < start || total <= end || total > downloadMax {
		return 0, 0, errors.New("Неверные границы продолжения загрузки")
	}
	return total, end - start + 1, nil
}
func download(ctx context.Context, url, digest, destination string, progress func(string)) error {
	return downloadWithLimit(ctx, url, digest, destination, downloadLimit.Load(), progress)
}
func downloadWithLimit(ctx context.Context, url, digest, destination string, limit int64, progress func(string)) error {
	report, _ := ctx.Value(downloadProgressKey{}).(func(int))
	if h, e := hashFile(destination); e == nil && h == digest {
		return nil
	}
	if !strings.HasPrefix(url, "https://") {
		return errors.New("Загрузка разрешена только по HTTPS")
	}
	decoded, e := hex.DecodeString(digest)
	if e != nil || len(decoded) != 32 {
		return errors.New("Неверная контрольная сумма")
	}
	if e = os.MkdirAll(filepath.Dir(destination), 0700); e != nil {
		return e
	}
	part := destination + ".partial"
	metaFile := part + ".json"
	reset := func() { os.Remove(part); os.Remove(metaFile) }
	var meta partialMeta
	b, me := os.ReadFile(metaFile)
	if me != nil || json.Unmarshal(b, &meta) != nil || meta.URL != url || meta.SHA != digest {
		reset()
		meta = partialMeta{URL: url, SHA: digest}
	}
	client := http.Client{Timeout: 10 * time.Minute, CheckRedirect: func(r *http.Request, via []*http.Request) error {
		if r.URL.Scheme != "https" || len(via) > 10 {
			return errors.New("Недопустимое перенаправление")
		}
		return nil
	}}
	for attempt := 0; attempt < 2; attempt++ {
		var offset int64
		if info, e := os.Stat(part); e == nil {
			offset = info.Size()
		}
		if offset < 0 || offset > downloadMax {
			reset()
			offset = 0
		}
		request, e := http.NewRequestWithContext(ctx, "GET", url, nil)
		if e != nil {
			return e
		}
		request.Header.Set("User-Agent", "ZS-Coop-Launcher/"+launcherVersion)
		if strings.HasPrefix(url, "https://assets.open.mp/") {
			request.Header.Set("User-Agent", "Mozilla/5.0 ZS-Coop-Launcher/"+launcherVersion)
		}
		request.Header.Set("Accept-Encoding", "identity")
		if offset > 0 {
			request.Header.Set("Range", fmt.Sprintf("bytes=%d-", offset))
			if meta.ETag != "" && !strings.HasPrefix(meta.ETag, "W/") {
				request.Header.Set("If-Range", meta.ETag)
			}
		}
		response, e := client.Do(request)
		if e != nil {
			return e
		}
		if response.StatusCode == 416 && offset > 0 {
			response.Body.Close()
			if h, e := hashFile(part); e == nil && h == digest {
				if e = replaceFile(part, destination); e != nil {
					return e
				}
				os.Remove(metaFile)
				return nil
			}
			reset()
			continue
		}
		total := response.ContentLength
		appendMode := false
		if response.StatusCode == 206 {
			var length int64
			total, length, e = parseRange(response.Header.Get("Content-Range"), offset)
			if e != nil || (response.ContentLength >= 0 && response.ContentLength != length) {
				response.Body.Close()
				return errors.New("Сервер неверно продолжил загрузку")
			}
			appendMode = true
		} else if response.StatusCode == 200 {
			offset = 0
		} else {
			response.Body.Close()
			return fmt.Errorf("Сервер загрузки: HTTP %d", response.StatusCode)
		}
		if total > downloadMax {
			response.Body.Close()
			return errors.New("Файл превышает лимит 150 МБ")
		}
		if report != nil && total > 0 {
			report(int(offset * 100 / total))
		}
		if total > offset {
			if e := checkFreeSpace(filepath.Dir(destination), uint64(total-offset)); e != nil {
				response.Body.Close()
				return e
			}
		}
		meta = partialMeta{URL: url, SHA: digest, ETag: response.Header.Get("ETag")}
		if e = savePartialMeta(metaFile, meta); e != nil {
			response.Body.Close()
			return e
		}
		hash := sha256.New()
		if appendMode && offset > 0 {
			previous, e := os.Open(part)
			if e != nil {
				response.Body.Close()
				return e
			}
			n, e := io.Copy(hash, io.LimitReader(previous, offset+1))
			previous.Close()
			if e != nil || n != offset {
				response.Body.Close()
				reset()
				continue
			}
		}
		flags := os.O_CREATE | os.O_WRONLY | os.O_TRUNC
		if appendMode {
			flags = os.O_CREATE | os.O_WRONLY | os.O_APPEND
		}
		file, e := os.OpenFile(part, flags, 0600)
		if e != nil {
			response.Body.Close()
			return e
		}
		started := time.Now()
		last := started
		received := int64(0)
		if offset > 0 {
			progress(fmt.Sprintf("Продолжение загрузки с %.1f МБ", float64(offset)/(1<<20)))
		}
		var readErr error
		buffer := make([]byte, 64*1024)
		for {
			n, re := response.Body.Read(buffer)
			if n > 0 {
				if offset+received+int64(n) > downloadMax {
					readErr = errors.New("Файл превышает лимит 150 МБ")
					break
				}
				if _, e = file.Write(buffer[:n]); e != nil {
					readErr = e
					break
				}
				hash.Write(buffer[:n])
				received += int64(n)
				if limit > 0 {
					wait := time.Duration(float64(received)/float64(limit)*float64(time.Second)) - time.Since(started)
					if wait > 0 {
						timer := time.NewTimer(wait)
						select {
						case <-ctx.Done():
							timer.Stop()
							readErr = ctx.Err()
						case <-timer.C:
						}
						if readErr != nil {
							break
						}
					}
				}
				if time.Since(last) >= 500*time.Millisecond {
					done := offset + received
					rate := float64(received) / time.Since(started).Seconds()
					if total > 0 {
						if report != nil {
							report(int(done * 100 / total))
						}
						remaining := total - done
						if remaining < 0 {
							remaining = 0
						}
						eta := 0
						if rate > 0 {
							eta = int(float64(remaining) / rate)
						}
						progress(fmt.Sprintf("%.1f / %.1f МБ (%d%%), %.1f МБ/с, осталось ~%d с", float64(done)/(1<<20), float64(total)/(1<<20), done*100/total, rate/(1<<20), eta))
					} else {
						progress(fmt.Sprintf("Загружено %.1f МБ; полный размер не указан", float64(done)/(1<<20)))
					}
					last = time.Now()
				}
			}
			if re == io.EOF {
				break
			}
			if re != nil {
				readErr = re
				break
			}
			if e = ctx.Err(); e != nil {
				readErr = e
				break
			}
		}
		response.Body.Close()
		syncErr := file.Sync()
		closeErr := file.Close()
		if readErr != nil {
			return readErr
		}
		if syncErr != nil {
			return syncErr
		}
		if closeErr != nil {
			return closeErr
		}
		if total >= 0 && offset+received != total {
			return io.ErrUnexpectedEOF
		}
		if hex.EncodeToString(hash.Sum(nil)) != digest {
			reset()
			return errors.New("SHA-256 не совпал. Прежний проверенный файл сохранён")
		}
		if e = replaceFile(part, destination); e != nil {
			return e
		}
		os.Remove(metaFile)
		if report != nil {
			report(100)
		}
		return nil
	}
	return errors.New("Не удалось возобновить загрузку; повтори попытку")
}
