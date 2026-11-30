The server creates survival.sqlite here. Do not copy a live SQLite file alone:
use manage.py backup (includes WAL consistently via SQLite Backup API).
Never put selftest.flag, restartcheck.flag crashcheck.flag or migrationcheck.flag in a live server.
No player credentials or live saves are distributed in this package.
