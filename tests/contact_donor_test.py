"""Fresh owned immutable export, reuse and corruption refusal tests. No donor writes."""
from pathlib import Path
import hashlib,sys
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from contact_donor import PINS,VALIDATOR,SHARED_HEADERS,prepare,validate_export
workspace=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).absolute()
if out.exists() or out!=out.resolve():raise RuntimeError('fresh canonical output required')
out.mkdir(parents=True)
root,sources,identity=prepare(workspace,out)
assert len(PINS)>14 and len(sources)==9
before={n:(root/n).read_bytes() for n in PINS};mtimes={n:(root/n).stat().st_mtime_ns for n in PINS}
root2,sources2,identity2=prepare(workspace,out)
assert root2==root and sources2==sources and identity2==identity
assert mtimes=={n:(root/n).stat().st_mtime_ns for n in PINS}
name=next(iter(PINS));(root/name).write_bytes(b'corrupt')
try:prepare(workspace,out)
except RuntimeError:pass
else:raise AssertionError('corrupt export accepted')
assert (root/name).read_bytes()==b'corrupt'
(root/name).write_bytes(before[name]);validate_export(root)
for rel in [VALIDATOR,'src/core_mesh_asset.h']:
 path=root/rel;value=path.read_bytes();path.write_bytes(b'corrupt dependency')
 try:prepare(workspace,out)
 except RuntimeError:pass
 else:raise AssertionError('derived/type dependency corruption accepted')
 assert path.read_bytes()==b'corrupt dependency';path.write_bytes(value);validate_export(root)
foreign=root/'foreign.c' ;foreign.write_text('foreign')
try:validate_export(root)
except RuntimeError:pass
else:raise AssertionError('foreign export accepted')
foreign.unlink();validate_export(root)
shadow=out/'shadow';shadow.mkdir();(shadow/'contact-donor').symlink_to(root,target_is_directory=True)
try:prepare(workspace,shadow)
except RuntimeError:pass
else:raise AssertionError('symlink export accepted')
(shadow/'contact-donor').unlink()
bad=out/'bad';bad.mkdir()
with patch('contact_donor.subprocess.check_output',return_value=b'wrong committed bytes'):
 try:prepare(workspace,bad)
 except RuntimeError:pass
 else:raise AssertionError('wrong committed digest accepted')
assert not (bad/'contact-donor').exists()
assert all(hashlib.sha256((root/n).read_bytes()).hexdigest()==h for n,h in PINS.items())
print('PASS donor: expanded pinned closure, 9 linked units, ordinary export/reuse; corrupt/foreign/symlink/digest refusal and restored recovery')
