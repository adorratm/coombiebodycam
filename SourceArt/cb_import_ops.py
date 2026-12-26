"""A30: the operators' own bodies (SourceArt/ZombieGen/ops/op_*/) -> /Game/CB/Operators/New/op_*/. Saved/cb_import_ops.txt. One per editor tick."""
import os
import time
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC, DST, QU = os.path.join(P, "SourceArt", "ZombieGen", "ops"), "/Game/CB/Operators/New", "/Game/CB/Quantum"
MEL, EAL = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
MP, ST = unreal.MaterialProperty, unreal.MaterialSamplerType
AT = unreal.AssetToolsHelpers.get_asset_tools()
Z = {"log": [], "t": time.time(), "busy": False, "skel": None}


def w(m):
    Z["log"].append("%.0f %s" % (time.time() - Z["t"], m))
    open(os.path.join(P, "Saved", "cb_import_ops.txt"), "w", encoding="utf-8").write("\n".join(Z["log"]))


def task(f, folder, name, opts=None):
    t = unreal.AssetImportTask()
    for k, v in (("filename", f), ("destination_path", folder), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True)):
        t.set_editor_property(k, v)
    if opts:
        t.set_editor_property("options", opts)
    AT.import_asset_tasks([t])
    return unreal.load_asset("%s/%s" % (folder, name))


def master(name, cut, orm):
    path = DST + "/" + name
    m = unreal.load_asset(path) if EAL.does_asset_exist(path) else AT.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(m)

    def tp(p, y, tex, st):
        e = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, y)
        for k, v in (("parameter_name", p), ("texture", tex), ("sampler_type", st)):
            e.set_editor_property(k, v)
        return e
    d = tp("D", 0, unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"), ST.SAMPLERTYPE_COLOR)
    n = tp("N", 300, unreal.load_asset("/Engine/EngineMaterials/FlatNormal"), ST.SAMPLERTYPE_NORMAL)
    o = tp("ORM", 600, orm, ST.SAMPLERTYPE_MASKS)
    ok = [MEL.connect_material_property(a, b, c) for a, b, c in ((d, "RGB", MP.MP_BASE_COLOR), (n, "RGB", MP.MP_NORMAL), (o, "R", MP.MP_AMBIENT_OCCLUSION), (o, "G", MP.MP_ROUGHNESS))]
    if cut:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        ok.append(MEL.connect_material_property(d, "A", MP.MP_OPACITY_MASK))
    else:
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
        c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 800)
        c.set_editor_property("r", .55)
        ok.append(MEL.connect_material_property(c, "", MP.MP_OPACITY))
    MEL.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, False)
    k = MEL.get_statistics(m).num_pixel_shader_instructions
    w("%s links %s instructions %d%s" % (name, all(ok), k, "" if k > 0 else " FAILED TO COMPILE"))
    return m


def one(k):
    f, folder = os.path.join(SRC, k), DST + "/" + k
    tex = {}
    C = unreal.TextureCompressionSettings
    for q, c in (("D", C.TC_DEFAULT), ("N", C.TC_NORMALMAP), ("ORM", C.TC_MASKS)):
        t = task(os.path.join(f, "T_%s_%s.png" % (k, q)), folder, "T_%s_%s" % (k, q))
        t.set_editor_property("srgb", q == "D")
        t.set_editor_property("compression_settings", c)
        t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER_NORMAL_MAP if q == "N" else unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        EAL.save_loaded_asset(t, False)
        tex[q] = t
    if "m" not in Z:
        Z["m"] = {"M_Op": master("M_Op", False, tex["ORM"]), "M_Op_Cut": master("M_Op_Cut", True, tex["ORM"])}
    mi = {}
    for s, par in Z["m"].items():
        n = "MI_%s%s" % (k, s[4:])
        p = folder + "/" + n
        a = unreal.load_asset(p) if EAL.does_asset_exist(p) else AT.create_asset(n, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(a, par)
        for q in tex:
            MEL.set_material_instance_texture_parameter_value(a, q, tex[q])
        MEL.update_material_instance(a)
        EAL.save_loaded_asset(a, False)
        mi[s] = a
    u = unreal.FbxImportUI()
    for a, v in (("import_mesh", True), ("import_as_skeletal", True), ("import_animations", False), ("import_materials", False), ("import_textures", False), ("create_physics_asset", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH), ("skeleton", Z["skel"])):
        u.set_editor_property(a, v)
    u.skeletal_mesh_import_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    m = task(os.path.join(f, k + ".fbx"), folder, k, u)
    if not isinstance(m, unreal.SkeletalMesh):
        w("%s MESH FAILED" % k)
        return
    if Z["skel"] is None:
        Z["skel"] = m.get_editor_property("skeleton")
        EAL.save_loaded_asset(Z["skel"], False)
    ms, bad = m.get_editor_property("materials"), []
    for i in range(len(ms)):
        s = ms[i]
        n = str(s.get_editor_property("material_slot_name"))
        a = mi.get(n) or unreal.load_asset("%s/MI_Q_%s" % (QU, n.replace("M_", "", 1)))
        if a:
            s.set_editor_property("material_interface", a)
            ms[i] = s
        else:
            bad.append(n)
    m.set_editor_property("materials", ms)
    EAL.save_loaded_asset(m, False)
    b = m.get_bounds()
    w("%s ok height %.0f slots %s %s" % (k, b.box_extent.z * 2, [str(x.get_editor_property("material_interface").get_name()) if x.get_editor_property("material_interface") else None for x in m.get_editor_property("materials")], "NO MATERIAL %s" % bad if bad else ""))


def tick(dt):
    if Z["busy"]:
        return
    Z["busy"] = True
    try:
        if not Z["q"]:
            unreal.unregister_slate_post_tick_callback(Z["h"])
            unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX True")
            w("DONE")
        else:
            one(Z["q"].pop(0))
    except Exception:  # noqa
        w("FAILED " + traceback.format_exc())
        if len([l for l in Z["log"] if "FAILED" in l]) > 3:
            Z["q"] = []
    Z["busy"] = False


if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
    w("FAILED the game is running")
else:
    Z["q"] = sorted(d for d in os.listdir(SRC) if os.path.exists(os.path.join(SRC, d, d + ".fbx")))
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX False")
    Z["h"] = unreal.register_slate_post_tick_callback(tick)
