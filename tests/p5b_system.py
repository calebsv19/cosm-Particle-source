"""Public P5b tetrahedron qualification; immutable P5a scenario is the input."""
import argparse,hashlib,json,math,subprocess,sys,time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from run_corpus import Agent as Transport
from p4f_scenes import make
p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--expected',choices=['baseline','candidate'],required=True);p.add_argument('--old-checkpoint',type=Path);p.add_argument('--old-result',type=Path);args=p.parse_args()
binary=args.binary.resolve();fixture=args.fixture.resolve();out=args.output.absolute()
if out.exists() or out!=out.resolve():p.error('fresh absolute output required')
for path in [fixture,args.old_checkpoint,args.old_result]:
 if path is not None and not path.is_file():p.error('missing input file: '+str(path))
out.mkdir();checks=0;owners=[]
class Owner:
 def __init__(self,name):
  self.log=(out/(name+'.ndjson')).open('x');self.t=Transport(binary,self.log);self.rev='0';self.seq=0;self.instance=self.send('inspect')['instance'];owners.append(self)
 def send(self,op,values=None,mut=False,error=None):
  global checks
  q=dict(schema='particle_sim_command_v1',op=op,args=values or {})
  if mut:self.seq+=1;q.update(instance=self.instance,expected_revision=self.rev,request_id=str(self.seq))
  z=self.t.send(q,op);checks+=1;assert z['ok']==(error is None),z
  if error:assert z['error']==error,z
  self.rev=z['revision'];return z
 def open(self,path):
  a=self.send('artifact_inspect',dict(path=str(path)))['artifact'];return self.send(a['kind']+'_open',dict(path=str(path),artifact_id=a['artifact_id']),True)
 def state(self):return dict(inspect=self.send('inspect'),time=self.send('time'),particles=[self.send('particle_read',dict(id=str(i)))['particle'] for i in range(1,5)],ledger=self.send('ledger')['ledger'])
 def step(self,count):return self.send('step',dict(steps=str(count)),True)
 def close(self):
  if self.t.p.poll() is None:self.t.close()
  self.log.close()
def norm(x):return math.sqrt(sum(v*v for v in x))
def payload(path):
 d=json.loads(path.read_bytes().split(b'\n\n',1)[1])['state'];d.pop('generation');return d
def metrics(initial,final):
 particles=final['particles'];ledger=final['ledger']['contact']
 drift=max(norm([float(x)-float(y) for x,y in zip(a['position'],b['position'])]) for a,b in zip(particles,initial['particles']))
 speed=max(norm([float(x) for x in a['velocity']]) for a in particles);spin=max(norm([float(x) for x in a['omega']]) for a in particles)
 kinetic=sum(.5*float(a['mass'])*sum(float(x)**2 for x in a['velocity'])+.2*float(a['mass'])*float(a['radius'])**2*sum(float(x)**2 for x in a['omega']) for a in particles)
 work=sum(float(a['mass'])*(-9.81)*(float(a['position'][2])-float(b['position'][2])) for a,b in zip(particles,initial['particles']))
 balance=kinetic-work+float(ledger['dissipation_j'])-float(ledger['integration_defect_j'])
 nr=float(ledger['normal_residual_mps']);tr=float(ledger['tangent_residual_mps']);penetration=float(ledger['penetration_m'])
 assert all(math.isfinite(x) for x in [drift,speed,spin,balance,nr,tr,penetration]);assert drift<=1e-9 and speed<=1e-8 and max(nr,tr)<=1e-8 and penetration<=1e-9 and abs(balance)<=1e-8,(drift,speed,spin,balance,nr,tr,penetration)
 for a in particles:assert abs(norm([float(x) for x in a['orientation']])-1)<=1e-10
 return dict(drift_m=drift,speed_mps=speed,spin_radps=spin,normal_residual_mps=nr,tangent_residual_mps=tr,penetration_m=penetration,energy_balance_error_J=balance)
try:
 a=Owner('original');a.open(fixture);initial=a.state();result=dict(fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),expected=args.expected)
 if args.expected=='baseline':
  for count in [1000,1]:a.send('step',dict(steps=str(count)),True,'rest_convergence');assert a.state()==initial
  result['pre_repair_failure_control']=True
 else:
  started=time.monotonic();a.step(1);one=a.state();result['one_step']=metrics(initial,one)
  a.step(999);mid=a.state();checkpoint=out/'tetrahedron-checkpoint.psa';a.send('checkpoint_save',dict(path=str(checkpoint)),True)
  a.step(1000);final=a.state();result['two_seconds']=metrics(initial,final);assert final['time']['clock']['latest']['ticks']=='2000'
  target=out/'tetrahedron-result.psa';a.send('result_export',dict(path=str(target)),True)
  b=Owner('restart');b.open(checkpoint)
  for n in [333,333,334]:b.step(n)
  resumed=out/'tetrahedron-resumed.psa';b.send('result_export',dict(path=str(resumed)),True);assert payload(target)==payload(resumed)
  reader=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(target),'--ledger'],capture_output=True,text=True,timeout=10);assert reader.returncode==0 and json.loads(reader.stdout)['ledger']==final['ledger']
  # Reset and bounded run must reproduce the same complete final state.
  a.send('reset',{},True);a.send('run',dict(steps='1000'),True);a.send('pause',{},True);a.send('run',dict(steps='1000'),True);replay=out/'tetrahedron-replay.psa';a.send('result_export',dict(path=str(replay)),True);assert payload(target)==payload(replay)
  # Genuine low-budget failure remains atomic and does not poison a later success.
  low=make('tetrahedral_four');low['contact']['sweeps']='1';a.send('replace',dict(experiment=low),True);before=a.state();a.send('step',dict(steps='1'),True,'rest_convergence');assert a.state()==before
  a.open(fixture);a.step(1);metrics(initial,a.state())
  if args.old_checkpoint:
   old=args.old_checkpoint.resolve();meta=a.send('artifact_inspect',dict(path=str(old)))['artifact'];before=a.state();a.send('checkpoint_open',dict(path=str(old),artifact_id=meta['artifact_id']),True,'checkpoint_engine_mismatch');assert a.state()==before;result['old_checkpoint_refused_atomically']=True
  if args.old_result:
   old=args.old_result.resolve();read=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(old),'--ledger'],capture_output=True,text=True,timeout=10);assert read.returncode==0;result['historical_frozen_result_readable']=True
  result.update(restart_exact=True,reset_run_pause_exact=True,solver_free_reader_exact=True,low_budget_atomic_refusal_and_recovery=True,seconds=time.monotonic()-started)
 for owner in owners:owner.close()
 result.update(passed=True,checks=checks);(out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
except BaseException as error:
 for owner in owners:owner.close()
 (out/'failure.json').write_text(json.dumps(dict(passed=False,error=str(error),checks=checks),indent=2)+'\n');raise
