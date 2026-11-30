"""P5c long-run public command, retention, restart and refusal qualification."""
import argparse,copy,hashlib,json,subprocess,time
from pathlib import Path
from p5c_transport import Owner,payload
p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--native',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=Path(__file__).resolve().parents[1];binary=a.binary.resolve();out=a.output.absolute();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
if out.exists() or out!=out.resolve():p.error('fresh canonical output required')
manifest_path=r/'examples/p5c/manifest.json';manifest=json.loads(manifest_path.read_text());native_result=json.loads(a.native.read_text());assert native_result['passed'] and native_result['manifest_sha256']==sha(manifest_path);native={c['name']:c for c in native_result['cases']}
for c in manifest['cases']:assert sha(manifest_path.parent/c['file'])==c['sha256']
out.mkdir();owners=[];results=[];started=time.monotonic()
def owner(name):
 z=Owner(binary,out,name);owners.append(z);return z
def complete(z,remaining,batch,run=False):
 while remaining:n=min(batch,remaining);z.advance(n,run);remaining-=n
try:
 for c in manifest['cases']:
  e=json.loads((manifest_path.parent/c['file']).read_text());n=c['steps'];name=c['name'];z=owner(name);z.send('replace',dict(experiment=e),True);scenario=out/(name+'-scenario.psa');z.send('scenario_save',dict(path=str(scenario)),True);saved=z.send('observe')['observation'];copy_saved=copy.deepcopy(saved)
  if native[name]['outcome']=='refused':
   # A probe refusal must preserve the whole command state; never count it as stable.
   left=int(native[name]['completed_steps']);complete(z,left,512);before=z.state(e);z.send('step',dict(steps='1'),True,native[name]['error']);assert z.state(e)==before;z.close();results.append(dict(name=name,outcome='unsupported_refusal',error=native[name]['error'],completed_steps=left,qualified=False));continue
  mid=n//2;complete(z,mid,512);checkpoint=out/(name+'-checkpoint.psa');z.send('checkpoint_save',dict(path=str(checkpoint)),True)
  before=z.state(e);z.send('step',dict(steps='1025'),True,'step_count_range');assert z.state(e)==before
  complete(z,n-mid,512);final=z.state(e);clock=final['time']['clock'];assert clock['completed_steps']==str(n) and clock['latest']['ticks']==str(n) and clock['sample_count']==min(n+1,4096) and int(clock['first_sample'])==max(0,n+1-4096)
  generation=clock['latest']['generation'];first=int(clock['first_sample']);old=z.send('observe',dict(generation=generation,sample=str(first)))['observation'];assert old['ticks']==str(first) and saved==copy_saved
  if first:z.send('observe',dict(generation=generation,sample=str(first-1)),error='observation_unavailable')
  for original,body in zip(e['particles'],final['particles']):
   expected=next(x for x in native[name]['bodies'] if x['id']==body['id'])
   for key in ['position','velocity','omega','orientation']:assert [float(x) for x in body[key]]==expected[key],(name,key)
   t=z.send('trajectory_read',dict(id=original['id']))['trajectory'];assert t['total_entries']==str(n+1) and t['sample']==str(n) and t['first_entry']==str(max(0,n+1-256))
   z.send('trajectory_read',dict(id=original['id'],entry=t['first_entry']))
   if int(t['first_entry']):z.send('trajectory_read',dict(id=original['id'],entry=str(int(t['first_entry'])-1)),error='trajectory_unavailable')
  target=out/(name+'-result.psa');z.send('result_export',dict(path=str(target)),True);reader=subprocess.run([str(binary.parent/'particle_sim_result_reader'),str(target),'--ledger'],capture_output=True,text=True,timeout=10);assert reader.returncode==0 and json.loads(reader.stdout)['ledger']==final['ledger']
  restart=owner(name+'-restart');restart.open(checkpoint);complete(restart,n-mid,257);resumed=out/(name+'-resumed.psa');restart.send('result_export',dict(path=str(resumed)),True);assert payload(resumed)==payload(target);restart.close()
  if name=='tetra_original':
   z.send('reset',{},True);z.send('observe',dict(generation=generation,sample=str(n)),error='observation_unavailable');z.advance(512,True);before=z.state(e);z.send('step',dict(steps='1'),True,'pause_required');assert z.state(e)==before;z.send('pause',{},True);complete(z,n-512,512,True);replay=out/'reset-run-result.psa';z.send('result_export',dict(path=str(replay)),True);assert payload(replay)==payload(target)
  results.append(dict(name=name,outcome='accepted',qualified=True,steps=n,peak=native[name]['peak'],exact_native_state=True,exact_restart=True,observation_and_trajectory_rollover=True,frozen_reader=True,max_step_command_seconds=max(z.max_seconds,restart.max_seconds),scenario_sha256=sha(scenario),result_sha256=sha(target)));z.close();print(name,'PASS',n,'steps',flush=True)
 # A physical refusal after5000 successful steps must preserve rolled-over histories.
 rr=r/'examples/p5c_refusal';ref=json.loads((rr/'manifest.json').read_text());assert sha(rr/ref['file'])==ref['sha256'];e=json.loads((rr/ref['file']).read_text());z=owner('late-refusal');z.send('replace',dict(experiment=e),True);complete(z,ref['successful_prefix_steps'],512);before=z.state(e);cp=out/'late-refusal-checkpoint.psa';z.send('checkpoint_save',dict(path=str(cp)),True);before=z.state(e)
 for count in [1,512]:z.send('step',dict(steps=str(count)),True,ref['error']);assert z.state(e)==before
 repeat=owner('late-refusal-restart');repeat.open(cp);before_repeat=repeat.state(e);repeat.send('step',dict(steps='1'),True,ref['error']);assert repeat.state(e)==before_repeat;repeat.close()
 # Successful ordinary recovery in the same owner follows the failure.
 safe=json.loads((manifest_path.parent/'tetra_original.json').read_text());z.send('replace',dict(experiment=safe),True);z.advance(1);z.close()
 # The insufficient-sweep refusal is an independent mechanism.
 z=owner('one-sweep');safe['contact']['sweeps']='1';z.send('replace',dict(experiment=safe),True);before=z.state(safe);z.send('step',dict(steps='1'),True,'rest_convergence');assert z.state(safe)==before;z.close()
 assert len(results)==len(manifest['cases']);summary=dict(passed=True,manifest_sha256=sha(manifest_path),cases=results,late_physical_refusal=dict(successful_prefix=ref['successful_prefix_steps'],error=ref['error'],atomic_single_and_batch=True,checkpoint_replay=True,recovery=True),insufficient_sweep_atomic=True,reset_run_pause_exact=True,checks=Owner.checks,seconds=time.monotonic()-started);(out/'result.json').write_text(json.dumps(summary,indent=2)+'\n');print('PASS P5c public:',Owner.checks,'commands/checks',flush=True)
except BaseException as error:
 for z in owners:z.close()
 (out/'failure.json').write_text(json.dumps(dict(passed=False,error=str(error),cases=results,checks=Owner.checks),indent=2)+'\n');raise
