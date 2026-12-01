"""Download the pinned factual SA terrain field; no plugin binary is used.
Generated chunks are installed as immutable data, separately from saves.
"""
import hashlib,urllib.request,zipfile,argparse
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--archive',type=Path);a=p.parse_args()
cache=a.archive or Path('/tmp/zs-mapandreas-v1.2.1.zip')
if not cache.exists():
    urllib.request.urlretrieve('https://github.com/philip1337/samp-plugin-mapandreas/releases/download/v1.2.1/MapAndreas-linux-x86.zip',cache)
if hashlib.sha256(cache.read_bytes()).hexdigest()!='028a73e42f2c397abbcb04d1c75e18b5a66e4f05821544c2d20be39ed363c05b':raise RuntimeError('Terrain archive checksum mismatch')
with zipfile.ZipFile(cache) as z:data=z.read('linux/scriptfiles/SAfull.hmap')
assert len(data)==72000000 and hashlib.sha256(data).hexdigest()=='07e37ce9f70bc88d57589c92751915df1d24f40d62eb5c6d81dda4927232e1fb'
out=ROOT/'server/scriptfiles/zs_terrain';out.mkdir(parents=True,exist_ok=True)
for i in range(36):(out/f'{i:02}.bin').write_bytes(data[i*2000000:(i+1)*2000000])
print('Prepared 36 verified one-metre height chunks')
