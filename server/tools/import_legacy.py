"""Offline, one-time migration of MoonLoader INI inventories/world records.
Player positions, cash, weapons and real vehicle identities cannot be recovered
from the old shared INI and are deliberately not invented.
"""
import configparser,hashlib,math,time
from pathlib import Path
from .persistence import connect,initialize,server_lock,backup
ITEMS=('food','water','medkit','vaccine','fuel','wood','scrap','parts','tools','cloth','bandage','splint')
BASES=((2495,-1687,13.5),(-2105,-2480,30.6),(2025,1007,10.8))
def parser(path):
    p=configparser.ConfigParser(interpolation=None)
    if path.exists():p.read(path,encoding='utf-8-sig')
    return p

def quantity(value,maximum=50000):
    n=int(value)
    if n<0 or n>maximum:raise ValueError('Invalid legacy quantity')
    return n

def number(value,minimum=-3000,maximum=3000):
    n=float(value)
    if not math.isfinite(n) or not minimum<=n<=maximum:raise ValueError('Invalid legacy coordinate/value')
    return n

def migrate(directory,name,database,world=False):
    directory=Path(directory)
    shared_path=directory/'ZS_Shared.ini'
    if not shared_path.is_file():raise ValueError('ZS_Shared.ini not found')
    shared=parser(shared_path);buildings=parser(directory/'ZS_Buildings.ini');generators=parser(directory/'ZS_Generators.ini')
    stock={item:quantity(shared.get('stock',item,fallback='0')) for item in ITEMS}
    if sum(stock.values())>20:raise ValueError('Legacy backpack exceeds 20; resolve before importing')
    digest=hashlib.sha256(shared_path.read_bytes()).hexdigest()
    with server_lock(database):
        initialize(database,lock_held=True);backup(database)
        c=connect(database)
        try:
            with c:
                c.execute('BEGIN IMMEDIATE')
                account=c.execute('SELECT id FROM accounts WHERE name=?',(name,)).fetchone()
                if not account:raise ValueError('Create this account first')
                account=account[0]
                revision=c.execute('SELECT revision FROM characters WHERE account_id=?',(account,)).fetchone()[0]
                if revision or c.execute('SELECT 1 FROM events WHERE account_id=?',(account,)).fetchone():raise ValueError('Import requires an account that has never played')
                key=f'legacy_player_{account}'
                if c.execute('SELECT 1 FROM world_state WHERE key=?',(key,)).fetchone():raise ValueError('Already imported for this player')
                c.execute('DELETE FROM inventory WHERE account_id=?',(account,))
                c.executemany('INSERT INTO inventory VALUES(?,?,?)',[(account,i,stock[item]) for i,item in enumerate(ITEMS)])
                xp=[quantity(shared.get('progress',skill,fallback='0'),500) for skill in ('survival','mechanics','medicine')]
                c.execute('UPDATE characters SET survival=?,mechanics=?,medicine=? WHERE account_id=?',(*xp,account))
                c.execute('INSERT INTO world_state VALUES(?,?)',(key,digest))
                if world:
                    if c.execute("SELECT 1 FROM world_state WHERE key='legacy_world'").fetchone():raise ValueError('Legacy world already imported')
                    supplies={item:quantity(shared.get('stash',item,fallback='0')) for item in ITEMS}
                    # Old car records have no durable identity/position: salvage their
                    # cargo into bases, rather than attaching it to unrelated cars.
                    for section in shared.sections():
                        if section.startswith('cargo_v_'):
                            for item in ITEMS:supplies[item]+=quantity(shared.get(section,item,fallback='0'))
                    for item,n in supplies.items():
                        remaining=n
                        for base in range(1,4):
                            stored=c.execute('SELECT COALESCE(sum(qty),0) FROM base_cargo WHERE base_id=?',(base,)).fetchone()[0]
                            add=min(remaining,max(0,500-stored))
                            c.execute('INSERT OR IGNORE INTO base_cargo VALUES(?,?,0)',(base,ITEMS.index(item)))
                            c.execute('UPDATE base_cargo SET qty=qty+? WHERE base_id=? AND item=?',(add,base,ITEMS.index(item)))
                            remaining-=add
                        if remaining:raise ValueError('Legacy world supplies exceed total base capacity 1500')
                    for section in buildings.sections():
                        w=buildings[section];hp=number(w.get('hp','0'),0,250)
                        if not hp:continue
                        if w.get('kind') not in ('wood','metal'):raise ValueError('Unknown barricade kind')
                        x,y,z=number(w['x']),number(w['y']),number(w['z'],-100,2000)
                        base=min(range(3),key=lambda i:(x-BASES[i][0])**2+(y-BASES[i][1])**2)
                        c.execute('INSERT INTO structures(base_id,kind,x,y,z,angle,hp) VALUES(?,?,?,?,?,?,?)',(base+1,int(w['kind']=='metal'),x,y,z,number(w.get('heading','0'),-360,360),hp))
                    if c.execute('SELECT count(*) FROM structures WHERE hp>0').fetchone()[0]>64:raise ValueError('Structure limit exceeded')
                    for section in generators.sections():
                        g=generators[section]
                        if g.get('built','false').lower() not in ('true','1'):continue
                        x,y=number(g['x']),number(g['y'])
                        matches=[i for i,b in enumerate(BASES) if (b[0]-x)**2+(b[1]-y)**2<16]
                        if not matches:raise ValueError('Custom legacy base: move it manually before import')
                        c.execute('UPDATE bases SET generator=1,power=0,fuel=? WHERE id=?',(number(g.get('fuel','0'),0,100),matches[0]+1))
                    c.execute("INSERT INTO world_state VALUES('legacy_world',?)",(digest,))
        finally:c.close()
