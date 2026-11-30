"""Independent geometry, Newton force/torque, rolling and continuous floor references."""
import math
from decimal import Decimal,localcontext
V=lambda a,b:[x+y for x,y in zip(a,b)]
S=lambda a,s:[x*s for x in a]
D=lambda a,b:V(a,S(b,-1))
N=lambda a:math.sqrt(sum(x*x for x in a))
C=lambda a,b:[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]

def floor_at(e,seconds):
 with localcontext() as ctx:
  ctx.prec=70;d=Decimal;p=e['particles'][0];r=d(p['radius']);z=d(p['position'][2]);v=d(p['velocity'][2]);g=-d(e['gravity'][2]);left=d(str(seconds));ep=d(e['planes'][0]['restitution']);hits=0;elapsed=d(0);first=None
  for _ in range(256):
   if z==r and v==0:return dict(position=float(z),velocity=0.,impacts=hits,settled_time=float(elapsed),first_impact=first)
   t=(v+(v*v+2*g*(z-r)).sqrt())/g
   if t>left:return dict(position=float(z+v*left-g*left*left/2),velocity=float(v-g*left),impacts=hits,first_impact=first)
   incoming=g*t-v;elapsed+=t;left-=t;hits+=1
   if first is None:first=float(elapsed)
   z=r;v=incoming*ep if incoming>d('.1') else d(0)
  raise AssertionError('independent floor reference event budget')

def force_accounting(e,d,gates):
 ps={p['id']:p for p in d['previous']};final={p['id']:p for p in d['bodies']};g=list(map(float,e['gravity']));forces={k:S(g,p['mass']) for k,p in ps.items()};torques={k:[0.]*3 for k in ps};mu=float(e['contact']['friction']);cone=0.
 for c in d['final_constraints']:
  a=ps[c['a']];pa=a['position']
  if c['plane_id']:
   plane=next(x for x in e['planes'] if int(x['id'])==c['plane_id']);normal=S(list(map(float,plane['normal'])),-1);point=V(pa,S(normal,a['radius']));b=None
  else:
   b=ps[c['b']];delta=D(b['position'],pa);normal=S(delta,1/N(delta));point=S(V(V(pa,S(normal,a['radius'])),D(b['position'],S(normal,b['radius']))),.5)
  lam=c['normal_impulse_Ns'];t=c['tangent_impulse_Ns'];assert lam>=0;cone=max(cone,N(t)-mu*lam);impulse=V(S(normal,lam),t);fa=S(impulse,-1000);forces[c['a']]=V(forces[c['a']],fa);torques[c['a']]=V(torques[c['a']],C(D(point,pa),fa))
  if b:fb=S(fa,-1);forces[c['b']]=V(forces[c['b']],fb);torques[c['b']]=V(torques[c['b']],C(D(point,b['position']),fb))
 force_error=torque_error=0.
 for k,p in ps.items():
  f=final[k];acc=S(D(f['velocity'],p['velocity']),p['mass']*1000);angular=S(D(f['omega'],p['omega']),.4*p['mass']*p['radius']**2*1000);force_error=max(force_error,N(D(forces[k],acc)));torque_error=max(torque_error,N(D(torques[k],angular)))
 result=dict(max_force_N=max(map(N,forces.values())),max_torque_Nm=max(map(N,torques.values())),max_force_accounting_error_N=force_error,max_torque_accounting_error_Nm=torque_error,cone_excess_Ns=max(0,cone))
 assert result['max_force_N']<=gates['static_force_N'] and result['max_torque_Nm']<=gates['static_torque_Nm'],result
 assert force_error<=gates['impulse_accounting_N'] and torque_error<=gates['impulse_accounting_Nm'] and cone<=1e-12,result
 return result

def qualify(c,e,d,gates):
 assert d['error']=='none' and int(d['completed_steps'])==c['steps'],(c['name'],d)
 result=dict(passed=True,law=c['law'],kind=c['kind']);kind=c['kind'];b=d['bodies']
 if kind.startswith('rolling_'):
  p=e['particles'][0];m=float(p['mass']);r=float(p['radius']);I=.4*m*r*r;u=float(p['velocity'][0]);omega=float(e['contact']['angular'][0]['omega'][1]);J=-(u-r*omega)/(1/m+r*r/I);v=u+J/m;spin=omega-r*J/I;assert abs(J)<=float(e['contact']['friction'])*m*9.81*.001
  error=max(abs(b[0]['velocity'][0]-v),abs(b[0]['omega'][1]-spin),abs(b[0]['position'][0]-(float(p['position'][0])+v*c['steps']*.001)));assert error<=1e-8 and abs(v)>1e-4 and d['last_moving_step']==str(c['steps'])
  for measured in d['speed_at_1_10_100_1000']:assert abs(measured-abs(v))<=1e-8
  result.update(analytical_velocity_mps=v,analytical_spin_radps=spin,max_reference_error=error,rolling_persists=True)
 else:
  assert d['tail']['speed_mps']<=gates['settled_speed_mps'] and d['tail']['spin_radps']<=gates['settled_spin_radps'] and d['tail']['drift_m']<=gates['settled_tail_drift_m'],(c['name'],d['tail'])
  assert int(d['last_moving_step'])<=c['steps']-gates['tail_steps'],(c['name'],d['last_moving_step'])
  if kind=='settled_floor':assert abs(b[0]['position'][2]-float(e['particles'][0]['radius']))<=1e-9
  if kind=='settled_column':
   column=sorted(b,key=lambda p:p['position'][2]);z=0.
   for p in column:z+=p['radius'];assert abs(p['position'][2]-z)<=1e-9;z+=p['radius']
  result.update(sustained_settled_tail=True,settled_by_step=int(d['last_moving_step'])+1)
 if c['law'].startswith('cold_'):result['independent_support_accounting']=force_accounting(e,d,gates)
 else:
  errors=[]
  for tick,speed in zip([1,10,100,1000],d['speed_at_1_10_100_1000']):errors.append(abs(speed-abs(floor_at(e,tick/1000)['velocity'])))
  ref=floor_at(e,c['steps']/1000);errors.extend([abs(b[0]['position'][2]-ref['position']),abs(b[0]['velocity'][2]-ref['velocity'])]);assert max(errors)<=1e-8
  assert int(d['first_active_step'])==math.ceil(ref['first_impact']*1000);result.update(continuous_floor_reference=ref,max_reference_error=max(errors))
 return result
