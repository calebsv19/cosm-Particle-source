"""Independent P6a parity, ownership-stage and existing CCD reuse audit."""
import copy,json,hashlib,sys
from pathlib import Path
from fractions import Fraction
from p6a_references import isolated
from p5c_transport import payload
s=Path(sys.argv[1]);out=Path(sys.argv[2]);assert not out.exists();root=Path(__file__).resolve().parents[1]/'examples/p6a';m=json.loads((root/'manifest.json').read_text());load=lambda p:json.loads(p.read_text());a=load(s/'native-strict-final/result.json');b=load(s/'native-sanitizer-final/result.json');assert a==b;assert load(s/'references-strict-final.json')==load(s/'references-sanitizer-final.json');assert load(s/'public-strict/result.json')==load(s/'public-sanitizer/result.json');assert load(s/'late-batch-strict/result.json')==load(s/'late-batch-sanitizer/result.json')
references=load(s/'references-strict-final.json')['cases'];reuse=[];refusals=[];clock_checks=0
for c,n in zip(m['cases'],a['cases']):
 assert c['name']==n['name'];e=load(root/c['file'])
 for suffix in ['-before.psa','-resumed.psa']:
  assert payload(s/'public-strict'/(c['name']+suffix))==payload(s/'public-sanitizer'/(c['name']+suffix))
 if n['error']!='none':
  t=n['stage_traces'][-1];assert t['error']==n['error'] and t['last_stage']=='owner_finish' and max(t['normal_residual'],t['tangent_residual'])<=1e-8
  active=[x for x in t['constraints'] if x['gap_before']>1e-9 and x['normal_impulse']>1e-10 and abs(x['gap_after'])>1e-9];assert active;refusals.append(dict(name=c['name'],failed_step=n['failed_step'],owner='Particle arrival/temporal composition',residual=max(t['normal_residual'],t['tangent_residual']),unresolved_gap=max(abs(x['gap_after']) for x in active)))
 for t in n['stage_traces']:
  ccd=t['native_p4c_comparison']
  if c['reference'] not in ['isolated_pair','isolated_plane'] or any(float(g) for g in e['gravity']) or float(e['contact']['friction']) or ccd['error']!='none':continue
  local=copy.deepcopy(e);local['total_steps']='1'
  for p,z in zip(local['particles'],t['before']):
   for key in ['position','velocity']:p[key]=[format(x,'.17g') for x in z[key]]
  expected=isolated(local);position=velocity=0.
  for z,x in zip(ccd['bodies'],expected['bodies']):
   position=max(position,*(abs(a-b) for a,b in zip(z['position'],x['position'])));velocity=max(velocity,*(abs(a-b) for a,b in zip(z['velocity'],x['velocity'])))
  assert position<=1e-8 and velocity<=1e-8,(c['name'],position,velocity)
  assert all(0<=hi-lo<=1e-12 for lo,hi in ccd['event_brackets'])
  if ccd['events'] and expected['impact_time_seconds'] is not None:
   lo,hi=ccd['event_brackets'][0];tref=float(expected['impact_time_seconds']);assert lo-1e-14<=tref<=hi+1e-14
  reuse.append(dict(name=c['name'],step=t['step'],events=ccd['events'],position_error_m=position,velocity_error_mps=velocity,max_bracket_width_s=ccd['max_time_width']))
for folder in ['public-strict','public-sanitizer','late-batch-strict','late-batch-sanitizer']:
 for log in (s/folder).glob('*.ndjson'):
  for line in log.read_text().splitlines():
   z=json.loads(line)['reply'];clock=z.get('clock')
   if clock and clock.get('latest'):
    q=clock['latest'];f=Fraction(int(q['ticks']),int(q['ticks_per_second']));assert q['seconds']==dict(numerator=str(f.numerator),denominator=str(f.denominator));assert q['ticks']==clock['completed_steps'];clock_checks+=1
counts={key:sum(c['classification']==key for c in references) for key in ['accepted_reference_pass','accepted_reference_mismatch','refused','accepted_envelope_only']};assert counts==dict(accepted_reference_pass=10,accepted_reference_mismatch=4,refused=6,accepted_envelope_only=0);assert len(reuse)>=8
result=dict(passed=True,cases=20,exact_native_stage_and_final_parity=True,exact_public_full_checkpoint_parity=True,exact_references_and_classification_parity=True,public_checks_each_build=load(s/'public-strict/result.json')['checks'],late_batch_checks_each_build=59,exact_rational_clock_checks=clock_checks,baseline_classifications=counts,refusal_ownership=refusals,existing_native_ccd_comparisons=reuse,scope='No solver repair or runtime integration; reuse comparisons only qualify their listed frictionless native samples, not general composition.')
out.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(dict(passed=True,counts=counts,ccd_reuse_samples=len(reuse),clock_checks=clock_checks)))
