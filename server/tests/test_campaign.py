import concurrent.futures,sqlite3,tempfile,unittest,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from tools.persistence import initialize,connect,add_player,check
class CampaignTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.db=Path(self.temp.name)/'survival.sqlite';initialize(self.db)
    def test_v3_upgrade_preserves_live_world(self):
        old=Path(self.temp.name)/'old.sqlite';c=sqlite3.connect(old);c.executescript((Path(__file__).parent/'fixtures/schema_v3.sql').read_text())
        c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Old_Player','s',?)",('0'*64,));c.execute('INSERT INTO characters(account_id,cash) VALUES(1,987)');c.execute('INSERT INTO character_wounds VALUES(1,1,0)');c.execute('INSERT INTO character_coop VALUES(1,2,1234,5678)');c.execute('INSERT INTO facilities VALUES(1,1,4,0)');c.execute('UPDATE world_event SET sequence=7,kind=0,claimed_by=1');c.execute('INSERT INTO event_claims VALUES(7,1,123)');c.commit();c.close()
        initialize(old);initialize(old);check(old);c=connect(old)
        self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],4);self.assertEqual(c.execute('SELECT role,role_after,down_until FROM character_coop').fetchone(),(2,1234,5678));self.assertEqual(c.execute('SELECT stored FROM facilities').fetchone()[0],4);self.assertEqual(c.execute('SELECT sequence FROM event_claims').fetchone()[0],7);self.assertEqual(c.execute('SELECT cash FROM characters').fetchone()[0],987);self.assertEqual(c.execute('SELECT count(*) FROM districts').fetchone()[0],3);c.close()
        snapshots=list((old.parent/'before-migration').glob('*.sqlite'));self.assertEqual(len(snapshots),1);c=sqlite3.connect(snapshots[0]);self.assertEqual(c.execute('PRAGMA user_version').fetchone()[0],3);c.close()
    def test_new_world_bounds_are_enforced(self):
        account,_=add_player('Player_A',self.db);c=connect(self.db)
        for sql,args in [('UPDATE evacuation SET fuel=7',()),('UPDATE districts SET defense=101',()),('INSERT INTO battery_packs(account_id,charge) VALUES(?,-1)',(account,)),('UPDATE radio_job SET phase=3',())]:
            with self.assertRaises(sqlite3.IntegrityError):c.execute(sql,args)
            c.rollback()
        c.close()
    def test_backpack_concurrent_pickup_never_duplicates_charge(self):
        accounts=[add_player(n,self.db)[0] for n in ('Player_A','Player_B')];c=connect(self.db)
        c.execute('DELETE FROM inventory');c.execute('INSERT INTO world_traces(kind,owner_id,x,y,z,expires) VALUES(0,?,0,0,0,2147480000)',(accounts[0],));c.execute('INSERT INTO trace_items VALUES(1,5,5)');c.execute('INSERT INTO trace_batteries(trace_id,charge) VALUES(1,25)');c.commit();c.close()
        def take(account):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    if c.execute('UPDATE world_traces SET claimed_by=? WHERE id=1 AND claimed_by IS NULL',(account,)).rowcount!=1:return False
                    c.execute('INSERT INTO inventory SELECT ?,item,qty FROM trace_items WHERE trace_id=1',(account,));c.execute('INSERT INTO battery_packs(account_id,charge) SELECT ?,charge FROM trace_batteries WHERE trace_id=1',(account,));return True
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:results=list(pool.map(take,accounts))
        self.assertEqual(sum(results),1);c=connect(self.db);self.assertEqual(c.execute('SELECT sum(qty) FROM inventory').fetchone()[0],5);self.assertEqual(c.execute('SELECT sum(charge) FROM battery_packs').fetchone()[0],25);c.close()
    def test_evac_reward_is_once_even_with_duplicate_connections(self):
        account,_=add_player('Player_A',self.db);c=connect(self.db);c.execute('UPDATE evacuation SET state=2,deadline=2147480000');c.execute('INSERT INTO evac_members VALUES(1,?,0)',(account,));c.commit();c.close()
        def board(_):
            c=connect(self.db)
            try:
                with c:
                    c.execute('BEGIN IMMEDIATE')
                    if c.execute('UPDATE evac_members SET rewarded=1 WHERE account_id=? AND cycle=1 AND rewarded=0',(account,)).rowcount!=1:return False
                    c.execute('UPDATE characters SET cash=cash+500 WHERE account_id=?',(account,));return True
            finally:c.close()
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:results=list(pool.map(board,range(2)))
        self.assertEqual(sum(results),1);c=connect(self.db);self.assertEqual(c.execute('SELECT cash FROM characters').fetchone()[0],1000);c.close()
if __name__=='__main__':unittest.main()
