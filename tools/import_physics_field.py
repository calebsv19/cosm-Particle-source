"""Copy a bounded native PhysicsSim capture into an explicit Particle Sim template.
Inputs remain untouched. Output is a new canonical absolute JSON file. Admission
still belongs to the native shared dispatcher; use --binary to validate first.
"""
import argparse, copy, hashlib, json, math, subprocess
from pathlib import Path

def require(ok,message):
    if not ok: raise ValueError(message)

def load(path, with_hash=False):
    path = Path(path)
    if not path.is_file() or path.is_symlink() or path.stat().st_size > 2 * 1024 * 1024:
        raise ValueError('input must be bounded regular file')

    def pairs(items):
        d = {}
        for k, v in items:
            if k in d:
                raise ValueError('duplicate input key')
            d[k] = v
        return d
    with path.open('rb') as stream: data=stream.read(2*1024*1024+1)
    require(len(data)<=2*1024*1024,'input bytes exceeded')
    obj=json.loads(data, object_pairs_hook=pairs, parse_constant=lambda s: (_ for _ in ()).throw(ValueError('nonfinite input')))
    return (obj,digest(data)) if with_hash else obj

def digest(data):
    return hashlib.sha256(data).hexdigest()

def number(x):
    if not isinstance(x, (float, int)) or not math.isfinite(x) or abs(x) > 1000000.0:
        raise ValueError('native numeric range')
    return format(x, '.17g')

def convert(capture, identity, template, capture_sha):
    meta = dict(identity)
    build = meta.pop('build_id')
    require(digest(json.dumps(meta, sort_keys=True, separators=(',', ':')).encode()) == build, 'build identity mismatch')
    require(digest(json.dumps(identity['producer_source_sha256'], sort_keys=True, separators=(',', ':')).encode()) == identity['source_id'], 'source identity mismatch')
    require(capture['capture_schema'] == 'particle_sim_native_periodic_capture_v1' and capture['kind'] in ('constant', 'shear'), 'capture contract refused')
    n = capture['n']
    require(type(n) == int and 4 <= n <= 8, 'capture contract refused')
    require(1 <= len(capture['history']) <= 4, 'capture contract refused')
    e = copy.deepcopy(template)
    e['profile'] = 'stokes_physics_sim_v1'
    f = e['airflow']
    require(f['schema'] == 'particle_sim_analytic_airflow_v1', 'capture contract refused')
    require(str(capture['rate']) == e['timebase']['ticks_per_second'], 'capture contract refused')
    f['support'] = dict(min=['0'] * 3, max=['2'] * 3)
    require(all(float(v)==0 for row in f['gradient'] for v in row), 'unsupported authored reconstruction')
    require(f['solids']==[], 'unsupported authored obstacles')
    history = []
    for i, row in enumerate(capture['history']):
        fields = row['fields']
        require(fields['schema'] == 'physics_sim_cartesian3d_fields_v1', 'capture contract refused')
        require(fields['ordering'] == 'q=(k*Ny+j)*Nx+i; velocity row is lower X/Y/Z face m/s; pressure cell-center Pa; duct upper Y/Z normal wall faces implicitly zero', 'capture contract refused')
        require(fields['spacing_m'] == [2 / n] * 3 and len(fields['velocity_faces_m_s']) == n ** 3, 'capture contract refused')
        require(row['ticks'] >= 0 and (not i or row['ticks'] > capture['history'][i - 1]['ticks']), 'capture contract refused')
        require(0 <= row['residual'] <= 1e-11 and 0 <= row['divergence'] < 1e-08, 'capture contract refused')
        faces = [';'.join(map(number, v)) for v in fields['velocity_faces_m_s']]
        require(all((len(v) == 3 for v in fields['velocity_faces_m_s'])), 'capture contract refused')
        history.append(dict(ticks=str(row['ticks']), sequence=str(i + 1), residual=number(row['residual']), divergence=number(row['divergence']), payload_sha256=digest(('\n'.join(faces) + '\n').encode()), faces=faces))
    f['knots'] = [dict(ticks=v['ticks'], velocity=['0'] * 3) for v in history]
    steady = capture['kind'] == 'constant'
    require(not steady or len(history) == 1, 'capture contract refused')
    if not steady:
        require(f['until_ticks'] == history[-1]['ticks'], 'capture contract refused')
    run = digest(json.dumps(dict(build_id=build, capture_sha256=capture_sha), sort_keys=True, separators=(',', ':')).encode())
    source = dict(program='physics_sim', profile='periodic3d_unforced_v1', source_id=identity['source_id'], build_id=build, run_id=run, coordinate_system='right_handed_z_up_meters', units='si_m_kg_s', layout='lower_mac_xyz', boundary='periodic_xyz', obstacles='none', sampling='containing_cell_adjacent_faces', domain=e['timebase']['domain'], ticks_per_second=str(capture['rate']), grid=[str(n)] * 3, length=['2'] * 3, density='1', viscosity='0.050000000000000003', accepted=True, steady_reuse=steady, history=history)
    f['density'] = source['density']
    f['viscosity'] = source['viscosity']
    e['airflow'] = dict(schema='particle_sim_physics_sim_airflow_v1', analytical=f, source=source, expected={k: source[k] for k in ('source_id', 'build_id', 'run_id')})
    return e

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('capture', 'identity', 'template', 'output'):
        p.add_argument('--' + name, required=True, type=Path)
    p.add_argument('--binary', type=Path)
    a = p.parse_args()
    out = a.output.absolute()
    if out != out.resolve() or out.exists():
        p.error('output must be new canonical absolute path')
    cap, capture_sha = load(a.capture, with_hash=True)
    identity = load(a.identity)
    template = load(a.template)
    e = convert(cap, identity, template, capture_sha)
    data = json.dumps(e, separators=(',', ':')) + '\n'
    if a.binary:
        request = dict(schema='particle_sim_command_v1', op='validate', args=dict(experiment=e))
        proc = subprocess.run([str(a.binary), '--request'], input=json.dumps(request), capture_output=True, text=True, timeout=20)
        if proc.returncode or not json.loads(proc.stdout)['ok']:
            raise RuntimeError('native admission refused: ' + proc.stdout + proc.stderr)
    with out.open('x') as f:
        f.write(data)
    print(json.dumps(dict(ok=True, output=str(out), sha256=digest(data.encode()), run_id=e['airflow']['source']['run_id'])))
if __name__ == '__main__':
    main()
