import sys,unittest,tempfile,sqlite3,concurrent.futures
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from tools.persistence import initialize,add_player,connect,check,backup,restore,server_lock

class PersistenceTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.db=Path(self.temp.name)/'survival.sqlite';initialize(self.db)
    def tearDown(self): self.temp.cleanup()
    def test_ten_accounts_and_no_duplicate_name(self):
        for i in range(10):add_player(f'Player_{i}',self.db)
        with self.assertRaises(sqlite3.IntegrityError):add_player('Player_11',self.db)
        c=connect(self.db);self.assertEqual(c.execute('SELECT count(*) FROM characters').fetchone()[0],10);c.close()
    def test_tokens_not_plaintext(self):
        import hashlib
        account,token=add_player('Player_One',self.db)
        c=connect(self.db);salt,digest=c.execute('SELECT salt,token_hash FROM accounts WHERE id=?',(account,)).fetchone();c.close()
        self.assertEqual(len(token),64);self.assertEqual(digest,hashlib.sha256((token+salt).encode()).hexdigest().upper());self.assertNotEqual(token,digest)
    def test_backup_live_wal_restore_and_lock(self):
        account,_=add_player('Player_One',self.db)
        c=connect(self.db)
        with c:c.execute('UPDATE characters SET cash=1234 WHERE account_id=?',(account,))
        snapshot=backup(self.db)
        with c:c.execute('UPDATE characters SET cash=5 WHERE account_id=?',(account,))
        c.close()
        with server_lock(self.db):
            with self.assertRaises(RuntimeError):restore(snapshot,self.db)
        restore(snapshot,self.db);check(self.db)
        c=connect(self.db);self.assertEqual(c.execute('SELECT cash FROM characters').fetchone()[0],1234);c.close()
    def test_ten_concurrent_transfers_no_creation_or_loss(self):
        accounts=[add_player(f'Player_{i}',self.db)[0] for i in range(10)]
        def move(account):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    result=c.execute('UPDATE inventory SET qty=qty-1 WHERE account_id=? AND item=0 AND qty>=1',(account,))
                    if result.rowcount!=1:raise ValueError('underflow')
                    c.execute('INSERT OR IGNORE INTO base_cargo VALUES(1,0,0)')
                    c.execute('UPDATE base_cargo SET qty=qty+1 WHERE base_id=1 AND item=0')
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=10) as pool:list(pool.map(move,accounts*2))
        c=connect(self.db)
        self.assertEqual(c.execute('SELECT sum(qty) FROM inventory WHERE item=0').fetchone()[0],0)
        self.assertEqual(c.execute('SELECT qty FROM base_cargo WHERE base_id=1 AND item=0').fetchone()[0],20)
        c.close();check(self.db)
    def test_negative_and_orphan_inventory_rejected(self):
        account,_=add_player('Player_One',self.db);c=connect(self.db)
        with self.assertRaises(sqlite3.IntegrityError):
            with c:c.execute('UPDATE inventory SET qty=-1 WHERE account_id=? AND item=0',(account,))
        with self.assertRaises(sqlite3.IntegrityError):
            with c:c.execute('INSERT INTO inventory VALUES(9999,0,1)')
        c.close()
    def test_newer_schema_not_downgraded(self):
        c=connect(self.db);c.execute('PRAGMA user_version=99');c.close()
        with self.assertRaises(ValueError):initialize(self.db)


    def test_restore_corrupt_database_preserves_quarantine(self):
        add_player('Player_One',self.db)
        snapshot=backup(self.db)
        self.db.write_bytes(b'not a sqlite database')
        restore(snapshot,self.db)
        check(self.db)
        self.assertTrue(list(self.db.parent.glob('corrupt-*')))
        self.assertFalse((self.db.parent/'restore.pending').exists())

    def test_legacy_import_atomic_and_one_time(self):
        from tools.import_legacy import migrate
        add_player('Player_One',self.db)
        old=Path(self.temp.name)/'old';old.mkdir()
        (old/'ZS_Shared.ini').write_text('[stock]\nfood=3\nwater=2\n[stash]\nwood=4\n[progress]\nsurvival=123\n[cargo_v_50_400]\nparts=2\n')
        (old/'ZS_Buildings.ini').write_text('[wall1]\nkind=wood\nx=2490\ny=-1685\nz=13.5\nheading=0\nhp=50\n')
        migrate(old,'Player_One',self.db,world=True)
        c=connect(self.db)
        self.assertEqual(c.execute('SELECT qty FROM inventory WHERE item=0').fetchone()[0],3)
        self.assertEqual(c.execute('SELECT survival FROM characters').fetchone()[0],123)
        self.assertEqual(c.execute('SELECT sum(qty) FROM base_cargo WHERE item=7').fetchone()[0],2)
        self.assertEqual(c.execute('SELECT hp FROM structures').fetchone()[0],50)
        c.close()
        with self.assertRaises(ValueError):migrate(old,'Player_One',self.db,world=True)
        check(self.db)


    def test_token_rotation_keeps_progress(self):
        from tools.persistence import rotate_token
        account,old=add_player('Player_One',self.db)
        c=connect(self.db)
        with c:c.execute('UPDATE characters SET cash=777 WHERE account_id=?',(account,))
        c.close()
        new=rotate_token('Player_One',self.db)
        self.assertNotEqual(old,new)
        c=connect(self.db)
        self.assertEqual(c.execute('SELECT cash FROM characters WHERE account_id=?',(account,)).fetchone()[0],777)
        c.close()


    def test_v1_migration_preserves_world_and_creates_backup(self):
        old=Path(self.temp.name)/'old.sqlite'
        fixture=Path(__file__).parent/'fixtures/schema_v1.sql'
        c=sqlite3.connect(old)
        c.executescript(fixture.read_text())
        c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Legacy_Player','salt',?)",('0'*64,))
        c.execute('INSERT INTO characters(account_id,cash,health) VALUES(1,1234,73)')
        c.execute('INSERT INTO inventory VALUES(1,0,4)')
        c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(1,413,2490,-1650,13.5)')
        c.execute('INSERT INTO vehicle_cargo VALUES(1,5,3)')
        c.commit();c.close()
        initialize(old);check(old)
        c=connect(old)
        self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],3)
        self.assertEqual(c.execute('SELECT cash,health FROM characters').fetchone(),(1234,73))
        self.assertEqual(c.execute('SELECT qty FROM vehicle_cargo').fetchone()[0],3)
        self.assertEqual(c.execute('SELECT bleeding,fracture FROM character_wounds').fetchone(),(0,0));c.close()
        snapshots=list((old.parent/'before-migration').glob('*.sqlite'));self.assertTrue(snapshots)
        copy=sqlite3.connect(snapshots[0]);self.assertEqual(copy.execute('PRAGMA user_version').fetchone()[0],1);copy.close()

    def test_two_accounts_contend_for_last_cargo_item(self):
        accounts=[add_player(name,self.db)[0] for name in ('Player_A','Player_B')]
        c=connect(self.db)
        with c:
            c.execute('INSERT INTO vehicles(model,x,y,z) VALUES(413,2490,-1650,13.5)')
            c.execute('INSERT INTO vehicle_cargo VALUES(1,5,1)')
        c.close()
        def take(account):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    changed=c.execute('UPDATE vehicle_cargo SET qty=qty-1 WHERE vehicle_id=1 AND item=5 AND qty>=1').rowcount
                    if not changed:return False
                    c.execute('UPDATE inventory SET qty=qty+1 WHERE account_id=? AND item=5',(account,))
                    return True
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:results=list(pool.map(take,accounts))
        self.assertEqual(sum(results),1)
        c=connect(self.db);self.assertEqual(c.execute('SELECT qty FROM vehicle_cargo').fetchone()[0],0)
        self.assertEqual(c.execute('SELECT sum(qty) FROM inventory WHERE item=5').fetchone()[0],7);c.close()


    def test_migration_refuses_running_server_lock(self):
        old=Path(self.temp.name)/'busy.sqlite'
        c=sqlite3.connect(old);c.executescript((Path(__file__).parent/'fixtures/schema_v1.sql').read_text());c.close()
        with server_lock(old):
            with self.assertRaises(RuntimeError):initialize(old)
        c=sqlite3.connect(old);self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],1);c.close()


class ProtocolTests(unittest.TestCase):
    def test_static_chat_messages_fit_client_limit(self):
        import re
        modules=Path(__file__).resolve().parents[1]/'gamemodes'
        for source in modules.rglob('*'):
            if source.suffix not in ('.inc','.pwn'):continue
            for line_number,line in enumerate(source.read_text().splitlines(),1):
                if 'SendClientMessage' not in line:continue
                for literal in re.findall(r'"([^"\\]*(?:\\.[^"\\]*)*)"',line):
                    self.assertLessEqual(len(literal),144,f'{source.name}:{line_number}')

if __name__=='__main__':unittest.main()





