"""Read-only viewer regression against retained artifacts; no input writes.
Output is a new explicitly owned evidence directory.
"""
import hashlib,json,subprocess,sys
from pathlib import Path
binary=Path(sys.argv[1]);evidence=Path(sys.argv[2]);out=Path(sys.argv[3]);out.mkdir(parents=True,exist_ok=False)
invalid=out/'invalid.psa';invalid.write_text('invalid artifact\n')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
artifacts=sorted(evidence.rglob('*.psa'));before={str(p):sha(p) for p in artifacts}
accepted=[];refused=[]
for f in artifacts:
 head=f.read_bytes()[:256]
 if b'\nkind result\n' in head or b'\nkind checkpoint\n' in head:
  subprocess.run([str(binary),str(f),str(invalid)],check=True,stdout=subprocess.DEVNULL);accepted.append(str(f))
 elif b'\nkind scenario\n' in head:refused.append(str(f))
if not accepted:raise AssertionError('no accepted artifacts')
for f in refused:subprocess.run([str(binary),accepted[0],f],check=True,stdout=subprocess.DEVNULL)
assert before=={str(p):sha(p) for p in artifacts}
(out/'summary.json').write_text(json.dumps({'accepted_results_checkpoints':accepted,'refused_scenarios':refused,'preserved_artifact_sha256':before,'tests':'copied state, invalid/scenario refusal preservation, time bounds, camera immutability, sparse history, selection and teardown'},indent=2)+'\n')
print(f'PASS viewer retained compatibility: {len(accepted)} results/checkpoints; {len(refused)} scenario refusals; {len(artifacts)} input digests preserved')
