"""Independent wire-level P0.2 admission, ownership and transport checks."""
import copy
import json
import subprocess
import sys
from pathlib import Path
binary = str(Path(sys.argv[1]).resolve())
scenario = dict(schema='particle_sim_experiment_v1', profile='clock_only_v1', name='reference',
                coordinate_system='right_handed_z_up_meters',
                timebase=dict(domain='1', ticks_per_second='1000'),
                step_ticks='1', total_steps='1000', particles=[])
checks = 0
def wire(op, args=None, **kw):
    return dict(schema='particle_sim_command_v1', op=op, args=args or {}, **kw)
def doc(value):
    return json.dumps(value, ensure_ascii=False, separators=(',', ':'))
def cli(raw):
    p = subprocess.run([binary, '--request'], input=raw, capture_output=True, timeout=10)
    assert p.returncode in (0, 2), (p.returncode, p.stdout, p.stderr)
    result = json.loads(p.stdout)
    assert result['ok'] == (p.returncode == 0)
    return result
class Agent:
    def __init__(self):
        self.p = subprocess.Popen([binary, '--agent-stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    def send(self, value, raw=False):
        data = value if raw else doc(value).encode()
        self.p.stdin.write(data + b'\n'); self.p.stdin.flush()
        line = self.p.stdout.readline()
        assert line, self.p.stderr.read()
        return json.loads(line)
    def close(self):
        self.p.stdin.close(); self.p.wait(timeout=10)
        assert self.p.returncode == 0 and self.p.stderr.read() == b''
def check(ok, detail=None):
    global checks
    assert ok, detail
    checks += 1
agent = Agent()
initial = agent.send(wire('inspect')); instance = initial['instance']
check(initial['revision'] == '0' and initial['experiment'] is None)
valid = wire('validate', {'experiment': scenario})
check(cli(doc(valid).encode())['ok'])
check(agent.send(valid)['experiment'] == scenario)
replace = wire('replace', {'experiment': scenario}, instance=instance, expected_revision='0', request_id='1')
accepted = agent.send(replace)
check(accepted['ok'] and accepted['revision'] == '1')
before = agent.send(wire('inspect'))
check(agent.send(replace)['duplicate'])
check(agent.send(wire('inspect')) == before)
for change, error in [({'instance': '0' * 32}, 'stale_instance'),
                      ({'expected_revision': '1'}, 'request_id_conflict'),
                      ({'request_id': '2'}, 'stale_revision'),
                      ({'request_id': '0'}, 'guard_range')]:
    bad = copy.deepcopy(replace); bad.update(change)
    reply = agent.send(bad)
    check(not reply['ok'] and reply['error'] == error, reply)
    check(agent.send(wire('inspect')) == before)
# Another process cannot reuse this instance guard.
check(cli(doc(replace).encode())['error'] == 'stale_instance')
cases = []
def admission(mutator):
    value = copy.deepcopy(scenario); mutator(value)
    cases.append(doc(wire('validate', {'experiment': value})).encode())
for key, value in [('schema', 'v2'), ('profile', 'physical_v1'), ('coordinate_system', 'unknown'),
                   ('particles', [{}]), ('particles', None), ('extra', True),
                   ('name', ''), ('name', 'x' * 257), ('name', 'a\x00b'),
                   ('name', 'a\nb'), ('name', 4), ('step_ticks', 1),
                   ('step_ticks', '01'), ('step_ticks', '-1'), ('step_ticks', '1.0'),
                   ('step_ticks', '18446744073709551616'), ('step_ticks', '18446744073709551615'),
                   ('total_steps', '0'), ('total_steps', '1000001')]:
    admission(lambda s, k=key, v=value: s.__setitem__(k, v))
for field, value in [('domain', '0'), ('ticks_per_second', '0'), ('ticks_per_second', '1000000001'),
                     ('ticks_per_second', 1000)]:
    admission(lambda s, k=field, v=value: s['timebase'].__setitem__(k, v))
for key in scenario:
    admission(lambda s, k=key: s.pop(k))
base = doc(valid).encode()
cases += [b'', b'{}', b'[]', b'null', b'true', b'{', b'{}{}', b'{} trailing',
          b'{"x":01}', b'{"x":.1}', b'{"x":1.}', b'{"x":+1}', b'{"x":NaN}',
          b'{"x":Infinity}', b'{"x":1e999}', b'{"x":true,}', b'[0,]',
          b'{"x":"\\ud800"}', b'{"x":"\\udc00"}', b'{"x":"\\u0000"}',
          b'{"x":"\xc0\x80"}', b'{"x":"\xf4\x90\x80\x80"}', b'{"x":"\xed\xa0\x80"}',
          b'{"x":0,"\\u0078":1}', b'{}\x00',
          base.replace(b'"name":"reference"', b'"name":"a","name":"b"'),
          base.replace(b'"domain":"1"', b'"domain":"1","domain":"2"'),
          base.replace(b'"op":"validate"', b'"op":"validate","op":"replace"'),
          b'[' * 17 + b'0' + b']' * 17]
for raw in cases:
    one = cli(raw); two = agent.send(raw, raw=True)
    check(not one['ok'] and not two['ok'], raw[:200])
    check(one['error'] == two['error'], (one, two))
    check(agent.send(wire('inspect')) == before)
# Rejected descriptor replacements must preserve accepted data and retry guards.
for mutation in [('profile', 'physical_v1'), ('total_steps', '0'), ('name', 'x' * 257)]:
    bad_scenario = copy.deepcopy(scenario); bad_scenario[mutation[0]] = mutation[1]
    bad_request = wire('replace', {'experiment': bad_scenario}, instance=instance,
                       expected_revision='1', request_id='2')
    check(not agent.send(bad_request)['ok'])
    check(agent.send(wire('inspect')) == before)
# Boundaries and exact integers beyond binary64's exact-integer range.
for key, value in [('name', 'x' * 256), ('name', 'é' * 128), ('name', '"' * 256),
                   ('total_steps', '1000000')]:
    s = copy.deepcopy(scenario); s[key] = value
    check(agent.send(wire('validate', {'experiment': s}))['ok'])
s = copy.deepcopy(scenario); s['step_ticks'] = '18446744073709551615'; s['total_steps'] = '1'
s['timebase'] = dict(domain='18446744073709551615', ticks_per_second='1000000000')
r = agent.send(wire('validate', {'experiment': s})); check(r['ok'] and r['experiment'] == s)
# One-byte-over limit is drained and the next NDJSON request remains usable.
for n, ok in [(1048576, True), (1048577, False)]:
    raw = base + b' ' * (n - len(base))
    check(cli(raw)['ok'] == ok)
    check(agent.send(raw, raw=True)['ok'] == ok)
    check(agent.send(wire('inspect')) == before)
# Reordered keys / whitespace preserve semantic retry identity.
check(agent.send(json.dumps(replace, sort_keys=True).encode(), raw=True)['duplicate'])
# New valid replacement after all refusals; guard/retry state was not consumed.
s = copy.deepcopy(scenario); s['name'] = 'second'
r = agent.send(wire('replace', {'experiment': s}, instance=instance, expected_revision='1', request_id='2'))
check(r['ok'] and r['revision'] == '2')
check(agent.send(wire('inspect'))['experiment'] == s)
for op in ['coupled_advance', 'particle_pair_force']:
    r = agent.send(wire(op)); check(not r['ok'] and r['error'] == 'unsupported_operation')
agent.close()
print(f'PASS: {checks} wire checks; CLI/agent parity, schema/limits, exact integers, guard/refusal preservation, retry, stream recovery, continued valid replacement')
