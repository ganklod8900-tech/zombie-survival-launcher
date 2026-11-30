import concurrent.futures,sqlite3,tempfile,unittest,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from tools.persistence import initialize,connect,add_player,server_lock,world_rules,set_world_rule,check
class CoopTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.db=Path(self.temp.name)/'survival.sqlite';initialize(self.db)
    def test_v2_upgrade_keeps_skills_wounds_and_inventory(self):
        old=Path(self.temp.name)/'old.sqlite'
        c=sqlite3.connect(old);c.executescript((Path(__file__).parent/'fixtures/schema_v2.sql').read_text())
        c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Old_Player','s',?)",('0'*64,));c.execute('INSERT INTO characters(account_id,cash,medicine) VALUES(1,333,217)');c.execute('INSERT INTO character_wounds VALUES(1,1,1)');c.execute('INSERT INTO inventory VALUES(1,2,3)');c.commit();c.close()
        initialize(old);check(old);initialize(old)
        c=connect(old);self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],5);self.assertEqual(c.execute('SELECT cash,medicine FROM characters').fetchone(),(333,217));self.assertEqual(c.execute('SELECT bleeding,fracture FROM character_wounds').fetchone(),(1,1));self.assertEqual(c.execute('SELECT qty FROM inventory').fetchone()[0],3);self.assertEqual(c.execute('SELECT role,down_until FROM character_coop').fetchone(),(0,0));c.close()
        snapshots=list((old.parent/'before-migration').glob('*.sqlite'));self.assertEqual(len(snapshots),1);c=sqlite3.connect(snapshots[0]);self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],2);c.close()
    def test_host_settings_have_bounds_backup_and_running_lock(self):
        self.assertEqual(world_rules(self.db)['zombies'],40)
        for key,val in [('zombies',41),('friendly_fire',2),('death_cash',-1),('event_seconds',0),('bad;DROP TABLE accounts',1),('difficulty',True)]:
            with self.assertRaises(ValueError):set_world_rule(key,val,self.db)
        with server_lock(self.db):
            with self.assertRaises(RuntimeError):set_world_rule('difficulty',2,self.db)
        snapshot=set_world_rule('difficulty',2,self.db);self.assertEqual(world_rules(self.db)['difficulty'],2);self.assertTrue(snapshot.is_file());self.assertEqual(world_rules(snapshot)['difficulty'],1)
        c=connect(self.db);self.assertEqual(c.execute("SELECT payload FROM events WHERE action='world_rule'").fetchone()[0],'difficulty=2');c.close()
    def test_two_connections_cannot_claim_one_event(self):
        accounts=[add_player(n,self.db)[0] for n in ('Player_A','Player_B')]
        c=connect(self.db);c.execute('UPDATE world_event SET sequence=17,kind=0,ends_at=2147480000');c.commit();c.close()
        def claim(account):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    if c.execute('UPDATE world_event SET claimed_by=? WHERE id=1 AND sequence=17 AND claimed_by IS NULL',(account,)).rowcount!=1:return False
                    c.execute('INSERT INTO event_claims VALUES(17,?,123)',(account,));c.execute('UPDATE characters SET cash=cash+100 WHERE account_id=?',(account,));return True
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:results=list(pool.map(claim,accounts))
        self.assertEqual(sum(results),1);c=connect(self.db);self.assertEqual(c.execute('SELECT count(*) FROM event_claims').fetchone()[0],1);self.assertEqual(c.execute('SELECT sum(cash) FROM characters').fetchone()[0],1100);c.close()
    def test_down_deadline_does_not_change_on_reinitialization(self):
        account,_=add_player('Player_A',self.db);c=connect(self.db);c.execute('INSERT INTO character_coop VALUES(?,3,123456,234567)',(account,));c.commit();c.close();initialize(self.db);c=connect(self.db);self.assertEqual(c.execute('SELECT role,role_after,down_until FROM character_coop').fetchone(),(3,123456,234567));c.close()
if __name__=='__main__':unittest.main()
