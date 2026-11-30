"""Own and retire successful P2a smoke/corpus fixtures; retain failures."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
source=Path(__file__).resolve().parents[1]
root=Path(tempfile.mkdtemp(prefix='particle-p2a-smoke-',dir='/private/tmp'))
try:
    subprocess.run([sys.executable,str(source/'tests/airflow_smoke.py'),sys.argv[1],str(root/'wire')],check=True,timeout=120)
    subprocess.run([sys.executable,str(source/'tools/run_corpus.py'),'--binary',sys.argv[1],'--profile','stokes_analytic_v1','--output',str(root/'corpus')],check=True,timeout=30)
except Exception:
    print('FAILED: fixtures retained:',root,file=sys.stderr)
    raise
else:
    shutil.rmtree(root)
