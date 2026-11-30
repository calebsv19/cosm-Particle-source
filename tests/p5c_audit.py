"""Independent final parity, exact-clock and source-bound case-count audit."""
import argparse,json
from fractions import Fraction
from pathlib import Path
from p5c_transport import payload
p=argparse.ArgumentParser();p.add_argument('--strict',type=Path,required=True);p.add_argument('--sanitizer',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();assert not a.output.exists();roots=[a.strict.resolve(),a.sanitizer.resolve()]
def load(root,path):return json.loads((root/path).read_text())
native=[load(x,'native/result.json') for x in roots];public=[load(x,'public/result.json') for x in roots]
for d in native:
 assert d['passed'] and len(d['cases'])==15
 for c in d['cases']:c.pop('seconds');assert c['outcome']=='accepted'
assert native[0]==native[1]
for d in public:
 assert d['passed'] and len(d['cases'])==15 and all(c['qualified'] for c in d['cases']);d.pop('seconds')
 for c in d['cases']:
  c.pop('max_step_command_seconds');c.pop('scenario_sha256');c.pop('result_sha256')
assert public[0]==public[1]
for c in public[0]['cases']:
 for ending in ['-checkpoint.psa','-result.psa','-resumed.psa']:assert payload(roots[0]/'public'/(c['name']+ending))==payload(roots[1]/'public'/(c['name']+ending)),(c['name'],ending)
assert load(roots[0],'late-batch/result.json')==load(roots[1],'late-batch/result.json')
clocks=0
for root in roots:
 for log in list((root/'public').glob('*.ndjson'))+list((root/'late-batch').glob('*.ndjson')):
  for line in log.read_text().splitlines():
   z=json.loads(line)['reply'];clock=z.get('clock')
   if clock and clock.get('latest'):
    q=clock['latest'];f=Fraction(int(q['ticks']),int(q['ticks_per_second']));assert q['seconds']==dict(numerator=str(f.numerator),denominator=str(f.denominator));assert q['ticks']==clock['completed_steps'];clocks+=1
out=dict(passed=True,exact_native_metrics_and_final_state=True,exact_public_metrics_and_complete_physical_state=True,exact_checkpoint_and_restart_state=True,exact_late_batch_rollback=True,exact_rational_clock_checks=clocks,cases=15,native_accepted_steps_each_build=sum(int(c['completed_steps']) for c in native[0]['cases']),public_checks_each_build=public[0]['checks'],late_batch_checks_each_build=load(roots[0],'late-batch/result.json')['checks']);a.output.write_text(json.dumps(out,indent=2)+'\n');print(json.dumps(out))
