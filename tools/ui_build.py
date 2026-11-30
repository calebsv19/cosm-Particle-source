"""Build existing UI/render modules from an immutable Git input snapshot.
No shared working-tree writes or vendored subtree updates. Scratch is caller-owned.
"""
import hashlib,json,subprocess,tarfile,io
from pathlib import Path
SHARED_COMMIT='ba91a3b4f5f0df4f980af5541c99b6a0328b8255'
MODULES=['core/core_base','core/core_theme','core/core_font','kit/kit_render','kit/kit_ui','vk_renderer','vk_runtime']
def build_ui(workspace,out,cc,flags):
    donor=workspace/'shared';snapshot=out/'shared'
    archive=subprocess.check_output(['git','-C',str(donor),'archive',SHARED_COMMIT,*MODULES,'assets/fonts'])
    snapshot.mkdir()
    with tarfile.open(fileobj=io.BytesIO(archive)) as tf:
        tf.extractall(snapshot,filter='data')
    pins={str(f.relative_to(snapshot)):hashlib.sha256(f.read_bytes()).hexdigest() for f in snapshot.rglob('*') if f.is_file()}
    includes=['-I'+str(snapshot/m/'include') for m in MODULES]
    pkg=lambda flag:subprocess.check_output(['pkg-config',flag,'sdl2','SDL2_ttf','vulkan'],text=True).split()
    common=flags+includes+pkg('--cflags')+['-DKIT_RENDER_ENABLE_VK_BACKEND=1','-DVK_USE_PLATFORM_METAL_EXT','-DVK_RUNTIME_BUILD_VERSION="'+(snapshot/'vk_runtime/VERSION').read_text().strip()+'"']
    files=[]
    for m in ['core/core_base','core/core_theme','core/core_font','kit/kit_render','vk_renderer','vk_runtime']:files+=sorted((snapshot/m/'src').glob('*.c'))
    for n in ['kit_ui','kit_ui_button','kit_ui_interaction','kit_ui_interaction_sdl','kit_ui_surface','kit_ui_text_edit','kit_ui_text_edit_sdl','kit_ui_native_text_sdl','kit_ui_text_presentation','kit_ui_text_presentation_render','kit_ui_window_sdl']:
        files.append(snapshot/f'kit/kit_ui/src/{n}.c')
    objects=[]
    for i,f in enumerate(files):
        obj=out/f'ui-{i}.o';subprocess.run(cc+common+['-Wno-deprecated-declarations','-c',str(f),'-o',str(obj)],check=True);objects.append(str(obj))
    libs=pkg('--libs')+['-framework','Metal','-framework','QuartzCore','-framework','CoreText','-framework','CoreGraphics','-framework','Cocoa','-framework','IOKit','-framework','CoreVideo']
    return common,objects,libs,{'commit':SHARED_COMMIT,'versions':{m:(snapshot/m/'VERSION').read_text().strip() for m in MODULES},'sha256':pins}
