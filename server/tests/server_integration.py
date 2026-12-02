"""Run against the actual pinned open.mp runtime, no GTA client needed.
The supplied runtime is copied; its original saves are never modified.
"""
import argparse,json,os,shutil,sqlite3,subprocess,tempfile,threading,queue,time,socket,struct,shlex,sys
from contextlib import closing
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--runtime',type=Path,required=True)
p.add_argument('--temp-parent',type=Path)
p.add_argument('--emulator',type=Path)
p.add_argument('--sysroot',type=Path)
a=p.parse_args()
log=[]
with tempfile.TemporaryDirectory(prefix='zs-integration-',dir=a.temp_parent) as temp:
    server=Path(temp)
    shutil.copytree(a.runtime,server,dirs_exist_ok=True,ignore=shutil.ignore_patterns('scriptfiles','logs','qawno','log.txt','core','core.*'))
    (server/'scriptfiles').mkdir()
    shutil.copytree(ROOT/'scriptfiles/zs_terrain',server/'scriptfiles/zs_terrain')
    (server/'gamemodes').mkdir(exist_ok=True)
    shutil.copy2(ROOT/'gamemodes/zs.amx',server/'gamemodes/zs.amx')
    cfg=json.loads((ROOT/'config.json').read_text());cfg['network']['port']=17777
    (server/'config.json').write_text(json.dumps(cfg))
    cmd=[str(server/('omp-server.exe' if os.name=='nt' else 'omp-server'))]
    if a.emulator:
        libs=f'{a.sysroot}/lib32:{a.sysroot}/usr/lib32'
        cmd=[str(a.emulator),'-L',str(a.sysroot),'-E','LD_LIBRARY_PATH='+libs]+cmd
    def run(flag,expected):
        (server/'scriptfiles'/flag).touch()
        try:
            try:
                result=subprocess.run(cmd,cwd=server,capture_output=True,text=True,timeout=40)
            except subprocess.TimeoutExpired as err:
                print((err.stdout or b'').decode(errors='replace'),file=sys.stderr)
                raise
            out=result.stdout+result.stderr;log.append(out)
            assert result.returncode==0,out
            assert expected in out and 'SELFTEST FAIL' not in out and 'STORAGE FAILURE' not in out,out
        finally:(server/'scriptfiles'/flag).unlink(missing_ok=True)
    # The extension gets its own save, keeping all earlier migration fixtures intact.
    living=server/'living-probe'
    shutil.copytree(server,living,ignore=shutil.ignore_patterns('living-probe','log.txt','logs'))
    for flag,expected in [('livingtest.flag','LIVING SELFTEST COMPLETE healthy=1'),('livingrestart.flag','LIVING RESTART COMPLETE healthy=1'),('nightrecover.flag','NIGHT RECOVERY COMPLETE healthy=1')]:
        (living/'scriptfiles'/flag).touch()
        result=subprocess.run(cmd,cwd=living,capture_output=True,text=True,timeout=50)
        out=result.stdout+result.stderr;log.append(out)
        assert result.returncode==0 and expected in out and 'SELFTEST FAIL' not in out and 'STORAGE FAILURE' not in out,out
        (living/'scriptfiles'/flag).unlink()
    print('PASS actual server: living camps, resident tasks, talents, raid guards, story, convoy, editor rights and extension restart')
    print('PASS actual server: night convoy pickup by one of ten NPC accounts, trunk persistence, wreck recovery and delivery')
    # Reuse the isolated runtime with a clean database for the vehicle campaign.
    for suffix in ('', '-wal', '-shm'):
        (living/'scriptfiles'/('survival.sqlite'+suffix)).unlink(missing_ok=True)
    for flag, expected in [('fieldcars.flag','FIELD CARS COMPLETE healthy=1'),('fieldcarsrestart.flag','FIELD CARS RESTART COMPLETE healthy=1')]:
        marker=living/'scriptfiles'/flag
        marker.touch()
        result=subprocess.run(cmd,cwd=living,capture_output=True,text=True,timeout=50)
        out=result.stdout+result.stderr
        log.append(out)
        assert result.returncode==0 and expected in out and 'SELFTEST FAIL' not in out and 'STORAGE FAILURE' not in out,out
        marker.unlink()
    print('PASS actual server: scoped car keys, modular workshop, towing trial, blackout generator cargo, persisted circuits and native graphics fixtures')
    run('selftest.flag','SELFTEST COMPLETE healthy=1')
    print('PASS actual server: permanent keys, break-in/claim separation, tuning natives, garage, wreck recovery and atomic sale')
    with closing(sqlite3.connect(server/'scriptfiles/survival.sqlite')) as saved:
        fleet_before=saved.execute('SELECT id,vehicle_id FROM road_vehicle_slots WHERE vehicle_id IS NOT NULL ORDER BY id').fetchall()
        intro_before=saved.execute("SELECT stage,target FROM field_intro JOIN accounts ON account=accounts.id WHERE name='__campcheck'").fetchone()
        armory_before=saved.execute("SELECT slot,weapon,ammo FROM weapons JOIN accounts ON accounts.id=account_id WHERE name='__campcheck' AND weapon=22").fetchone()
        cash_before=saved.execute("SELECT cash FROM characters JOIN accounts ON accounts.id=account_id WHERE name='__campcheck'").fetchone()
        assert armory_before==(2,22,48),armory_before
        assert saved.execute("SELECT count(*) FROM events WHERE action IN ('armory_weapon','armory_ammo')").fetchone()==(2,)
        street_before=saved.execute("SELECT key,value FROM world_state WHERE key LIKE 'street_%' ORDER BY key").fetchall()
        assert len(street_before)==2 and all(int(ready)>0 for _,ready in street_before),street_before
        street_intro=saved.execute("SELECT stage,target FROM field_intro JOIN accounts ON account=accounts.id WHERE name='__peer'").fetchone()
        assert street_intro==(3,-1)
        job_before=saved.execute('SELECT cycle,step,cooldown FROM field_jobs WHERE id=4').fetchone()
        assert intro_before[0]==3 and job_before[1]==2 and job_before[2]>0
        assert saved.execute('SELECT count(*) FROM field_job_completions WHERE job=4').fetchone()==(1,)
    assert len(fleet_before)>=65,fleet_before
    run('restartcheck.flag','RESTART COMPLETE healthy=1')
    with closing(sqlite3.connect(server/'scriptfiles/survival.sqlite')) as saved:
        fleet_after=saved.execute('SELECT id,vehicle_id FROM road_vehicle_slots WHERE vehicle_id IS NOT NULL ORDER BY id').fetchall()
        assert saved.execute("SELECT stage,target FROM field_intro JOIN accounts ON account=accounts.id WHERE name='__campcheck'").fetchone()==intro_before
        assert saved.execute("SELECT slot,weapon,ammo FROM weapons JOIN accounts ON accounts.id=account_id WHERE name='__campcheck' AND weapon=22").fetchone()==armory_before
        assert saved.execute("SELECT cash FROM characters JOIN accounts ON accounts.id=account_id WHERE name='__campcheck'").fetchone()==cash_before
        assert saved.execute("SELECT key,value FROM world_state WHERE key LIKE 'street_%' ORDER BY key").fetchall()==street_before
        assert saved.execute("SELECT stage,target FROM field_intro JOIN accounts ON account=accounts.id WHERE name='__peer'").fetchone()==street_intro
        assert saved.execute('SELECT cycle,step,cooldown FROM field_jobs WHERE id=4').fetchone()==job_before
        assert saved.execute('SELECT count(*) FROM field_job_completions WHERE job=4').fetchone()==(1,)
        assert saved.execute('SELECT integrity,lit FROM camp_security WHERE camp=0').fetchone()==(100,1)
        # Release the temporary account slot needed by the crash probe.
        saved.execute('PRAGMA foreign_keys=ON')
        with saved:
            saved.execute("DELETE FROM events WHERE account_id=(SELECT id FROM accounts WHERE name='__campcheck')")
            saved.execute("DELETE FROM accounts WHERE name='__campcheck'")
    assert fleet_after==fleet_before,(fleet_before,fleet_after)
    print(f'PASS actual server: {len(fleet_after)} roadside cars keep their identities across restart')
    print('PASS actual server: armory cash and ammo, expedition, street cooldowns, team receipts and repaired gate survive restart')
    print('PASS actual server: process restart preserves characters, inventory, money, cars and cooldowns')
    (server/'scriptfiles/crashcheck.flag').touch()
    child=subprocess.Popen(cmd,cwd=server,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    lines=queue.Queue()
    def reader():
        for line in child.stdout: lines.put(line)
    thread=threading.Thread(target=reader,daemon=True);thread.start()
    deadline=time.monotonic()+40;found=False;captured=[]
    try:
        while time.monotonic()<deadline:
            line=lines.get(timeout=max(.1,deadline-time.monotonic()));captured.append(line)
            if 'CRASH_READY' in line: found=True;break
        assert found,''.join(captured)
    finally:
        child.kill();child.wait(timeout=10);thread.join(timeout=3)
        (server/'scriptfiles/crashcheck.flag').unlink()
        log.append(''.join(captured))
    c=sqlite3.connect(server/'scriptfiles/survival.sqlite')
    assert c.execute('PRAGMA integrity_check').fetchone()[0]=='ok'
    assert not c.execute('PRAGMA foreign_key_check').fetchall()
    crash_account=c.execute("SELECT id FROM accounts WHERE name='__crash'").fetchone()
    assert crash_account,''.join(captured)
    account=crash_account[0]
    assert c.execute('SELECT qty FROM inventory WHERE account_id=? AND item=0',(account,)).fetchone()[0]==5
    assert c.execute('SELECT qty FROM base_cargo WHERE base_id=1 AND item=0').fetchone()[0]==5
    assert c.execute('SELECT count(*) FROM event_claims').fetchone()[0]==4
    assert c.execute("SELECT role FROM character_coop WHERE account_id=(SELECT id FROM accounts WHERE name='__coop')").fetchone()[0]==1
    assert c.execute('SELECT sum(stored) FROM facilities').fetchone()[0]==0
    assert c.execute('SELECT powered,defense FROM districts WHERE id=0').fetchone()==(1,100)
    assert c.execute('SELECT count(*) FROM radio_claims').fetchone()[0]==3
    assert c.execute('SELECT sum(rewarded) FROM evac_members').fetchone()[0]==2
    assert c.execute('SELECT sum(charge) FROM battery_packs').fetchone()[0]==200
    assert c.execute("SELECT count(*) FROM world_traces WHERE kind=0 AND owner_id=(SELECT id FROM accounts WHERE name='__campaign') AND claimed_by IS NOT NULL").fetchone()[0]==1
    c.close()
    print('PASS actual server: SIGKILL rolls back campaign, evac rewards, battery energy, backpacks and previous survival systems')
    run('restartcheck.flag','RESTART COMPLETE healthy=1')
    print('PASS actual server: clean recovery after forced termination')
    run('campaignmid.flag','MIDPOINT PREPARED healthy=1')
    run('campaignresume.flag','MIDPOINT RESUMED healthy=1')
    print('PASS actual server: restart midway through evacuation, radio job and world event; resumed rewards stay unique')
    # Genuine v1 fixture: a direct old-database boot must refuse migration;
    # the host tool first backs it up and then upgrades it atomically.
    database=server/'scriptfiles/survival.sqlite'
    for suffix in ('','-wal','-shm'):
        candidate=Path(str(database)+suffix)
        if candidate.exists():candidate.unlink()
    c=sqlite3.connect(database)
    c.executescript((ROOT/'tests/fixtures/schema_v1.sql').read_text())
    c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Legacy_Player','salt',?)",('0'*64,))
    c.execute('INSERT INTO characters(account_id,cash,health) VALUES(1,1234,73)')
    c.execute('INSERT INTO inventory VALUES(1,0,4)')
    c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(1,413,2490,-1650,13.5)')
    c.execute('INSERT INTO vehicle_cargo VALUES(1,5,3)')
    c.commit();c.close()
    run('migrationcheck.flag','ZS MIGRATION REQUIRED')
    import sys
    sys.path.insert(0,str(ROOT))
    from tools.persistence import initialize
    initialize(database)
    assert list((database.parent/'before-migration').glob('*.sqlite'))
    run('migrationcheck.flag','MIGRATION COMPLETE healthy=1')
    print('PASS actual server: v1 save upgraded with pre-migration backup, players and cargo preserved')
    # v2 is the version used by the previous public launcher release.
    for suffix in ('','-wal','-shm'):Path(str(database)+suffix).unlink(missing_ok=True)
    c=sqlite3.connect(database);c.executescript((ROOT/'tests/fixtures/schema_v2.sql').read_text())
    c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Legacy_Player','salt',?)",('0'*64,))
    c.execute('INSERT INTO characters(account_id,cash,health,medicine) VALUES(1,1234,73,217)')
    c.execute('INSERT INTO character_wounds VALUES(1,1,1)')
    c.execute('INSERT INTO inventory VALUES(1,0,4)')
    c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(1,413,2490,-1650,13.5)')
    c.execute('INSERT INTO vehicle_cargo VALUES(1,5,3)');c.commit();c.close()
    run('v2migrationcheck.flag','ZS MIGRATION REQUIRED')
    initialize(database);run('v2migrationcheck.flag','MIGRATION COMPLETE healthy=1')
    print('PASS actual server: v2 upgrade preserves medicine, wounds, money and cargo with verified backup')
    for suffix in ('','-wal','-shm'):Path(str(database)+suffix).unlink(missing_ok=True)
    c=sqlite3.connect(database);c.executescript((ROOT/'tests/fixtures/schema_v3.sql').read_text())
    c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Legacy_Player','salt',?)",('0'*64,))
    c.execute('INSERT INTO characters(account_id,cash,health,medicine) VALUES(1,1234,73,217)');c.execute('INSERT INTO character_wounds VALUES(1,1,1)')
    c.execute('INSERT INTO character_coop VALUES(1,2,0,?)',(int(time.time())+600,))
    c.execute('INSERT INTO inventory VALUES(1,0,4)');c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(1,413,2490,-1650,13.5)');c.execute('INSERT INTO vehicle_cargo VALUES(1,5,3)');c.commit();c.close()
    run('v3migrationcheck.flag','ZS MIGRATION REQUIRED');initialize(database);run('v3migrationcheck.flag','MIGRATION COMPLETE healthy=1')
    print('PASS actual server: schema 3 to 4 keeps role and downed deadline with pre-migration backup')
    for suffix in ('','-wal','-shm'):Path(str(database)+suffix).unlink(missing_ok=True)
    c=sqlite3.connect(database);c.executescript((ROOT/'tests/fixtures/schema_v4.sql').read_text())
    c.execute("INSERT INTO accounts(name,salt,token_hash) VALUES('Legacy_Player','salt',?)",('0'*64,));c.execute('INSERT INTO characters(account_id,cash,health,medicine) VALUES(1,1234,73,217)');c.execute('INSERT INTO character_wounds VALUES(1,1,1)');c.execute('INSERT INTO character_coop VALUES(1,2,0,?)',(int(time.time())+600,))
    c.execute('INSERT INTO inventory VALUES(1,0,4)');c.execute('INSERT INTO vehicles(owner_id,model,x,y,z) VALUES(1,413,2490,-1650,13.5)');c.execute('INSERT INTO vehicle_cargo VALUES(1,5,3)');c.commit();c.close()
    run('v4migrationcheck.flag','ZS MIGRATION REQUIRED');initialize(database);run('v4migrationcheck.flag','MIGRATION COMPLETE healthy=1')
    c=sqlite3.connect(database);assert c.execute('SELECT account_id FROM vehicle_keys WHERE vehicle_id=1').fetchone()[0]==1;c.close()
    print('PASS actual server: v4 to v5 migration preserves existing ownership and supplies the owner key')
    # Exercise the launcher-controlled Python host against the actual server.
    for name in ('start.py','schema.sql'):
        shutil.copy2(ROOT/name,server/name)
    shutil.copytree(ROOT/'tools',server/'tools',dirs_exist_ok=True)
    if a.emulator:
        executable=server/'omp-server'
        executable.rename(server/'omp-server.bin')
        wrapped=[str(a.emulator),'-L',str(a.sysroot),'-E','LD_LIBRARY_PATH='+libs,str(server/'omp-server.bin')]
        executable.write_text('#!/bin/sh\nexec '+shlex.join(wrapped)+'\n');executable.chmod(0o700)
    def query(op):
        header=b'SAMP'+socket.inet_aton('127.0.0.1')+struct.pack('<H',17777)+op
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as udp:
            udp.settimeout(.3);udp.sendto(header,('127.0.0.1',17777));data=udp.recv(65507)
        assert data[:11]==header
        return data[11:]
    for use_eof in (False,True):
        proc=subprocess.Popen([sys.executable,'start.py','--controlled'],cwd=server,stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,text=True)
        try:
            deadline=time.monotonic()+20
            while True:
                try:
                    info=query(b'i');rules=query(b'r')
                    if b'coop_version' in rules:break
                except (OSError,AssertionError):pass
                assert proc.poll() is None,'controlled host exited early'
                assert time.monotonic()<deadline,'controlled host did not respond'
                time.sleep(.15)
            count=struct.unpack_from('<H',rules)[0];offset=2;values={}
            for _ in range(count):
                n=rules[offset];offset+=1;key=rules[offset:offset+n].decode();offset+=n
                n=rules[offset];offset+=1;value=rules[offset:offset+n].decode();offset+=n;values[key]=value
            assert values['coop_human_limit']=='10' and values['coop_humans']=='0',values
            assert '0.3.7' in values['allowed_clients'],values
            assert values['coop_version']=='0.25.0' and values['coop_state']=='ready',values
            if not use_eof:proc.stdin.write('stop\n');proc.stdin.flush()
            proc.stdin.close();proc.wait(timeout=30)
            assert proc.returncode==0,proc.returncode
        finally:
            if proc.poll() is None:proc.kill();proc.wait(timeout=5)
    assert list((server/'scriptfiles/backups').glob('*.sqlite'))
    c=sqlite3.connect(database);assert c.execute('PRAGMA integrity_check').fetchone()[0]=='ok';c.close()
    print('PASS actual server: UDP human limit/status rules; controlled stop and launcher EOF both save and back up')
(ROOT/'tests/last_server_test.txt').write_text('\n'.join(log))
