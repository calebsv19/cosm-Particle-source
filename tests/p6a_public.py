"""P6a public baseline/restart/refusal diagnosis matched to native measurements."""
import argparse,json,hashlib,subprocess
from pathlib import Path
from p5c_transport import Owner,payload
p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--native',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=Path(__file__).resolve().parents[1];out=a.output.absolute();assert not out.exists() and out==out.resolve();root=r/'examples/p6a';manifest=root/'manifest.json';m=json.loads(manifest.read_text());native=json.loads(a.native.read_text());assert native['passed'] and native['manifest_sha256']==hashlib.sha256(manifest.read_bytes()).hexdigest();out.mkdir();owners=[];results=[]
def owner(name):z=Owner(a.binary.resolve(),out,name);owners.append(z);return z
def advance(z,n,batch):
 while n:q=min(n,batch);z.advance(q);n-=q
try:
 for case,measurement in zip(m['cases'],native['cases']):
  assert case['name']==measurement['name'];name=case['name'];e=json.loads((root/case['file']).read_text());z=owner(name);z.send('replace',dict(experiment=e),True);z.send('scenario_save',dict(path=str(out/(name+'-scenario.psa'))),True)
  completed=int(measurement['completed_steps']);mid=completed//2;advance(z,mid,512);checkpoint=out/(name+'-checkpoint.psa');z.send('checkpoint_save',dict(path=str(checkpoint)),True);restart=owner(name+'-restart');restart.open(checkpoint);advance(z,completed-mid,512);advance(restart,completed-mid,257)
  before=z.state(e);clock=before['time']['clock'];assert clock['completed_steps']==str(completed) and clock['latest']['ticks']==str(completed)
  for actual,expected in zip(before['particles'],measurement['bodies']):
   assert actual['id']==expected['id']
   for key in ['position','velocity','omega','orientation']:assert list(map(float,actual[key]))==expected[key],(name,key)
  final=out/(name+'-before.psa');resumed=out/(name+'-resumed.psa');z.send('checkpoint_save',dict(path=str(final)),True);restart.send('checkpoint_save',dict(path=str(resumed)),True);assert payload(final)==payload(resumed),name
  if measurement['error']!='none':
   before=z.state(e)
   for count in [1,min(512,case['steps']-completed)]:z.send('step',dict(steps=str(count)),True,measurement['error']);assert z.state(e)==before
   after=out/(name+'-after.psa');z.send('checkpoint_save',dict(path=str(after)),True);assert payload(final)==payload(after)
   resumed_before=restart.state(e);restart.send('step',dict(steps='1'),True,measurement['error']);assert restart.state(e)==resumed_before
   safe=json.loads((r/'examples/p5c/tetra_original.json').read_text());z.send('replace',dict(experiment=safe),True);z.advance(1);assert z.state(safe)['time']['clock']['completed_steps']=='1'
  else:
   result=out/(name+'-result.psa');z.send('result_export',dict(path=str(result)),True);q=subprocess.run([str(a.binary.resolve().parent/'particle_sim_result_reader'),str(result),'--ledger'],capture_output=True,text=True,check=True);assert q.stdout
  results.append(dict(name=name,native_error=measurement['error'],completed_steps=completed,exact_native_final=True,exact_complete_restart_state=True,atomic_refusal=measurement['error']!='none',recovery=measurement['error']!='none'));z.close();restart.close();print(name,'PASS public diagnosis',completed,measurement['error'],flush=True)
 (out/'result.json').write_text(json.dumps(dict(passed=True,cases=results,checks=Owner.checks,scope='Diagnosis parity; accepted solver state does not imply prospective physical reference passes'),indent=2)+'\n')
finally:
 for z in owners:z.close()
