#!/usr/bin/env python3
import hashlib,os,platform,shutil,tarfile,tempfile,urllib.request,zipfile
from pathlib import Path,PurePosixPath
ROOT=Path(__file__).resolve().parents[1]
RELEASE='v1.6.7.3218'
ASSETS={
 'Windows':('open.mp-win-x86.zip','db44b6cedc78e79fa4c7470ec81186ad9e880ad34529ae78fddfea70ec603223'),
 'Linux':('open.mp-linux-x86.tar.gz','0f7bfe70bb68ea780fe24a910b69412046e53d10feb65a9d4a9de8ff1f7f1329')}
PROTECTED={'config.json','gamemodes','scriptfiles','bans.json','filterscripts','npcmodes','models'}
def main():
    system=platform.system()
    if system not in ASSETS: raise SystemExit('Supported server hosts: Windows or Linux x86/x86_64')
    if system=='Linux' and platform.machine() not in ('x86_64','i686','i386'): raise SystemExit('Linux runtime requires x86/x86_64')
    name,digest=ASSETS[system]
    with tempfile.TemporaryDirectory() as folder:
        path=Path(folder)/name
        urllib.request.urlretrieve(f'https://github.com/openmultiplayer/open.mp/releases/download/{RELEASE}/{name}',path)
        with path.open('rb') as source:
            actual=hashlib.file_digest(source,'sha256').hexdigest()
        if actual!=digest: raise SystemExit('SHA-256 mismatch; nothing installed')
        def target(name):
            parts=PurePosixPath(name.replace('\\','/')).parts
            if parts and parts[0].lower()=='server': parts=parts[1:]
            if not parts or parts[0] in PROTECTED: return None
            if any(p in ('..','') for p in parts) or PurePosixPath(*parts).is_absolute(): raise ValueError('Unsafe archive path')
            dest=ROOT.joinpath(*parts)
            if not dest.resolve().is_relative_to(ROOT.resolve()): raise ValueError('Archive path escapes root')
            dest.parent.mkdir(parents=True,exist_ok=True); return dest
        if name.endswith('.zip'):
            with zipfile.ZipFile(path) as archive:
                for entry in archive.infolist():
                    if entry.is_dir(): continue
                    dest=target(entry.filename)
                    if dest:
                        with archive.open(entry) as src,dest.open('wb') as out: shutil.copyfileobj(src,out)
        else:
            with tarfile.open(path) as archive:
                for entry in archive:
                    if not entry.isfile(): continue
                    dest=target(entry.name)
                    if dest:
                        with archive.extractfile(entry) as src,dest.open('wb') as out: shutil.copyfileobj(src,out)
                        dest.chmod(entry.mode&0o777)
    for directory in ('models','npcmodes','filterscripts','scriptfiles'):(ROOT/directory).mkdir(exist_ok=True)
    print('Pinned open.mp installed; custom config, gamemode and saves preserved.')
    print('Next: python manage.py init; python manage.py add-player Your_Name; python start.py')
if __name__=='__main__': main()
