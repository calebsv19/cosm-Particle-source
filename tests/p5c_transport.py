"""Small public transport helper for the frozen P5c qualification."""
import json,sys,time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from run_corpus import Agent as Transport
class Owner:
 checks=0
 def __init__(self,binary,out,name):
  self.log=(out/(name+'.ndjson')).open('x');self.t=Transport(binary,self.log);self.rev='0';self.seq=0;self.max_seconds=0;self.instance=self.send('inspect')['instance']
 def send(self,op,args=None,mut=False,error=None):
  q=dict(schema='particle_sim_command_v1',op=op,args=args or {})
  if mut:self.seq+=1;q.update(instance=self.instance,expected_revision=self.rev,request_id=str(self.seq))
  start=time.monotonic();z=self.t.send(q,op);elapsed=time.monotonic()-start;Owner.checks+=1
  assert elapsed<10 and z['ok']==(error is None),(q,z,elapsed)
  if error:assert z['error']==error,z
  if op in ['step','run']:self.max_seconds=max(self.max_seconds,elapsed)
  self.rev=z['revision'];return z
 def open(self,path):
  meta=self.send('artifact_inspect',dict(path=str(path)))['artifact'];return self.send(meta['kind']+'_open',dict(path=str(path),artifact_id=meta['artifact_id']),True)
 def state(self,e):return dict(inspect=self.send('inspect'),time=self.send('time'),ledger=self.send('ledger')['ledger'],particles=[self.send('particle_read',dict(id=p['id']))['particle'] for p in e['particles']])
 def advance(self,n,run=False):return self.send('run' if run else 'step',dict(steps=str(n)),True)
 def close(self):
  if self.t.p.poll() is None:self.t.close()
  self.log.close()
def payload(path):
 d=json.loads(path.read_bytes().split(b'\n\n',1)[1])['state'];d.pop('generation');return d
