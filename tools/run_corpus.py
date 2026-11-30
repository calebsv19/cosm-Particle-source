#!/usr/bin/env python3
"""Run the fixed, bounded foundation corpus through the public NDJSON transport.

Output must be a new canonical absolute directory. Preserve it on failure. The
transcript records concrete guards/paths, so it is evidence, not a reusable script.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import select
import subprocess
import time

MUTATIONS = frozenset(('replace', 'run', 'step', 'pause', 'reset', 'scenario_save',
                      'scenario_open', 'checkpoint_save', 'checkpoint_open',
                      'result_export', 'result_open', 'particle_create', 'particle_remove'))


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def field(value, path):
    for key in path.split('.'):
        value = value[key]
    return value


class Agent:
    def __init__(self, binary, transcript):
        self.p = subprocess.Popen([str(binary), '--agent-stdio'], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.transcript = transcript
        self.pending = b''

    def send(self, request, label):
        wire = json.dumps(request, separators=(',', ':')).encode() + b'\n'
        require(len(wire) <= 16384, 'corpus request exceeds small-runner bound')
        # The fixed corpus has small requests (<16KiB) and replies; no bulk pipe IO.
        self.p.stdin.write(wire)
        self.p.stdin.flush()
        deadline = time.monotonic() + 10
        while b'\n' not in self.pending:
            remaining = deadline - time.monotonic()
            require(remaining > 0, 'agent reply timeout: ' + label)
            ready, _, _ = select.select([self.p.stdout], [], [], remaining)
            require(ready, 'agent reply timeout: ' + label)
            data = os.read(self.p.stdout.fileno(), 4096)
            require(data, 'agent closed output: ' + label)
            self.pending += data
            require(len(self.pending) <= 8192, 'agent reply exceeds bound')
        line, self.pending = self.pending.split(b'\n', 1)
        reply = json.loads(line)
        self.transcript.write(json.dumps(dict(label=label, request=request, reply=reply)) + '\n')
        self.transcript.flush()
        return reply

    def close(self):
        self.p.stdin.close()
        try:
            code = self.p.wait(timeout=10)
        except subprocess.TimeoutExpired:
            self.p.kill()
            self.p.wait(timeout=5)
            raise RuntimeError('owned agent failed to exit after EOF')
        diagnostic = self.p.stderr.read(16384).decode(errors='replace')
        self.p.stdout.close()
        self.p.stderr.close()
        require(code == 0 and not diagnostic, 'agent failed: ' + diagnostic)


def run(binary, output, profile):
    corpus_path = Path(__file__).resolve().parents[1] / ('examples/contact_corpus.json' if profile=='sphere_contact_friction_v1' else 'examples/physics_field_corpus.json' if profile=='stokes_physics_sim_v1' else 'examples/airflow_corpus.json' if profile=='stokes_analytic_v1' else 'examples/boundary_corpus.json' if profile=='fixed_planes_v1' else 'examples/particle_corpus.json' if profile=='independent_gravity_v1' else 'examples/foundation_corpus.json')
    require(corpus_path.stat().st_size <= 32768, 'corpus exceeds 32KiB')
    corpus = json.loads(corpus_path.read_text())
    require(corpus['schema'] == 'particle_sim_corpus_v1', 'unsupported corpus schema')
    require(0 < len(corpus['steps']) <= 64, 'corpus step bound')
    replies, requests = {}, {}
    checks, operations = 0, set()

    def resolve(value):
        if isinstance(value, dict):
            return {k: resolve(v) for k, v in value.items()}
        if isinstance(value, list):
            return [resolve(v) for v in value]
        if value == '$experiment':
            return corpus['experiment']
        if isinstance(value, str) and value.startswith('$'):
            return field(replies, value[1:])
        if isinstance(value, str) and value.startswith('@output/'):
            name = value[len('@output/'):]
            require(name in ('scenario.psa', 'checkpoint.psa', 'result.psa'), 'unowned corpus path')
            return str(output / name)
        return value

    with (output / 'transcript.ndjson').open('x') as transcript:
        agent = Agent(binary, transcript)
        try:
            for step in corpus['steps']:
                name = step['name']
                require(name not in replies, 'duplicate corpus label')
                before = agent.send(dict(schema='particle_sim_command_v1', op='inspect', args={}), name + ':before')
                require(before.get('ok') is True, 'inspection failed')
                if 'retry_of' in step:
                    request = requests[step['retry_of']]
                else:
                    op = step['op']
                    request = dict(schema='particle_sim_command_v1', op=op, args=resolve(step['args']))
                    if op in MUTATIONS:
                        request.update(instance=before['instance'], expected_revision=before['revision'],
                                       request_id=str(int(before['highest_request_id']) + 1))
                reply = agent.send(request, name)
                requests[name], replies[name] = request, reply
                operations.add(request['op'])
                for path, expected in step['expect'].items():
                    require(field(reply, path) == expected, f'{name}: {path}: {reply}')
                    checks += 1
                after = agent.send(dict(schema='particle_sim_command_v1', op='inspect', args={}), name + ':after')
                require(after.get('ok') is True, 'inspection failed')
                if not reply['ok'] or request['op'] not in MUTATIONS or 'retry_of' in step:
                    require(after == before, name + ': read/refusal/retry changed accepted state')
                else:
                    require(int(after['revision']) == int(before['revision']) + 1,
                            name + ': mutation did not commit exactly once')
                checks += 1
            advertised = set(replies['capabilities']['capabilities']['operations'])
            if profile not in ('stokes_analytic_v1','stokes_physics_sim_v1'):advertised -= {'field_sample'}
            if profile=='clock_only_v1':
                advertised -= {'particle_create','particle_remove','particle_read','trajectory_read','ledger'}
            require(advertised <= operations, 'corpus misses advertised operations')
            checks += 1
        finally:
            agent.close()
    reader = subprocess.run([str(binary.parent / 'particle_sim_result_reader'), str(output / 'result.psa')],
                            capture_output=True, text=True, timeout=10)
    require(reader.returncode == 0 and not reader.stderr, 'independent reader failed: ' + reader.stderr)
    replay = json.loads(reader.stdout)
    require(replay['ok'] and replay['observation']['ticks'] == '84', 'independent replay differs')
    checks += 1
    (output / 'reader.json').write_text(json.dumps(replay, indent=2) + '\n')
    artifacts = {}
    for kind in ('scenario', 'checkpoint', 'result'):
        path = output / (kind + '.psa')
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        require(digest == replies[kind]['artifact']['artifact_id'], kind + ': file identity differs')
        artifacts[path.name] = dict(sha256=digest, bytes=path.stat().st_size)
        checks += 1
    return dict(ok=True, schema='particle_sim_corpus_result_v1', profile=profile, steps=len(corpus['steps']),
                checks=checks, operations=sorted(advertised), engine_id=replies['capabilities']['capabilities']['engine_id'],
                corpus_sha256=hashlib.sha256(corpus_path.read_bytes()).hexdigest(),
                binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(), artifacts=artifacts,
                final_ticks='84', physical_motion_exercised=profile!='clock_only_v1')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['clock_only_v1','independent_gravity_v1','fixed_planes_v1','stokes_analytic_v1','stokes_physics_sim_v1','sphere_contact_friction_v1'], default='clock_only_v1')
    parser.add_argument('--binary', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    output = args.output
    if not output.is_absolute() or output != output.resolve():
        parser.error('output must be a canonical absolute path (use /private/tmp, not /tmp)')
    if not output.parent.is_dir():
        parser.error('output parent must already exist')
    try:
        output.mkdir(exist_ok=False)
    except FileExistsError:
        parser.error('output must not already exist; existing content is preserved')
    try:
        summary = run(args.binary.resolve(strict=True), output, args.profile)
    except Exception as error:
        summary = dict(ok=False, error=str(error), retained_output=str(output))
    (output / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(json.dumps(summary, sort_keys=True))
    return 0 if summary['ok'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
