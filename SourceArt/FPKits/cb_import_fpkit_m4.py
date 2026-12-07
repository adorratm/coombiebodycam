# Run in the editor:  py "C:/Users/adorr/Downloads/coombiebodycam/SourceArt/FPKits/cb_import_fpkit_m4.py"
# "M4 - FPS Weapon Animations Pack FREE" (Fab) -> /Game/CB/FPKit/M4 : arms+rifle skeletal mesh, 6 anims, materials
import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'M4')
DST = '/Game/CB/FPKit/M4'
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

# textures
tex_tasks = []
for f in os.listdir(SRC):
    if f.lower().endswith(('.png', '.jpg')):
        t = unreal.AssetImportTask(); t.filename = os.path.join(SRC, f); t.destination_path = DST + '/Textures'
        t.replace_existing = True; t.automated = True; t.save = True; tex_tasks.append(t)
tools.import_asset_tasks(tex_tasks)
for f in os.listdir(SRC):
    if f.endswith('_N.png'):
        p = DST + '/Textures/' + f[:-4]
        tx = eal.load_asset(p)
        if tx:
            tx.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
            tx.set_editor_property('srgb', False)
            eal.save_asset(p)

# mesh + animations
opt = unreal.FbxImportUI()
opt.set_editor_property('import_mesh', True)
opt.set_editor_property('import_as_skeletal', True)
opt.set_editor_property('import_animations', True)
opt.set_editor_property('import_materials', True)
opt.set_editor_property('import_textures', False)
opt.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
opt.skeletal_mesh_import_data.set_editor_property('import_morph_targets', False)
opt.anim_sequence_import_data.set_editor_property('import_bone_tracks', True)
t = unreal.AssetImportTask(); t.filename = os.path.join(SRC, 'M4.fbx'); t.destination_path = DST
t.options = opt; t.replace_existing = True; t.automated = True; t.save = True
tools.import_asset_tasks([t])
unreal.log('COOMBIE FPKIT imported: ' + ', '.join(t.get_editor_property('imported_object_paths')))

# materials: masked/opaque operator material with the kit textures
parent = eal.load_asset('/Game/CB/Materials/M_CB_Operator')
mesh = None
for a in eal.list_assets(DST, recursive=False):
    o = eal.load_asset(a)
    if isinstance(o, unreal.SkeletalMesh): mesh = o
    unreal.log('COOMBIE FPKIT asset: %s (%s)' % (a, type(o).__name__))
if mesh and parent:
    mats = mesh.get_editor_property('materials')
    for i, sm in enumerate(mats):
        name = str(sm.get_editor_property('material_slot_name'))
        key = 'M4'
        for k in ('Glove', 'Hand', 'Bullet', 'M4'):
            if k.lower() in name.lower(): key = k; break
        if key == 'Bullet': key = 'Bullet5_56x45mm'
        mi_path = DST + '/MI_FP_' + key.replace('.', '_')
        mi = eal.load_asset(mi_path) if eal.does_asset_exist(mi_path) else tools.create_asset('MI_FP_' + key.replace('.', '_'), DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        unreal.MaterialEditingLibrary.set_material_instance_parent(mi, parent)
        d = eal.load_asset(DST + '/Textures/' + key + '_D')
        n = eal.load_asset(DST + '/Textures/' + key + '_N')
        if d: unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, 'BaseColor', d)
        if n: unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, 'Normal', n)
        eal.save_asset(mi_path)
        sm.set_editor_property('material_interface', mi)
        mats[i] = sm
        unreal.log('COOMBIE FPKIT slot %d %s -> %s' % (i, name, key))
    mesh.set_editor_property('materials', mats)
    eal.save_asset(mesh.get_path_name())
