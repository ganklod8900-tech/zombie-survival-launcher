"""Refresh the launcher's embedded server ZIP after Pawn compilation (development only)."""
from pathlib import Path
import subprocess,zipfile
root=Path(__file__).resolve().parents[1]
server=root/'server'
names=subprocess.check_output(['git','ls-files','server'],cwd=root,text=True).splitlines()
files=[root/n for n in names if not n.endswith('.zip')]
files += [server/'gamemodes/zs.amx',server/'tests/last_server_test.txt']
files += list((server/'scriptfiles/zs_terrain').glob('*.bin'))
if len(list((server/'scriptfiles/zs_terrain').glob('*.bin')))!=36:raise RuntimeError('Run tools/prepare_terrain.py first')
with zipfile.ZipFile(root/'launcher/assets/server.zip','w',zipfile.ZIP_DEFLATED) as archive:
    for f in sorted(set(files)):
        if not f.is_file() or f.name.endswith(('.key','.sqlite','.db','.dat')):raise RuntimeError('Unsafe or missing input: '+str(f))
        archive.write(f,'zs-multiplayer/'+f.relative_to(server).as_posix())
