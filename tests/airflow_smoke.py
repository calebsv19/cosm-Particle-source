"""P1b independent plane-hit, restitution, contact, capture and restart oracles."""
import copy
from decimal import Decimal, localcontext
import hashlib
import json
import math
import os
from pathlib import Path
import select
import subprocess
import sys
import time
binary=Path(sys.argv[1]).resolve();root=Path(sys.argv[2]).resolve();root.mkdir(exist_ok=False)
foreign=Path(sys.argv[3]).resolve() if len(sys.argv)>3 else None
checks=0;agents=[];errors=[]
def check(ok,detail=None):
 global checks
 if not ok:raise RuntimeError(str(detail))
 checks+=1
def near(actual,expected):
 a,e=float(actual),float(expected);error=abs(a-e);check(error<=1e-9+1e-10*abs(e),(a,e,error));errors.append(error)
def plane(id=1,n=None,d='0',e='1',collector='',speed='0'):
 return dict(id=str(id),normal=n or ['1','0','0'],offset=d,restitution=e,collector=collector,capture_speed=speed)
def particle(id='1',x=None,v=None,r='0.1'):
 return dict(id=id,material='1',mass='2',radius=r,position=x or ['1.1','0','0'],velocity=v or ['-2','3','0'])
def scene(rate=10,total=10):
 e=json.loads((Path(__file__).resolve().parents[1]/'examples/airflow_corpus.json').read_text())['experiment']
 e.update(name='airflow qualification',step_ticks='1',total_steps=str(total),timebase=dict(domain='1',ticks_per_second=str(rate)),planes=[],gravity=['0']*3)
 e['particles']=[dict(id='1',material='1',mass='1.8849555921538758e-8',radius='1e-6',position=['0']*3,velocity=['0']*3)]
 e['airflow']['density']='0.001';e['airflow']['until_ticks']=str(total);e['airflow']['knots'][0]['velocity']=['1','0','0']
 return e
class Agent:
 def __init__(self):
  self.p=subprocess.Popen([str(binary),'--agent-stdio'],stdin=subprocess.PIPE,stdout=subprocess.PIPE);self.pending=b'';agents.append(self)
 def send(self,q):
  self.p.stdin.write(json.dumps(q).encode()+b'\n');self.p.stdin.flush();deadline=time.monotonic()+10
  while b'\n' not in self.pending:
   ready,_,_=select.select([self.p.stdout],[],[],max(0,deadline-time.monotonic()));check(bool(ready),'timeout')
   data=os.read(self.p.stdout.fileno(),4096);check(bool(data),'EOF');self.pending+=data
  row,self.pending=self.pending.split(b'\n',1);return json.loads(row)
 def read(self,op='inspect',args=None):
  r=self.send(dict(schema='particle_sim_command_v1',op=op,args=args or {}));check(r['ok'],r);return r
 def mutate(self,op,args=None,error=None):
  before=self.read();q=dict(schema='particle_sim_command_v1',op=op,args=args or {},instance=before['instance'],expected_revision=before['revision'],request_id=str(int(before['highest_request_id'])+1));r=self.send(q)
  if error:check(not r['ok'] and r['error']==error,r);check(self.read()==before,op)
  else:check(r['ok'],r)
  return q,r
 def close(self):
  self.p.stdin.close()
  try:check(self.p.wait(timeout=10)==0,'exit')
  except subprocess.TimeoutExpired:self.p.kill();self.p.wait(timeout=5);raise
 def done(self):self.close();agents.remove(self)
def current(a):return a.read('particle_read',dict(id='1'))['particle']
def run(e):
 a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1'));return a
try:
 # Independent Decimal exponential with authored tau, gravity/terminal settling.
 for rate in (1,10,100):
  e=scene(rate,rate*3);e['gravity']=['0','0','-0.2'];e['particles'][0]['velocity']=['-0.3','0.2','0.7']
  a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps=str(rate*3)));p=current(a)
  with localcontext() as c:
   c.prec=70;t=Decimal(3);tau=Decimal(e['particles'][0]['mass'])/(Decimal('18.8495559215387594308')*Decimal('.001')*Decimal('1e-6'));z=(-t/tau).exp()
   for k in range(3):
    v0=Decimal(e['particles'][0]['velocity'][k]);vf=Decimal(e['airflow']['knots'][0]['velocity'][k])+Decimal(e['gravity'][k])*tau
    near(p['velocity'][k],vf+(v0-vf)*z);near(p['position'][k],vf*t+(v0-vf)*tau*(1-z))
  a.done()
 # Independent smooth temporal and spatial affine solutions; h/h2/h4 order.
 convergence={}
 for mode in ('temporal','spatial'):
  measured=[]
  for rate in (10,20,40):
   e=scene(rate,rate);f=e['airflow'];f['knots'][0]['velocity']=['0']*3
   if mode=='temporal':f.update(sampling='linear',knots=[dict(ticks='0',velocity=['0']*3),dict(ticks=str(rate),velocity=['0.2','0','0'])])
   else:f['gradient'][0][0]='0.2';e['particles'][0]['position'][0]='1'
   a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps=str(rate)));p=current(a)
   with localcontext() as c:
    c.prec=70;tau=Decimal(e['particles'][0]['mass'])/(Decimal('18.8495559215387594308')*Decimal('.001')*Decimal('1e-6'));decay=(-1/tau).exp()
    if mode=='temporal':x=Decimal('.2')*(Decimal('.5')-tau+tau*tau*(1-decay));v=Decimal('.2')*(1-tau+tau*decay)
    else:
     d=(1+Decimal('.8')*tau).sqrt();lp=(-1+d)/(2*tau);lm=(-1-d)/(2*tau);cp=-lm/(lp-lm);cm=lp/(lp-lm);x=cp*lp.exp()+cm*lm.exp();v=cp*lp*lp.exp()+cm*lm*lm.exp()
   err=max(abs(float(p['position'][0])-float(x)),abs(float(p['velocity'][0])-float(v)));check(err>0);measured.append(err);a.done()
  orders=[math.log(measured[i]/measured[i+1],2) for i in (0,1)];check(all(1.8<=n<=2.2 for n in orders),(mode,measured,orders));check(measured[-1]<=1e-3);convergence[mode]=dict(errors=measured,orders=orders,steps=[.1,.05,.025])
 # Translation/proper rotation acts on positions and free vectors differently.
 e=scene();e['particles']=[];e['tracked_ids']=[];f=e['airflow'];f['origin']=['10','20','30'];f['rotation']=[['0','-1','0'],['1','0','0'],['0','0','1']];f['gradient']=[['2','0','0'],['0','4','0'],['0']*3];f['knots'][0]['velocity']=['1','2','3']
 a=Agent();a.mutate('replace',dict(experiment=e));before=a.read();reply=a.read('field_sample',dict(domain='1',ticks='5',position=['9.75','20.5','30']));check(reply['field_sample']['velocity']==['-3','2','3']);check(a.read()==before);a.done()
 # Exact, right-continuous hold, linear interpolation and typed domain/time errors.
 for policy in ('exact','hold','linear'):
  e=scene();e['airflow'].update(sampling=policy,knots=[dict(ticks='0',velocity=['1','0','0']),dict(ticks='10',velocity=['3','0','0'])])
  a=Agent();a.mutate('replace',dict(experiment=e));args=dict(domain='1',ticks='5',position=['0']*3)
  if policy=='exact':
   before=a.read();rr=a.send(dict(schema='particle_sim_command_v1',op='field_sample',args=args));check(rr['error']=='field_exact_unavailable');check(a.read()==before);a.mutate('step',dict(steps='1'),'field_exact_interval_unsupported')
  else:check(a.read('field_sample',args)['field_sample']['velocity'][0]==('1' if policy=='hold' else '2'))
  check(a.read('field_sample',dict(args,ticks='10'))['field_sample']['velocity'][0]=='3')
  for args,error in [(dict(args,domain='2'),'field_time_domain'),(dict(args,ticks='11'),'field_time_gap'),(dict(args,ticks='0',position=['1001','0','0']),'field_out_of_support')]:
   before=a.read();rr=a.send(dict(schema='particle_sim_command_v1',op='field_sample',args=args));check(rr['error']==error,rr);check(a.read()==before)
  a.done()
 # Hold jump: step splits exactly at knot rather than averaging jump.
 e=scene(2,2);e['airflow']['knots']=[dict(ticks='0',velocity=['0']*3),dict(ticks='1',velocity=['1','0','0'])];e['step_ticks']='2';e['total_steps']='1'
 a=run(e);near(current(a)['position'][0],.5-1+math.exp(-.5));near(current(a)['velocity'][0],1-math.exp(-.5));a.done()
 # Admission refusals and current-time create refusals preserve all accepted state.
 a=Agent();a.mutate('replace',dict(experiment=scene()))
 for key,value,error in [('viscosity','0','fluid_range'),('density','-1','fluid_range'),('law','quadratic','field_law'),('rotation',[['1','0','0'],['0','1','0'],['0','0','-1']],'field_transform'),('sampling','nearest','field_sampling'),('knots',[],'field_knots'),('until_ticks','1000000011','field_time_range')]:
  e=scene();e['airflow'][key]=value;a.mutate('replace',dict(experiment=e),error)
 e=scene();e['particles'][0]['velocity']=['100000','0','0'];a.mutate('replace',dict(experiment=e),'drag_reynolds')
 e=scene();e['particles'][0]['mass']='1e-30';a.mutate('replace',dict(experiment=e),'particle_range')
 e=scene();e['airflow']['knots']=[dict(ticks=str(i),velocity=['0']*3) for i in range(17)];a.mutate('replace',dict(experiment=e),'field_knots')
 e=scene();e['airflow']['solids']=[dict(min=['10']*3,max=['11']*3)]*9;a.mutate('replace',dict(experiment=e),'field_solids')
 # Accepted exact limits (16 knots,8 solids); unsupported varying contacts.
 e=scene(10,15);e['airflow']['knots']=[dict(ticks=str(i),velocity=['0']*3) for i in range(16)];e['airflow']['solids']=[dict(min=['10']*3,max=['11']*3)]*8;a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='15'))
 e['planes']=[plane(n=['0','0','1'],d='-1')];a.mutate('replace',dict(experiment=e),'field_contacts_unsupported');a.done()
 # Whole-flight refusals with safe endpoints: turning path crosses support/solid.
 for kind in ('support','solid'):
  e=scene(1,1);e['particles'][0]['velocity']=['1','0','0'];e['airflow']['knots'][0]['velocity']=['-1','0','0']
  if kind=='support':e['airflow']['support']['max'][0]='0.2'
  else:e['airflow']['solids']=[dict(min=['0.2','-1','-1'],max=['0.25','1','1'])]
  a=Agent();a.mutate('replace',dict(experiment=e));p=current(a);a.mutate('step',dict(steps='1'),'field_out_of_support' if kind=='support' else 'field_solid');check(current(a)==p);a.done()
 # Low Re violation after earlier steps: entire command rollback, no observation loss.
 e=scene(10,10);e['gravity']=['100','0','0'];e['airflow']['density']='1';e['airflow']['knots'][0]['velocity']=['0']*3
 a=Agent();a.mutate('replace',dict(experiment=e));p=current(a);a.mutate('step',dict(steps='10'),'drag_reynolds');check(current(a)==p);a.done()
 # Drag rebound against independent Decimal root and post-hit exponential.
 e=scene(1,2);e.update(step_ticks='2',total_steps='1');e['airflow']['knots'][0]['velocity']=['0']*3;e['gravity']=['0','0','-1'];e['particles'][0]['position']=['0','0','1'];e['planes']=[plane(n=['0','0','1'],e='0.5')]
 a=run(e)
 with localcontext() as c:
  c.prec=70;tau=Decimal(e['particles'][0]['mass'])/(Decimal('18.8495559215387594308')*Decimal('.001')*Decimal('1e-6'));lo=Decimal(0);hi=Decimal(2);r=Decimal('1e-6')
  for _ in range(240):
   t=(lo+hi)/2;gap=1-tau*t+tau*tau*(1-(-t/tau).exp())-r
   if gap>0:lo=t
   else:hi=t
  hit=(lo+hi)/2;vi=-tau*(1-(-hit/tau).exp());out=-vi/2;h=2-hit;vf=-tau
  near(current(a)['position'][2],r+vf*h+(out-vf)*tau*(1-(-h/tau).exp()));near(current(a)['velocity'][2],vf+(out-vf)*(-h/tau).exp())
 check(a.read('ledger')['ledger']['boundary']['impacts']=='1');a.done()
 # Impulse at the model endpoint must also satisfy the low-Re admission.
 e=scene(1,1);e['airflow']['knots'][0]['velocity']=['-0.3','0','0'];e['airflow']['density']='100';e['particles'][0]['position']=['0.30000099999999','0','0'];e['particles'][0]['velocity']=['-0.3','0','0'];e['planes']=[plane()]
 a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1'),'drag_reynolds');a.done()
 e['particles'][0]['position'][0]='0.3000010000000001';a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1'),'drag_reynolds');a.done()
 # Solid point sampling and creation at current time; world escape stays distinct.
 e=scene();e['airflow']['solids']=[dict(min=['2','-1','-1'],max=['3','1','1'])];a=Agent();a.mutate('replace',dict(experiment=e));before=a.read();rr=a.send(dict(schema='particle_sim_command_v1',op='field_sample',args=dict(domain='1',ticks='0',position=['2.5','0','0'])));check(rr['error']=='field_solid');check(a.read()==before)
 p=copy.deepcopy(e['particles'][0]);p.pop('id');p['position'][0]='2.5';a.mutate('particle_create',dict(particle=p,track=False),'field_solid');a.done()
 e=scene();e['escape_box']['max'][0]='0.1';a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='10'));check(a.read('ledger')['ledger']['counts']['escaped']=='1');a.done()
 # Field coverage applies after all particles are removed, and gradient budget refuses.
 e=scene();e['airflow']['until_ticks']='1';a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('particle_remove',dict(id='1'));a.mutate('step',dict(steps='2'),'field_time_gap');a.done()
 e=scene(1,1);e['airflow']['gradient'][0][0]='0.2';a=Agent();a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1'),'field_step_gradient');a.done()
 # Constant-flow collector, frozen restart and full field identity binding.
 e=scene(10,50);e['particles'][0]['position']=['0','0','1'];e['gravity']=['0','0','-1'];e['planes']=[plane(n=['0','0','1'],collector='floor',speed='3')]
 a=Agent();a.mutate('replace',dict(experiment=e));flow=a.read('field_sample',dict(domain='1',ticks='0',position=['0']*3))['field_sample']['field_id'];a.mutate('step',dict(steps='10'))
 path=root/'flow-checkpoint.psa';_,saved=a.mutate('checkpoint_save',dict(path=str(path)));check(path.read_bytes().startswith(b'particle_sim_artifact_v4\n'))
 a.mutate('step',dict(steps='40'));p=current(a);ledger=a.read('ledger')['ledger'];check(p['status']=='deposited');near(p['position'][2],1e-6);check(ledger['counts']['deposited']=='1')
 result=root/'flow-result.psa';_,exported=a.mutate('result_export',dict(path=str(result)))
 b=Agent();b.mutate('checkpoint_open',dict(path=str(path),artifact_id=saved['artifact']['artifact_id']));check(b.read('field_sample',dict(domain='1',ticks='0',position=['0']*3))['field_sample']['field_id']==flow);b.mutate('step',dict(steps='40'));check(current(b)==p);check(b.read('ledger')['ledger']==ledger);b.done()
 proc=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(result),'--particle','1'],capture_output=True,text=True);check(proc.returncode==0,proc.stdout+proc.stderr);check(json.loads(proc.stdout)['particle']==p)
 # Tampered immutable field with recomputed outer checksum still violates scenario id.
 header,payload=path.read_bytes().split(b'\n\n',1);obj=json.loads(payload);obj['experiment']['airflow']['viscosity']='0.002';raw=json.dumps(obj,separators=(',',':')).encode();lines=header.splitlines();lines[3]=b'payload '+str(len(raw)).encode();lines[4]=b'sha256 '+hashlib.sha256(raw).hexdigest().encode();bad=root/'changed-field.psa';bad.write_bytes(b'\n'.join(lines)+b'\n\n'+raw)
 a.mutate('checkpoint_open',dict(path=str(bad),artifact_id=hashlib.sha256(bad.read_bytes()).hexdigest()),'artifact_scenario_identity');a.done()
 if foreign:
  a=Agent();cp=foreign/'flow-checkpoint.psa';info=a.read('artifact_inspect',dict(path=str(cp)));check(not info['checkpoint_compatible']);a.mutate('checkpoint_open',dict(path=str(cp),artifact_id=info['artifact']['artifact_id']),'checkpoint_engine_mismatch')
  rp=foreign/'flow-result.psa';info=a.read('artifact_inspect',dict(path=str(rp)));a.mutate('result_open',dict(path=str(rp),artifact_id=info['artifact']['artifact_id']));check(current(a)['status']=='deposited');a.done()
 symbols=subprocess.check_output(['nm',str(binary.parent/'particle_sim_result_reader')],text=True)
 for name in ('_ps_drag_flight','_ps_field_advance','_ps_field_certificate','_ps_boundary_drag','_ps_clock_advance','_ps_dispatch'):check(name not in symbols,name)
 report=dict(ok=True,checks=checks,max_constant_error=max(errors),absolute_tolerance=1e-9,relative_tolerance=1e-10,convergence=convergence,foreign_engine_checked=bool(foreign));(root/'qualification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
 for a in agents:a.close()
