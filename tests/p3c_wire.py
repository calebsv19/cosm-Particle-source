"""Compare all five UI-owner corpus workflows with fresh headless processes."""
import json,subprocess,sys
from pathlib import Path
binary,corpus,output=sys.argv[1],Path(sys.argv[2]),Path(sys.argv[3]);output.mkdir(exist_ok=False)
checks=0
class Agent:
    def __init__(self):
        self.p=subprocess.Popen([binary,'--agent-stdio'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        self.identity=self.send('inspect')['instance'];self.revision='0';self.next_id=1
    def send(self,op,args=None,mutation=False,refusal=False):
        global checks
        request=dict(schema='particle_sim_command_v1',op=op,args=args or {})
        if mutation:request.update(instance=self.identity,expected_revision=self.revision,request_id=str(self.next_id));self.next_id+=1
        self.p.stdin.write(json.dumps(request)+'\n');self.p.stdin.flush();reply=json.loads(self.p.stdout.readline());checks+=1
        assert reply['ok']!=refusal,reply
        if mutation:self.revision=reply['revision']
        return reply
    def open(self,path):
        value=self.send('artifact_inspect',dict(path=str(path)))['artifact']
        return self.send(value['kind']+'_open',dict(path=str(path),artifact_id=value['artifact_id']),True)
    def close(self):
        self.p.stdin.close();assert self.p.wait(timeout=10)==0 and not self.p.stderr.read()
def payload(path):return json.loads(path.read_bytes().split(b'\n\n',1)[1])
def state(path):
    p=payload(path);p['state'].pop('generation');return p['schema'],p['scenario_id'],p['experiment'],p['state']
for profile in range(5):
    for kind in ['scenario','checkpoint']:
        a=Agent();a.open(corpus/f'profile-{profile}-{kind}.psa')
        while a.send('time')['clock']['mode']!='complete':a.send('run',dict(steps='1024'),True)
        path=output/f'profile-{profile}-{kind}-result.psa';a.send('result_export',dict(path=str(path)),True)
        a.send('artifact_inspect',dict(path=str(path)));assert state(path)==state(corpus/f'profile-{profile}-result.psa');checks+=1
        a.close()
    a=Agent();a.open(output/f'profile-{profile}-checkpoint-result.psa');a.send('step',dict(steps='1'),True,True);a.close()
print(f'PASS P3c five-profile actual CLI: {checks} checks, complete observable state/history/ledger equality, fresh scenario/checkpoint processes and frozen replay')
