"""Finite P5c case construction. Generate once, then qualify the frozen JSON corpus."""
import copy,hashlib,json,math
from pathlib import Path
from p4f_scenes import make,particle,plane

def cases():
 result=[]
 def add(name,e,kind='support',tier='required',steps=10000):
  e['name']='P5c '+name;e['total_steps']=str(steps)
  e['particles'].sort(key=lambda p:int(p['id']));angular={p['id']:p for p in e['contact']['angular']}
  e['tracked_ids']=[p['id'] for p in e['particles']]
  e['contact']['angular']=[angular.get(p['id'],dict(id=p['id'],omega=['0']*3,orientation=['1','0','0','0'])) for p in e['particles']]
  result.append(dict(name=name,kind=kind,tier=tier,steps=steps,experiment=e))
 e=make('tetrahedral_four');add('tetra_original',e)
 e=make('tetrahedral_four')
 for p,a,i in zip(e['particles'],e['contact']['angular'],[40,10,30,20]):p['id']=a['id']=str(i)
 add('tetra_relabel',e)
 for name,angle,tier in [('tetra_rotate_90',math.pi/2,'required'),('tetra_rotate_0p37',.37,'probe')]:
  e=make('tetrahedral_four')
  for p in e['particles']:
   x,y=map(float,p['position'][:2]);p['position'][:2]=[format(x*math.cos(angle)-y*math.sin(angle),'.17g'),format(x*math.sin(angle)+y*math.cos(angle),'.17g')]
  add(name,e,tier=tier)
 add('column_three',make('column_three'));add('triangular_three',make('triangular_three'))
 e=make('column_three');e['particles']=[particle(1,[-.6,-.25,.125]),particle(2,[-.6,-.25,.375],m=2),particle(3,[.4,.35,.125],m=3),particle(4,[.4,.35,.375],m=.5),particle(5,[.4,.35,.625],m=1.5)];e['contact']['angular']=[];add('asymmetric_two_columns',e)
 e=make('column_three');z=0;previous=0
 for p,r,m in zip(e['particles'],[.08,.125,.18],[2,.5,1.5]):
  z+=previous+r;p['radius']=str(r);p['mass']=str(m);p['position'][2]=format(z,'.17g');previous=r
 add('mixed_radius_column',e)
 e=make('tetrahedral_four');parts=[]
 for group,shift in enumerate([-.5,.5]):
  for p in e['particles']:
   q=copy.deepcopy(p);q['id']=str(int(q['id'])+4*group);q['position'][0]=format(float(q['position'][0])+shift,'.17g');parts.append(q)
 e['particles']=parts;e['contact']['angular']=[];e['planes']=[plane(1,[0,0,1]),plane(2,[0,0,-1],-1.5),plane(3,[1,0,0],-1.5),plane(4,[-1,0,0],-1.5),plane(5,[0,1,0],-1.5),plane(6,[0,-1,0],-1.5)];add('two_tetra_eight',e,steps=2000)
 e=make('tetrahedral_four');e['particles'][3]['velocity'][2]='-0.0001';add('tetra_top_down_kick',e,kind='support_after_kick')
 add('lossy_floor_settling',make('lossy_settling'),kind='settling')
 e=make('lossy_settling');e['planes'][0]['restitution']='0';e['particles'][0]['position'][2]='0.125';e['particles'][0]['velocity']=['0.001','0','0'];add('floor_velocity_kick',e,kind='rolling_velocity')
 e=copy.deepcopy(e);e['particles'][0]['velocity']=['0']*3;e['contact']['angular'][0]['omega']=['0','0.02','0'];add('floor_spin_kick',e,kind='rolling_spin')
 e=make('tetrahedral_four')
 for p,m in zip(e['particles'],[1,2,3,2]):p['mass']=str(m)
 add('tetra_unequal_mass',e,tier='probe')
 e=make('tetrahedral_four');e['contact']['friction']='0.4';add('tetra_low_friction',e,tier='probe')
 return result

if __name__=='__main__':
 import sys
 root=Path(sys.argv[1]).resolve();assert not root.exists();root.mkdir();manifest=dict(schema='particle_sim_p5c_qualification_v1',limits=dict(bodies=8,constraints=76,sweeps=64,dt_seconds=.001),gates=dict(velocity_residual_mps=1e-8,penetration_m=1e-9,support_drift_m=1e-9,support_speed_mps=1e-8,quaternion_norm_error=1e-10,scaled_energy_balance_error=1e-8,analytical_error=1e-8,max_command_seconds=10),rules=dict(required='all declared required cases must complete with their checks; any failure blocks readiness',probe='envelope measurement; only full-duration passing probes become qualified cases, atomic refusals remain unsupported and retain reproducers',repair='qualification only; no solver, tolerance, capacity, timestep or law change'),cases=[])
 for c in cases():
  e=c.pop('experiment');raw=(json.dumps(e,indent=2)+'\n').encode();path=root/(c['name']+'.json');path.write_bytes(raw);c.update(file=path.name,sha256=hashlib.sha256(raw).hexdigest());manifest['cases'].append(c)
 (root/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');print(len(manifest['cases']),'frozen cases')
