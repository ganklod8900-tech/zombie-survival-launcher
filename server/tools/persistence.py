from __future__ import annotations
import contextlib, datetime, hashlib, os, secrets, sqlite3, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
DB=ROOT/'scriptfiles/survival.sqlite'

def connect(path=DB):
    path=Path(path); path.parent.mkdir(parents=True,exist_ok=True)
    c=sqlite3.connect(path,timeout=5)
    c.execute('PRAGMA foreign_keys=ON'); c.execute('PRAGMA busy_timeout=5000')
    c.execute('PRAGMA journal_mode=WAL'); c.execute('PRAGMA synchronous=FULL')
    return c

def initialize(path=DB,lock_held=False):
    c=connect(path)
    try:
        version=c.execute('PRAGMA user_version').fetchone()[0]
        if version>5: raise ValueError(f'Unsupported future schema {version}; do not downgrade')
        if version in (1,2,3,4) and not lock_held:
            c.close()
            with server_lock(path): return initialize(path,lock_held=True)
        if version in (1,2,3,4): backup(path,directory=Path(path).parent/'before-migration',retain=12)
        c.executescript('BEGIN IMMEDIATE;\n'+(ROOT/'schema.sql').read_text()+'\nCOMMIT;')
        check_connection(c)
    finally: c.close()
    try: Path(path).chmod(0o600)
    except OSError: pass

def check_connection(c):
    result=c.execute('PRAGMA integrity_check').fetchall()
    if result!=[('ok',)]: raise ValueError(f'Database integrity: {result}')
    if c.execute('PRAGMA foreign_key_check').fetchall(): raise ValueError('Broken foreign keys')
    if c.execute('PRAGMA user_version').fetchone()[0] not in (1,2,3,4,5): raise ValueError('Unsupported schema')

def check(path=DB):
    c=sqlite3.connect(Path(path).resolve().as_uri()+'?mode=ro',uri=True)
    try: check_connection(c)
    finally: c.close()

def add_player(name,path=DB):
    import re
    if not re.fullmatch(r'[A-Za-z0-9_]{3,24}',name): raise ValueError('Use 3-24 letters, digits or underscore')
    initialize(path)
    token=secrets.token_hex(32); salt=secrets.token_hex(16)
    digest=hashlib.sha256((token+salt).encode('ascii')).hexdigest().upper()
    c=connect(path)
    try:
        with c:
            c.execute('BEGIN IMMEDIATE')
            row=c.execute('INSERT INTO accounts(name,salt,token_hash) VALUES(?,?,?)',(name,salt,digest))
            account=row.lastrowid
            c.execute('INSERT INTO characters(account_id) VALUES(?)',(account,))
            c.execute('INSERT INTO character_wounds(account_id) VALUES(?)',(account,))
            c.executemany('INSERT INTO inventory VALUES(?,?,?)',[(account,item,qty) for item,qty in [(0,2),(1,2),(2,1),(4,1),(5,3),(6,3),(7,2),(8,1)]])
            c.execute('INSERT INTO weapons VALUES(?,?,?,?)',(account,2,22,34))
    finally: c.close()
    return account,token

def backup(path=DB,directory=None,retain=12):
    path=Path(path); directory=Path(directory or path.parent/'backups'); directory.mkdir(parents=True,exist_ok=True)
    stamp=datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%S')
    target=directory/f'survival-{stamp}-{time.time_ns()%1000000000:09d}.sqlite'
    temporary=target.with_suffix('.partial')
    src=sqlite3.connect(path.resolve().as_uri()+'?mode=ro',uri=True,timeout=5)
    dest=sqlite3.connect(temporary)
    try:
        src.backup(dest,pages=128,sleep=0.01)
        check_connection(dest)
        dest.commit()
    finally: src.close(); dest.close()
    os.replace(temporary,target)
    try: target.chmod(0o600)
    except OSError: pass
    for old in sorted(directory.glob('survival-*.sqlite'))[:-retain]: old.unlink()
    return target

@contextlib.contextmanager
def server_lock(path=DB):
    lock=Path(path).with_suffix('.server.lock'); lock.parent.mkdir(parents=True,exist_ok=True)
    handle=lock.open('a+b')
    if lock.stat().st_size==0: handle.write(b'0'); handle.flush()
    try:
        handle.seek(0)
        if os.name=='nt':
            import msvcrt
            msvcrt.locking(handle.fileno(),msvcrt.LK_NBLCK,1)
        else:
            import fcntl
            fcntl.flock(handle.fileno(),fcntl.LOCK_EX|fcntl.LOCK_NB)
    except OSError:
        handle.close(); raise RuntimeError('Server or restore is already running') from None
    try: yield
    finally: handle.close()

def restore(source,path=DB):
    source=Path(source).resolve(); path=Path(path).resolve()
    if source==path: raise ValueError('Backup and live database must differ')
    check(source)
    with server_lock(path):
        path.parent.mkdir(parents=True,exist_ok=True)
        pending=path.parent/'restore.pending'
        if path.exists():
            try: backup(path,directory=path.parent/'before-restore',retain=12)
            except (sqlite3.DatabaseError,ValueError):
                quarantine=path.parent/('corrupt-'+str(time.time_ns()))
                quarantine.mkdir()
                pending.write_text(f'Validated source: {source}\nQuarantine: {quarantine}\n')
                for suffix in ('','-wal','-shm'):
                    old=Path(str(path)+suffix)
                    if old.exists():os.replace(old,quarantine/old.name)
        src=sqlite3.connect(source.as_uri()+'?mode=ro',uri=True)
        dest=connect(path)
        try:
            # SQLite backup API replaces destination contents in a transaction,
            # including journal handling; never copy a live .sqlite file alone.
            src.backup(dest,pages=128,sleep=0.01)
            check_connection(dest)
        finally: src.close(); dest.close()
        pending.unlink(missing_ok=True)

def rotate_token(name,path=DB):
    with server_lock(path):
        token=secrets.token_hex(32); salt=secrets.token_hex(16)
        digest=hashlib.sha256((token+salt).encode('ascii')).hexdigest().upper()
        c=connect(path)
        try:
            with c:
                result=c.execute('UPDATE accounts SET salt=?,token_hash=? WHERE name=?',(salt,digest,name))
                if result.rowcount!=1: raise ValueError('Unknown player')
        finally:c.close()
        return token

WORLD_RULES = {
    'difficulty': (0, 2), 'zombies': (0, 40), 'loot_seconds': (60, 86400),
    'friendly_fire': (0, 1), 'death_cash': (0, 100), 'death_bag': (0, 1),
    'event_seconds': (300, 86400),
}
def world_rules(path=DB):
    c=sqlite3.connect(Path(path).resolve().as_uri()+'?mode=ro',uri=True)
    try:
        c.row_factory=sqlite3.Row
        row=c.execute('SELECT * FROM world_rules WHERE id=1').fetchone()
        return {name:row[name] for name in WORLD_RULES}
    finally:c.close()

def set_world_rule(name,value,path=DB):
    if name not in WORLD_RULES:raise ValueError('Unknown world setting')
    low,high=WORLD_RULES[name]
    if type(value) is not int or not low<=value<=high:raise ValueError(f'{name}: expected integer {low}..{high}')
    with server_lock(path):
        initialize(path,lock_held=True)
        snapshot=backup(path)
        c=connect(path)
        try:
            with c:
                c.execute('BEGIN IMMEDIATE')
                c.execute(f'UPDATE world_rules SET {name}=? WHERE id=1',(value,))
                c.execute("INSERT INTO events(action,payload) VALUES('world_rule',?)",(f'{name}={value}',))
        finally:c.close()
        return snapshot

def set_handling_assist(value,path=DB):
    if type(value) is not int or value not in (0,1):raise ValueError('handling assist must be 0 or 1')
    with server_lock(path):
        initialize(path,lock_held=True);snapshot=backup(path);c=connect(path)
        try:
            with c:
                c.execute("UPDATE world_state SET value=? WHERE key='tuning_assist'",(str(value),))
                c.execute("INSERT INTO events(action,payload) VALUES('handling_assist',?)",(str(value),))
        finally:c.close()
        return snapshot
