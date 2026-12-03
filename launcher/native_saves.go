package main

import (
	"context"
	"crypto/rand"
	"crypto/sha256"
	"database/sql"
	_ "embed"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	_ "modernc.org/sqlite"
	"net/url"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"time"
)

//go:embed assets/schema.sql
var nativeSchema string

const nativeSchemaVersion = 5

func savePath(root string) string { return filepath.Join(root, "scriptfiles", "survival.sqlite") }
func randomHex(n int) (string, error) {
	b := make([]byte, n)
	_, e := rand.Read(b)
	return hex.EncodeToString(b), e
}
func atomicWrite(file string, b []byte) error {
	if e := os.MkdirAll(filepath.Dir(file), 0700); e != nil {
		return e
	}
	f, e := os.CreateTemp(filepath.Dir(file), ".zs-write-*")
	if e != nil {
		return e
	}
	defer os.Remove(f.Name())
	if e = f.Chmod(0600); e == nil {
		_, e = f.Write(b)
	}
	if e == nil {
		e = f.Sync()
	}
	if ce := f.Close(); e == nil {
		e = ce
	}
	if e != nil {
		return e
	}
	return replaceFile(f.Name(), file)
}
func openSave(ctx context.Context, file string, readOnly bool) (*sql.DB, error) {
	absolute, e := filepath.Abs(file)
	if e != nil {
		return nil, e
	}
	if !readOnly {
		if e = os.MkdirAll(filepath.Dir(absolute), 0700); e != nil {
			return nil, e
		}
	}
	uriPath := filepath.ToSlash(absolute)
	if len(uriPath) > 1 && uriPath[1] == ':' {
		uriPath = "/" + uriPath
	}
	u := url.URL{Scheme: "file", Path: uriPath}
	q := u.Query()
	if readOnly {
		q.Set("mode", "ro")
	}
	q.Add("_pragma", "busy_timeout(5000)")
	q.Add("_pragma", "foreign_keys(1)")
	u.RawQuery = q.Encode()
	db, e := sql.Open("sqlite", u.String())
	if e != nil {
		return nil, e
	}
	db.SetMaxOpenConns(1)
	if e = db.PingContext(ctx); e != nil {
		db.Close()
		return nil, e
	}
	if !readOnly {
		_, e = db.ExecContext(ctx, "PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;")
		if e != nil {
			db.Close()
			return nil, e
		}
	}
	return db, nil
}
func checkSaveDB(ctx context.Context, db *sql.DB) error {
	rows, e := db.QueryContext(ctx, "PRAGMA integrity_check;")
	if e != nil {
		return e
	}
	count := 0
	for rows.Next() {
		var state string
		if e = rows.Scan(&state); e != nil {
			rows.Close()
			return e
		}
		count++
		if state != "ok" {
			rows.Close()
			return errors.New("База повреждена; восстанови резервную копию")
		}
	}
	e = rows.Err()
	rows.Close()
	if e != nil {
		return e
	}
	if count != 1 {
		return errors.New("Не удалось проверить сохранение")
	}
	rows, e = db.QueryContext(ctx, "PRAGMA foreign_key_check;")
	if e != nil {
		return e
	}
	broken := rows.Next()
	e = rows.Err()
	rows.Close()
	if e != nil {
		return e
	}
	if broken {
		return errors.New("Нарушены связи данных сохранения")
	}
	var version int
	if e = db.QueryRowContext(ctx, "PRAGMA user_version;").Scan(&version); e != nil {
		return e
	}
	if version < 1 || version > nativeSchemaVersion {
		return fmt.Errorf("Неподдерживаемая схема сохранения %d", version)
	}
	var extensionTables int
	if e = db.QueryRowContext(ctx, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name='lws_meta';").Scan(&extensionTables); e != nil {
		return e
	}
	if extensionTables > 0 {
		var extension int
		if e = db.QueryRowContext(ctx, "SELECT version FROM lws_meta WHERE id=1;").Scan(&extension); e != nil {
			return e
		}
		if extension != 1 {
			return fmt.Errorf("Неподдерживаемая версия живого мира %d", extension)
		}
	}
	return nil
}
func checkSave(ctx context.Context, file string) error {
	db, e := openSave(ctx, file, true)
	if e != nil {
		return e
	}
	defer db.Close()
	return checkSaveDB(ctx, db)
}
func backupSave(ctx context.Context, file, directory string) (string, error) {
	return backupSaveKind(ctx, file, directory, "auto")
}
func backupSaveKind(ctx context.Context, file, directory, kind string) (string, error) {
	if e := os.MkdirAll(directory, 0700); e != nil {
		return "", e
	}
	stamp := time.Now().UTC().Format("20060102T150405.000000000")
	target := filepath.Join(directory, "survival-"+stamp+".sqlite")
	temp := target + ".partial"
	defer os.Remove(temp)
	db, e := openSave(ctx, file, true)
	if e != nil {
		return "", e
	}
	_, e = db.ExecContext(ctx, "VACUUM INTO ?;", temp)
	ce := db.Close()
	if e == nil {
		e = ce
	}
	if e != nil {
		return "", e
	}
	if e = checkSave(ctx, temp); e != nil {
		return "", e
	}
	f, e := os.OpenFile(temp, os.O_RDWR, 0600)
	if e != nil {
		return "", e
	}
	e = f.Sync()
	f.Close()
	if e != nil {
		return "", e
	}
	if e = replaceFile(temp, target); e != nil {
		return "", e
	}
	_ = os.Chmod(target, 0600)
	_ = atomicWrite(target+".source", []byte(kind))
	entries, _ := filepath.Glob(filepath.Join(directory, "survival-*.sqlite"))
	sort.Strings(entries)
	if len(entries) > 12 {
		for _, old := range entries[:len(entries)-12] {
			_ = os.Remove(old)
			_ = os.Remove(old + ".source")
		}
	}
	return target, nil
}
func initializeSave(ctx context.Context, root string) error {
	file := savePath(root)
	if _, e := os.Stat(filepath.Join(root, "scriptfiles", "restore.pending")); e == nil {
		return errors.New("Восстановление не завершено. Повтори восстановление из проверенной копии")
	}
	db, e := openSave(ctx, file, false)
	if e != nil {
		return e
	}
	var version int
	e = db.QueryRowContext(ctx, "PRAGMA user_version;").Scan(&version)
	if e != nil {
		db.Close()
		return e
	}
	if version > nativeSchemaVersion {
		db.Close()
		return errors.New("Сохранение создано более новой версией; обнови лаунчер")
	}
	if version > 0 {
		if e = checkSaveDB(ctx, db); e != nil {
			db.Close()
			return e
		}
	}
	var extensions int
	if e = db.QueryRowContext(ctx, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN('lws_meta','road_vehicle_slots','roadside_caches','field_intro','field_discovery','field_jobs','field_job_completions','camp_security','night_convoy','field_observations','field_signals','field_display','field_incident_claim','vehicle_role_keys','vehicle_fieldwork','vehicle_spares','vehicle_fleets','vehicle_expeditions','trace_vehicle_spares','workshop_parts','workshop_presets','workshop_salvage','workshop_trials');").Scan(&extensions); e != nil {
		db.Close()
		return e
	}
	db.Close()
	if version > 0 && (version < nativeSchemaVersion || extensions < 23) {
		if _, e = backupSave(ctx, file, filepath.Join(root, "scriptfiles", "before-migration")); e != nil {
			return e
		}
	}
	db, e = openSave(ctx, file, false)
	if e != nil {
		return e
	}
	defer db.Close()
	tx, e := db.BeginTx(ctx, nil)
	if e != nil {
		return e
	}
	defer tx.Rollback()
	if _, e = tx.ExecContext(ctx, nativeSchema); e != nil {
		return e
	}
	if e = tx.Commit(); e != nil {
		return e
	}
	_ = os.Chmod(file, 0600)
	return checkSaveDB(ctx, db)
}
func restoreSave(ctx context.Context, root, source string) error {
	file := savePath(root)
	a, e := filepath.Abs(source)
	if e != nil {
		return e
	}
	b, e := filepath.Abs(file)
	if e != nil {
		return e
	}
	if strings.EqualFold(a, b) {
		return errors.New("Выбери резервную копию, а не текущую базу")
	}
	if e = checkSave(ctx, source); e != nil {
		return e
	}
	lock, e := acquireHostLock(file)
	if e != nil {
		return e
	}
	defer lock.Close()
	stageDir, e := os.MkdirTemp(filepath.Dir(file), ".restore-*")
	if e != nil {
		return e
	}
	defer os.RemoveAll(stageDir)
	prepared, e := backupSave(ctx, source, stageDir)
	if e != nil {
		return e
	}
	if _, e = os.Stat(file); e == nil {
		_, _ = backupSave(ctx, file, filepath.Join(root, "scriptfiles", "before-restore"))
	}
	pending := filepath.Join(root, "scriptfiles", "restore.pending")
	if e = atomicWrite(pending, []byte("Native restore in progress; original database and WAL retained.\n")); e != nil {
		return e
	}
	raw := filepath.Join(root, "scriptfiles", "before-restore", "raw-"+time.Now().UTC().Format("20060102T150405.000000000"))
	if e = os.MkdirAll(raw, 0700); e != nil {
		return e
	}
	for _, suffix := range []string{"", "-wal", "-shm"} {
		old := file + suffix
		if _, se := os.Stat(old); se == nil {
			if e = os.Rename(old, filepath.Join(raw, filepath.Base(old))); e != nil {
				return e
			}
		}
	}
	if e = replaceFile(prepared, file); e != nil {
		return e
	}
	if e = checkSave(ctx, file); e != nil {
		return e
	}
	return os.Remove(pending)
}

type HostIdentity struct {
	ID      string `json:"id"`
	Version string `json:"version"`
}

func hostIdentity(root string) (HostIdentity, error) {
	var id HostIdentity
	b, e := os.ReadFile(filepath.Join(root, ".zs-host.json"))
	if e != nil {
		return id, e
	}
	e = json.Unmarshal(b, &id)
	if e != nil {
		return id, e
	}
	if len(id.ID) != 64 {
		return id, errors.New("Неверная идентификация сервера")
	}
	return id, nil
}

type LocalCredential struct {
	Nickname string `json:"nickname"`
	Token    string `json:"token"`
}
type credentialVault map[string]LocalCredential

func loadVault(root string) (credentialVault, error) {
	file := filepath.Join(root, ".zs-credentials.dat")
	b, e := os.ReadFile(file)
	if os.IsNotExist(e) {
		return credentialVault{}, nil
	}
	if e != nil {
		return nil, e
	}
	raw, e := unprotectLocal(b, root)
	if e != nil {
		return nil, errors.New("Не удалось открыть локальные данные входа под этой учётной записью Windows")
	}
	var out credentialVault
	e = json.Unmarshal(raw, &out)
	if out == nil && e == nil {
		out = credentialVault{}
	}
	return out, e
}
func storeVault(root string, v credentialVault) error {
	raw, e := json.Marshal(v)
	if e != nil {
		return e
	}
	b, e := protectLocal(raw, root)
	if e != nil {
		return e
	}
	return atomicWrite(filepath.Join(root, ".zs-credentials.dat"), b)
}

var accountNameRE = regexp.MustCompile(`^[A-Za-z0-9_]{3,24}$`)

func localAccount(ctx context.Context, root, name string, reset bool) (LocalCredential, error) {
	var empty LocalCredential
	if !accountNameRE.MatchString(name) {
		return empty, errors.New("Ник: 3–24 латинских буквы, цифры или _")
	}
	vault, e := loadVault(root)
	if e != nil {
		return empty, e
	}
	db, e := openSave(ctx, savePath(root), true)
	if e != nil {
		return empty, e
	}
	var salt, expected string
	e = db.QueryRowContext(ctx, "SELECT salt,token_hash FROM accounts WHERE name=?;", name).Scan(&salt, &expected)
	db.Close()
	key := strings.ToLower(name)
	if e == nil && !reset {
		if saved, ok := vault[key]; ok {
			sum := sha256.Sum256([]byte(saved.Token + salt))
			if strings.EqualFold(hex.EncodeToString(sum[:]), expected) {
				return saved, nil
			}
		}
		return empty, errors.New("Этот аккаунт уже существует. Для нового токена нажми «Сбросить токен» при остановленном сервере")
	}
	if e != nil && !errors.Is(e, sql.ErrNoRows) {
		return empty, e
	}
	if reset && errors.Is(e, sql.ErrNoRows) {
		return empty, errors.New("Аккаунт не найден")
	}
	lock, e := acquireHostLock(savePath(root))
	if e != nil {
		return empty, e
	}
	defer lock.Close()
	db, e = openSave(ctx, savePath(root), false)
	if e != nil {
		return empty, e
	}
	defer db.Close()
	token, e := randomHex(32)
	if e != nil {
		return empty, e
	}
	salt, e = randomHex(16)
	if e != nil {
		return empty, e
	}
	digest := sha256.Sum256([]byte(token + salt))
	hash := strings.ToUpper(hex.EncodeToString(digest[:]))
	tx, e := db.BeginTx(ctx, nil)
	if e != nil {
		return empty, e
	}
	defer tx.Rollback()
	var id int64
	if reset {
		res, e := tx.ExecContext(ctx, "UPDATE accounts SET salt=?,token_hash=? WHERE name=?;", salt, hash, name)
		if e != nil {
			return empty, e
		}
		n, _ := res.RowsAffected()
		if n != 1 {
			return empty, errors.New("Аккаунт не найден")
		}
	} else {
		res, e := tx.ExecContext(ctx, "INSERT INTO accounts(name,salt,token_hash) VALUES(?,?,?);", name, salt, hash)
		if e != nil {
			return empty, errors.New("Ник уже занят или достигнут лимит 10 аккаунтов")
		}
		id, e = res.LastInsertId()
		if e != nil {
			return empty, e
		}
		for _, q := range []string{"INSERT INTO characters(account_id) VALUES(?);", "INSERT INTO character_wounds(account_id) VALUES(?);", "INSERT INTO character_coop(account_id) VALUES(?);"} {
			if _, e = tx.ExecContext(ctx, q, id); e != nil {
				return empty, e
			}
		}
		for _, item := range [][2]int{{0, 2}, {1, 2}, {2, 1}, {4, 1}, {5, 3}, {6, 3}, {7, 2}, {8, 1}} {
			if _, e = tx.ExecContext(ctx, "INSERT INTO inventory VALUES(?,?,?);", id, item[0], item[1]); e != nil {
				return empty, e
			}
		}
		if _, e = tx.ExecContext(ctx, "INSERT INTO weapons VALUES(?,2,22,34);", id); e != nil {
			return empty, e
		}
	}
	result := LocalCredential{Nickname: name, Token: token}
	vault[key] = result
	if e = storeVault(root, vault); e != nil {
		return empty, e
	}
	if e = tx.Commit(); e != nil {
		return empty, e
	}
	return result, nil
}
func hostPassword(root string) (string, error) {
	b, e := os.ReadFile(filepath.Join(root, "config.json"))
	if e != nil {
		return "", e
	}
	var config map[string]json.RawMessage
	if e = json.Unmarshal(b, &config); e != nil {
		return "", e
	}
	var password string
	e = json.Unmarshal(config["password"], &password)
	return password, e
}
func configureHost(root string, port int, friends bool) error {
	if port < 1 || port > 65535 {
		return errors.New("Неверный порт")
	}
	b, e := os.ReadFile(filepath.Join(root, "config.json"))
	if e != nil {
		return e
	}
	var c map[string]any
	if e = json.Unmarshal(b, &c); e != nil {
		return e
	}
	n, ok := c["network"].(map[string]any)
	if !ok {
		n = map[string]any{}
	}
	// The official launcher uses the 0.3.7 base protocol, including with
	// open.mp encryption. With artwork enabled, false restricts admission to DL.
	// Apply this to existing hosts as well as freshly installed config files.
	n["allow_037_clients"] = true
	n["port"] = port
	n["bind"] = "127.0.0.1"
	if friends {
		n["bind"] = "0.0.0.0"
	}
	c["network"] = n
	c["enable_query"] = true // Required to verify the live endpoint before connecting.
	// This gamemode uses stock GTA models, not downloadable 0.3.DL artwork.
	artwork, ok := c["artwork"].(map[string]any)
	if !ok {
		artwork = map[string]any{}
	}
	artwork["enable"] = false
	c["artwork"] = artwork
	password, _ := c["password"].(string)
	if password == "" {
		raw := make([]byte, 18)
		if _, e = rand.Read(raw); e != nil {
			return e
		}
		c["password"] = base64.RawURLEncoding.EncodeToString(raw)
	}
	b, e = json.MarshalIndent(c, "", "  ")
	if e != nil {
		return e
	}
	return atomicWrite(filepath.Join(root, "config.json"), append(b, '\n'))
}

func hostAllowsFriends(root string) bool {
	b, e := os.ReadFile(filepath.Join(root, "config.json"))
	if e != nil {
		return false
	}
	var config struct {
		Network struct {
			Bind string `json:"bind"`
		} `json:"network"`
	}
	if json.Unmarshal(b, &config) != nil {
		return false
	}
	return config.Network.Bind == "0.0.0.0"
}

func currentHostConfig(root, port string) error {
	b, e := os.ReadFile(filepath.Join(root, "config.json"))
	if e != nil {
		return e
	}
	var c struct {
		Artwork struct {
			Enable bool `json:"enable"`
		} `json:"artwork"`
		Network struct {
			Port  int  `json:"port"`
			Allow bool `json:"allow_037_clients"`
		} `json:"network"`
	}
	if e = json.Unmarshal(b, &c); e != nil {
		return e
	}
	if c.Artwork.Enable || !c.Network.Allow || fmt.Sprint(c.Network.Port) != port {
		return errors.New("Настройка совместимости или порт требуют обновления")
	}
	identity, e := hostIdentity(root)
	if e != nil {
		return e
	}
	if identity.Version != launcherVersion {
		return errors.New("Работающий мир подготовлен другим лаунчером")
	}
	return nil
}

// Called only for the local host account during offline preparation, never invitations.
func grantLocalWorldEditor(ctx context.Context, root, nickname string) error {
	db, e := openSave(ctx, savePath(root), false)
	if e != nil {
		return e
	}
	defer db.Close()
	if _, e = db.ExecContext(ctx, "INSERT OR IGNORE INTO lws_editors(account_id) SELECT id FROM accounts WHERE name=?;", nickname); e != nil {
		return e
	}
	var count int
	if e = db.QueryRowContext(ctx, "SELECT count(*) FROM lws_editors JOIN accounts ON accounts.id=lws_editors.account_id WHERE name=?;", nickname).Scan(&count); e != nil {
		return e
	}
	if count != 1 {
		return errors.New("Не найден аккаунт хозяина мира")
	}
	return nil
}

func exportSaveCopy(ctx context.Context, source, destination string) error {
	if err := checkSave(ctx, source); err != nil {
		return err
	}
	input, err := os.Open(source)
	if err != nil {
		return err
	}
	defer input.Close()
	info, err := input.Stat()
	if err != nil {
		return err
	}
	if dst, err := os.Stat(destination); err == nil && os.SameFile(info, dst) {
		return errors.New("Выбери другой файл для экспорта")
	}
	temp, err := os.CreateTemp(filepath.Dir(destination), "zs-backup-*.tmp")
	if err != nil {
		return err
	}
	defer os.Remove(temp.Name())
	_, err = io.Copy(temp, contextReader{ctx, input})
	if err == nil {
		err = temp.Sync()
	}
	if closeErr := temp.Close(); err == nil {
		err = closeErr
	}
	if err != nil {
		return err
	}
	return replaceFile(temp.Name(), destination)
}
