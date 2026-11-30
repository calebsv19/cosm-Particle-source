from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
root = Path(tempfile.mkdtemp(prefix='particle-p04-native-', dir='/private/tmp'))
p = subprocess.run([str(Path(sys.argv[1]).resolve()), str(root)])
if p.returncode:
    print('Retained failed native persistence fixture:', root)
    raise SystemExit(p.returncode)
assert not list(root.iterdir()), list(root.iterdir())
shutil.rmtree(root)
