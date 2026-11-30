"""P5b immutable candidate admission: positive export/reuse and fail-closed recovery."""
from pathlib import Path
import hashlib,shutil,sys
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from contact_donor import CANDIDATE_PACKET,CANDIDATE_ID,PINS,candidate_data,prepare
workspace=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).absolute()
if out.exists() or out!=out.resolve():raise RuntimeError('fresh canonical output required')
out.mkdir();original=workspace/CANDIDATE_PACKET;shadow=out/'packet';shadow.mkdir()
shutil.copytree(original/'candidate',shadow/'candidate');shutil.copy2(original/'candidate_manifest.json',shadow/'candidate_manifest.json')
# Fault injection is confined to the task-owned shadow; owner files stay read-only.
for entry in shadow.rglob('*'):entry.chmod(0o700 if entry.is_dir() else 0o600)
checks=0
with patch('contact_donor.CANDIDATE_PACKET',str(shadow)):
 data=candidate_data(workspace);assert len(data)==31;checks+=1
 target=out/'ordinary';target.mkdir();root,_,identity=prepare(workspace,target);assert identity['candidate']['manifest_sha256']==CANDIDATE_ID and identity['source_kind']=='immutable_uncommitted_owner_candidate';checks+=1
 before={n:hashlib.sha256((root/n).read_bytes()).hexdigest() for n in PINS};assert prepare(workspace,target)[2]==identity;checks+=1
 def refuse(label):
  global checks
  target=out/label;target.mkdir()
  try:prepare(workspace,target)
  except (RuntimeError,OSError):pass
  else:raise AssertionError('candidate corruption accepted: '+label)
  assert not (target/'contact-donor').exists();checks+=1
 manifest=shadow/'candidate_manifest.json';raw=manifest.read_bytes();manifest.write_bytes(raw+b' ');refuse('manifest-drift');manifest.write_bytes(raw)
 name='src/physics/rigid3d/rigid_convex_manifold_solver_3d.c';source=shadow/'candidate'/name;raw=source.read_bytes();source.write_bytes(raw+b'\n');refuse('source-drift');source.write_bytes(raw)
 extra=shadow/'candidate/foreign.c';extra.write_text('foreign');refuse('foreign-source');extra.unlink()
 source.unlink();source.symlink_to(original/'candidate'/name);refuse('source-symlink');source.unlink();source.write_bytes(raw)
 link=out/'linked-packet';link.symlink_to(shadow,target_is_directory=True)
 with patch('contact_donor.CANDIDATE_PACKET',str(link)):refuse('packet-symlink')
 link.unlink();saved=manifest.read_bytes();manifest.unlink();refuse('missing-manifest');manifest.write_bytes(saved)
 assert candidate_data(workspace)==data and before=={n:hashlib.sha256((root/n).read_bytes()).hexdigest() for n in PINS};checks+=1
assert hashlib.sha256((original/'candidate_manifest.json').read_bytes()).hexdigest()==CANDIDATE_ID;checks+=1
print('PASS P5b donor:',checks,'checks; frozen31-file export/reuse, candidate manifest/source/foreign/symlink/missing refusal and restored recovery; original owner packet preserved')
