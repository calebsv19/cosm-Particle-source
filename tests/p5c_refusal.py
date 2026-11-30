"""Late-in-command rollback of complete rolled-over contact histories."""
import argparse,json
from pathlib import Path
from p5c_transport import Owner,payload
p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();r=Path(__file__).resolve().parents[1];out=a.output.absolute()
if out.exists() or out!=out.resolve():p.error('fresh canonical output required')
out.mkdir();ref=json.loads((r/'examples/p5c_refusal/manifest.json').read_text());e=json.loads((r/'examples/p5c_refusal'/ref['file']).read_text());z=Owner(a.binary.resolve(),out,'late-batch');owners=[z]
try:
 z.send('replace',dict(experiment=e),True);prefix=ref['successful_prefix_steps']-500;remaining=prefix
 while remaining:n=min(512,remaining);z.advance(n);remaining-=n
 before_file=out/'before.psa';z.send('checkpoint_save',dict(path=str(before_file)),True);before=z.state(e);obs=z.send('observe')['observation'];trajectories=[z.send('trajectory_read',dict(id=p['id'])) for p in e['particles']]
 z.send('step',dict(steps='512'),True,ref['error']);assert z.state(e)==before and z.send('observe')['observation']==obs and [z.send('trajectory_read',dict(id=p['id'])) for p in e['particles']]==trajectories
 after_file=out/'after.psa';z.send('checkpoint_save',dict(path=str(after_file)),True);assert payload(before_file)==payload(after_file)
 z.advance(500);at5000=z.state(e);assert at5000['time']['clock']['completed_steps']=='5000';z.send('step',dict(steps='1'),True,ref['error']);assert z.state(e)==at5000
 # Independent owner recovers the exact pre-attempt state and repeats the late failure.
 repeat=Owner(a.binary.resolve(),out,'late-batch-restart');owners.append(repeat);repeat.open(before_file);before=repeat.state(e);repeat.send('step',dict(steps='512'),True,ref['error']);assert repeat.state(e)==before;repeat.advance(500)
 # Domain state/history matches after the same accepted prefix under a new owner.
 resume=out/'resumed-prefix.psa';repeat.send('checkpoint_save',dict(path=str(resume)),True);accepted=out/'accepted-prefix.psa';z.send('checkpoint_save',dict(path=str(accepted)),True);assert payload(resume)==payload(accepted)
 for owner in owners:owner.close()
 summary=dict(passed=True,checks=Owner.checks,start_step=prefix,attempted_steps=512,staged_successes_discarded=500,failed_step=ref['failed_step'],error=ref['error'],entire_checkpoint_state_and_history_unchanged=True,observation_and_trajectory_unchanged=True,checkpoint_replay_exact=True,successful_prefix_continuation=True);(out/'result.json').write_text(json.dumps(summary,indent=2)+'\n');print(json.dumps(summary))
except BaseException:
 for owner in owners:owner.close()
 raise
