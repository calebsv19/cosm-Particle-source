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
producer=Path(sys.argv[3]).resolve();foreign=Path(sys.argv[4]).resolve() if len(sys.argv)>4 else None
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from import_physics_field import convert
# Existing PhysicsSim native observation qualification uses detect_leaks=0.
# Consumer processes retain the caller's detect_leaks=1 environment.
producer_env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1")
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

def captured(n=4,rate=100,kind='constant',steps=2):
 path=root/f'capture-{kind}-{n}-{rate}.json'
 if path.exists():return json.loads(path.read_text()),hashlib.sha256(path.read_bytes()).hexdigest()
 proc=subprocess.run([str(producer/'capture'),str(n),str(rate),kind,str(steps)],capture_output=True,text=True,timeout=20,env=producer_env);check(proc.returncode==0,proc.stderr);path.write_text(proc.stdout);return json.loads(proc.stdout),hashlib.sha256(path.read_bytes()).hexdigest()
def experiment(cap,sha):
 template=json.loads((Path(__file__).resolve().parents[1]/'examples/physics_template.json').read_text());template['timebase']['ticks_per_second']=str(cap['rate'])
 if cap['kind']!='constant':
  template['planes']=[];template['airflow']['sampling']='linear';template['airflow']['until_ticks']=str(cap['history'][-1]['ticks']);template['total_steps']=template['airflow']['until_ticks'];template['particles']=[];template['tracked_ids']=[]
 return convert(cap,json.loads((producer/'identity.json').read_text()),template,sha)
def sample(a,x,tick='0'):
 return a.read('field_sample',dict(domain='1',ticks=str(tick),position=[format(v,'.17g') for v in x]))['field_sample']
try:
 identity=json.loads((producer/'identity.json').read_text());producer_root=Path(identity['producer']);source_before={name:hashlib.sha256((producer_root/name).read_bytes()).hexdigest() for name in identity['producer_source_sha256']};check(source_before==identity['producer_source_sha256'],'producer drift')
 cap,sha=captured();e=experiment(cap,sha);a=Agent();a.mutate('replace',dict(experiment=e));field_id=sample(a,[.4,.5,.8])['field_id']
 for row in cap['history']:
  for probe in row['probes']:
   actual=sample(a,probe['requested_world_m'],row['ticks'])['velocity']
   for v,w in zip(actual,probe['values'][3:6]):near(v,w)
 # Real airflow-to-collector ledger: deposited, escaped, removed and airborne.
 for i,position in [(2,['1.9','0.5','1.8']),(3,['0.4','0.5','1']),(4,['0.4','0.5','1.8'])]:
  p=copy.deepcopy(e['particles'][0]);p.pop('id');p['position']=position;_,rr=a.mutate('particle_create',dict(particle=p,track=True));check(rr['particle_id']==str(i))
 a.mutate('particle_remove',dict(id='3'));a.mutate('step',dict(steps='200'));path=root/'integrated-checkpoint.psa';_,saved=a.mutate('checkpoint_save',dict(path=str(path)));a.mutate('step',dict(steps='400'))
 p=current(a);check(p['status']=='deposited');ledger=a.read('ledger')['ledger'];check(ledger['counts']['deposited']=='1' and ledger['counts']['escaped']=='1' and ledger['counts']['removed']=='1' and ledger['counts']['airborne']=='1',ledger)
 with localcontext() as c:
  c.prec=70;tau=Decimal(e['particles'][0]['mass'])/(Decimal('18.8495559215387594308')*Decimal('.05')*Decimal('1e-6'));lo=Decimal(0);hi=Decimal(6);r=Decimal('1e-6')
  for _ in range(240):
   t=(lo+hi)/2;gap=Decimal('.8')-Decimal('.2')*tau*t+Decimal('.2')*tau*tau*(1-(-t/tau).exp())-r
   if gap>0:lo=t
   else:hi=t
  hit=(lo+hi)/2
  for k in (0,1):
   u=Decimal('.1' if k==0 else '.02');x0=Decimal('.4' if k==0 else '.5');near(p['position'][k],x0+u*(hit-tau*(1-(-hit/tau).exp())))
  near(p['position'][2],r)
 check(sample(a,[.4,.5,.8])['field_id']==field_id)
 result=root/'integrated-result.psa';_,exported=a.mutate('result_export',dict(path=str(result)));check(result.read_bytes().startswith(b'particle_sim_artifact_v5\n'))
 b=Agent();b.mutate('checkpoint_open',dict(path=str(path),artifact_id=saved['artifact']['artifact_id']));b.mutate('step',dict(steps='400'));check(current(b)==p);check(b.read('ledger')['ledger']==ledger);check(sample(b,[.4,.5,.8])['field_id']==field_id);b.done()
 b=Agent();b.mutate('result_open',dict(path=str(result),artifact_id=exported['artifact']['artifact_id']));check(current(b)==p);sample(b,[.4,.5,.8]);b.mutate('step',dict(steps='1'),'frozen_result');b.done()
 proc=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(result),'--ledger'],capture_output=True,text=True);check(proc.returncode==0,proc.stderr);check(json.loads(proc.stdout)['ledger']==ledger)
 (root/'integrated-demo.json').write_text(json.dumps(dict(ok=True,source_id=identity['source_id'],build_id=identity['build_id'],run_id=e['airflow']['source']['run_id'],field_id=field_id,exact_final_ticks='600',particle=p,ledger=ledger),indent=2)+'\n')
 a.done()
 # Actual native varying field samples, including boundary cells and linear times.
 cap2,sha2=captured(8,100,'shear',20);vary=experiment(cap2,sha2);a=Agent();a.mutate('replace',dict(experiment=vary))
 for row in cap2['history']:
  for probe in row['probes']:
   actual=sample(a,probe['requested_world_m'],row['ticks'])['velocity']
   for v,w in zip(actual,probe['values'][3:6]):check(abs(float(v)-w)<=1e-12+1e-11*abs(w),(v,w))
 probe0=cap2['history'][0]['probes'][0];probe1=cap2['history'][1]['probes'][0]
 near(sample(a,probe0['requested_world_m'],5)['velocity'][0],.5*(probe0['values'][3]+probe1['values'][3]))
 # Proper translated frame transforms native vectors, preserving local support.
 rotated=copy.deepcopy(vary);rotated['airflow']['analytical']['rotation']=[['0','-1','0'],['1','0','0'],['0','0','1']];rotated['airflow']['analytical']['origin']=['10','20','30'];a.mutate('replace',dict(experiment=rotated));x=probe0['requested_world_m'];actual=sample(a,[10-x[1],20+x[0],30+x[2]])['velocity'];near(actual[0],0);near(actual[1],probe0['values'][3]);near(actual[2],0)
 # Wrong source semantics, hashes, records, coverage: complete state unchanged.
 a.mutate('replace',dict(experiment=e))
 invalid=[]
 for key,value,error in [('profile','hotgas','adapter_profile'),('units','centimeters','adapter_semantics'),('layout','cell_center','adapter_semantics'),('obstacles','unknown','adapter_semantics'),('accepted',False,'adapter_unaccepted'),('domain','2','adapter_timebase'),('grid',['3']*3,'adapter_grid'),('density','2','adapter_fluid'),('run_id','0'*64,'adapter_identity')]:
  bad=copy.deepcopy(e);bad['airflow']['source'][key]=value;invalid.append((bad,error))
 bad=copy.deepcopy(e);bad['airflow']['source']['history'][0]['faces'][0]='1;2;3';invalid.append((bad,'adapter_checksum'))
 bad=copy.deepcopy(e);bad['airflow']['source']['history'][0]['sequence']='2';invalid.append((bad,'adapter_history'))
 bad=copy.deepcopy(e);bad['airflow']['source']['history'][0]['residual']='0.001';invalid.append((bad,'adapter_unaccepted'))
 bad=copy.deepcopy(e);bad['airflow']['source']['history'][0]['faces'].pop();invalid.append((bad,'adapter_payload'))
 bad=copy.deepcopy(e);bad['airflow']['analytical']['support']['max'][0]='3';invalid.append((bad,'adapter_support'))
 bad=copy.deepcopy(e);bad['airflow']['analytical']['solids']=[dict(min=['1']*3,max=['2']*3)];invalid.append((bad,'adapter_obstacles'))
 bad=copy.deepcopy(vary);bad['airflow']['analytical']['sampling']='hold';bad['airflow']['analytical']['until_ticks']='21';invalid.append((bad,'adapter_stale'))
 bad=copy.deepcopy(vary);bad['airflow']['source']['steady_reuse']=True;invalid.append((bad,'adapter_steady'))
 bad=copy.deepcopy(vary);bad['planes']=e['planes'];invalid.append((bad,'field_contacts_unsupported'))
 bad=copy.deepcopy(vary);bad['airflow']['source']['history'][1]['ticks']='0';invalid.append((bad,'adapter_history'))
 bad=copy.deepcopy(e);rows=bad['airflow']['source']['history'][0]['faces'];rows[0]='1;2;3';bad['airflow']['source']['history'][0]['payload_sha256']=hashlib.sha256(('\n'.join(rows)+'\n').encode()).hexdigest();invalid.append((bad,'adapter_divergence'))
 for bad,error in invalid:a.mutate('replace',dict(experiment=bad),error)
 # Steady reuse cannot be manufactured by flagging a spatially varying snapshot.
 bad=copy.deepcopy(vary);bad['airflow']['source']['history']=bad['airflow']['source']['history'][:1];bad['airflow']['source']['steady_reuse']=True;bad['airflow']['analytical']['knots']=bad['airflow']['analytical']['knots'][:1];bad['airflow']['analytical']['sampling']='hold';a.mutate('replace',dict(experiment=bad),'adapter_steady')
 # Time/read refusals and late horizon rollback do not remove particles.
 for x,tick,error in [([2.01,1,1],0,'field_out_of_support'),([1,1,1],601,'field_time_gap')]:
  before=a.read();rr=a.send(dict(schema='particle_sim_command_v1',op='field_sample',args=dict(domain='1',ticks=str(tick),position=list(map(str,x)))));check(rr['error']==error);check(a.read()==before)
 late=copy.deepcopy(vary);late['total_steps']='21';late['particles']=copy.deepcopy(e['particles']);late['tracked_ids']=['1'];a.mutate('replace',dict(experiment=late));a.mutate('step',dict(steps='21'),'field_time_gap');a.done()
 # Four observations at the maximum8^3 grid are genuine accepted native captures.
 proc=subprocess.run([str(producer/'capture'),'8','100','shear','20','four'],capture_output=True,text=True,timeout=20,env=producer_env);check(proc.returncode==0,proc.stderr);raw4=json.loads(proc.stdout);check(len(raw4['history'])==4);four=experiment(raw4,hashlib.sha256(proc.stdout.encode()).hexdigest());a=Agent();a.mutate('replace',dict(experiment=four));sample(a,[.3,.6,.7],13);a.mutate('step',dict(steps='20'));a.done()
 # Source point samples remain exact/hold/linear, each explicitly selected.
 for policy in ('hold','exact'):
  configured=copy.deepcopy(vary);configured['airflow']['analytical']['sampling']=policy;a=Agent();a.mutate('replace',dict(experiment=configured))
  if policy=='hold':near(sample(a,probe0['requested_world_m'],5)['velocity'][0],probe0['values'][3])
  else:
   before=a.read();rr=a.send(dict(schema='particle_sim_command_v1',op='field_sample',args=dict(domain='1',ticks='5',position=['0.31','0.61','0.91'])));check(rr['error']=='field_exact_unavailable');check(a.read()==before)
  a.done()
 # Independent spatial refinement at native cell centers against the continuous
 # evolved shear, separating temporal refinement into the next experiment.
 spatial=[]
 for n in (4,6,8):
  capn,sh=captured(n,100,'shear',20);en=experiment(capn,sh);a=Agent();a.mutate('replace',dict(experiment=en));sums=0
  for j in range(n):
   x=[.37,(j+.5)*2/n,.73];actual=float(sample(a,x,20)['velocity'][0]);expected=.02*math.sin(math.pi*x[1])*math.exp(-.05*math.pi**2*.2);sums+=(actual-expected)**2
  spatial.append(math.sqrt(sums/n));a.done()
 spatial_orders=[math.log(spatial[i]/spatial[i+1])/math.log((4,6,8)[i+1]/(4,6,8)[i]) for i in (0,1)];check(all(1.7<=x<=2.3 for x in spatial_orders),(spatial,spatial_orders))
 # Independent temporal refinement against exact *discrete* diffusion amplitude.
 temporal=[]
 for rate in (50,100,200):
  ct,sh=captured(8,rate,'shear',rate//5);et=experiment(ct,sh);a=Agent();a.mutate('replace',dict(experiment=et));y=.625;actual=float(sample(a,[.3,y,.7],rate//5)['velocity'][0]);lam=4*math.sin(math.pi/8)**2/(.25*.25);expected=.02*math.sin(math.pi*y)*math.exp(-.05*lam*.2);temporal.append(abs(actual-expected));a.done()
 orders=[math.log(temporal[i]/temporal[i+1],2) for i in (0,1)];check(all(1.5<=x<=2.5 for x in orders),(temporal,orders))
 if foreign:
  a=Agent();cp=foreign/'integrated-checkpoint.psa';info=a.read('artifact_inspect',dict(path=str(cp)));check(not info['checkpoint_compatible']);a.mutate('checkpoint_open',dict(path=str(cp),artifact_id=info['artifact']['artifact_id']),'checkpoint_engine_mismatch');rp=foreign/'integrated-result.psa';info=a.read('artifact_inspect',dict(path=str(rp)));a.mutate('result_open',dict(path=str(rp),artifact_id=info['artifact']['artifact_id']));check(current(a)['status']=='deposited');a.done()
 symbols=subprocess.check_output(['nm',str(binary.parent/'particle_sim_result_reader')],text=True)
 for name in ('_cfd_periodic3d_step','_ps_drag_flight','_ps_field_certificate','_ps_field_advance','_ps_dispatch'):check(name not in symbols,name)
 check(source_before=={name:hashlib.sha256((producer_root/name).read_bytes()).hexdigest() for name in source_before},'producer modified')
 report=dict(ok=True,checks=checks,max_constant_error=max(errors),spatial_center_errors=spatial,spatial_center_orders=spatial_orders,temporal_discrete_errors=temporal,temporal_orders=orders,producer_unchanged=True,native_producer_leak_detection=False,foreign_engine_checked=bool(foreign));(root/'qualification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
 for a in agents:a.close()
