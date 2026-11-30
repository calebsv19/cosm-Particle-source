from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
root = Path(tempfile.mkdtemp(prefix='particle-p04-wire-', dir='/private/tmp'))
p = subprocess.run([sys.executable, str(Path(__file__).with_name('persistence_smoke.py')),
                    str(Path(sys.argv[1]).resolve()), str(root/'fixtures')])
if p.returncode:
    print('Retained failed wire persistence fixtures:', root)
    raise SystemExit(p.returncode)
shutil.rmtree(root)
