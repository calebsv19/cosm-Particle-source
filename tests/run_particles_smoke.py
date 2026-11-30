"""Owned fixtures for P1a wire and physical corpus; preserve failures."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
root=Path(tempfile.mkdtemp(prefix='particle-p1a-smoke-',dir='/private/tmp'))
source=Path(__file__).resolve().parents[1]
try:
    subprocess.run([sys.executable,str(source/'tests/particles_smoke.py'),sys.argv[1],str(root/'physical')],check=True,timeout=120)
    subprocess.run([sys.executable,str(source/'tools/run_corpus.py'),'--binary',sys.argv[1],
                    '--profile','independent_gravity_v1','--output',str(root/'corpus')],check=True,timeout=30)
except Exception:
    print('FAILED: fixtures retained:',root,file=sys.stderr)
    raise
else:
    shutil.rmtree(root)
