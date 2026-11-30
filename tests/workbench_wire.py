"""Replay actual workbench requests through the headless transport with fresh IO."""
import json
from pathlib import Path
import subprocess
import sys
trace = Path(sys.argv[2]).resolve()
output = Path(sys.argv[3]).resolve()
output.mkdir(exist_ok=False)
process = subprocess.Popen([sys.argv[1], '--agent-stdio'], stdin=subprocess.PIPE,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
def send(request):
    process.stdin.write(json.dumps(request, separators=(',', ':'))+'\n')
    process.stdin.flush()
    result = json.loads(process.stdout.readline())
    assert result['ok'], result
    return result
def read(op, args=None):
    return send(dict(schema='particle_sim_command_v1', op=op, args=args or {}))
instance = read('inspect')['instance']
checks = 0
try:
    for line in trace.read_text().splitlines():
        expected = json.loads(line)
        request = expected['request']
        if 'instance' in request:
            request['instance'] = instance
        if 'path' in request['args']:
            original = Path(request['args']['path'])
            assert original.parent == trace.parent
            request['args']['path'] = str(output/original.name)
            if request['op'].endswith('_open'):
                inspected = read('artifact_inspect', {'path': request['args']['path']})
                request['args']['artifact_id'] = inspected['artifact']['artifact_id']
        send(request)
        state = read('inspect')
        assert state['clock'] == expected['clock'], (checks, state['clock'], expected['clock'])
        if expected['particle'] is not None:
            actual = read('particle_read', {'id': '1'})['particle']
            assert actual == expected['particle'], (checks, actual, expected['particle'])
        checks += 1
    process.stdin.close()
    assert process.wait(timeout=10) == 0 and process.stderr.read() == ''
except BaseException:
    process.terminate()
    process.wait(timeout=10)
    raise
print(f'PASS P3b actual CLI transport: {checks} workbench requests; exact clocks and first-particle states; independent create-only IO and inspected-ID continuation')
