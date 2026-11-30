#!/usr/bin/env python3
import os,subprocess,threading,time,signal,sys
from tools.persistence import ROOT,DB,initialize,backup,server_lock

def main():
    executable=ROOT/('omp-server.exe' if os.name=='nt' else 'omp-server')
    if not executable.exists(): raise RuntimeError('Run: python tools/install_runtime.py')
    for flag in ('selftest.flag','restartcheck.flag','crashcheck.flag','migrationcheck.flag','v2migrationcheck.flag','v3migrationcheck.flag','v4migrationcheck.flag','campaignmid.flag','campaignresume.flag'):
        if (ROOT/'scriptfiles'/flag).exists(): raise RuntimeError(f'Remove test-only {flag} before hosting')
    if (DB.parent/'restore.pending').exists(): raise RuntimeError('An interrupted restore is pending; rerun manage.py restore before starting')
    with server_lock():
        initialize(lock_held=True); backup()
        stop=threading.Event()
        def snapshots():
            while not stop.wait(600):
                try: print('Backup:',backup(),flush=True)
                except Exception as e: print('BACKUP FAILED:',e,flush=True)
        worker=threading.Thread(target=snapshots,daemon=True); worker.start()
        child=subprocess.Popen([str(executable)],cwd=ROOT,stdin=subprocess.PIPE,text=True)
        if '--controlled' in sys.argv:
            def control():
                # EOF also stops safely when the launcher exits unexpectedly.
                for line in sys.stdin:
                    if line.strip() == 'stop': break
                if child.poll() is None:
                    try: child.stdin.write('exit\n'); child.stdin.flush()
                    except (OSError,ValueError): pass
            threading.Thread(target=control,daemon=True).start()
        try:
            while child.poll() is None: time.sleep(.2)
        except KeyboardInterrupt:
            print('Saving and stopping server...',flush=True)
            try:
                child.stdin.write('exit\n'); child.stdin.flush(); child.wait(timeout=20)
            except (OSError,subprocess.TimeoutExpired):
                child.terminate(); child.wait(timeout=10)
        finally:
            stop.set(); worker.join(timeout=10)
            if child.poll() is None: child.terminate(); child.wait(timeout=10)
            backup()
        return child.returncode
if __name__=='__main__':
    try: raise SystemExit(main())
    except RuntimeError as e: raise SystemExit(str(e))
