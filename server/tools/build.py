import os,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
compiler=ROOT/'qawno'/('pawncc.exe' if os.name=='nt' else 'pawncc')
if not compiler.exists(): raise SystemExit('Install runtime first: python tools/install_runtime.py')
env=os.environ.copy()
if os.name!='nt': env['LD_LIBRARY_PATH']=str(compiler.parent)+':'+env.get('LD_LIBRARY_PATH','')
subprocess.run([str(compiler),str(ROOT/'gamemodes/zs.pwn'),'-i'+str(ROOT/'qawno/include'),'-o'+str(ROOT/'gamemodes/zs.amx'),'-d2','-E'],cwd=ROOT,env=env,check=True)
