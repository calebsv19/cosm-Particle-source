"""Independent prospective dynamic references and baseline classification; no repair."""
from decimal import Decimal,localcontext
from pathlib import Path
import hashlib,json,math,sys
D=Decimal

def isolated(e):
 with localcontext() as ctx:
  ctx.prec=70;t=D(e['total_steps'])/D(1000);ps=e['particles'];r=[D(p['radius']) for p in ps];m=[D(p['mass']) for p in ps];x=[[D(z) for z in p['position']] for p in ps];v=[[D(z) for z in p['velocity']] for p in ps];initial_v=[a[:] for a in v];impact=None;loss=D(0)
  if len(ps)==1:
   gap=x[0][2]-r[0];vn=v[0][2]
   if vn<0 and gap/(-vn)<=t:
    impact=gap/(-vn);ep=D(e['planes'][0]['restitution']) if -vn>D('.1') else D(0);after=-ep*vn;loss=m[0]*(vn*vn-after*after)/2;x[0][2]+=vn*impact+after*(t-impact);v[0][2]=after
   else:x[0][2]+=vn*t
  else:
   delta=[x[1][k]-x[0][k] for k in range(3)];relative=[v[1][k]-v[0][k] for k in range(3)];rr=r[0]+r[1];A=sum(z*z for z in relative);B=sum(delta[k]*relative[k] for k in range(3));C=sum(z*z for z in delta)-rr*rr;disc=B*B-A*C
   if C<=0 and B<0:impact=D(0)
   elif A>0 and B<0 and disc>=0:
    q=(-B-disc.sqrt())/A
    if 0<=q<=t:impact=q
   if impact is not None:
    n=[(delta[k]+relative[k]*impact)/rr for k in range(3)];u=sum((v[0][k]-v[1][k])*n[k] for k in range(3));ep=D(e['contact']['restitution']) if u>D('.1') else D(0);J=(1+ep)*u/(1/m[0]+1/m[1]);loss=(1-ep*ep)*u*u/(2*(1/m[0]+1/m[1]))
    for k in range(3):v[0][k]-=J*n[k]/m[0];v[1][k]+=J*n[k]/m[1]
    for i in range(2):
     for k in range(3):x[i][k]+=initial_v[i][k]*impact+v[i][k]*(t-impact)
    # Validate the reference independently against momentum and kinetic loss.
    assert max(abs(sum(m[i]*(v[i][k]-initial_v[i][k]) for i in range(2))) for k in range(3))<D('1e-45')
    k0=sum(m[i]*sum(z*z for z in initial_v[i])/2 for i in range(2));k1=sum(m[i]*sum(z*z for z in v[i])/2 for i in range(2));assert abs(k0-k1-loss)<D('1e-40')
   else:
    for i in range(2):
     for k in range(3):x[i][k]+=v[i][k]*t
  return dict(reference='70-digit frictionless event-arrival target (prospective, not baseline timing law)',impact_time_seconds=None if impact is None else str(impact),loss_J=str(loss),bodies=[dict(id=p['id'],position=list(map(float,x[i])),velocity=list(map(float,v[i])),omega=[0.]*3) for i,p in enumerate(ps)])

def evaluate(e,c,d):
 kind=c['reference'];reference=None;error=0.;passed=None;errors=dict(position_m=0.,velocity_mps=0.,spin_radps=0.)
 if kind in ['isolated_pair','isolated_plane','pair_on_floor']:
  reference=isolated(e)
  if d['error']=='none':
   for actual,expected in zip(d['bodies'],reference['bodies']):
    assert actual['id']==expected['id']
    for key,unit in [('position','position_m'),('velocity','velocity_mps'),('omega','spin_radps')]:errors[unit]=max(errors[unit],*(abs(a-b) for a,b in zip(actual[key],expected[key])))
   error=max(errors.values())
   passed=error<=1e-8
 elif kind.startswith('settled'):
  reference=dict(reference='Declared2s settling target: supported low-speed end state; no unique cluster configuration claimed',speed_limit=1e-8,spin_limit=1e-8)
  if d['error']=='none':
   speed=max(math.sqrt(sum(v*v for v in b['velocity'])) for b in d['bodies']);spin=max(math.sqrt(sum(v*v for v in b['omega'])) for b in d['bodies']);error=max(speed,spin);passed=error<=1e-8
   if kind=='settled_floor':passed=passed and abs(d['bodies'][0]['position'][2]-float(e['particles'][0]['radius']))<=1e-9
   if kind=='settled_column':passed=passed and all(abs(b['position'][2]-(.125+.25*i))<=1e-9 for i,b in enumerate(d['bodies']))
 elif kind=='p5_reference':
  if 'rolling' in c['name']:
   velocity=.001*5/7;expected=velocity*c['steps']*.001;b=d['bodies'][0];error=max(abs(b['position'][0]-expected),abs(b['velocity'][0]-velocity),abs(b['omega'][1]-velocity/.125));passed=error<=1e-8
  else:
   error=max(math.dist(b['position'],list(map(float,p['position']))) for b,p in zip(d['bodies'],e['particles']));passed=error<=1e-9
  reference=dict(reference='Existing P5 support/persistent rolling sentinel',max_error=error)
 else:reference=dict(reference='Probe: generic admitted-law bounds only; no qualified Coulomb arrival reference')
 if d['error']!='none':classification='refused'
 elif passed is True:classification='accepted_reference_pass'
 elif passed is False:classification='accepted_reference_mismatch'
 else:classification='accepted_envelope_only'
 return dict(name=c['name'],boundary=c['boundary'],classification=classification,native_error=d['error'],completed_steps=d['completed_steps'],failed_step=d['failed_step'],reference=reference,max_reference_error=error,isolated_reference_errors=errors,reference_passed=passed)

if __name__=='__main__':
 root,native,out=(Path(x) for x in sys.argv[1:]);assert not out.exists();manifest=root/'manifest.json';m=json.loads(manifest.read_text());n=json.loads(native.read_text());assert n['passed'] and n['manifest_sha256']==hashlib.sha256(manifest.read_bytes()).hexdigest();cases=[]
 for c,d in zip(m['cases'],n['cases']):
  assert c['name']==d['name'];e=json.loads((root/c['file']).read_text());assert hashlib.sha256((root/c['file']).read_bytes()).hexdigest()==c['sha256'];cases.append(evaluate(e,c,d))
 assert all(c['classification']=='accepted_reference_pass' for c in cases if c['boundary']=='regression');out.write_text(json.dumps(dict(passed=True,scope='P6a baseline classification only; no future-case waiver or new capability qualification',cases=cases),indent=2)+'\n')
 for c in cases:print(c['name'],c['classification'],c['native_error'],c['max_reference_error'])
