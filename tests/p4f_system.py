"""Execute frozen P4f scenarios through the public dispatcher; preserve exact results."""
import copy,hashlib,json,math,subprocess,sys,time
from pathlib import Path
from p4f_scenes import make
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from run_corpus import Agent as Transport
r=Path(__file__).resolve().parents[1];binary=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve();out.mkdir(exist_ok=False)
contract=json.loads((r/'examples/contact_qualification.json').read_text());checks=0
agents=[]
class Agent:
 def __init__(self,name):
  self.log=(out/(name+'.ndjson')).open('x');self.t=Transport(binary,self.log);self.rev='0';self.i=0;self.instance=self.send('inspect')['instance'];agents.append(self)
 def send(self,op,args=None,mut=False,error=None):
  global checks
  q=dict(schema='particle_sim_command_v1',op=op,args=args or {})
  if mut:self.i+=1;q.update(instance=self.instance,expected_revision=self.rev,request_id=str(self.i))
  z=self.t.send(q,op);checks+=1;assert z['ok']==(error is None),z
  if error:assert error=='any' or z['error']==error,z
  self.rev=z['revision'];return z
 def open(self,p):
  z=self.send('artifact_inspect',dict(path=str(p)))['artifact'];return self.send(z['kind']+'_open',dict(path=str(p),artifact_id=z['artifact_id']),True)
 def close(self):self.t.close();self.log.close()
def vec(p,k):return [float(x) for x in p[k]]
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def norm(a):return math.sqrt(dot(a,a))
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def state(a,e):return [a.send('particle_read',dict(id=p['id']))['particle'] for p in e['particles']],a.send('ledger')['ledger']
def kinetic(p):return sum(.5*float(x['mass'])*dot(vec(x,'velocity'),vec(x,'velocity'))+.2*float(x['mass'])*float(x['radius'])**2*dot(vec(x,'omega'),vec(x,'omega')) for x in p)
def momenta(p):
 linear=[0.]*3;angular=[0.]*3
 for x in p:
  m=float(x['mass']);v=vec(x,'velocity');orb=cross(vec(x,'position'),v);spin=vec(x,'omega');inertia=.4*m*float(x['radius'])**2
  for k in range(3):linear[k]+=m*v[k];angular[k]+=m*orb[k]+inertia*spin[k]
 return linear,angular
def near(a,b,tol=1e-8):
 global checks
 checks+=1;assert abs(a-b)<=tol*max(1,abs(a),abs(b)),(a,b,tol)
def physical_payload(p):
 z=json.loads(p.read_bytes().split(b'\n\n',1)[1]);z['state'].pop('generation');return z['state']
results=[];started=time.monotonic()
try:
 for case in contract['cases']:
  name=case['name'];e=make(name);assert int(e['total_steps'])==case['steps'];a=Agent(name);a.send('replace',dict(experiment=e),True);initial,_=state(a,e)
  scenario=out/(name+'-scenario.psa');a.send('scenario_save',dict(path=str(scenario)),True)
  if case.get('expected')=='refuse':
   before=a.send('inspect');saved=state(a,e)
   a.send('step',dict(steps=str(min(1024,case['steps']//2))),True,case['error'])
   assert a.send('inspect')==before and state(a,e)==saved
   a.send('replace',dict(experiment=make('corner_support')),True);a.send('step',dict(steps='1'),True)
   a.close();results.append(dict(name=name,steps_attempted=min(1024,case['steps']//2),passed=True,outcome='qualified_refusal',error=case['error'],stability_demonstrated=False))
   print('QUALIFIED REFUSAL',name,case['error'],flush=True);continue
  total=case['steps'];middle=max(1,total//2);done=0;max_batch=0;max_residual=0;checkpoint=None
  while done<total:
   n=min(1024,(middle-done if done<middle else total-done));t=time.monotonic();a.send('step',dict(steps=str(n)),True);max_batch=max(max_batch,time.monotonic()-t);done+=n
   l=a.send('ledger')['ledger']['contact'];max_residual=max(max_residual,float(l['normal_residual_mps']),float(l['tangent_residual_mps']));assert max_batch<10
   if done==middle:
    checkpoint=out/(name+'-checkpoint.psa');a.send('checkpoint_save',dict(path=str(checkpoint)),True)
  final,ledger=state(a,e);l=ledger['contact'];path=out/(name+'-result.psa');a.send('result_export',dict(path=str(path)),True);assert a.send('time')['clock']['latest']['ticks']==str(total);a.close()
  drift=max(norm([float(x)-float(y) for x,y in zip(p['position'],q['position'])]) for p,q in zip(final,initial));speed=max(norm(vec(p,'velocity')) for p in final)
  for p in final:near(norm(vec(p,'orientation')),1,1e-10)
  work=sum(float(p['mass'])*dot([float(x)-float(y) for x,y in zip(p['position'],q['position'])],[float(x) for x in e['gravity']]) for p,q in zip(final,initial))
  balance=kinetic(final)-kinetic(initial)-work+float(l['dissipation_j'])-float(l['integration_defect_j']);near(balance,0)
  assert float(l['penetration_m'])<=1e-9 and max_residual<=1e-8
  if not e['planes']:
   pi,ai=momenta(initial);pf,af=momenta(final)
   for k in range(3):near(pi[k],pf[k]);near(ai[k],af[k])
  if name=='equal_mass_elastic':near(float(final[0]['velocity'][0]),-1);near(float(final[1]['velocity'][0]),1);near(kinetic(final),kinetic(initial))
  if name=='unequal_mass_lossy':near(float(final[0]['velocity'][0]),-1.25);near(float(final[1]['velocity'][0]),-.25)
  if name=='oblique_spin':
   near(float(final[0]['velocity'][1]),6/7);near(float(final[1]['velocity'][1]),1/7)
   for p in final:near(float(p['omega'][2]),-20/7)
  if name=='simultaneous_three':assert speed<1e-8
  if name in ['corner_support','column_three','triangular_three','tetrahedral_four']:assert drift<=1e-9 and speed<=1e-8,(name,drift,speed)
  if name=='lossy_settling':near(float(final[0]['position'][2]),.125,1e-9);assert speed<=1e-8
  if name=='incline_roll':
   normal=[float(x) for x in e['planes'][0]['normal']];g=[float(x) for x in e['gravity']];gt=[g[k]-normal[k]*dot(g,normal) for k in range(3)];acc=[5*x/7 for x in gt]
   for k in range(3):near(float(final[0]['velocity'][k]),acc[k]);near(float(final[0]['position'][k]),float(initial[0]['position'][k])+acc[k]*.001**2*total*(total+1)/2)
  if name=='maximum_eight':assert l['constraints']=='76';assert a.i>0
  # Independent fresh owner, different batching, complete history/ledger byte semantics.
  b=Agent(name+'-restart');b.open(checkpoint);remaining=total-middle
  while remaining:n=min(remaining,333);b.send('step',dict(steps=str(n)),True);remaining-=n
  resumed=out/(name+'-resumed-result.psa');b.send('result_export',dict(path=str(resumed)),True);b.close();assert physical_payload(resumed)==physical_payload(path),name
  read=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(path),'--ledger'],capture_output=True,text=True,timeout=10);assert read.returncode==0 and json.loads(read.stdout)['ledger']==ledger
  results.append(dict(name=name,steps=total,passed=True,outcome='accepted',final_speed_mps=speed,drift_m=drift,last_penetration_m=float(l['penetration_m']),max_observed_batch_residual_mps=max_residual,energy_balance_error_j=balance,maximum_batch_seconds=max_batch,artifact_sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
  print('PASS',name,'speed',speed,'drift',drift,flush=True)
 (out/'result.json').write_text(json.dumps(dict(schema='particle_sim_p4f_system_result_v1',passed=True,checks=checks,seconds=time.monotonic()-started,contract_sha256=hashlib.sha256((r/'examples/contact_qualification.json').read_bytes()).hexdigest(),cases=results),indent=2)+'\n')
except BaseException as error:
 for agent in agents:
  if agent.t.p.poll() is None:agent.t.close();agent.log.close()
 (out/'failure.json').write_text(json.dumps(dict(passed=False,error=str(error),cases=results,checks=checks),indent=2)+'\n');raise
print('PASS P4f system:',len(results),'cases;',checks,'checks/operations')
