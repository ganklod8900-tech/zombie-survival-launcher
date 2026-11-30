import unittest,tempfile,tarfile,io,hashlib,sys,shutil
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from tools import install_runtime as installer
class InstallerTests(unittest.TestCase):
    def test_pinned_extract_preserves_game_and_saves(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp=Path(tmp);root=tmp/'project';root.mkdir();archive=tmp/'runtime.tar.gz'
            (root/'config.json').write_text('keep config')
            (root/'gamemodes').mkdir();(root/'gamemodes/zs.amx').write_bytes(b'keep game')
            with tarfile.open(archive,'w:gz') as tar:
                for name,data in [('Server/omp-server',b'runtime'),('Server/components/Pawn.so',b'component'),('Server/config.json',b'overwrite'),('Server/gamemodes/zs.amx',b'overwrite')]:
                    info=tarfile.TarInfo(name);info.size=len(data);info.mode=0o755;tar.addfile(info,io.BytesIO(data))
            digest=hashlib.sha256(archive.read_bytes()).hexdigest()
            def retrieve(url,dest):shutil.copy2(archive,dest);return dest,None
            with patch.object(installer,'ROOT',root),patch.object(installer,'ASSETS',{'Linux':('runtime.tar.gz',digest)}),patch.object(installer.platform,'system',return_value='Linux'),patch.object(installer.platform,'machine',return_value='x86_64'),patch.object(installer.urllib.request,'urlretrieve',side_effect=retrieve):installer.main()
            self.assertEqual((root/'config.json').read_text(),'keep config')
            self.assertEqual((root/'gamemodes/zs.amx').read_bytes(),b'keep game')
            self.assertTrue((root/'components/Pawn.so').exists())
            self.assertTrue((root/'scriptfiles').is_dir())
if __name__=='__main__':unittest.main()
