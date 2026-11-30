"""Independent exact-clock and dispatcher acceptance tests; Fraction is the oracle."""
import copy
from fractions import Fraction
import json
from pathlib import Path
import subprocess
import sys
import time
binary = str(Path(sys.argv[1]).resolve())
checks = 0
def check(value, detail=None):
    global checks
    assert value, detail
    checks += 1
def request(op, args=None):
    return dict(schema='particle_sim_command_v1', op=op, args=args or {})
def experiment(total=10, rate=3, step=2):
    return dict(schema='particle_sim_experiment_v1', profile='clock_only_v1', name='exact clock',
                coordinate_system='right_handed_z_up_meters', particles=[],
                timebase=dict(domain='123', ticks_per_second=str(rate)),
                step_ticks=str(step), total_steps=str(total))
class Agent:
    def __init__(self):
        self.p = subprocess.Popen([binary, '--agent-stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        state = self.read('inspect'); self.instance = state['instance']; self.revision = '0'; self.id = 1
    def send(self, value):
        self.p.stdin.write(json.dumps(value).encode() + b'\n'); self.p.stdin.flush()
        return json.loads(self.p.stdout.readline())
    def read(self, op, args=None):
        reply = self.send(request(op, args)); check(reply['ok'], reply); return reply
    def mutate(self, op, args=None, error=None):
        before = self.read('inspect')
        req = request(op, args); req.update(instance=self.instance, expected_revision=self.revision, request_id=str(self.id))
        reply = self.send(req)
        if error:
            check(not reply['ok'] and reply['error'] == error, reply)
            check(self.read('inspect') == before, (op, reply))
        else:
            check(reply['ok'], reply); self.revision = reply['revision']; self.id += 1
        return req, reply
    def close(self):
        self.p.stdin.close(); self.p.wait(timeout=10); check(self.p.returncode == 0)

def exact(clock, completed, step, rate):
    sample = clock['latest']; ratio = sample['seconds']; expected = Fraction(completed * step, rate)
    check(clock['completed_steps'] == str(completed))
    check(sample['ticks'] == str(completed * step))
    check((ratio['numerator'], ratio['denominator']) == (str(expected.numerator), str(expected.denominator)))

agents = []
try:
    a = Agent(); agents.append(a)
    a.mutate('step', {'steps':'1'}, error='no_experiment')
    for op in ('time', 'observe'):
        r = a.send(request(op)); check(not r['ok'] and r['error'] == 'no_experiment')
    a.mutate('replace', {'experiment':experiment()})
    exact(a.read('time')['clock'], 0, 2, 3)
    saved_sample = a.read('observe')['observation']
    req, accepted = a.mutate('step', {'steps':'2'}); exact(accepted['clock'], 2, 2, 3)
    before = a.read('inspect'); check(a.send(req)['duplicate']); check(a.read('inspect') == before)
    changed = copy.deepcopy(req); changed['op'] = 'run'
    check(a.send(changed)['error'] == 'request_id_conflict'); check(a.read('inspect') == before)
    # Argument/range failures do not consume their IDs or clock/history/revision.
    for args in ({}, {'steps':'0'}, {'steps':'1025'}, {'steps':1}, {'steps':'01'},
                 {'steps':'18446744073709551616'}, {'steps':'1', 'other':0}):
        a.mutate('step', args, error='argument_keys' if not args or 'other' in args else 'step_count_range')
    a.mutate('step', {'steps':'9'}, error='past_terminal')
    _, r = a.mutate('run', {'steps':'3'}); exact(r['clock'], 5, 2, 3); check(r['clock']['mode'] == 'running')
    for op, args in [('step', {'steps':'1'}), ('reset', {}), ('replace', {'experiment':experiment()})]:
        a.mutate(op, args, error='pause_required')
    before = a.read('time')['clock']; time.sleep(.01)
    check(a.read('time')['clock'] == before)  # No autonomous wall-clock advancement.
    a.mutate('pause'); exact(a.read('time')['clock'], 5, 2, 3)
    _, r = a.mutate('step', {'steps':'5'}); exact(r['clock'], 10, 2, 3); check(r['clock']['mode'] == 'complete')
    a.mutate('run', {'steps':'1'}, error='run_complete')
    a.mutate('step', {'steps':'1'}, error='run_complete')
    retained = a.read('observe', {'generation':'1','sample':'2'})['observation']
    check(retained['ticks'] == '4' and saved_sample['ticks'] == '0')
    altered = copy.deepcopy(retained); altered['seconds']['numerator'] = '999'
    check(a.read('observe', {'generation':'1','sample':'2'})['observation'] == retained)
    before = a.read('inspect')
    for args in ({'sample':'2'}, {'generation':1, 'sample':'2'}, {'generation':'1','sample':'11'},
                 {'generation':'0','sample':'2'}):
        check(not a.send(request('observe', args))['ok']); check(a.read('inspect') == before)
    _, r = a.mutate('reset'); exact(r['clock'], 0, 2, 3)
    check(r['clock']['latest']['generation'] == '2' and r['clock']['sample_count'] == 1)
    check(a.send(request('observe', {'generation':'1','sample':'2'}))['error'] == 'observation_unavailable')
    _, r = a.mutate('run', {'steps':'1024'}); exact(r['clock'],10,2,3)  # Explicit terminal clamp.
    check(retained['ticks'] == '4' and saved_sample['ticks'] == '0')
    # Identical accepted histories under different grouping/inspection cadence.
    b,c = Agent(),Agent(); agents.extend([b,c])
    for agent in (b,c): agent.mutate('replace', {'experiment':experiment(64,7,3)})
    b.mutate('step', {'steps':'64'})
    for _ in range(8):
        c.mutate('step', {'steps':'8'}); c.read('observe'); c.read('time')
    check(b.read('time')['clock'] == c.read('time')['clock'])
    for i in range(65):
        args = {'generation':'1','sample':str(i)}
        check(b.read('observe',args)['observation'] == c.read('observe',args)['observation'])
    # Ring retention has explicit bounds and rejects evicted/future samples.
    b.mutate('replace', {'experiment':experiment(5000,7,3)})
    for _ in range(5): b.mutate('run', {'steps':'1024'})
    clock = b.read('time')['clock']; exact(clock,5000,3,7)
    check(clock['sample_count'] == 4096 and clock['first_sample'] == '905')
    before = b.read('inspect')
    for sample in ('0','904','5001'):
        check(b.send(request('observe',{'generation':'2','sample':sample}))['error']=='observation_unavailable')
        check(b.read('inspect') == before)
    check(b.read('observe',{'generation':'2','sample':'905'})['observation']['ticks'] == '2715')
    # Maximum exact admitted tick and reduced rational seconds, without doubles.
    c.mutate('replace',{'experiment':experiment(1,1000000000,18446744073709551615)})
    _, r = c.mutate('step',{'steps':'1'}); exact(r['clock'],1,18446744073709551615,1000000000)
    for op in ('coupled_advance','particle_pair_force','gpu_step'):
        check(c.send(request(op))['error']=='unsupported_operation')
    print(f'PASS: {checks} exact-clock/control/observation wire checks, Fraction oracle, grouped histories, inspection/wall cadence independence, reset generations, retry/refusal isolation, ring and uint64 boundaries')
finally:
    for a in agents: a.close()
