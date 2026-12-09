"""Sidewalk/curb slabs (merged SM_SM_curb_*) had no simple collision, so characters walked 16 cm inside
them. Use the render mesh as collision (complex as simple) on every generated map and save."""
import unreal
eal = unreal.EditorAssetLibrary
out = []
for p in eal.list_assets('/Game/CB/Maps/Generated', recursive=True, include_folder=False):
    name = p.split('/')[-1].split('.')[0]
    if 'curb' not in name.lower():
        continue
    m = unreal.load_asset(p)
    if not isinstance(m, unreal.StaticMesh):
        continue
    b = m.get_editor_property('body_setup')
    if b is None:
        out.append('no body ' + p); continue
    b.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    m.set_editor_property('body_setup', b)
    eal.save_loaded_asset(m)
    out.append('fixed ' + p)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/curbs.txt', 'w').write('\n'.join(out))
