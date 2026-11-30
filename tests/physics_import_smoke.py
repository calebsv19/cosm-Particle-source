"""Public optimized-Python import route and create-only output proof."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile,shutil,os
r=Path(__file__).resolve().parents[1];binary=Path(sys.argv[1]).resolve();producer=Path(sys.argv[2]).resolve();root=Path(tempfile.mkdtemp(prefix='particle-p2b-import-',dir='/private/tmp'))
def check(ok,message):
 if not ok:raise RuntimeError(message)
try:
 raw=subprocess.run([str(producer/'capture'),'4','100','constant','2'],capture_output=True,text=True,check=True,env=dict(os.environ,ASAN_OPTIONS="detect_leaks=0:halt_on_error=1"));capture=root/'capture.json';capture.write_text(raw.stdout);original=hashlib.sha256(capture.read_bytes()).hexdigest()
 def run(output):return subprocess.run([sys.executable,'-O',str(r/'tools/import_physics_field.py'),'--capture',str(capture),'--identity',str(producer/'identity.json'),'--template',str(r/'examples/physics_template.json'),'--output',str(output),'--binary',str(binary)],capture_output=True,text=True,timeout=20)
 output=root/'experiment.json';proc=run(output);check(proc.returncode==0,proc.stdout+proc.stderr);saved=output.read_bytes();check(hashlib.sha256(capture.read_bytes()).hexdigest()==original,'capture changed')
 check(run(output).returncode==2,'occupied import output accepted');check(output.read_bytes()==saved,'occupied import output changed')
 link=root/'alias';link.symlink_to(output);check(run(link).returncode==2,'symlink output admitted')
 bad=json.loads(raw.stdout);bad['kind']='hotgas';capture.write_text(json.dumps(bad));proc=run(root/'bad.json');check(proc.returncode!=0 and not (root/'bad.json').exists(),'unsupported capture wrote output')
 print('PASS: optimized-Python native import/dispatcher validation; source preservation; occupied/symlink refusal; invalid capture has no published output')
except Exception:
 print('FAILED: import fixtures retained:',root,file=sys.stderr);raise
else:shutil.rmtree(root)
