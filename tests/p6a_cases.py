"""P6a frozen future acceptance matrix; no solver or runtime behavior."""
import copy,hashlib,json,sys
from pathlib import Path
from p4f_scenes import make,particle,plane
R=Path(__file__).resolve().parents[1]
def cases():
 out=[]
 def add(name,e,boundary,reference,steps=4):
  e['name']='P6a '+name;e['total_steps']=str(steps);e['tracked_ids']=[p['id'] for p in e['particles']];e['contact']['angular']=[dict(id=p['id'],omega=['0']*3,orientation=['1','0','0','0']) for p in e['particles']];out.append(dict(name=name,boundary=boundary,reference=reference,steps=steps,experiment=e))
 def pair(gap=.0004,e=1,m=1,y=0,vy=0):
  z=make('equal_mass_elastic');z['particles']=[particle(1,[-.125-gap/2,0,0],[1,vy,0]),particle(2,[.125+gap/2,y,0],[-1,0,0],m)];z['contact']['restitution']=str(e);z['contact']['friction']='0';return z
 for name,gap,restitution,m in [('touch_equal_elastic',0,1,1),('gap_equal_elastic',.0004,1,1),('gap_unequal_lossy',.0004,.5,3),('gap_equal_plastic',.0004,0,1)]:add(name,pair(gap,restitution,m),'P6b','isolated_pair')
 add('gap_oblique_frictionless',pair(.0004,.5,1,.02,.3),'P6b','isolated_pair')
 def floor(gap,e):
  z=make('lossy_settling');z['gravity']=['0']*3;z['particles']=[particle(1,[0,0,.125+gap],[0,0,-1])];z['planes'][0]['restitution']=str(e);z['contact']['friction']='0';return z
 add('plane_touch_lossy',floor(0,.5),'P6b','isolated_plane')
 add('plane_gap_lossy',floor(.0004,.5),'P6b','isolated_plane')
 z=pair(.03,0,1,.2500001);add('separating_near_miss',z,'P6b','isolated_pair',200)
 late=json.loads((R/'examples/p5c_refusal/late_oblique.json').read_text());add('late_oblique',late,'P6b','isolated_pair',6000)
 z=pair(.0004,.5);z['gravity']=['0','0','-9.81'];z['planes']=[plane(1,[0,0,1])]
 for p in z['particles']:p['position'][2]='0.125'
 add('pair_arrival_on_floor',z,'P6b','pair_on_floor',20)
 z=floor(.375,.5);z['gravity']=['0','0','-9.81'];z['particles'][0]['velocity']=['0']*3;add('drop_floor',z,'P6c','settled_floor',2000)
 z=make('column_three');z['particles']=[particle(i+1,[0,0,.125+.25*i+.0004*i],[0,0,-.2*i]) for i in range(3)];add('drop_column_three',z,'P6c','settled_column',2000)
 for name,source in [('drop_tetra_four','tetra_original'),('drop_two_tetra_eight','two_tetra_eight')]:
  z=json.loads((R/'examples/p5c'/(source+'.json')).read_text())
  for p in z['particles']:p['position'][2]=format(float(p['position'][2])+.001,'.17g');p['velocity'][2]='-0.05'
  add(name,z,'P6c','settled_cluster',2000)
 add('exact_grazing',pair(.03,0,1,.25),'probe','isolated_pair',200)
 add('tick_endpoint_elastic',pair(.002,1),'probe','isolated_pair')
 z=pair(.0004,.5,1,.02,.3);z['particles'][0]['id']='20';z['particles'][1]['id']='10';z['particles'].sort(key=lambda p:int(p['id']));add('relabel_oblique',z,'probe','isolated_pair')
 z=pair(.0004,0,1,.02,.3);z['contact']['friction']='0.7';add('frictional_oblique_arrival',z,'probe','envelope_only',100)
 for name,source in [('p5_tetra_control','tetra_original'),('p5_rolling_control','floor_velocity_kick')]:
  z=json.loads((R/'examples/p5c'/(source+'.json')).read_text());add(name,z,'regression','p5_reference',2000)
 return out
if __name__=='__main__':
 root=Path(sys.argv[1]).absolute();assert root==root.resolve() and not root.exists();root.mkdir();manifest=dict(schema='particle_sim_p6a_dynamic_envelope_v1',law_baseline='cold_unilateral_coulomb_plastic_0p1_v1',scope=dict(bodies=8,constraints=76,sweeps=64,dt_seconds=.001,airflow=False,warm_history=False,multipoint=False),gates=dict(residual_mps=1e-8,penetration_m=1e-9,quaternion_error=1e-10,scaled_energy_balance=1e-8,analytical_position_m=1e-8,analytical_velocity_mps=1e-8,scaled_momentum=1e-8,settled_speed_mps=1e-8,settled_spin_radps=1e-8,public_command_seconds=10,arrival_time_bracket_s=1e-12),rules=dict(p6a='Diagnose all cases and independent references without production repair. Future-required failures are evidence, not waived gates.',future_required='All P6b/P6c cases must pass their frozen references and generic gates before that later boundary completes; no promotion by mere solver success.',probe='May refuse atomically; accepted output must be classified against reference. Never silently count a mismatch as qualified.',law='Continuous impact reference is a prospective arrival contract, distinct from current speculative whole-tick timing. P6b must explicitly resolve/version temporal semantics before runtime activation; do not silently reinterpret saved baseline law.'),cases=[])
 for c in cases():
  e=c.pop('experiment');p=root/(c['name']+'.json');p.write_text(json.dumps(e,indent=2)+'\n');c.update(file=p.name,sha256=hashlib.sha256(p.read_bytes()).hexdigest());manifest['cases'].append(c)
 (root/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');print(len(manifest['cases']),'frozen cases')
