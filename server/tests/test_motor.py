import concurrent.futures,sqlite3,tempfile,unittest,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from tools.persistence import initialize,connect,add_player,check,set_handling_assist,server_lock
class MotorTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.db=Path(self.temp.name)/'survival.sqlite';initialize(self.db)
    def test_v4_upgrade_preserves_owner_cargo_and_grants_key(self):
        old=Path(self.temp.name)/'old.sqlite';c=sqlite3.connect(old);c.executescript((Path(__file__).parent/'fixtures/schema_v4.sql').read_text())
        c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Old_Player','s',?)",('0'*64,));c.execute('INSERT INTO characters(account_id,cash) VALUES(1,987)');c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(1,560,1,2,3)');c.execute('INSERT INTO vehicles(model,x,y,z) VALUES(401,4,5,6)');c.execute('INSERT INTO vehicle_cargo VALUES(1,5,4)');c.execute('INSERT INTO vehicle_mods VALUES(1,1,1,1)');c.commit();c.close()
        initialize(old);initialize(old);check(old);c=connect(old)
        self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],5);self.assertEqual(c.execute('SELECT owner_id FROM vehicles WHERE id=1').fetchone()[0],1);self.assertEqual(c.execute('SELECT account_id,epoch FROM vehicle_keys').fetchone(),(1,1));self.assertEqual(c.execute('SELECT qty FROM vehicle_cargo').fetchone()[0],4);self.assertEqual(c.execute('SELECT rack,radiator,muffler FROM vehicle_mods').fetchone(),(1,1,1));self.assertEqual(c.execute('SELECT locked FROM vehicles WHERE id=2').fetchone()[0],1)
        c.execute('UPDATE vehicles SET locked=0 WHERE id=2');c.execute('UPDATE vehicle_security SET broken=1 WHERE vehicle_id=2');c.commit();c.close();initialize(old);c=connect(old);self.assertEqual(c.execute('SELECT locked FROM vehicles WHERE id=2').fetchone()[0],0);c.close()
        snapshots=list((old.parent/'before-migration').glob('*.sqlite'));self.assertEqual(len(snapshots),1);c=sqlite3.connect(snapshots[0]);self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],4);c.close()
    def test_two_accounts_cannot_claim_same_vehicle(self):
        accounts=[add_player(n,self.db)[0] for n in ('Player_A','Player_B')];c=connect(self.db);c.execute('INSERT INTO vehicles(model,x,y,z) VALUES(560,1,2,3)');c.execute('INSERT INTO vehicle_security(vehicle_id) VALUES(1)');c.commit();c.close()
        def claim(account):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    if c.execute('UPDATE vehicles SET owner_id=? WHERE id=1 AND owner_id IS NULL',(account,)).rowcount!=1:return False
                    c.execute('UPDATE vehicle_security SET epoch=epoch+1,rebuilt=1 WHERE vehicle_id=1');c.execute('INSERT INTO vehicle_keys VALUES(1,?,2)',(account,));return True
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:result=list(pool.map(claim,accounts))
        self.assertEqual(sum(result),1);c=connect(self.db);self.assertEqual(c.execute('SELECT count(*) FROM vehicle_keys').fetchone()[0],1);c.close()
    def test_stale_purchase_cannot_debit_cash_twice(self):
        account,_=add_player('Player_A',self.db);c=connect(self.db);c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(?,560,1,2,3)',(account,));c.commit();c.close()
        def buy(_):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    if c.execute('UPDATE vehicles SET revision=revision+1 WHERE id=1 AND revision=0').rowcount!=1:return False
                    c.execute('UPDATE characters SET cash=cash-100 WHERE account_id=?',(account,));return True
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:result=list(pool.map(buy,range(2)))
        self.assertEqual(sum(result),1);c=connect(self.db);self.assertEqual(c.execute('SELECT cash FROM characters').fetchone()[0],400);c.close()
    def test_key_epoch_and_tuning_constraints(self):
        a,_=add_player('Player_A',self.db);b,_=add_player('Player_B',self.db);c=connect(self.db);c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(?,560,1,2,3)',(a,));c.execute('INSERT INTO vehicle_security VALUES(1,2,1,0)');c.execute('INSERT INTO vehicle_keys VALUES(1,?,1)',(b,));c.execute('INSERT INTO vehicle_tuning(vehicle_id) VALUES(1)');c.commit()
        self.assertEqual(c.execute('SELECT count(*) FROM vehicle_keys JOIN vehicle_security USING(vehicle_id) WHERE vehicle_keys.epoch=vehicle_security.epoch').fetchone()[0],0)
        for sql in ('UPDATE vehicle_tuning SET engine=4','UPDATE vehicle_tuning SET colour1=256','UPDATE vehicle_security SET epoch=0','INSERT INTO vehicle_components VALUES(1,17,1000)'):
            with self.assertRaises(sqlite3.IntegrityError):c.execute(sql)
            c.rollback()
        c.close()
    def test_handling_setting_is_backed_up_and_refuses_live_host(self):
        with server_lock(self.db):
            with self.assertRaises(RuntimeError):set_handling_assist(0,self.db)
        snapshot=set_handling_assist(0,self.db);self.assertTrue(snapshot.exists())
        c=connect(self.db);self.assertEqual(c.execute("SELECT value FROM world_state WHERE key='tuning_assist'").fetchone()[0],'0');c.close()
        with self.assertRaises(ValueError):set_handling_assist(2,self.db)
if __name__=='__main__':unittest.main()
