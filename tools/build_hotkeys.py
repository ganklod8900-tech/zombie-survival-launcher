"""Build the original x86 key bridge with Zig 0.14.1; no SAMP/GTA binary included."""
import argparse,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--zig',required=True);a=p.parse_args()
subprocess.run([a.zig,'cc','-target','x86-windows-gnu','-std=c11','-shared','-Os','-s','-o',str(root/'launcher/assets/hotkeys/ZS-Keys.asi'),str(root/'client/hotkeys/zs_keys.c'),'-lbcrypt','-luser32','-lgdi32'],check=True)
