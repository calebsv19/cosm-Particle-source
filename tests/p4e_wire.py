"""Finite admitted contact corpus: actual transport, fresh-process restart and solver-free reads."""
import copy,hashlib,json,subprocess,sys
from pathlib import Path
binary,reader,out=Path(sys.argv[1]),Path(sys.argv[2]),Path(sys.argv[3]);out.mkdir(exist_ok=False)
checks=0
class Agent:
 def __init__(self):
  self.p=subprocess.Popen([str(binary),'--agent-stdio'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True);self.rev='0';self.n=0;self.identity=self.send('inspect')['instance']
 def send(self,op,args=None,mutation=False,error=None):
  global checks
  q=dict(schema='particle_sim_command_v1',op=op,args=args or {})
  if mutation:self.n+=1;q.update(instance=self.identity,expected_revision=self.rev,request_id=str(self.n))
  self.p.stdin.write(json.dumps(q)+'\n');self.p.stdin.flush();line=self.p.stdout.readline();assert line,(op,self.p.stderr.read());r=json.loads(line);checks+=1
  assert r['ok']==(error is None),r
  if error:assert error=='any' or r['error']==error,r
  if mutation:self.rev=r['revision']
  return r
 def open(self,p,error=None):
  a=self.send('artifact_inspect',dict(path=str(p)))['artifact'];return self.send(a['kind']+'_open',dict(path=str(p),artifact_id=a['artifact_id']),True,error)
 def close(self):
  self.p.stdin.close();assert self.p.wait(timeout=20)==0;err=self.p.stderr.read();assert not err,err
 def replace(self,e):return self.send('replace',dict(experiment=e),True)
def scene():
 return dict(schema='particle_sim_experiment_v1',profile='sphere_contact_friction_v1',name='Contact support and rolling',coordinate_system='right_handed_z_up_meters',timebase=dict(domain='1',ticks_per_second='1000'),step_ticks='1',total_steps='300',gravity=['0','0','-9.81'],escape_box=dict(min=['-10']*3,max=['10']*3),tracked_ids=['1'],particles=[dict(id='1',material='1',mass='1',radius='0.125',position=['0','0','0.125'],velocity=['0.05','0','0'])],planes=[dict(id='1',normal=['0','0','1'],offset='0',restitution='0',collector='',capture_speed='0')],contact=dict(law='cold_unilateral_coulomb_plastic_0p1_v1',restitution='0',friction='0.5',sweeps='64',constraint_capacity='76',angular=[dict(id='1',omega=['0','0','0'],orientation=['1','0','0','0'])]))
def payload(path):return json.loads(path.read_bytes().split(b'\n\n',1)[1])
def physical(a):return a.send('particle_read',dict(id='1'))['particle'],a.send('ledger')['ledger']
def rewrite(path,data):
 prefix,raw=path.read_bytes().split(b'\n\n',1);new=json.dumps(data,separators=(',',':')).encode();lines=prefix.decode().splitlines();lines[3]='payload '+str(len(new));lines[4]='sha256 '+hashlib.sha256(new).hexdigest();dest=out/('tampered-'+str(len(list(out.glob('tampered*'))))+'.psa');dest.write_bytes('\n'.join(lines).encode()+b'\n\n'+new);return dest
# All profile law/shape/time mismatches must leave accepted state unchanged.
a=Agent();e=scene();a.replace(e);before=physical(a)
mutations=[lambda x:x.update(step_ticks='2'),lambda x:x['contact'].update(law='unknown'),lambda x:x['contact'].update(friction='1.1'),lambda x:x['contact'].update(sweeps='65'),lambda x:x['contact'].update(constraint_capacity='0'),lambda x:x['contact']['angular'][0].update(orientation=['0']*4),lambda x:x['contact']['angular'][0].update(omega=['101','0','0']),lambda x:x['planes'][0].update(collector='floor',capture_speed='1'),lambda x:x.update(airflow={}),lambda x:x['particles'][0].update(mass='0.0001'),lambda x:x['particles'][0].update(position=['0','0','0'])]
for mutate in mutations:
 bad=copy.deepcopy(e);mutate(bad);a.send('replace',dict(experiment=bad),True,'any');assert physical(a)==before
# Pause/run gates, exact time and copied angular trajectories.
a.send('run',dict(steps='13'),True);a.send('step',dict(steps='1'),True,'pause_required');a.send('pause',{},True)
a.send('particle_remove',dict(id='1'),True,'contact_authored_population');p=copy.deepcopy(e['particles'][0]);p.pop('id');a.send('particle_create',dict(particle=p,track=True),True,'contact_authored_population')
a.send('step',dict(steps='1025'),True,'step_count_range');a.send('step',dict(steps='0'),True,'step_count_range')
checkpoint=out/'checkpoint.psa';scenario=out/'scenario.psa';a.send('scenario_save',dict(path=str(scenario)),True);a.send('checkpoint_save',dict(path=str(checkpoint)),True);a.send('checkpoint_save',dict(path=str(checkpoint)),True,'any');saved=physical(a)
assert a.send('time')['clock']['latest']['ticks']=='13';assert float(saved[0]['omega'][1])>0
assert a.send('trajectory_read',dict(id='1'))['trajectory']['particle']==saved[0]
a.send('run',dict(steps='1024'),True);expected=physical(a);result=out/'result.psa';a.send('result_export',dict(path=str(result)),True);a.close()
# Fresh process checkpoint restart, different grouping, exact governing state/ledgers.
b=Agent();b.open(checkpoint);assert physical(b)==saved
for n in [1,17,269]:b.send('step',dict(steps=str(n)),True)
assert physical(b)==expected
b.open(result);b.send('reset',{},True,'frozen_result');b.send('step',dict(steps='1'),True,'frozen_result');assert physical(b)==expected
b.open(scenario);assert b.send('time')['clock']['completed_steps']=='0';b.send('reset',{},True);assert physical(b)[0]['omega']==['0']*3
# Payload tampering has recomputed envelope checksum: semantic validation still refuses.
for field,value in [('particles',['1;1;1;0.125;0;0;0.125;0;0;0;c;0;0;0;0;0;0;0']),('contact',dict(payload(result)['state']['physical']['contact'],penetration_m='1'))]:
 data=payload(result);data['state']['physical'][field]=value;bad=rewrite(result,data);b.send('artifact_inspect',dict(path=str(bad)),False,'any')
b.close()
# Frozen executable exposes spin and ledgers without linked solver.
for args,key in [(['--particle','1'],'particle'),(['--ledger'],'ledger'),(['--trajectory','1'],'trajectory')]:
 p=subprocess.run([str(reader),str(result)]+args,text=True,capture_output=True);assert p.returncode==0,p.stdout+p.stderr;r=json.loads(p.stdout);assert r['ok'];checks+=1
 if key=='particle':assert r[key]==expected[0]
 if key=='ledger':assert r[key]==expected[1]
symbols=subprocess.check_output(['nm',str(reader)],text=True);assert '_ps_contact_constrained_step' not in symbols and '_ball_rigid3d_convex_manifold_solver_iterate' not in symbols
# Pair contact through the admitted profile: equal-mass elastic normal exchange.
pair=scene();pair['gravity']=['0']*3;pair['planes']=[];pair['total_steps']='1';pair['contact']['restitution']='1';pair['contact']['friction']='0'
pair['particles'][0].update(position=['-0.125','0','0'],velocity=['1','0','0'])
pair['particles'].append(dict(pair['particles'][0],id='2',position=['0.125','0','0'],velocity=['-1','0','0']));pair['contact']['angular'].append(dict(id='2',omega=['0']*3,orientation=['1','0','0','0']));pair['tracked_ids']=['1','2']
y=Agent();y.replace(pair);y.send('step',dict(steps='1'),True)
assert float(y.send('particle_read',dict(id='1'))['particle']['velocity'][0])==-1
assert float(y.send('particle_read',dict(id='2'))['particle']['velocity'][0])==1
pairresult=out/'pair-result.psa';y.send('result_export',dict(path=str(pairresult)),True);y.open(pairresult);y.close()
# Solver refusal through the command dispatcher preserves complete accepted state.
x=Agent();bad=scene();bad['planes'][0]['restitution']='1';bad['particles'][0]['velocity']=['0','0','-1'];x.replace(bad);saved=physical(x);ticks=x.send('time')['clock'];x.send('step',dict(steps='1'),True,'rest_energy_creation');assert physical(x)==saved and x.send('time')['clock']==ticks;x.close()
# Maximum eight-body/76-slot complete artifact and trajectory ring rollover.
m=scene();m['planes']=[];m['gravity']=['0']*3;m['particles']=[];m['contact']['angular']=[];m['tracked_ids']=[]
for i in range(8):
 p=copy.deepcopy(e['particles'][0]);p.update(id=str(i+1),position=[str(i-4),'0','1'],velocity=['0','0','0']);m['particles'].append(p);m['tracked_ids'].append(str(i+1));m['contact']['angular'].append(dict(id=str(i+1),omega=['0','0','1'],orientation=['1','0','0','0']))
m['planes']=[dict(id=str(2*k+side+1),normal=[str((1 if side==0 else -1) if j==k else 0) for j in range(3)],offset='-9',restitution='0',collector='',capture_speed='0') for k in range(3) for side in range(2)]
c=Agent();c.replace(m);bad=copy.deepcopy(m);bad['particles'].append(dict(m['particles'][0],id='9',position=['4','0','1']));bad['contact']['angular'].append(dict(id='9',omega=['0']*3,orientation=['1','0','0','0']));c.send('replace',dict(experiment=bad),True,'any');c.send('run',dict(steps='300'),True);assert c.send('ledger')['ledger']['contact']['constraints']=='76';maxresult=out/'maximum-result.psa';c.send('result_export',dict(path=str(maxresult)),True);c.open(maxresult);assert c.send('trajectory_read',dict(id='8'))['trajectory']['first_entry']=='45';c.close()
# Save a reusable small transport corpus with symbolic guards for inspection.
(out/'corpus.json').write_text(json.dumps({'profile':e,'workflow':['replace','run 13','pause','scenario_save','checkpoint_save','fresh checkpoint_open','step 1','step 17','step 269','result_export','result_open','particle_read','trajectory_read','ledger'],'checks':checks},indent=2)+'\n')
print(f'PASS P4e transport: {checks} operations; admission rollback, exact time, angular trajectories, fresh restart, full ledgers, max state, frozen reader and semantic tamper refusals')
