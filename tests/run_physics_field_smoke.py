"""Verify P2b with an explicit contained producer capture build."""
from pathlib import Path
import shutil,subprocess,sys,tempfile
r=Path(__file__).resolve().parents[1];root=Path(tempfile.mkdtemp(prefix='particle-p2b-smoke-',dir='/private/tmp'))
try:
 subprocess.run([sys.executable,str(r/'tests/physics_field_smoke.py'),sys.argv[1],str(root/'wire'),sys.argv[2]],check=True,timeout=120)
 subprocess.run([sys.executable,str(r/'tests/physics_import_smoke.py'),sys.argv[1],sys.argv[2]],check=True,timeout=60)
 subprocess.run([sys.executable,str(r/'tools/run_corpus.py'),'--binary',sys.argv[1],'--profile','stokes_physics_sim_v1','--output',str(root/'corpus')],check=True,timeout=30)
except Exception:
 print('FAILED: fixtures retained:',root,file=sys.stderr);raise
else:shutil.rmtree(root)
