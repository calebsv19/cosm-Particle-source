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
 a,e=float(actual),float(expected);error=abs(a-e);check(error<=1e-8+1e-10*abs(e),(a,e,error));errors.append(error)
def plane(id=1,n=None,d='0',e='1',collector='',speed='0'):
 return dict(id=str(id),normal=n or ['1','0','0'],offset=d,restitution=e,collector=collector,capture_speed=speed)
def particle(id='1',x=None,v=None,r='0.1'):
 return dict(id=id,material='1',mass='2',radius=r,position=x or ['1.1','0','0'],velocity=v or ['-2','3','0'])
def scene(planes=None,p=None,g=None,rate='1',step='1',total='1'):
 return dict(schema='particle_sim_experiment_v1',profile='fixed_planes_v1',name='boundary qualification',coordinate_system='right_handed_z_up_meters',timebase=dict(domain='1',ticks_per_second=rate),step_ticks=step,total_steps=total,gravity=g or ['0']*3,escape_box=dict(min=['-100']*3,max=['100']*3),tracked_ids=['1'],particles=[p or particle()],planes=planes or [plane()])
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
 # Normal restitution / independent tangential motion and energy.
 for restitution in ('0','0.5','1'):
  a=run(scene([plane(e=restitution)]));p=current(a);coef=float(restitution)
  near(p['position'][0],0.1+coef);near(p['position'][1],3);near(p['velocity'][0],2*coef);near(p['velocity'][1],3)
  ledger=a.read('ledger')['ledger'];near(ledger['boundary']['impact_loss_j'],4*(1-coef*coef));check(ledger['boundary']['impacts']=='1');a.done()
 # Tilted plane and preserved frictionless tangent.
 a=run(scene([plane(n=['0.6','0.8','0'],e='0.5')],particle(x=['0.66','0.88','0'],v=['-2','-1','0'])))
 p=current(a);near(p['position'][0],-0.44);near(p['position'][1],1.08);near(float(p['velocity'][0])*0.6+float(p['velocity'][1])*0.8,1);near(-float(p['velocity'][0])*0.8+float(p['velocity'][1])*0.6,1);a.done()
 # Constant-gravity quadratic root, rebound and remaining step (Decimal oracle).
 e=scene([plane(n=['0','0','1'],e='0.5')],particle(x=['0','0','1.1'],v=['0','0','1']),['0','0','-2'],rate='2',step='5')
 a=run(e)
 with localcontext() as c:
  c.prec=70;t=(Decimal(1)+Decimal(5).sqrt())/2;remaining=Decimal('2.5')-t;out=Decimal(5).sqrt()/2
  near(current(a)['position'][2],Decimal('.1')+out*remaining-remaining*remaining);near(current(a)['velocity'][2],out-2*remaining)
 near(a.read('ledger')['ledger']['boundary']['impact_loss_j'],3.75);a.done()
 # Exact-law refinement at common final time: no fitted convergence order.
 for rate in (10,20,40):
  a=Agent();e=scene([plane(n=['0','0','1'],e='0.5')],particle(x=['0','0','1.1'],v=['0','0','1']),['0','0','-2'],rate=str(rate),total=str(rate*5//2))
  a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps=str(rate*5//2)))
  with localcontext() as c:
   c.prec=70;t=(Decimal(1)+Decimal(5).sqrt())/2;remaining=Decimal('2.5')-t;out=Decimal(5).sqrt()/2
   near(current(a)['position'][2],Decimal('.1')+out*remaining-remaining*remaining);near(current(a)['velocity'][2],out-2*remaining)
  check(a.read('ledger')['ledger']['boundary']['impacts']=='1');a.done()
 # Continuous high-speed thin-domain proof and exact8/just-over impact budget.
 walls=[plane(),plane(2,n=['-1','0','0'],d='-1')]
 a=run(scene(walls,particle(x=['0.5','0','0'],v=['6.4','0','0'])));near(current(a)['position'][0],0.5);near(current(a)['velocity'][0],6.4);check(a.read('ledger')['ledger']['boundary']['impacts']=='8');a.done()
 a=Agent();e=scene(walls,particle(x=['0.5','0','0'],v=['7.2','0','0']));a.mutate('replace',dict(experiment=e));saved=current(a);a.mutate('step',dict(steps='1'),'impact_budget');check(current(a)==saved);a.done()
 thin=[plane(),plane(2,n=['-1','0','0'],d='-0.001')]
 a=run(scene(thin,particle(x=['0.0005','0','0'],v=['640','0','0'],r='0.0001'),rate='1000000000',step='10000'));near(current(a)['position'][0],0.0005);check(a.read('ledger')['ledger']['boundary']['impacts']=='8');a.done()
 # Grazing and zero-normal-speed support: no manufactured bounce or chatter.
 a=run(scene([plane()],particle(x=['0.1','0','0'],v=['0','2','0'])));near(current(a)['position'][0],0.1);check(a.read('ledger')['ledger']['boundary']['impacts']=='0');a.done()
 ground=plane(n=['0','0','1'],e='0')
 a=Agent();e=scene([ground],particle(x=['0','0','1.1'],v=['0','0','0']),['0','0','-2'],total='1000');a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1000'));near(current(a)['position'][2],0.1);near(current(a)['velocity'][2],0);check(a.read('ledger')['ledger']['boundary']['impacts']=='1');a.done()
 # Orthogonal simultaneous corner; ambiguous nonorthogonal simultaneous roots refuse.
 corner=[plane(),plane(2,n=['0','1','0'])]
 a=run(scene(corner,particle(x=['1.1','1.1','0'],v=['-2','-2','0'])));p=current(a);near(p['position'][0],1.1);near(p['position'][1],1.1);check(a.read('ledger')['ledger']['boundary']['impacts']=='2');a.done()
 a=Agent();e=scene([plane(),plane(2,n=['0.6','0.8','0'])],particle(x=['1.1','0.55','0'],v=['-2','-1','0']));a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1'),'unresolved_contacts');a.done()
 # Admission refusals leave accepted state intact;6 planes and named policies are bounded.
 a=Agent();a.mutate('replace',dict(experiment=scene()))
 invalid=[]
 for field,value,error in [('normal',['0','0','0'],'plane_range'),('normal',['1','1','0'],'plane_range'),('restitution','-1','plane_range'),('restitution','1.1','plane_range'),('offset','nan','plane_range'),('collector','bad name','collector_name'),('capture_speed','1','collector_policy')]:
  e=scene();e['planes'][0][field]=value;invalid.append((e,error))
 e=scene();e['planes']*=7;invalid.append((e,'plane_capacity'))
 e=scene();e['planes']*=2;invalid.append((e,'plane_id_order'))
 e=scene();e['particles'][0]['position'][0]='0.05';invalid.append((e,'boundary_penetration'))
 e=scene([plane(d='2'),plane(2,n=['-1','0','0'],d='-1')]);invalid.append((e,'boundary_domain_unresolved'))
 e=scene();e['escape_box']['max'][0]='1000001';invalid.append((e,'boundary_world_range'))
 for e,error in invalid:a.mutate('replace',dict(experiment=e),error)
 create=particle();create.pop('id');create['position'][0]='0.05';a.mutate('particle_create',dict(particle=create,track=False),'boundary_penetration');a.done()
 # Collector capture outside the escape box must never create an unsavable deposit.
 a=Agent();e=scene([plane(d='-100',collector='outside',speed='300')],particle(x=['0','0','0'],v=['-200','0','0']));e['escape_box']=dict(min=['-1']*3,max=['1']*3)
 a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='1'),'collector_outside');a.done()
 # Collector capture: freeze once, preserve mass, track event and energy; no chatter.
 collector=plane(n=['0','0','1'],e='0.5',collector='floor',speed='3')
 a=Agent();e=scene([collector],particle(x=['0','0','1.1'],v=['0','0','0']),['0','0','-2'],rate='2',total='1000');a.mutate('replace',dict(experiment=e));a.mutate('step',dict(steps='2'))
 p=current(a);check(p['status']=='deposited' and p['collector_id']=='1');near(p['position'][2],0.1)
 initial_ledger=a.read('ledger')['ledger'];check(initial_ledger['counts']['deposited']=='1' and initial_ledger['counts']['airborne']=='0');near(initial_ledger['boundary']['deposition_loss_j'],4);near(initial_ledger['boundary']['impact_loss_j'],0)
 check(a.read('trajectory_read',dict(id='1'))['trajectory']['event']=='deposited')
 a.mutate('step',dict(steps='998'));check(current(a)==p);check(a.read('ledger')['ledger']==initial_ledger)
 a.mutate('particle_remove',dict(id='1'));l=a.read('ledger')['ledger'];check(l['counts']['removed']=='1' and l['counts']['deposited']=='0');check(l['mass_kg']['removed']=='2');a.done()
 # Total speed, rather than only normal speed, controls collector capture.
 for speed,expected in [('3','airborne'),('4','deposited')]:
  a=run(scene([plane(collector='side',speed=speed)]));p=current(a);check(p['status']==expected)
  if expected=='deposited':near(p['position'][0],0.1);near(p['position'][1],1.5);near(a.read('ledger')['ledger']['boundary']['deposition_loss_j'],13)
  else:near(p['velocity'][1],3)
  a.done()
 # Save/resume before, at, and after an impact, both rebound and deposited states.
 for label,q in [('bounce',plane(n=['0','0','1'])),('deposit',collector)]:
  a=Agent();e=scene([q],particle(x=['0','0','1.1'],v=['0','0','0']),['0','0','-2'],rate='2',total='6');a.mutate('replace',dict(experiment=e));saves=[]
  for i in (1,2,3):
   a.mutate('step',dict(steps='1'));path=root/f'{label}-{i}.psa';_,reply=a.mutate('checkpoint_save',dict(path=str(path)));saves.append((i,path,reply['artifact']['artifact_id']))
  a.mutate('step',dict(steps='3'));expected=current(a);ledger=a.read('ledger')['ledger'];trace=a.read('trajectory_read',dict(id='1'))['trajectory']
  for i,path,id in saves:
   b=Agent();b.mutate('checkpoint_open',dict(path=str(path),artifact_id=id));b.mutate('step',dict(steps=str(6-i)));check(current(b)==expected);check(b.read('ledger')['ledger']==ledger);check(b.read('trajectory_read',dict(id='1'))['trajectory']==trace);b.done()
  result=root/f'{label}-result.psa';_,reply=a.mutate('result_export',dict(path=str(result)));check(result.read_bytes().startswith(b'particle_sim_artifact_v3\n'))
  b=Agent();b.mutate('result_open',dict(path=str(result),artifact_id=reply['artifact']['artifact_id']));check(current(b)==expected);b.mutate('step',dict(steps='1'),'frozen_result');b.done()
  for flag,key in [('--particle','particle'),('--trajectory','trajectory')]:
   proc=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(result),flag,'1'],capture_output=True,text=True,timeout=10);check(proc.returncode==0,proc.stdout+proc.stderr);check(json.loads(proc.stdout)[key]==(expected if key=='particle' else trace))
  a.done()
 # Valid-checksum corrupted energy/deposit rows still refuse without acceptance.
 a=Agent();a.mutate('replace',dict(experiment=scene()))
 source=root/'deposit-2.psa';original=source.read_bytes();header,payload=original.split(b'\n\n',1)
 for index in range(3):
  obj=json.loads(payload)
  if index==0:obj['state']['physical']['boundary']['impact_loss_j']='-1'
  elif index==1:obj['state']['physical']['particles'][0]=obj['state']['physical']['particles'][0].rsplit(';',1)[0]+';6'
  else:
   fields=obj['state']['physical']['particles'][0].split(';');fields[7]='1';obj['state']['physical']['particles'][0]=';'.join(fields)
  raw=json.dumps(obj,separators=(',',':')).encode();lines=header.splitlines();lines[3]=b'payload '+str(len(raw)).encode();lines[4]=b'sha256 '+hashlib.sha256(raw).hexdigest().encode();bad=root/f'bad-{index}.psa';bad.write_bytes(b'\n'.join(lines)+b'\n\n'+raw)
  before=a.read();request=dict(schema='particle_sim_command_v1',op='checkpoint_open',args=dict(path=str(bad),artifact_id=hashlib.sha256(bad.read_bytes()).hexdigest()),instance=before['instance'],expected_revision=before['revision'],request_id=str(int(before['highest_request_id'])+1));check(not a.send(request)['ok']);check(a.read()==before)
 if foreign:
  checkpoint=foreign/'deposit-2.psa';info=a.read('artifact_inspect',dict(path=str(checkpoint)));check(not info['checkpoint_compatible']);a.mutate('checkpoint_open',dict(path=str(checkpoint),artifact_id=info['artifact']['artifact_id']),'checkpoint_engine_mismatch')
  result=foreign/'deposit-result.psa';info=a.read('artifact_inspect',dict(path=str(result)));a.mutate('result_open',dict(path=str(result),artifact_id=info['artifact']['artifact_id']));check(current(a)['status']=='deposited')
 a.done()
 symbols=subprocess.check_output(['nm',str(binary.parent/'particle_sim_result_reader')],text=True)
 for name in ('_ps_boundary_advance','_ps_particles_step','_ps_clock_advance','_ps_dispatch','_ps_particles_create'):check(name not in symbols,name)
 report=dict(ok=True,checks=checks,max_absolute_error=max(errors),absolute_tolerance=1e-8,relative_tolerance=1e-10,foreign_engine_checked=bool(foreign));(root/'qualification.json').write_text(json.dumps(report,indent=2)+'\n')
 print(f'PASS: {checks} P1b wire/oracle/geometry/impact-budget/rest/capture/ledger/restart/frozen checks; max component error={max(errors):.3g}')
finally:
 for a in agents:a.close()
