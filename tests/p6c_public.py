"""P6c public transient/support restart, batch, lifecycle and refusal qualification."""
import argparse,copy,hashlib,json,subprocess
from pathlib import Path
from p5c_transport import Owner,payload
p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--native',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=Path(__file__).resolve().parents[1];root=r/'examples/p6c';out=a.output.absolute();assert not out.exists() and out==out.resolve();out.mkdir();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();m=json.loads((root/'manifest.json').read_text());native=json.loads(a.native.read_text());assert native['passed'] and native['manifest_sha256']==sha(root/'manifest.json');measure={c['name']:c for c in native['cases']};owners=[];results=[]
def owner(name):z=Owner(a.binary.resolve(),out,name);owners.append(z);return z
def complete(z,n,batch=512,run=False):
 while n:q=min(batch,n);z.advance(q,run);n-=q
try:
 for c in m['cases']:
  if c['tier'] in ['probe','admission_probe']:continue
  e=json.loads((root/c['file']).read_text());assert sha(root/c['file'])==c['sha256'];d=measure[c['name']];assert d['qualification']['passed'];name=c['name'];z=owner(name);z.send('validate',dict(experiment=e));z.send('replace',dict(experiment=e),True);scenario=out/(name+'-scenario.psa');z.send('scenario_save',dict(path=str(scenario)),True);initial=z.send('observe')['observation'];copied=copy.deepcopy(initial)
  # Save while a drop is still in flight, and in the final stable/rolling window.
  z.advance(2,True);before=z.state(e);z.send('step',dict(steps='1'),True,'pause_required');assert z.state(e)==before;z.send('pause',{},True);transient=out/(name+'-transient.psa');z.send('checkpoint_save',dict(path=str(transient)),True)
  early=owner(name+'-early-restart');early.open(transient);stable_tick=c['steps']-500;complete(z,stable_tick-2);supported=out/(name+'-supported.psa');z.send('checkpoint_save',dict(path=str(supported)),True);late=owner(name+'-supported-restart');late.open(supported)
  before=z.state(e);z.send('step',dict(steps='1025'),True,'step_count_range');assert z.state(e)==before
  complete(z,500,512);complete(early,c['steps']-2,257,True);complete(late,500,17);final=z.state(e);clock=final['time']['clock'];assert clock['completed_steps']==str(c['steps']) and clock['latest']['ticks']==str(c['steps']);assert clock['sample_count']==min(c['steps']+1,4096) and int(clock['first_sample'])==max(0,c['steps']+1-4096)
  assert initial==copied;generation=clock['latest']['generation'];first=clock['first_sample'];z.send('observe',dict(generation=generation,sample=first))
  if int(first):z.send('observe',dict(generation=generation,sample=str(int(first)-1)),error='observation_unavailable')
  for b in final['particles']:
   ref=next(x for x in d['bodies'] if x['id']==b['id'])
   for key in ['position','velocity','omega','orientation']:assert list(map(float,b[key]))==ref[key],(name,key)
   t=z.send('trajectory_read',dict(id=b['id']))['trajectory'];assert t['total_entries']==str(c['steps']+1) and t['first_entry']==str(c['steps']+1-256) and t['sample']==str(c['steps']);z.send('trajectory_read',dict(id=b['id'],entry=t['first_entry']));z.send('trajectory_read',dict(id=b['id'],entry=str(int(t['first_entry'])-1)),error='trajectory_unavailable')
  final_path=out/(name+'-result.psa');z.send('result_export',dict(path=str(final_path)),True)
  for suffix,peer in [('early',early),('late',late)]:
   path=out/(name+'-'+suffix+'.psa');peer.send('result_export',dict(path=str(path)),True);assert payload(path)==payload(final_path);peer.close()
  for args in [[],['--ledger'],['--particle',e['particles'][0]['id']],['--trajectory',e['particles'][0]['id']]]:
   q=subprocess.run([str(a.binary.resolve().parent/'particle_sim_result_reader'),str(final_path)]+args,capture_output=True,text=True,check=True);assert json.loads(q.stdout)['ok']
  frozen=owner(name+'-frozen');frozen.open(final_path);assert frozen.send('inspect')['replay'];assert frozen.send('particle_read',dict(id=e['particles'][0]['id']))['particle']==final['particles'][0];accepted=frozen.state(e);frozen.send('step',dict(steps='1'),True,'frozen_result');assert frozen.state(e)==accepted;frozen.close()
  z.send('reset',{},True);z.send('observe',dict(generation=generation,sample=str(c['steps'])),error='observation_unavailable');complete(z,c['steps'],512,True);repeat=out/(name+'-reset.psa');z.send('result_export',dict(path=str(repeat)),True);assert payload(repeat)==payload(final_path)
  z.open(scenario);assert z.send('time')['clock']['completed_steps']=='0';results.append(dict(name=name,steps=c['steps'],qualified=True,native_exact=True,transient_restart_exact=True,supported_restart_exact=True,reset_run_history_exact=True,copied_observation=True,frozen_result=True,retention_rollover=c['steps']>=4096,max_command_seconds=max(z.max_seconds,early.max_seconds,late.max_seconds)));z.close();print(name,'PASS public sustained',flush=True)
 # Unsupported physics is never counted as settling. Failure preserves state/history.
 safe=json.loads((root/'drop_floor.json').read_text());probe_results=[]
 for c in m['cases']:
  if c['tier'] not in ['probe','admission_probe']:continue
  z=owner(c['name']);e=json.loads((root/c['file']).read_text());z.send('replace',dict(experiment=safe),True)
  if c['tier']=='admission_probe':before=z.state(safe);z.send('replace',dict(experiment=e),True,c['expected_error']);assert z.state(safe)==before
  else:
   z.send('replace',dict(experiment=e),True);done=int(measure[c['name']]['completed_steps']);complete(z,done);before_path=out/(c['name']+'-before.psa');z.send('checkpoint_save',dict(path=str(before_path)),True);before=z.state(e);obs=z.send('observe');tracks=[z.send('trajectory_read',dict(id=x['id'])) for x in e['particles']]
   for count in [1,512]:z.send('step',dict(steps=str(count)),True,c['expected_error']);assert z.state(e)==before and z.send('observe')==obs and [z.send('trajectory_read',dict(id=x['id'])) for x in e['particles']]==tracks
   after=out/(c['name']+'-after.psa');z.send('checkpoint_save',dict(path=str(after)),True);assert payload(before_path)==payload(after)
   peer=owner(c['name']+'-repeat');peer.open(before_path);accepted=peer.state(e);peer.send('run',dict(steps='512'),True,c['expected_error']);assert peer.state(e)==accepted;peer.close()
  z.send('replace',dict(experiment=safe),True);z.advance(1);z.close();probe_results.append(dict(name=c['name'],qualified=False,error=c['expected_error'],atomic_refusal=True,ordinary_recovery=True))
 (out/'result.json').write_text(json.dumps(dict(passed=True,cases=results,probes=probe_results,checks=Owner.checks),indent=2)+'\n');print('PASS P6c public',Owner.checks,'checks',flush=True)
finally:
 for z in owners:z.close()
