"""Compile existing native PhysicsSim solver/observers in a new owned output root.
No producer builds, clean targets, source writes or installed binaries are used.
"""

def require(ok, message):
    if not ok:
        raise ValueError(message)
import argparse, hashlib, json, os, shlex, subprocess
from pathlib import Path
p = argparse.ArgumentParser()
p.add_argument('--producer', required=True, type=Path)
p.add_argument('--output', required=True, type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[1]
src = a.producer.resolve()
out = a.output.absolute()
if out != out.resolve() or out.exists():
    p.error('output must be new canonical absolute directory')
out.mkdir(parents=True)
units = 'cfd_obstacle3d cfd_obstacle3d_box cfd_obstacle3d_reconstruction cfd_obstacle3d_mixed cfd_obstacle3d_observation cfd_transient3d_observation cfd_3d_harmonic cfd_wall3d cfd_wall3d_reference cfd_startup3d cfd_startup3d_reference cfd_mixed3d cfd_cartesian3d cfd_duct3d cfd_sparse_mg cfd_memory cfd_open3d cfd_open3d_observation cfd_periodic3d cfd_3d_session cfd_3d_observation cfd_channel cfd_channel_observation'.split()
inputs = [src / 'src/app' / (s + '.c') for s in units] + list((src / 'include/app').glob('cfd*.h')) + [src / 'VERSION']
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
before = {str(f.relative_to(src)): sha(f) for f in inputs}
cc = shlex.split(os.environ.get('CC', 'clang'))
flags = ['-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-fno-fast-math', '-ffp-contract=off', '-I' + str(src / 'include')] + shlex.split(os.environ.get('CFLAGS', ''))
require(not any('-DNDEBUG' in x for x in flags), 'capture assertions must remain enabled')
jsonflags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'json-c'], text=True))
subprocess.run(cc + flags + [str(root / 'tools/physics_sim_capture.c')] + [str(src / 'src/app' / (s + '.c')) for s in units] + jsonflags + ['-lm', '-o', str(out / 'capture')], check=True)
require(before == {str(f.relative_to(src)): sha(f) for f in inputs}, 'producer drift during compilation')
source_id = hashlib.sha256(json.dumps(before, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
meta = dict(producer=str(src), producer_source_sha256=before, source_id=source_id, compiler=subprocess.check_output(cc + ['--version'], text=True).splitlines()[0], flags=flags, json_c=jsonflags, harness_sha256=sha(root / 'tools/physics_sim_capture.c'), binary_sha256=sha(out / 'capture'))
meta['build_id'] = hashlib.sha256(json.dumps(meta, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
(out / 'identity.json').write_text(json.dumps(meta, indent=2) + '\n')
print('PASS: contained native producer capture build', out)
