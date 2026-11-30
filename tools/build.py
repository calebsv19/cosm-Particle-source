#!/usr/bin/env python3
"""Contained P2b compiler: full rebuild, no recursive cleanup or shared builds."""
from contact_donor import prepare, validate_export
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--output', required=True)
args = parser.parse_args()
out = Path(args.output).absolute()
if out != out.resolve():
    parser.error('symlink output paths are not admitted')
if out == root or (root in out.parents and out != root / 'build'):
    parser.error('inside source tree only the dedicated build root is admitted')
marker = out / '.particle-sim-build-owner'
identity = str(root) + '\n'
allowed = {marker.name, 'particle_sim', 'lifecycle_test', 'contact_pairs_test', 'contact_response_test', 'three_body_test', 'contact_rest_test', 'command_test', 'clock_test', 'persistence_test', 'particles_test', 'boundaries_test', 'airflow_test', 'physics_field_test', 'particle_sim_result_reader', 'cjson.o', 'particle_sim_engine.h', 'build_identity.json'}
debug_dirs = {'particle_sim.dSYM', 'lifecycle_test.dSYM', 'contact_pairs_test.dSYM', 'contact_response_test.dSYM', 'three_body_test.dSYM', 'contact_rest_test.dSYM', 'command_test.dSYM', 'clock_test.dSYM', 'persistence_test.dSYM', 'particles_test.dSYM', 'boundaries_test.dSYM', 'airflow_test.dSYM', 'physics_field_test.dSYM', 'particle_sim_result_reader.dSYM'}
if out.exists():
    if not out.is_dir():
        parser.error('output must be a directory')
    entries = list(out.iterdir())
    if entries and (not marker.is_file() or marker.is_symlink() or marker.read_text() != identity):
        parser.error('refusing occupied output without matching ownership marker')
    for p in entries:
        if p.name == 'contact-donor':
            validate_export(p)
        elif p.name in debug_dirs and p.is_dir() and not p.is_symlink():
            if any(q.is_symlink() or not (q.is_file() or q.is_dir()) for q in p.rglob('*')):
                parser.error('refusing unexpected debug bundle contents')
        elif p.is_symlink() or not p.is_file() or p.name not in allowed:
            parser.error('refusing unexpected output contents')
else:
    out.mkdir(parents=True)
marker.write_text(identity)
cc = shlex.split(os.environ.get('CC', 'clang'))
flags = ['-std=c11', '-Wall', '-Wextra', '-Werror', '-Wpedantic', '-O1', '-g',
         '-fno-fast-math', '-ffp-contract=off', '-I' + str(root / 'include')]
flags += shlex.split(os.environ.get('CFLAGS', ''))
from source_sets import COMMON as common
workspace = root.parent
donor_root, donor_sources, donor_identity = prepare(workspace, out)
flags += ['-I' + str(donor_root / 'src')]
parser_root = workspace / 'shared/shape/external/cjson'
expected = {'cJSON.h': 'fda63720ffad1d007802f62204831018d167084c26e2ce08ad36f11529a90682', 'cJSON.c': 'f892717f26cf3d21b7108de50cea95b6e48092950427615fe1d8d9c46ea09cca'}
for name, digest in expected.items():
    if hashlib.sha256((parser_root / name).read_bytes()).hexdigest() != digest:
        parser.error('pinned cJSON source drift: ' + name)
flags += ['-I' + str(parser_root), '-DCJSON_NESTING_LIMIT=16']

time_root = workspace / 'shared/core/core_sim'
time_expected = {'include/core_sim_time.h': 'dd0345f9bde7e13dc5b5a491ad94cef5ee324f24f2380eae47d43ea0b795cb47', 'src/core_sim_time.c': 'd91537b2f764cfc1777237c8766bb663ce5fca9a97915121ac288d29699a90d8', 'VERSION': 'aaf6721dc37c40b4233accfc081f25776ff3bd1d2a4b9d5cea760d1c2cf86665'}
for name, digest in time_expected.items():
    if hashlib.sha256((time_root / name).read_bytes()).hexdigest() != digest:
        parser.error('pinned core_sim time source drift: ' + name)
flags += ['-I' + str(time_root / 'include')]

digest_root = workspace / 'shared/core'
digest_expected = {'core_scene_compile/src/core_scene_compile_digest.c': '16c99030275aa7f94edd77501608c5fff337505149b08e3e075bc726e9db27c5', 'core_scene_compile/include/core_scene_compile.h': '1a0aba516389f06ad9123509eda0ad642c73f11083ad21d67a05541e0f20cf93', 'core_scene_compile/VERSION': 'aaf6721dc37c40b4233accfc081f25776ff3bd1d2a4b9d5cea760d1c2cf86665', 'core_base/include/core_base.h': 'fc2ea14b5cac03ae962483caafcec17f9e62d89972a9c44a66d598f876dd2b9f'}
for name, digest in digest_expected.items():
    if hashlib.sha256((digest_root / name).read_bytes()).hexdigest() != digest:
        parser.error('pinned shared digest source drift: ' + name)
flags += ['-I' + str(digest_root / 'core_scene_compile/include'), '-I' + str(digest_root / 'core_base/include')]
collision_root = workspace / 'shared/core/core_collision3d'
collision_expected = {'src/core_collision3d.c': '21087049b20e5f15f2be8546097383b3abebcd6b87bab76289641db348dd10ce', 'include/core_collision3d.h': '48a8c5616fb29e224f040639cb945f842765af317258a2fb158be2b834d068fa', 'VERSION': '80447316529fc62014fbaa047fb67c51ac30e32830cda370405349d8d66d196c'}
for name,digest in collision_expected.items():
    if hashlib.sha256((collision_root / name).read_bytes()).hexdigest() != digest:
        parser.error('pinned core_collision3d source drift: ' + name)
flags += ['-I' + str(collision_root / 'include')]
space_root = workspace / 'shared/core/core_space'
space_expected = {'src/core_space_frame_3d.c': '8996afe1a96ea82d7338bcf8d1cf4bd3fb75f3f6c2d26c9aa96fd748ebd8283a', 'include/core_space_frame_3d.h': 'eb160df5f140b4775e54003036ebcfb2e101c6d0b81bc511a53eb604fc8b8a3e', 'VERSION': '1575e1af4a95f12f70b4ee6a6adce8160953d93ea17dc2611b90883ccc3ad3b8'}
for name,digest in space_expected.items():
    if hashlib.sha256((space_root / name).read_bytes()).hexdigest() != digest:
        parser.error('pinned core_space frame source drift: ' + name)
flags += ['-I' + str(space_root / 'include')]
compiler_version = subprocess.check_output(cc + ['--version'], text=True).splitlines()[0]
engine_inputs = {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
                 for folder in ['src', 'include'] for p in (root / folder).rglob('*') if p.is_file()}
for name in ['VERSION', 'tools/build.py', 'tools/source_sets.py', 'tools/contact_donor.py', 'Makefile']:
    engine_inputs[name] = hashlib.sha256((root / name).read_bytes()).hexdigest()
engine_id = hashlib.sha256(json.dumps({'inputs': engine_inputs, 'parser': expected, 'contact_donor': donor_identity,
    'frame': space_expected, 'exact_time': time_expected, 'collision': collision_expected, 'digest': digest_expected, 'compiler': compiler_version,
    'flags': flags}, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
(out / 'particle_sim_engine.h').write_text('#define PS_ENGINE_ID "' + engine_id + '"\n')
flags += ['-I' + str(out)]

# Keep donor-only SDK deprecations scoped to the pinned third-party unit.
subprocess.run(cc + flags + ['-Wno-deprecated-declarations', '-c', str(parser_root / 'cJSON.c'),
                             '-o', str(out / 'cjson.o')], check=True)
object_scope = tempfile.TemporaryDirectory(prefix='compile-', dir=out)
object_root = Path(object_scope.name)
objects = {}
def compiled(paths):
    result = []
    for source in paths:
        source = str(source)
        if source not in objects:
            dest = object_root / (hashlib.sha256(source.encode()).hexdigest()+'.o')
            subprocess.run(cc + flags + ['-c', source, '-o', str(dest)], check=True)
            objects[source] = str(dest)
        result.append(objects[source])
    return result
for target, entry in [('particle_sim', 'src/main.c'), ('three_body_test', 'tests/three_body_test.c'), ('lifecycle_test', 'tests/lifecycle_test.c'), ('contact_pairs_test', 'tests/contact_pairs_test.c'), ('contact_response_test', 'tests/contact_response_test.c'), ('contact_rest_test', 'tests/contact_rest_test.c'), ('command_test', 'tests/command_test.c'), ('clock_test', 'tests/clock_test.c'), ('persistence_test', 'tests/persistence_test.c'), ('particles_test', 'tests/particles_test.c'), ('boundaries_test', 'tests/boundaries_test.c'), ('airflow_test', 'tests/airflow_test.c'), ('physics_field_test', 'tests/physics_field_test.c')]:
    subprocess.run(cc + flags + compiled([str(root / p) for p in [entry] + common] + donor_sources + [str(space_root / 'src/core_space_frame_3d.c'), str(time_root / 'src/core_sim_time.c'), str(collision_root / 'src/core_collision3d.c'), str(digest_root / 'core_scene_compile/src/core_scene_compile_digest.c')]) + [str(out / 'cjson.o')] +
                   ['-o', str(out / target)], check=True)
reader_sources = ['src/contact/three_profile.c','src/contact/profile.c','src/contact/ledger.c','src/contact/world.c','src/experiment/replay_main.c', 'src/experiment/store.c',
                  'src/experiment/artifact.c', 'src/experiment/artifact_decode.c',
                  'src/runtime/observation.c', 'src/document/json.c', 'src/document/schema.c', 'src/particles/scalars.c', 'src/particles/spec.c', 'src/particles/state.c', 'src/particles/codec.c', 'src/particles/boundary_schema.c', 'src/particles/boundary_geometry.c', 'src/field/grid_schema.c', 'src/field/grid_write.c', 'src/field/grid_sample.c', 'src/field/schema.c', 'src/field/sample.c']
subprocess.run(cc + flags + compiled([str(root / p) for p in reader_sources] +
    [str(space_root / 'src/core_space_frame_3d.c'), str(time_root / 'src/core_sim_time.c'), str(collision_root / 'src/core_collision3d.c'),
     str(digest_root / 'core_scene_compile/src/core_scene_compile_digest.c')]) +
    [str(out / 'cjson.o'), '-o', str(out / 'particle_sim_result_reader')], check=True)
object_scope.cleanup()
validate_export(donor_root)
current_inputs = {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest() for folder in ['src', 'include'] for p in (root / folder).rglob('*') if p.is_file()}
for name in ['VERSION', 'tools/build.py', 'tools/source_sets.py', 'tools/contact_donor.py', 'Makefile']:
    current_inputs[name] = hashlib.sha256((root / name).read_bytes()).hexdigest()
if current_inputs != engine_inputs: raise RuntimeError('source drift during build')
inputs = common + ['src/main.c', 'tests/lifecycle_test.c', 'src/app/lifecycle.h',
                    'src/runtime/runtime.h', 'include/particle_sim/app.h', 'VERSION', 'tools/build.py']
(out / 'build_identity.json').write_text(json.dumps({
    'binary_sha256': {name: hashlib.sha256((out / name).read_bytes()).hexdigest() for name in ['particle_sim', 'particle_sim_result_reader', 'lifecycle_test', 'contact_pairs_test', 'contact_response_test', 'contact_rest_test', 'command_test', 'clock_test', 'persistence_test', 'particles_test', 'boundaries_test', 'airflow_test', 'physics_field_test']},
    'frame': {'version': (space_root / 'VERSION').read_text().strip(), 'sha256': space_expected},
    'collision': {'version': '0.1.1', 'sha256': collision_expected},
    'contact_donor': donor_identity, 'checkpoint': 'P4e-contact-profile', 'engine_id': engine_id, 'engine_inputs': engine_inputs, 'digest': digest_expected, 'source_root': str(root), 'compiler': cc, 'flags': flags,
    'compiler_version': subprocess.check_output(cc + ['--version'], text=True).splitlines()[0],
    'sha256': {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
               for folder in ['src', 'include', 'tests', 'tools']
               for p in (root / folder).rglob('*') if p.is_file()},
    'exact_time': {'source': str(time_root), 'version': '0.8.1', 'sha256': time_expected},
    'parser': {'source': str(parser_root), 'version': '1.7.18', 'sha256': expected,
               'extra_compile_flags': ['-Wno-deprecated-declarations']}
}, indent=2) + '\n')
print('Built native backend and qualification tests:', out)
