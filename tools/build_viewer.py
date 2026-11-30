#!/usr/bin/env python3
"""Fresh shared-render read-only viewer build, using a qualified contained backend build.
Creates only a new output directory; no cleanup, package, install or shared builds.
"""
import argparse,hashlib,json,os,shlex,subprocess
from ui_build import build_ui
from source_sets import COMMON
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--backend',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
r=Path(__file__).resolve().parents[1]
workspace = r.parent
source_base = json.loads((r / 'SOURCE.json').read_text())['particle_base_commit']
out=a.output.absolute();backend=a.backend.resolve()
if out!=out.resolve() or out.exists():p.error('output must be a new canonical absolute directory')
identity=json.loads((backend/'build_identity.json').read_text())
if identity['source_root']!=str(r):p.error('backend must belong to this source checkout')
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
for name,digest in identity['sha256'].items():
    if name.startswith(('src/','include/')) and not name.startswith('src/viewer/') and sha(r/name)!=digest:p.error('backend source drift: '+name)
viewport=workspace/'shared/core/core_viewport3d'
# Capture and recheck exact shared source; no shared API or source changes.
expected={'VERSION':'e9dd8507f4bf0c6f42458e41aea833ad0bd3f6127272335eee9bf4d58541ed67','include/core_viewport3d.h':'65ca5461d745216051abac2fd828280056ca713e1d41ccc9197e22f7c3d8e3f9','src/core_viewport3d.c':'b8566e964c34d1f7b44217a80cf0482497f9c2eb2967b40c1d140d3beb54eac2'}
for name,digest in expected.items():
    if sha(viewport/name)!=digest:p.error('pinned core_viewport3d drift: '+name)
pins={str(viewport/name):digest for name,digest in expected.items()}
cc=shlex.split(os.environ.get('CC','clang'))
if subprocess.check_output(cc+['--version'],text=True).splitlines()[0]!=identity['compiler_version']:p.error('viewer compiler must match qualified backend compiler')
flags=identity['flags']+['-I'+str(viewport/'include')]
sources=['src/contact/three_profile.c','src/contact/profile.c','src/contact/ledger.c','src/contact/world.c','src/viewer/model.c','src/experiment/store.c','src/experiment/artifact.c','src/experiment/artifact_decode.c','src/runtime/observation.c','src/document/json.c','src/document/schema.c','src/particles/scalars.c','src/particles/spec.c','src/particles/state.c','src/particles/codec.c','src/particles/boundary_schema.c','src/particles/boundary_geometry.c','src/field/grid_schema.c','src/field/grid_write.c','src/field/grid_sample.c','src/field/schema.c','src/field/sample.c']
shared=['core_space/src/core_space_frame_3d.c','core_sim/src/core_sim_time.c','core_collision3d/src/core_collision3d.c','core_scene_compile/src/core_scene_compile_digest.c','core_viewport3d/src/core_viewport3d.c']
inputs={str(f):sha(f) for f in [r/s for s in set(sources+COMMON+['src/workbench/three_experiment.c','src/workbench/bead_run.c','src/workbench/session.c','src/workbench/form.c','src/workbench/corpus.c','src/workbench/dynamic_corpus.c','src/workbench/frictional_corpus.c','src/workbench/refusal.c','src/workbench/workbench.h','src/viewer/form_ui.c','src/viewer/form_ui.h','src/viewer/workbench_smoke.c','tests/workbench_test.c','tests/workbench_grid_test.c','tests/p3c_workbench_test.c','tests/p4e_workbench_test.c','tests/p4e_attachment_test.c','tests/p5d_attachment_test.c','src/viewer/p5d_smoke.c','src/viewer/p6d_smoke.c','src/viewer/p7d_smoke.c','tests/p6d_attachment_test.c','tests/p7d_attachment_test.c','src/viewer/qualification_smoke.c','src/viewer/contact_smoke.c'])]+[r/'src/viewer/bead_view.c',r/'tests/bead_run_test.c',r/'src/viewer/host.c',r/'src/viewer/presentation.c',r/'src/viewer/attachment.c',r/'src/viewer/attachment.h',r/'src/viewer/model.h',r/'tests/viewer_test.c',r/'tests/attachment_test.c',r/'tools/ui_build.py',Path(__file__).resolve()]}
inputs.update({str(f):sha(f) for f in (r/'src').rglob('*.h')})
inputs.update({str(f):sha(f) for f in (r/'src/viewer').glob('workspace*.c')})
inputs[str(r/'src/viewer/recording_smoke.c')]=sha(r/'src/viewer/recording_smoke.c')
inputs.update({str(f):sha(f) for f in (r/'src/recording').glob('*.c')})
inputs[str(r/'tests/basic_usability_test.c')]=sha(r/'tests/basic_usability_test.c')
inputs[str(r/'src/viewer/basic_smoke.c')]=sha(r/'src/viewer/basic_smoke.c')
inputs[str(r/'tests/workspace_test.c')]=sha(r/'tests/workspace_test.c')
inputs[str(r/'tests/recording_test.c')]=sha(r/'tests/recording_test.c')
inputs[str(r/'tests/three_workspace_test.c')]=sha(r/'tests/three_workspace_test.c')
out.mkdir(parents=True);(out/'.particle-viewer-owner').write_text(str(r)+'\n')
objects=[]
for i,src in enumerate([r/s for s in sources]+[workspace/'shared/core'/s for s in shared]):
    obj=out/f'unit-{i}.o';subprocess.run(cc+flags+['-c',str(src),'-o',str(obj)],check=True);objects.append(str(obj))
objects.append(str(backend/'cjson.o'))
controller_objects=list(objects)
controller_sources=[name for name in COMMON if name not in sources]+['src/workbench/three_experiment.c','src/workbench/bead_run.c','src/workbench/session.c','src/workbench/form.c','src/workbench/corpus.c','src/workbench/dynamic_corpus.c','src/workbench/frictional_corpus.c','src/workbench/refusal.c','src/recording/recording.c','src/recording/recording_file.c']
for i,name in enumerate(controller_sources):
    obj=out/f'controller-{i}.o';subprocess.run(cc+flags+['-c',str(r/name),'-o',str(obj)],check=True);controller_objects.append(str(obj))
subprocess.run(cc+flags+[str(r/'tests/viewer_test.c')]+objects+['-o',str(out/'viewer_test')],check=True)
uiflags,uiobjects,libs,uipins=build_ui(workspace,out,cc,flags)
dialog=out/'workspace-dialog.o'
subprocess.run(cc+[f for f in uiflags if f!='-std=c11']+['-Wno-deprecated-declarations','-c',str(r/'src/viewer/workspace_dialog.m'),'-o',str(dialog)],check=True)
uiobjects.append(str(dialog));libs+=['-framework','Cocoa']
inputs[str(r/'src/viewer/workspace_dialog.m')]=sha(r/'src/viewer/workspace_dialog.m')
form_ui=out/'form-ui.o'
subprocess.run(cc+uiflags+['-c',str(r/'src/viewer/form_ui.c'),'-o',str(form_ui)],check=True)
controller_objects.append(str(form_ui))
# Native contact adapter links only the immutable backend-qualified donor closure.
from contact_donor import validate_export
donor_root=Path(identity['contact_donor']['root']);validate_export(donor_root)
for i,name in enumerate(identity['contact_donor']['sources']):
    if name.endswith('.c'):
        obj=out/f'contact-donor-{i}.o';subprocess.run(cc+flags+['-c',str(donor_root/name),'-o',str(obj)],check=True);controller_objects.insert(-1,str(obj))
for test in ['workbench_test','workbench_grid_test','p3c_workbench_test','p4e_workbench_test','bead_run_test']:
    subprocess.run(cc+flags+[str(r/f'tests/{test}.c')]+controller_objects[:-1]+['-o',str(out/test)],check=True)
attachment=out/'attachment.o'
subprocess.run(cc+uiflags+['-c',str(r/'src/viewer/attachment.c'),'-o',str(attachment)],check=True)
subprocess.run(cc+uiflags+[str(r/'tests/attachment_test.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/'attachment_test')],check=True)
subprocess.run(cc+uiflags+[str(r/'tests/p4e_attachment_test.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/'p4e_attachment_test')],check=True)
subprocess.run(cc+uiflags+[str(r/'tests/workspace_test.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/'workspace_test')],check=True)
subprocess.run(cc+uiflags+[str(r/'tests/recording_test.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/'recording_test')],check=True)
subprocess.run(cc+uiflags+[str(r/'tests/three_workspace_test.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/'three_workspace_test')],check=True)
for test in ['basic_usability_test','p5d_attachment_test','p6d_attachment_test','p7d_attachment_test']:
    subprocess.run(cc+uiflags+[str(r/f'tests/{test}.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/test)],check=True)
subprocess.run(cc+uiflags+[str(r/'src/viewer/host.c'),str(r/'src/viewer/presentation.c'),str(r/'src/viewer/workbench_smoke.c'),str(r/'src/viewer/qualification_smoke.c'),str(r/'src/viewer/contact_smoke.c'),str(r/'src/viewer/p5d_smoke.c'),str(r/'src/viewer/p6d_smoke.c'),str(r/'src/viewer/p7d_smoke.c'),*[str(r/('src/viewer/'+n+'.c')) for n in ['workspace_library','workspace_playback','workspace_ui','workspace_smoke','workspace_recording','recording_smoke','workspace_story','basic_smoke']],str(r/'src/viewer/bead_view.c'),str(attachment)]+controller_objects+uiobjects+libs+['-o',str(out/'particle_sim_viewer')],check=True)
if uipins['sha256']!={str(f.relative_to(out/'shared')):sha(f) for f in (out/'shared').rglob('*') if f.is_file()}:raise RuntimeError('immutable UI input drift during build')
if pins!={f:sha(Path(f)) for f in pins} or inputs!={f:sha(Path(f)) for f in inputs}:raise RuntimeError('source drift during build')
validate_export(donor_root)
(out/'viewer_identity.json').write_text(json.dumps({'contact_donor':identity['contact_donor'],'shared_ui':uipins,'profile':'particle-source-viewer','program_version':(r/'VERSION').read_text().strip(),'source_root':str(r),'base_commit':source_base,'source_sha256':inputs,'viewport_version':(viewport/'VERSION').read_text().strip(),'viewport_sha256':pins,'backend_engine_id':identity['engine_id'],'compiler':identity['compiler_version'],'flags':flags,'binary_sha256':{n:sha(out/n) for n in ['basic_usability_test','three_workspace_test','recording_test','workspace_test','particle_sim_viewer','viewer_test','attachment_test','workbench_test','workbench_grid_test','p3c_workbench_test','p4e_workbench_test','p4e_attachment_test','p5d_attachment_test','p6d_attachment_test','p7d_attachment_test']}},indent=2)+'\n')
print('Built shared native workbench:',out)
