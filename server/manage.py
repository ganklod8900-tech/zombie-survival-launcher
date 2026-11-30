#!/usr/bin/env python3
import argparse,json,secrets
from pathlib import Path
from tools.persistence import ROOT,DB,initialize,add_player,check,backup,restore,connect,rotate_token,world_rules,set_world_rule,set_handling_assist
p=argparse.ArgumentParser(description='Private co-op account and save administration')
p.add_argument('--db',type=Path,default=DB)
s=p.add_subparsers(dest='command',required=True)
s.add_parser('init'); a=s.add_parser('add-player'); a.add_argument('name')
a=s.add_parser('reset-token'); a.add_argument('name')
s.add_parser('check'); s.add_parser('backup'); s.add_parser('players')
a=s.add_parser('import-legacy'); a.add_argument('name'); a.add_argument('directory',type=Path); a.add_argument('--world',action='store_true')
a=s.add_parser('restore'); a.add_argument('backup',type=Path)
a=s.add_parser('world'); a.add_argument('operation',nargs='?',default='show',choices=('show','set')); a.add_argument('setting',nargs='?'); a.add_argument('value',nargs='?',type=int)
a=s.add_parser('audit'); a.add_argument('--limit',type=int,default=50)
a=s.add_parser('handling'); a.add_argument('value',type=int,choices=(0,1))
a=p.parse_args()
try:
    if a.command=='handling':
        print('Handling setting saved; backup:',set_handling_assist(a.value,a.db))
    elif a.command=='world':
        if a.operation=='show': print(json.dumps(world_rules(a.db),indent=2))
        else:
            snapshot=set_world_rule(a.setting,a.value,a.db)
            print('World setting saved; previous state backed up:',snapshot)
    elif a.command=='audit':
        if not 1<=a.limit<=1000:raise ValueError('limit must be 1..1000')
        c=connect(a.db)
        for row in c.execute('SELECT id,at,account_id,action,payload FROM events ORDER BY id DESC LIMIT ?',(a.limit,)):print(*row,sep=' | ')
        c.close()
    elif a.command=='init':
        initialize(a.db)
        cfg=ROOT/'config.json'; d=json.loads(cfg.read_text())
        if not d.get('password'):
            d['password']=secrets.token_urlsafe(18); cfg.write_text(json.dumps(d,indent=2)+'\n')
        print('Database ready. Server connection password:',d['password'])
    elif a.command=='add-player':
        account,token=add_player(a.name,a.db)
        print(f'Account #{account}: {a.name}\nPersonal token (keep private): {token}')
    elif a.command=='reset-token': print('New personal token:',rotate_token(a.name,a.db))
    elif a.command=='check': check(a.db); print('integrity_check + foreign_key_check: OK')
    elif a.command=='backup': print(backup(a.db))
    elif a.command=='restore': restore(a.backup,a.db); print('Restored and verified. Pre-restore snapshot retained.')
    elif a.command=='import-legacy':
        from tools.import_legacy import migrate
        migrate(a.directory,a.name,a.db,world=a.world); print('Imported once, atomically. Pre-import backup retained.')
    elif a.command=='players':
        c=connect(a.db)
        for row in c.execute('SELECT a.id,a.name,c.cash,c.revision FROM accounts a JOIN characters c ON c.account_id=a.id ORDER BY a.id'): print(*row)
        c.close()
except Exception as e:
    p.exit(1,f'{type(e).__name__}: {e}\n')
