"""Prepare public release files locally; private key stays outside the repository.
Run Pawn compilation and tests first. This script never uploads anything.
"""
import argparse,hashlib,json,os,re,shutil,subprocess,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--tag',required=True)
p.add_argument('--key',type=Path,required=True)
p.add_argument('--go',default='go')
p.add_argument('--output-root',type=Path,default=ROOT/'distribution')
p.add_argument('--reuse-server',action='store_true',help='reuse the checked-in server ZIP for a client-only update')
a=p.parse_args()
if not re.fullmatch(r'v\d+\.\d+\.\d+',a.tag):p.error('invalid tag')
key=a.key.resolve()
if key.is_relative_to(ROOT):p.error('private key must be outside repository')
server=ROOT/'server';launcher=ROOT/'launcher';out=a.output_root.resolve()/a.tag
if out.exists():p.error('release directory already exists; do not overwrite a prepared release')
if a.reuse_server:
    if not (launcher/'assets/server.zip').is_file():p.error('embedded server ZIP is missing')
else:
    if not (server/'gamemodes/zs.amx').is_file():p.error('compile Pawn first')
    if json.loads((server/'config.json').read_text()).get('password'):p.error('public config must not have a connection password')
    tracked=subprocess.check_output(['git','ls-files','server'],cwd=ROOT,text=True).splitlines()
    files=[ROOT/name for name in tracked if not name.endswith('.zip')]
    files += [server/'gamemodes/zs.amx',server/'tests/last_server_test.txt']
    files += list((server/'scriptfiles/zs_terrain').glob('*.bin'))
    if len(list((server/'scriptfiles/zs_terrain').glob('*.bin')))!=36:raise RuntimeError('Run tools/prepare_terrain.py first')
    with zipfile.ZipFile(launcher/'assets/server.zip','w',zipfile.ZIP_DEFLATED) as z:
        for f in sorted(set(files)):
            name=f.name.lower()
            if not f.is_file() or name.endswith('.key') or '.sqlite' in name or name.endswith('.db'):raise RuntimeError('unsafe or missing release input: '+str(f))
            z.write(f,'zs-multiplayer/'+f.relative_to(server).as_posix())
    shutil.copy2(server/"schema.sql",launcher/"assets/schema.sql")
out.mkdir(parents=True)
env={**os.environ,'GOOS':'windows','GOARCH':'386','CGO_ENABLED':'0'}
subprocess.run([a.go,'build','-trimpath','-ldflags=-H=windowsgui -s -w','-o',str(out/'ZS-Launcher.exe'),'.'],cwd=launcher,env=env,check=True)
subprocess.run([a.go,'build','-trimpath','-ldflags=-s -w','-o',str(out/'ZS-Publish.exe'),'./cmd/release'],cwd=launcher,env=env,check=True)
subprocess.run([a.go,'run','./cmd/release','--key',str(key),'--version',a.tag.removeprefix('v'),'--bundle','assets/server.zip','--launcher-exe',str(out/'ZS-Launcher.exe'),'--base-url','https://github.com/ganklod8900-tech/zombie-survival-launcher/releases/download/'+a.tag,'--out',str(out)],cwd=launcher,check=True)
shutil.copy2(launcher/'server.json',out/'server.json')
shutil.copy2(out/'ZS-Launcher.exe',out/('ZS-Launcher-'+a.tag+'.exe'))
with zipfile.ZipFile(out/'ZS-Launcher-Windows.zip','w',zipfile.ZIP_DEFLATED) as z:
    for name in ('README_RU.txt','FEATURES_RU.md','UPDATES_RU.md','THIRD_PARTY_NOTICES.md','THIRD_PARTY_LICENSES.txt','LICENSE','server.json'):
        z.write(launcher/name,'ZS-Launcher/'+name)
    z.write(out/'ZS-Launcher.exe','ZS-Launcher/ZS-Launcher.exe')
    z.write(out/'ZS-Publish.exe','ZS-Launcher/tools/ZS-Publish.exe')
    for f in sorted(launcher.rglob('*')):
        if f.is_file() and f.suffix!='.lib' and (f.parent in (launcher/'assets/infected',launcher/'assets/hotkeys',launcher/'assets/launcher') or f.suffix=='.syso' or f.suffix=='.go' or f.name in ('go.mod','go.sum','server.json','THIRD_PARTY_NOTICES.md','THIRD_PARTY_LICENSES.txt') or f in (launcher/'assets/server.zip',launcher/'assets/schema.sql',launcher/'assets/client-files.json')):
            z.write(f,'ZS-Launcher/source/'+f.relative_to(launcher).as_posix())
    for source_dir in (ROOT/'client'/'hotkeys', ROOT/'client'/'graphics'):
        for source in sorted(source_dir.iterdir()):
            if source.suffix in ('.c', '.h'):
                z.write(source,'ZS-Launcher/source/'+source.relative_to(ROOT).as_posix())
    for name in ('tools/build_infected_models.py','client/models/source/makehuman-hm08.tar.gz','client/models/source/README.md'):
        z.write(ROOT/name,'ZS-Launcher/source/'+name)
(out/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.name+'\n' for f in sorted(out.iterdir()) if f.name!='SHA256SUMS.txt'))
print('Prepared',out)
