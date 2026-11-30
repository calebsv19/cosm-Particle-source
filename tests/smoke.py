import json
from pathlib import Path
import subprocess
import sys
binary = str(Path(sys.argv[1]).resolve())
def run(*args):
    return subprocess.run([binary, *args], text=True, capture_output=True, timeout=5)
p = run('--capabilities'); assert p.returncode == 0, p
caps = json.loads(p.stdout)
assert caps['checkpoint'] == 'P6b' and caps['bounded_contact_supported'] is True and caps['lifecycle'] is True
for name in ('physical_motion_supported',):
    assert caps[name] is True
assert caps['scenario_io_supported'] and caps['checkpoint_io_supported'] and caps['result_replay_supported']
assert caps['simulation_time_supported']
assert caps['schema_admission_supported'] and caps['agent_dispatch_supported']
p = run('--lifecycle-proof'); assert p.returncode == 0
proof = json.loads(p.stdout)
assert proof['stages'] == ['bootstrap', 'config_load', 'state_seed', 'subsystems_init',
                           'runtime_start', 'run_loop', 'shutdown']
assert proof['shutdown_count'] == 1 and proof['resources_released'] is True
for args in [('--step',), ('--capabilities', 'extra'), ('--fail-before', 'run_loop')]:
    p = run(*args); assert p.returncode == 2
    refusal = json.loads(p.stdout)
    assert refusal['stage'] == 'bootstrap' and refusal['resources_released']
for args in [(), ('--help',)]:
    p = run(*args); assert p.returncode == 0 and 'fixed planes; no pair contacts or airflow' in p.stdout
print('PASS: capability truth, lifecycle CLI, invalid/extra args, private injection refusal, help')
