"""A27: Quantum Modular Character Free Sample (Fab) -> /Game/CB/Quantum. Needs SourceArt/Quantum/{FBX,PBR_Textures} (not in git).
Editor job: py:cb_import_quantum.py -> Saved/cb_quantum.txt (meshes, bones, material slots)"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT, "SourceArt", "Quantum")
DST = "/Game/CB/Quantum"
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
rep = []


def task(path, dest, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path = path, dest
    t.automated, t.save, t.replace_existing = True, True, True
    if options:
        t.options = options
    tools.import_asset_tasks([t])
    return [str(p) for p in t.get_editor_property("imported_object_paths")]


# ---- textures: base colour, DirectX normal, ORM
for root, _d, files in os.walk(os.path.join(SRC, "PBR_Textures")):
    for f in sorted(files):
        low = f.lower()
        if "unity" in low or not any(k in low for k in ("basecolor", "_normal", "occlusionroughnessmetallic")):
            continue
        name = os.path.splitext(f)[0].replace(".", "_")
        if eal.does_asset_exist(DST + "/Textures/" + name):
            continue
        got = task(os.path.join(root, f), DST + "/Textures")
        tex = next((a for a in (unreal.load_asset(g) for g in got) if isinstance(a, unreal.Texture2D)), None)
        if not tex:
            rep.append("TEX FAILED " + f)
            continue
        if "normal" in low:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        elif "occlusion" in low:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        tex.set_editor_property("max_texture_size", 4096 if "head" in low or "arms" in low else 2048)
        eal.save_loaded_asset(tex)
        rep.append("tex %s %dx%d" % (tex.get_name(), tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))

# ---- meshes
for f in ("SKM_Character.fbx", "SKM_Character_NoHead.fbx", "SKM_Arms.fbx", "SM_Cap.fbx", "SM_Rifle.fbx"):
    name = os.path.splitext(f)[0]
    if eal.does_asset_exist("%s/%s" % (DST, name)):
        continue
    ui = unreal.FbxImportUI()
    skel = f.startswith("SKM")
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", skel)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH if skel else unreal.FBXImportType.FBXIT_STATIC_MESH)
    rep.append("mesh %s -> %s" % (f, task(os.path.join(SRC, "FBX", f), DST, ui)))

for p in eal.list_assets(DST, False):
    a = unreal.load_asset(p.split(".")[0])
    if isinstance(a, unreal.SkeletalMesh):
        b = a.get_bounds()
        sk = a.get_editor_property("skeleton")
        rep.append("SKM %s skeleton=%s origin=%s ext=%s slots=%s" % (a.get_name(), sk.get_path_name() if sk else None, b.origin, b.box_extent, [str(m.get_editor_property("material_slot_name")) for m in a.get_editor_property("materials")]))
        ss = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        rep.append("   verts LOD0 %s" % ss.get_num_verts(a, 0))
        try:
            mod = unreal.SkeletonModifier()
            mod.set_skeletal_mesh(a)
            rep.append("   bones %s" % [str(n) for n in mod.get_all_bone_names()])
        except Exception as ex:  # noqa
            rep.append("   bones n/a %s" % ex)
    elif isinstance(a, unreal.StaticMesh):
        rep.append("SM %s %s slots=%s" % (a.get_name(), a.get_bounding_box(), [str(m.material_slot_name) for m in a.static_materials]))
open(os.path.join(PROJECT, "Saved", "cb_quantum.txt"), "w", encoding="utf-8").write("\n".join(rep))
