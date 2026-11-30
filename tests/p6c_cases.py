"""Frozen P6c qualification matrix, preserving each descriptor's explicit law."""
import copy,hashlib,json,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]

def matrix():
 m=json.loads((R/'examples/p6a/manifest.json').read_text());cases=[]
 def add(name,e,kind,tier='required',**extra):
  cases.append(dict(name=name,experiment=e,kind=kind,tier=tier,**extra))
 for c in m['cases']:
  if c['boundary']!='P6c':continue
  base=json.loads((R/'examples/p6a'/c['file']).read_text());add(c['name'],base,c['reference'],source_p6a=c['file'],source_sha256=c['sha256'])
  e=copy.deepcopy(base);n=len(e['particles']);mapping={p['id']:str((n-i)*10) for i,p in enumerate(e['particles'])}
  for group in ['particles']:
   for p in e[group]:p['id']=mapping[p['id']]
  for p in e['contact']['angular']:p['id']=mapping[p['id']]
  e['particles'].sort(key=lambda p:int(p['id']));e['contact']['angular'].sort(key=lambda p:int(p['id']));e['tracked_ids']=[p['id'] for p in e['particles']];e['name']='P6c relabel '+c['name'];add(c['name']+'_relabel',e,c['reference'],equivalent_to=c['name'],physical_ids={v:k for k,v in mapping.items()})
  e=copy.deepcopy(base);e['name']='P6c perturb '+c['name']
  for p in e['particles']:
   p['position'][0]=format(float(p['position'][0])+1e-5,'.17g');p['position'][2]=format(float(p['position'][2])+1e-6,'.17g');p['velocity'][2]=format(float(p['velocity'][2])-.001,'.17g')
  add(c['name']+'_perturb',e,c['reference'],perturbation=dict(common_x_m=1e-5,common_lift_m=1e-6,common_downward_velocity_mps=.001))
 for name,kind,n in [('floor_velocity_kick','rolling_velocity',5000),('floor_spin_kick','rolling_spin',5000),('tetra_original','supported_control',2000)]:
  e=json.loads((R/'examples/p5c'/(name+'.json')).read_text());e['total_steps']=str(n);add(name,e,kind,tier='control')
 e=json.loads((R/'examples/p6a/drop_floor.json').read_text());e['contact']['law']='event_resolved_frictionless_plastic_0p1_v1';e['name']='P6c explicit event floor';add('event_drop_floor',e,'settled_floor',tier='event_control')
 e=json.loads((R/'examples/p6a/drop_column_three.json').read_text());e['contact']['friction']='0';e['contact']['law']='event_resolved_frictionless_plastic_0p1_v1';add('event_nonuniform_column',e,'unsupported',tier='probe',expected_error='event_nonuniform_acceleration')
 e=json.loads((R/'examples/p5c/tetra_original.json').read_text());e['contact']['sweeps']='1';e['total_steps']='2000';add('one_sweep_tetra',e,'unsupported',tier='probe',expected_error='rest_convergence')
 e=json.loads((R/'examples/p6a/drop_tetra_four.json').read_text());e['contact']['law']='event_resolved_frictionless_plastic_0p1_v1';add('event_friction_refusal',e,'unsupported',tier='admission_probe',expected_error='event_friction_unsupported')
 return cases

if __name__=='__main__':
 out=Path(sys.argv[1]).absolute();assert not out.exists() and out==out.resolve();out.mkdir();m=dict(schema='particle_sim_p6c_qualification_v1',p6a_manifest_sha256=hashlib.sha256((R/'examples/p6a/manifest.json').read_bytes()).hexdigest(),gates=dict(residual_mps=1e-8,penetration_m=1e-9,quaternion_error=1e-10,scaled_energy_balance=1e-8,settled_speed_mps=1e-8,settled_spin_radps=1e-8,tail_steps=500,settled_tail_drift_m=1e-9,reference_m=1e-8,relabel_state_error=1e-8,static_force_N=1e-6,static_torque_Nm=1e-6,impulse_accounting_N=1e-8,impulse_accounting_Nm=1e-8,command_seconds=10),scope=dict(spheres=8,constraints=76,sweeps=64,step_seconds=.001,law='descriptor explicit; original four cold v6 unchanged; event floor v7 separately'),cases=[])
 for c in matrix():
  e=c.pop('experiment');p=out/(c['name']+'.json');p.write_text(json.dumps(e,indent=2)+'\n');c.update(file=p.name,sha256=hashlib.sha256(p.read_bytes()).hexdigest(),steps=int(e['total_steps']),law=e['contact']['law']);m['cases'].append(c)
 (out/'manifest.json').write_text(json.dumps(m,indent=2)+'\n');print(len(m['cases']),'cases frozen before qualification')
