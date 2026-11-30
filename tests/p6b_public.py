"""Opt-in arrival-law public/restart/refusal and old-reader separation gates."""
import argparse,copy,hashlib,json,subprocess
from pathlib import Path
from p5c_transport import Owner,payload
from p4f_scenes import particle
p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--baseline',type=Path);p.add_argument('--native',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=Path(__file__).resolve().parents[1];out=a.output.absolute();assert not out.exists() and out==out.resolve();out.mkdir();m=json.loads((r/'examples/p6a/manifest.json').read_text());native=json.loads(a.native.read_text());owners=[];results=[];law='event_resolved_frictionless_plastic_0p1_v1'
def owner(name,binary=None):z=Owner((binary or a.binary).resolve(),out,name);owners.append(z);return z
def advance(z,n,batch,run=False):
 while n:q=min(n,batch);z.advance(q,run);n-=q

def mutate_version(path,target):
 raw=path.read_bytes();head,body=raw.split(b'\n\n',1);lines=head.decode().splitlines();source=lines[0][-1];body=body.replace(('particle_sim_scenario_v'+source).encode(),('particle_sim_scenario_v'+str(target)).encode());lines[0]='particle_sim_artifact_v'+str(target);lines[3]='payload '+str(len(body));lines[4]='sha256 '+hashlib.sha256(body).hexdigest();new=out/'wrong-law-version.psa';new.write_bytes(('\n'.join(lines)+'\n\n').encode()+body);return new
try:
 selected=[c for c in m['cases'] if c['boundary']=='P6b'];assert len(selected)==len(native['cases'])==10
 for c,d in zip(selected,native['cases']):
  name=c['name'];assert name==d['name'] and d['reference_qualification']['reference_passed'];e=json.loads((r/'examples/p6a'/c['file']).read_text());e['contact']['law']=law
  z=owner(name);caps=z.send('capabilities')['capabilities'];assert law in caps['contact_laws'];z.send('validate',dict(experiment=e));z.send('replace',dict(experiment=e),True);assert z.send('inspect')['experiment']['law']==law
  scenario=out/(name+'-scenario.psa');z.send('scenario_save',dict(path=str(scenario)),True);assert scenario.read_bytes().startswith(b'particle_sim_artifact_v7\n');mid=c['steps']//2;advance(z,mid,512,True);z.send('pause',{},True);checkpoint=out/(name+'-mid.psa');z.send('checkpoint_save',dict(path=str(checkpoint)),True)
  restart=owner(name+'-restart');restart.open(checkpoint);advance(z,c['steps']-mid,512);advance(restart,c['steps']-mid,257,True)
  before=z.state(e);clock=before['time']['clock'];assert clock['completed_steps']==str(c['steps']) and clock['latest']['ticks']==str(c['steps'])
  for actual,expected in zip(before['particles'],d['bodies']):
   for key in ['position','velocity','omega','orientation']:assert list(map(float,actual[key]))==expected[key],(name,key)
  final=out/(name+'-final.psa');resumed=out/(name+'-resumed.psa');z.send('checkpoint_save',dict(path=str(final)),True);restart.send('checkpoint_save',dict(path=str(resumed)),True);assert payload(final)==payload(resumed)
  result=out/(name+'-result.psa');z.send('result_export',dict(path=str(result)),True)
  for args in [[],['--ledger'],['--particle',e['particles'][0]['id']],['--trajectory',e['particles'][0]['id']]]:
   q=subprocess.run([str(a.binary.resolve().parent/'particle_sim_result_reader'),str(result)]+args,capture_output=True,text=True,check=True);assert json.loads(q.stdout)['ok']
  replay=owner(name+'-replay');replay.open(result);assert replay.send('inspect')['replay'];assert replay.send('particle_read',dict(id=e['particles'][0]['id']))['particle']==before['particles'][0]
  z.send('reset',{},True);assert z.send('time')['clock']['completed_steps']=='0';z.open(scenario);advance(z,c['steps'],512);reset_final=out/(name+'-reset.psa');z.send('checkpoint_save',dict(path=str(reset_final)),True);assert payload(final)==payload(reset_final)
  results.append(dict(name=name,accepted_steps=c['steps'],native_exact=True,restart_history_exact=True,reset_scenario_replay_exact=True,result_solver_free=True));z.close();restart.close();replay.close();print(name,'PASS arrival/public',flush=True)
 # Explicit law/version refusal and late-in-command unsupported support rollback.
 z=owner('refusals');safe=json.loads((r/'examples/p6a/gap_equal_elastic.json').read_text());safe['contact']['law']=law;z.send('replace',dict(experiment=safe),True);before=z.state(safe)
 for changes,error in [({'law':'unknown_timing_v1'},'contact_law'),({'friction':'0.2'},'event_friction_unsupported')]:
  bad=copy.deepcopy(safe);bad['contact'].update(changes);z.send('replace',dict(experiment=bad),True,error);assert z.state(safe)==before
 wrong=mutate_version(out/'gap_equal_elastic-scenario.psa',6);z.send('artifact_inspect',dict(path=str(wrong)),False,'artifact_profile_version');assert z.state(safe)==before
 old=owner('old-reader',a.baseline) if a.baseline else owner('v6-roundtrip')
 if a.baseline:
  old.send('replace',dict(experiment=safe),True,'contact_law');old.send('artifact_inspect',dict(path=str(out/'gap_equal_elastic-scenario.psa')),False,'artifact_header')
 # Existing v6 law is readable, still emitted as v6, with original descriptor identity.
 legacy=copy.deepcopy(safe);legacy['contact']['law']='cold_unilateral_coulomb_plastic_0p1_v1';old.send('replace',dict(experiment=legacy),True);legacy_scenario=out/'legacy-v6.psa';old.send('scenario_save',dict(path=str(legacy_scenario)),True);assert legacy_scenario.read_bytes().startswith(b'particle_sim_artifact_v6\n');z.open(legacy_scenario);assert z.send('inspect')['scenario_id']==old.send('inspect')['scenario_id']
 rollback=json.loads((r/'examples/p6a/plane_gap_lossy.json').read_text());rollback['name']='P6b nonuniform support refusal';rollback['total_steps']='20';rollback['gravity']=['0','0','-9.81'];rollback['planes'][0]['restitution']='0';rollback['contact']['law']=law;rollback['particles'][0]['position'][2]='0.1274';rollback['particles'].append(particle(2,[2,0,1],[0,0,0]));rollback['tracked_ids']=['1','2'];rollback['contact']['angular'].append(dict(id='2',omega=['0']*3,orientation=['1','0','0','0']))
 z.send('replace',dict(experiment=rollback),True);before=z.state(rollback);initial=out/'unsupported-before.psa';z.send('checkpoint_save',dict(path=str(initial)),True)
 z.advance(2);assert z.send('time')['clock']['completed_steps']=='2';z.send('step',dict(steps='1'),True,'event_nonuniform_acceleration');z.send('reset',{},True);before=z.state(rollback);obs=z.send('observe');z.send('run',dict(steps='10'),True,'event_nonuniform_acceleration');assert z.state(rollback)==before and z.send('observe')==obs
 after=out/'unsupported-after.psa';z.send('checkpoint_save',dict(path=str(after)),True);assert payload(initial)==payload(after)
 z.send('replace',dict(experiment=safe),True);z.advance(1);assert z.send('time')['clock']['completed_steps']=='1'
 (out/'result.json').write_text(json.dumps(dict(passed=True,cases=results,checks=Owner.checks,late_batch_staged_successes_discarded=2,law_separation=True,old_v6_readable=True,new_v7_refused_by_old_reader=True if a.baseline else None,old_reader_gate_rerun=bool(a.baseline),unsupported_arrival_atomic=True),indent=2)+'\n')
finally:
 for z in owners:z.close()
