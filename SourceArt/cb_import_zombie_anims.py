"""Import the extra Mixamo zombie animations (SourceArt/Mixamo/Animations/*.fbx, without skin)
onto the zombie skeleton -> /Game/CB/Zombies/Animations/Set/<Name>. Idempotent."""
import os, re, unreal
PROJECT = 'C:/Users/adorr/Downloads/coombiebodycam'
SRC = os.path.join(PROJECT, 'SourceArt', 'Mixamo', 'Animations')
DEST = '/Game/CB/Zombies/Animations/Set'
eal = unreal.EditorAssetLibrary
log = []
def safe(n): return re.sub(r'[^A-Za-z0-9]+', '_', n).strip('_')
mesh = unreal.load_asset('/Game/CB/Zombies/Copzombie_L_Actisdato/Copzombie_L_Actisdato')
skel = mesh.get_editor_property('skeleton')
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')
tasks = []
for f in sorted(os.listdir(SRC)):
    if not f.lower().endswith('.fbx'): continue
    name = 'A_' + safe(os.path.splitext(f)[0])
    if eal.does_asset_exist(DEST + '/' + name): continue
    o = unreal.FbxImportUI()
    o.set_editor_property('import_mesh', False)
    o.set_editor_property('import_as_skeletal', True)
    o.set_editor_property('import_animations', True)
    o.set_editor_property('import_materials', False)
    o.set_editor_property('import_textures', False)
    o.set_editor_property('create_physics_asset', False)
    o.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    o.set_editor_property('skeleton', skel)
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', os.path.join(SRC, f))
    t.set_editor_property('destination_path', DEST)
    t.set_editor_property('destination_name', name)
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', True)
    t.set_editor_property('options', o)
    tasks.append(t)
if tasks:
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX True')
for p in eal.list_assets(DEST, recursive=False):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.AnimSequence):
        log.append('%s %.2fs' % (a.get_name(), a.get_play_length()))
open(PROJECT + '/Saved/zanims.txt', 'w').write('\n'.join(log))
