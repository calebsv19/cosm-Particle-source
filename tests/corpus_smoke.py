"""Public corpus usability: optimized Python, readback, and create-only output."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
runner = Path(__file__).resolve().parents[1] / 'tools/run_corpus.py'
root = Path(tempfile.mkdtemp(prefix='particle-p05-corpus-test-', dir='/private/tmp'))

def check(ok, message):
    if not ok:
        raise RuntimeError(message)

def run(output, executable=binary):
    return subprocess.run([sys.executable, '-O', str(runner), '--binary', str(executable),
                           '--output', str(output)], capture_output=True, text=True, timeout=30)

try:
    output = root / 'example'
    result = run(output)
    check(result.returncode == 0, result.stdout + result.stderr)
    summary = json.loads((output / 'summary.json').read_text())
    check(summary['ok'] and summary['steps'] == 26 and summary['checks'] == 89,
          'corpus acceptance coverage changed')
    check(len(summary['operations']) == 17, 'operation coverage')
    check(summary['binary_sha256'] == hashlib.sha256(binary.read_bytes()).hexdigest(), 'binary identity')
    before = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in output.iterdir()}
    check(run(output).returncode == 2, 'occupied output accepted')
    check(before == {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in output.iterdir()},
          'occupied output changed')
    (root / 'alias').symlink_to(output, target_is_directory=True)
    check(run(root / 'alias').returncode == 2, 'symlink output accepted')
    failure = run(root / 'failure', root / 'missing-binary')
    check(failure.returncode == 1 and not json.loads((root / 'failure/summary.json').read_text())['ok'],
          'failure did not retain diagnostic result')
    print('PASS: corpus 26 commands / 89 checks / all17 operations, optimized-Python run, binary/file identities, occupied/symlink preservation, retained failure diagnostic')
except Exception:
    print('FAILED: fixtures retained:', root, file=sys.stderr)
    raise
else:
    shutil.rmtree(root)
