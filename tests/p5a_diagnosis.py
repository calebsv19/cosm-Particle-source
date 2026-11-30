"""Independent numerical checks of test-only traces and the immutable reproducer."""
import hashlib,json,math,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from run_corpus import Agent
trace,binary,fixture,out=(Path(x).resolve() for x in sys.argv[1:]);out.mkdir(exist_ok=False)
def add(a,b):return [x+y for x,y in zip(a,b)]
def scale(a,s):return [s*x for x in a]
def sub(a,b):return add(a,scale(b,-1))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def norm(a):return math.sqrt(dot(a,a))
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
e=json.loads(fixture.read_bytes().split(b'\n\n',1)[1])['experiment'];rows=[[float(v) for v in s.split(';')] for s in e['particles']];positions=[r[4:7] for r in rows];r=.125;g=9.81;h=.001
assert positions==[[-r,-r/math.sqrt(3),r],[r,-r/math.sqrt(3),r],[0,2*r/math.sqrt(3),r],[0,0,r+math.sqrt(8/3)*r]]
# Independent static witness, including sphere torque and Coulomb inequalities.
forces=[[0,0,-g] for _ in rows];torques=[[0.,0.,0.] for _ in rows];ratios=[];gaps=[]
def apply(i,f,arm):
 forces[i]=add(forces[i],f);torques[i]=add(torques[i],cross(arm,f))
for i in range(3):
 n=scale(sub(positions[3],positions[i]),1/norm(sub(positions[3],positions[i])));rad=scale(positions[i][:2]+[0],1/math.hypot(*positions[i][:2]));t=add(scale(rad,math.sqrt(2/3)),[0,0,1/math.sqrt(3)])
 N=g/3;T=N/math.sqrt(3)/(1+math.sqrt(2/3));f=add(scale(n,N),scale(t,T));apply(i,scale(f,-1),scale(n,r));apply(3,f,scale(n,-r));apply(i,add(scale(rad,-T),[0,0,4*g/3]),[0,0,-r]);ratios.extend([T/N,T/(4*g/3)]);gaps.append(norm(sub(positions[3],positions[i]))-2*r)
witness=dict(max_force_defect_N=max(map(norm,forces)),max_torque_defect_Nm=max(map(norm,torques)),max_cone_ratio=max(ratios),mu=.7,max_contact_gap_m=max(map(abs,gaps)),post_kick_max_speed= h*max(map(norm,forces)),post_kick_max_spin=h*max(map(norm,torques))/(.4*r*r),free_kick_energy_J=4*.5*(g*h)**2,stationary_postsolve_energy_J=0,stationary_position_work_J=0)
assert witness['max_force_defect_N']<1e-12 and witness['max_torque_defect_Nm']<1e-12 and max(ratios)<.7 and max(map(abs,gaps))<1e-9
results=[]
for line in trace.read_text().splitlines():
 case=json.loads(line);mass=case['mass'];history=[]
 for sample in case['sweeps']:
  bodies=sample['bodies'];impulses=[[0.,0.,0.] for _ in bodies];angular=[[0.,0.,0.] for _ in bodies];nr=tr=cone=0.;worst=[]
  for c in sample['constraints']:
   assert c['lambda']>=0 and c['effective_mass']>0
   if c['friction']:
    k11,k12,k22=c['k'];assert k11>0 and k22>0 and k11*k22>k12*k12
   a=c['a'];b=c['b'];va=add(bodies[a]['v'],cross(bodies[a]['omega'],c['ra']));vb=add(bodies[b]['v'],cross(bodies[b]['omega'],c['rb'])) if b<4 else [0]*3;rel=sub(va,vb);closing=dot(rel,c['n']);lam=c['lambda'];em=c['effective_mass'];normal=abs(max(0,lam+(closing-c['target'])*em)-lam)/em;tangent=0.
   if c['friction']:
    u=dot(rel,c['t1']);v=dot(rel,c['t2']);k11,k12,k22=c['k'];det=k11*k22-k12*k12;delta=add(scale(c['t1'],(k22*u-k12*v)/det),scale(c['t2'],(k11*v-k12*u)/det));proposed=add(c['tangent'],delta);limit=case['mu']*lam
    if norm(proposed)>limit:proposed=scale(proposed,limit/norm(proposed))
    tangent=norm(sub(proposed,c['tangent']))*(max(k11,k22)+abs(k12));cone=max(cone,norm(c['tangent'])-limit)
   nr=max(nr,normal);tr=max(tr,tangent)
   if max(normal,tangent)>1e-8:worst.append(dict(slot=c['slot'],a=a,b=b,plane=c['plane'],normal=normal,tangent=tangent,gap=c['gap']))
   J=add(scale(c['n'],lam),c['tangent']);impulses[a]=sub(impulses[a],J);angular[a]=sub(angular[a],cross(c['ra'],J))
   if b<4:impulses[b]=add(impulses[b],J);angular[b]=add(angular[b],cross(c['rb'],J))
  linear_error=max(norm(sub(x['v'],add([0,0,-g*h],scale(impulses[i],1/mass)))) for i,x in enumerate(bodies))
  angular_error=max(norm(sub(x['omega'],scale(angular[i],1/(.4*mass*r*r)))) for i,x in enumerate(bodies))
  consistency=max(linear_error,angular_error)
  suppression_bound=sample["sweep"]*len(sample["constraints"])*1e-12*(1/mass+2*r/(.4*mass*r*r))+1e-12
  assert math.isfinite(consistency) and consistency<=suppression_bound and cone<1e-10,(case["case"],sample["sweep"],consistency,cone)
  history.append(dict(sweep=sample['sweep'],normal=nr,tangent=tr,cone_excess=cone,linear_impulse_consistency_mps=linear_error,angular_impulse_consistency_radps=angular_error,max_speed=max(norm(x['v']) for x in bodies),max_spin=max(norm(x['omega']) for x in bodies),static_force_defect_N=max(norm(add(scale(j,1/h),[0,0,-mass*g])) for j in impulses),static_torque_defect_Nm=max(norm(scale(j,1/h)) for j in angular),failing_constraints=worst))
 assert bool(history[-1]['failing_constraints'])==(case['public_error']=='rest_convergence')
 results.append(dict(case=case['case'],error=case['public_error'],atomic_refusal=case['atomic_refusal'],history=history))
assert len(results)==8 and all(x['error']=='rest_convergence' and x['atomic_refusal'] for x in results[:7]) and results[7]['error']=='none'
assert results[0]['history']==results[1]['history']==results[3]['history']
assert [x['slot'] for x in results[0]['history'][-1]['failing_constraints']]==[0,1,2,4,5]
# Frictionless wall reference has a positive analytic normal-only support witness.
a=1/math.sqrt(3);b=math.sqrt(2/3);N=g/(3*b);H=N*a;D=4*g/3
wall_balance=[]
for pos in positions[:3]:
 rad=scale(pos[:2]+[0],1/math.hypot(*pos[:2]));n=add(scale(rad,-a),[0,0,b]);wall_balance.append(norm(add(add(scale(n,-N),scale(rad,-H)),[0,0,D-g])))
wall_witness=dict(top_normal_N=N,floor_normal_N=D,wall_normal_N=H,max_force_defect_N=max(wall_balance+[abs(3*N*b-g)]),torque_defect_Nm=0)
assert wall_witness['max_force_defect_N']<1e-12
# Public dispatcher reads original saved bytes; failed batch and single step preserve state.
with (out/'runtime.ndjson').open('x') as log:
 a=Agent(binary,log);rev='0';instance=None;seq=0
 def send(op,args=None,mut=False):
  global rev,instance,seq
  q=dict(schema='particle_sim_command_v1',op=op,args=args or {})
  if mut:seq+=1;q.update(instance=instance,expected_revision=rev,request_id=str(seq))
  z=a.send(q,op);rev=z['revision'];instance=z['instance'];return z
 assert send('inspect')['ok'];meta=send('artifact_inspect',dict(path=str(fixture)))['artifact'];assert send('scenario_open',dict(path=str(fixture),artifact_id=meta['artifact_id']),True)['ok']
 before=send('inspect');time=send('time');ledger=send('ledger');bodies=[send('particle_read',dict(id=str(i))) for i in range(1,5)]
 for count in ('1000','1'):
  failure=send('step',dict(steps=count),True);assert not failure['ok'] and failure['error']=='rest_convergence';assert send('inspect')==before and send('time')==time and send('ledger')==ledger and [send('particle_read',dict(id=str(i))) for i in range(1,5)]==bodies
 a.close()
summary=dict(fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),first_failing_step=1,public_batch_and_single_step_atomic=True,static_witness=witness,wall_witness=wall_witness,cases=results)
(out/'diagnosis.json').write_text(json.dumps(summary,indent=2)+'\n');print(json.dumps(dict(witness=witness,cases=[dict(case=x['case'],error=x['error'],final_normal=x['history'][-1]['normal'],final_tangent=x['history'][-1]['tangent']) for x in results]),indent=2))
