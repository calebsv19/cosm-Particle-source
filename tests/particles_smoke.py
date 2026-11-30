"""Independent P1a analytical, transaction, ledger, restart and frozen-read proof."""
import copy
from fractions import Fraction
import hashlib
import json
import math
from pathlib import Path
import select
import subprocess
import sys
import time

binary = Path(sys.argv[1]).resolve()
root = Path(sys.argv[2]).resolve()
root.mkdir(exist_ok=False)
foreign = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else None
checks = 0
agents = []

def check(ok, detail=None):
    global checks
    if not ok:
        raise RuntimeError(str(detail))
    checks += 1

def particle(id='1', mass='0.25', x=None, v=None):
    return dict(id=id, material='1', mass=mass, radius='0.01',
                position=x or ['0', '0', '10'], velocity=v or ['1', '2', '3'])

def experiment(rate=100, gravity=None, particles=None, total=None):
    return dict(schema='particle_sim_experiment_v1', profile='independent_gravity_v1',
                name='analytical physical test', coordinate_system='right_handed_z_up_meters',
                timebase=dict(domain='1', ticks_per_second=str(rate)), step_ticks='1',
                total_steps=str(total or rate), gravity=gravity or ['0', '0', '-9.81'],
                escape_box=dict(min=['-1000']*3, max=['1000']*3), tracked_ids=['1'],
                particles=particles or [particle()])

class Agent:
    def __init__(self):
        self.p = subprocess.Popen([str(binary), '--agent-stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.pending = b''
        agents.append(self)
    def send(self, request):
        self.p.stdin.write(json.dumps(request).encode()+b'\n'); self.p.stdin.flush()
        deadline = time.monotonic()+10
        while b'\n' not in self.pending:
            ready, _, _ = select.select([self.p.stdout], [], [], max(0, deadline-time.monotonic()))
            check(bool(ready), 'reply timeout')
            import os
            data = os.read(self.p.stdout.fileno(), 4096)
            check(bool(data), 'unexpected EOF')
            self.pending += data
        row, self.pending = self.pending.split(b'\n', 1)
        return json.loads(row)
    def read(self, op='inspect', args=None):
        reply = self.send(dict(schema='particle_sim_command_v1', op=op, args=args or {}))
        check(reply['ok'], reply)
        return reply
    def mutate(self, op, args=None, error=None):
        before = self.read()
        request = dict(schema='particle_sim_command_v1', op=op, args=args or {},
                       instance=before['instance'], expected_revision=before['revision'],
                       request_id=str(int(before['highest_request_id'])+1))
        reply = self.send(request)
        if error:
            check(not reply['ok'] and reply['error'] == error, reply)
            check(self.read() == before, ('refusal changed state', op))
        else:
            check(reply['ok'], reply)
        return request, reply
    def close(self):
        self.p.stdin.close()
        try:
            check(self.p.wait(timeout=10) == 0, 'agent EOF exit')
        except subprocess.TimeoutExpired:
            self.p.kill(); self.p.wait(timeout=5); raise

def close_enough(actual, expected):
    a, e = float(actual), float(expected)
    error = abs(a-e)
    check(error <= 1e-9+1e-11*abs(e), (a, e, error))
    return error

def freeze_rewrite(path, edit):
    raw = path.read_bytes(); header, payload = raw.split(b'\n\n', 1)
    obj = json.loads(payload); edit(obj)
    payload = json.dumps(obj, separators=(',', ':')).encode()
    rows = header.splitlines(); rows[3] = b'payload '+str(len(payload)).encode()
    rows[4] = b'sha256 '+hashlib.sha256(payload).hexdigest().encode()
    target = root / ('bad-'+str(len(list(root.glob('bad-*'))))+'.psa')
    target.write_bytes(b'\n'.join(rows)+b'\n\n'+payload)
    return target

try:
    errors = []
    # Independent Fraction oracle across exact common times and three step sizes.
    for gravity in (['0']*3, ['0', '0', '-9.81'], ['1.25', '-2.5', '-9.81']):
        for rate in (100, 200, 400):
            a = Agent(); e = experiment(rate, gravity)
            a.mutate('replace', dict(experiment=e))
            worst = 0
            for delta in (rate//4, rate//4, rate//2):
                a.mutate('step', dict(steps=str(delta)))
                state = a.read(); index = int(state['clock']['completed_steps'])
                t = Fraction(index, rate); p = a.read('particle_read', dict(id='1'))['particle']
                for k in range(3):
                    x0, v0, g = map(Fraction, (e['particles'][0]['position'][k], e['particles'][0]['velocity'][k], gravity[k]))
                    worst = max(worst, close_enough(p['position'][k], x0+v0*t+g*t*t/2),
                                close_enough(p['velocity'][k], v0+g*t))
                obs = a.read('observe')['observation']; check(obs['particle_count']==1, obs)
                check(Fraction(int(obs['seconds']['numerator']), int(obs['seconds']['denominator'])) == t)
            errors.append(dict(gravity=gravity, rate=rate, max_absolute_error=worst))
    a, b = Agent(), Agent()
    for agent in (a, b): agent.mutate('replace', dict(experiment=experiment()))
    a.mutate('step', dict(steps='100'))
    for _ in range(10): b.mutate('step', dict(steps='10'))
    check(a.read('particle_read', dict(id='1'))['particle']==b.read('particle_read', dict(id='1'))['particle'])
    check(a.read('ledger')['ledger']==b.read('ledger')['ledger'])
    # Aliasing/no advance on read and replayed accepted create/remove IDs.
    saved = a.read('particle_read', dict(id='1')); changed = copy.deepcopy(saved); changed['particle']['mass']='999'
    before = a.read(); check(a.read('particle_read', dict(id='1'))==saved); check(a.read()==before)
    a.mutate('reset'); check(a.read('particle_read',dict(id='1'))['particle']['position']==['0','0','10'])
    # Physical admission refusals, including duplicate identity and all scalar categories.
    invalid = []
    for key, value in [('mass','0'),('mass','-1'),('mass','1e-13'),('mass','1e13'),('radius','0'),('material','33'),('mass','nan'),('mass','1e999')]:
        e = experiment(); e['particles'][0][key]=value; invalid.append((e,'particle_range'))
    for value in ('nan','1e999',' 1','0x1p0','01','1e-999'):
        e=experiment();e['particles'][0]['position'][0]=value;invalid.append((e,'particle_range'))
    e=experiment();e['particles'].append(copy.deepcopy(e['particles'][0]));invalid.append((e,'particle_id_order'))
    e=experiment();e['particles'][0]['position'][0]='1001';invalid.append((e,'particle_outside'))
    e=experiment();e['tracked_ids']=['1','1'];invalid.append((e,'track_id'))
    e=experiment();e['particles'][0]['extra']='1';invalid.append((e,'particle_keys'))
    e=experiment();e['gravity'][0]='1000001';invalid.append((e,'world_range'))
    e=experiment();e['escape_box']['max'][0]=e['escape_box']['min'][0];invalid.append((e,'world_range'))
    e=experiment();e['particles'][0]['velocity'][0]='1000000000001';invalid.append((e,'particle_range'))
    e=experiment();e['timebase']['ticks_per_second']='1000000000';e['step_ticks']='1000000000000001';e['total_steps']='1';invalid.append((e,'physical_time_range'))
    e=experiment();e['timebase']['ticks_per_second']='1000000000';e['step_ticks']='1000000000000000';e['total_steps']='1001';invalid.append((e,'physical_time_range'))
    for e, error in invalid: a.mutate('replace',dict(experiment=e),error)
    # Count/material/scalar boundaries accepted, just-over counts refused.
    e=experiment(); e['particles'][0].update(mass='1e-12',radius='1e12',material='32')
    a.mutate('replace',dict(experiment=e)); check(a.read('particle_read',dict(id='1'))['particle']['material']=='32')
    e['tracked_ids']=['1']*65;a.mutate('replace',dict(experiment=e),'track_capacity')
    # Late numerical refusal rolls back all earlier particles and model steps.
    e=experiment(1, ['0']*3, [particle(),particle('2',x=['0','0','10'],v=['600000000000','0','0'])],total=10)
    e['escape_box']=dict(min=['-1e12']*3,max=['1e12']*3)
    a.mutate('replace',dict(experiment=e)); before=a.read('particle_read',dict(id='1'))
    a.mutate('step',dict(steps='2'),'particle_state_range'); check(a.read('particle_read',dict(id='1'))==before)
    # Creation/removal/endpoint escape, stable IDs, mass and exact restart.
    a=Agent();e=experiment(2,['0']*3,[particle('1',x=['0']*3,v=['0']*3),particle('3','0.5',x=['0']*3,v=['2','0','0'])],total=4)
    e['escape_box']=dict(min=['-1']*3,max=['1']*3)
    a.mutate('replace',dict(experiment=e))
    created=particle('4','0.75',x=['0']*3,v=['0']*3);created.pop('id')
    req,reply=a.mutate('particle_create',dict(particle=created,track=True));check(reply['particle_id']=='4')
    before=a.read();check(a.send(req)['duplicate']);check(a.read()==before)
    req,reply=a.mutate('particle_remove',dict(id='1'));before=a.read();check(a.send(req)['duplicate']);check(a.read()==before)
    a.mutate('step',dict(steps='2'))
    ledger=a.read('ledger')['ledger'];check(ledger['counts']==dict(initial='2',created='1',airborne='1',deposited='0',escaped='1',removed='1'),ledger)
    check(ledger['mass_kg']==dict(initial='0.75',created='0.75',airborne='0.75',deposited='0',escaped='0.5',removed='0.25'),ledger)
    a.mutate('particle_remove',dict(id='1'),'particle_unavailable')
    checkpoint=root/'checkpoint.psa';_,cp=a.mutate('checkpoint_save',dict(path=str(checkpoint)))
    scenario=root/'scenario.psa';_,sc=a.mutate('scenario_save',dict(path=str(scenario)))
    check(checkpoint.read_bytes().startswith(b'particle_sim_artifact_v2\n'))
    a.mutate('checkpoint_save',dict(path=str(checkpoint)),'file_publish_refused')
    a.mutate('step',dict(steps='2')); expected=a.read('particle_read',dict(id='4'))['particle']; expected_ledger=a.read('ledger')['ledger']
    expected_track=a.read('trajectory_read',dict(id='4'))['trajectory']
    result=root/'result.psa';_,res=a.mutate('result_export',dict(path=str(result)))
    b=Agent();b.mutate('checkpoint_open',dict(path=str(checkpoint),artifact_id=cp['artifact']['artifact_id']));b.mutate('step',dict(steps='2'))
    check(b.read('particle_read',dict(id='4'))['particle']==expected);check(b.read('ledger')['ledger']==expected_ledger)
    check(b.read('trajectory_read',dict(id='4'))['trajectory']==expected_track)
    b.mutate('particle_create',dict(particle=created,track=False));check(b.read('ledger')['ledger']['highest_id']=='5')
    # Corruption with valid recalculated hashes must still fail semantic admission.
    edits=[lambda o:o['state']['physical'].update(highest_id='0'),
           lambda o:o['state']['physical']['counts'].__setitem__(0,'999'),
           lambda o:o['state']['physical']['masses'].__setitem__(0,'nan'),
           lambda o:o['state']['physical']['tracks'][0].update(id='999'),
           lambda o:o['state']['samples'][-1].__setitem__(2,'4097')]
    for edit in edits:
        bad=freeze_rewrite(checkpoint,edit); artifact_id=hashlib.sha256(bad.read_bytes()).hexdigest(); before=b.read()
        q=dict(schema='particle_sim_command_v1',op='checkpoint_open',args=dict(path=str(bad),artifact_id=artifact_id),
               instance=before['instance'],expected_revision=before['revision'],request_id=str(int(before['highest_request_id'])+1))
        refused=b.send(q);check(not refused['ok'],refused);check(b.read()==before)
    b.mutate('result_open',dict(path=str(result),artifact_id=res['artifact']['artifact_id']))
    for op,args in [('step',dict(steps='1')),('reset',{}),('particle_create',dict(particle=created,track=False)),('particle_remove',dict(id='4'))]:
        b.mutate(op,args,'frozen_result')
    check(b.read('particle_read',dict(id='4'))['particle']==expected)
    for flag,id,key in [('--particle','4','particle'),('--trajectory','4','trajectory')]:
        read=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(result),flag,id],capture_output=True,text=True,timeout=10)
        check(read.returncode==0,read.stderr+read.stdout);data=json.loads(read.stdout)
        check(data[key]==(expected if key=='particle' else expected_track))
    read=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(result),'--ledger'],capture_output=True,text=True,timeout=10)
    check(read.returncode==0 and json.loads(read.stdout)['ledger']==expected_ledger)
    symbols=subprocess.check_output(['nm',str(binary.parent/'particle_sim_result_reader')],text=True)
    for name in ('_ps_clock_advance','_ps_clock_init','_ps_dispatch','_ps_particles_step','_ps_particles_create','_ps_particles_remove'):
        check(name not in symbols, name)
    b.mutate('scenario_open',dict(path=str(scenario),artifact_id=sc['artifact']['artifact_id']))
    check(b.read('ledger')['ledger']['counts']['airborne']=='2');check(b.read('ledger')['ledger']['highest_id']=='3')
    b.mutate('run',dict(steps='1'));b.mutate('particle_remove',dict(id='1'),'pause_required');b.mutate('pause')
    # Ring eviction: retained entries distinguish physical history from clock history.
    e=experiment(1000,['0']*3,total=500);b.mutate('replace',dict(experiment=e));b.mutate('step',dict(steps='500'))
    tr=b.read('trajectory_read',dict(id='1'))['trajectory'];check(tr['first_entry']=='245' and tr['total_entries']=='501')
    before=b.read();refused=b.send(dict(schema='particle_sim_command_v1',op='trajectory_read',args=dict(id='1',entry='244')))
    check(refused['error']=='trajectory_unavailable');check(b.read()==before)
    if foreign:
        cp_path=foreign/'checkpoint.psa';r_path=foreign/'result.psa'
        info=b.read('artifact_inspect',dict(path=str(cp_path)));check(not info['checkpoint_compatible'])
        b.mutate('checkpoint_open',dict(path=str(cp_path),artifact_id=info['artifact']['artifact_id']),'checkpoint_engine_mismatch')
        info=b.read('artifact_inspect',dict(path=str(r_path)));b.mutate('result_open',dict(path=str(r_path),artifact_id=info['artifact']['artifact_id']))
        check(b.read('particle_read',dict(id='4'))['particle']==expected)
    report=dict(ok=True,checks=checks,analytical_errors=errors,absolute_tolerance=1e-9,relative_tolerance=1e-11,
                max_absolute_error=max(x['max_absolute_error'] for x in errors),foreign_engine_checked=bool(foreign))
    (root/'qualification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'PASS: {checks} P1a analytical/refusal/ledger/restart/frozen-reader checks; max error={report["max_absolute_error"]:.3g}; dt/dt2/dt4; artifact v2; mutable symbols absent')
finally:
    for agent in agents: agent.close()
