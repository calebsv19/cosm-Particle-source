"""Compare complete UI/CLI clock, physical, observation and trajectory payloads.
Read-only inputs; fresh output only. Includes fresh-process UI checkpoint continuation.
"""
import argparse,hashlib,json,subprocess
from pathlib import Path
from p5c_transport import Owner,payload
p=argparse.ArgumentParser();p.add_argument('--backend',type=Path,required=True);p.add_argument('--corpus',type=Path,required=True);p.add_argument('--ui-fixtures',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();out=a.output.absolute();assert out==out.resolve() and not out.exists();out.mkdir();catalog=json.loads((a.corpus/'index.json').read_text());assert catalog['passed'];results=[]
for i,c in enumerate(catalog['cases']):
 if not c['qualified']:continue
 expected=a.corpus/(c['name']+'-result.psa');actual=a.ui_fixtures/('result-'+str(i)+'.psa');target=payload(expected);assert payload(actual)==target,(c['name'],'UI / CLI full payload')
 z=Owner(a.backend/'particle_sim',out,c['name'])
 try:
  z.open(a.ui_fixtures/('case-'+str(i)+'.psa'));assert z.send('time')['clock']['completed_steps']=='1'
  remaining=c['steps']-1
  while remaining:n=min(257,remaining);z.advance(n);remaining-=n
  dest=out/(c['name']+'-resumed.psa');z.send('result_export',dict(path=str(dest)),True);assert payload(dest)==target,(c['name'],'UI checkpoint / fresh CLI')
  for args in [[],['--ledger']]:
   v=subprocess.run([str(a.backend/'particle_sim_result_reader'),str(actual),*args],capture_output=True,text=True,check=True);assert json.loads(v.stdout)['ok']
  results.append(dict(name=c['name'],law=c['law'],steps=c['steps'],complete_state_clock_history_sha256=hashlib.sha256(json.dumps(target,sort_keys=True,separators=(',',':')).encode()).hexdigest()))
 finally:z.close()
(out/'result.json').write_text(json.dumps(dict(passed=True,cases=results,checks=Owner.checks,complete_ui_cli_payload_exact=True,ui_checkpoint_fresh_process_exact=True,solver_free_result_readback=True),indent=2)+'\n');print('PASS P7d wire',len(results),'full histories;',Owner.checks,'checks')
