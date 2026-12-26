"""A30: our own zombies (SourceArt/ZombieGen/out/<Kind>/) -> /Game/CB/Zombies/Zed/<Kind>/. Saved/cb_zed_ids.txt limits the kinds; Saved/cb_import_zed.txt = log.
One kind per editor tick, safe to run again (files are replaced)."""
import os
import time
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC, DST = os.path.join(P, "SourceArt", "ZombieGen", "out"), "/Game/CB/Zombies/Zed"
MEL, EAL = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
MP, ST = unreal.MaterialProperty, unreal.MaterialSamplerType
AT = unreal.AssetToolsHelpers.get_asset_tools()
Z = {"log": [], "t": time.time(), "busy": False}


def w(m):
    Z["log"].append("%.0f %s" % (time.time() - Z["t"], m))
    open(os.path.join(P, "Saved", "cb_import_zed.txt"), "w", encoding="utf-8").write("\n".join(Z["log"]))


def task(f, folder, name, opts=None):
    t = unreal.AssetImportTask()
    for k, v in (("filename", f), ("destination_path", folder), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True)):
        t.set_editor_property(k, v)
    if opts:
        t.set_editor_property("options", opts)
    AT.import_asset_tasks([t])
    return unreal.load_asset("%s/%s" % (folder, name))


def master(name, cut):
    path = DST + "/" + name
    m = unreal.load_asset(path) if EAL.does_asset_exist(path) else AT.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(m)
    ok = []

    def E(c, x, y, **k):
        e = MEL.create_material_expression(m, c, x, y)
        for a, b in k.items():
            e.set_editor_property(a, b)
        return e

    def con(a, ao, b, bi):
        ok.append(MEL.connect_material_expressions(a, ao, b, bi))
        return b

    def op(c, a, ao, b, bo, x, y):
        e = E(c, x, y)
        con(a, ao, e, "A")
        con(b, bo, e, "B")
        return e
    white, flat = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"), unreal.load_asset("/Engine/EngineMaterials/FlatNormal")
    d = E(unreal.MaterialExpressionTextureSampleParameter2D, -1300, 0, parameter_name="D", texture=white, sampler_type=ST.SAMPLERTYPE_COLOR)
    n = E(unreal.MaterialExpressionTextureSampleParameter2D, -1300, 300, parameter_name="N", texture=flat, sampler_type=ST.SAMPLERTYPE_NORMAL)
    o = E(unreal.MaterialExpressionTextureSampleParameter2D, -1300, 600, parameter_name="ORM", texture=Z["orm"], sampler_type=ST.SAMPLERTYPE_MASKS)
    v = E(unreal.MaterialExpressionVectorParameter, -1300, 900, parameter_name="Vary", default_value=unreal.LinearColor(0, 0, 0, 0), use_custom_primitive_data=True, primitive_data_index=0)
    one = E(unreal.MaterialExpressionConstant, -1300, 1100, r=1.0)
    cl = op(unreal.MaterialExpressionAdd, v, "", one, "", -1000, 850)      # cloth x (1 + rgb)
    sk = op(unreal.MaterialExpressionAdd, v, "A", one, "", -1000, 1000)      # skin x (1 + a); the unnamed output is rgb only
    sk3 = E(unreal.MaterialExpressionAppendVector, -900, 1000)      # one number -> three, the cloth side is rgb
    con(sk, "", sk3, "A")
    con(sk, "", sk3, "B")
    sk4 = E(unreal.MaterialExpressionAppendVector, -820, 1000)
    con(sk3, "", sk4, "A")
    con(sk, "", sk4, "B")
    mix = E(unreal.MaterialExpressionLinearInterpolate, -750, 850)
    con(sk4, "", mix, "A")
    con(cl, "", mix, "B")
    con(o, "B", mix, "Alpha")
    col = op(unreal.MaterialExpressionMultiply, d, "RGB", mix, "", -500, 0)
    ok.append(MEL.connect_material_property(col, "", MP.MP_BASE_COLOR))
    ok.append(MEL.connect_material_property(n, "RGB", MP.MP_NORMAL))
    ok.append(MEL.connect_material_property(o, "R", MP.MP_AMBIENT_OCCLUSION))
    ok.append(MEL.connect_material_property(o, "G", MP.MP_ROUGHNESS))
    s = E(unreal.MaterialExpressionConstant, -500, 500, r=.4)
    ok.append(MEL.connect_material_property(s, "", MP.MP_SPECULAR))
    if cut:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        ok.append(MEL.connect_material_property(d, "A", MP.MP_OPACITY_MASK))
    gc = E(unreal.MaterialExpressionVectorParameter, -900, 1250, parameter_name="GlowColor", default_value=unreal.LinearColor(0, 0, 0, 0))
    g = op(unreal.MaterialExpressionMultiply, gc, "", o, "A", -500, 1250)
    ok.append(MEL.connect_material_property(g, "", MP.MP_EMISSIVE_COLOR))
    MEL.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, False)
    st = MEL.get_statistics(m)      # compiles it now; no instructions = the engine would show the white default material
    w("%s links %s, pixel instructions %d %s" % (name, "ok" if all(ok) else ok, st.num_pixel_shader_instructions, "" if st.num_pixel_shader_instructions > 0 else "FAILED TO COMPILE"))
    return m


GLOW = {"Burner": (6, 1.6, .25), "Kamikaze": (6, 1.0, .15), "Acid": (1.1, 1.8, .15), "Toxtrail": (.8, 1.5, .15), "Radioactive": (.8, 2.6, .4), "Volt": (.8, 1.7, 4.5), "Stalker": (1.2, 1.1, .5), "Shaman": (2.2, .8, .2), "Runner": (.6, .02, .01), "Leaper": (.6, .02, .01),
        "Alpha": (.8, .03, .01)}


def mesh_opts(skel):
    u = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_as_skeletal", True), ("import_animations", False), ("import_materials", False), ("import_textures", False), ("create_physics_asset", True), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH), ("skeleton", skel)):
        u.set_editor_property(k, v)
    return u


def kind(k):
    f, folder = os.path.join(SRC, k), DST + "/" + k
    tex = {}
    for q in ("D", "N", "ORM"):
        t = task(os.path.join(f, "T_%s_%s.png" % (k, q)), folder, "T_%s_%s" % (k, q))
        t.set_editor_property("srgb", q == "D")
        t.set_editor_property("compression_settings", {"D": unreal.TextureCompressionSettings.TC_DEFAULT, "N": unreal.TextureCompressionSettings.TC_NORMALMAP, "ORM": unreal.TextureCompressionSettings.TC_MASKS}[q])
        t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER_NORMAL_MAP if q == "N" else unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        EAL.save_loaded_asset(t, False)
        tex[q] = t
    if not Z.get("m"):
        Z["orm"] = tex["ORM"]
        Z["m"] = (master("M_Zed", False), master("M_Zed_Cut", True))
    mis = []
    for i, sfx in enumerate(("", "_Cut")):
        n = "MI_%s%s" % (k, sfx)
        p = folder + "/" + n
        mi = unreal.load_asset(p) if EAL.does_asset_exist(p) else AT.create_asset(n, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, Z["m"][i])
        for q in tex:
            MEL.set_material_instance_texture_parameter_value(mi, q, tex[q])
        c = GLOW.get(k, (0, 0, 0))
        MEL.set_material_instance_vector_parameter_value(mi, "GlowColor", unreal.LinearColor(c[0], c[1], c[2], 0))
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi, False)
        mis.append(mi)
    base = unreal.load_asset("/Game/CB/Zombies/Copzombie_L_Actisdato/Copzombie_L_Actisdato").get_editor_property("skeleton")
    m = task(os.path.join(f, k + ".fbx"), folder, k, mesh_opts(base))
    own = ""
    if not isinstance(m, unreal.SkeletalMesh):
        m = task(os.path.join(f, k + ".fbx"), folder, k, mesh_opts(None))
        own = " OWN SKELETON"
        if not isinstance(m, unreal.SkeletalMesh):
            w("%s MESH FAILED" % k)
            return
        sk = m.get_editor_property("skeleton")
        for a, b in ((base, sk), (sk, base)):
            comp = list(a.get_editor_property("compatible_skeletons"))
            if b not in comp:
                a.set_editor_property("compatible_skeletons", comp + [b])
                EAL.save_loaded_asset(a, False)
    ms = m.get_editor_property("materials")
    for i in range(len(ms)):
        s = ms[i]
        s.set_editor_property("material_interface", mis[1 if "Cut" in str(s.get_editor_property("material_slot_name")) else 0])
        ms[i] = s
    m.set_editor_property("materials", ms)
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    ok = sub.regenerate_lod(m, 4, True, False)
    EAL.save_loaded_asset(m, False)
    pa = m.get_editor_property("physics_asset")
    if pa:
        EAL.save_loaded_asset(pa, False)
    b = m.get_bounds()
    w("%s ok%s lods %s verts %s height %.0f slots %s phys %s" % (k, own, sub.get_lod_count(m), [sub.get_num_verts(m, i) for i in range(sub.get_lod_count(m))], b.box_extent.z * 2, [str(x.get_editor_property("material_interface").get_name()) for x in m.get_editor_property("materials")], pa is not None))


def tick(dt):
    if Z["busy"]:
        return
    Z["busy"] = True
    try:
        if not Z["q"]:
            unreal.unregister_slate_post_tick_callback(Z["h"])
            unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX True")
            unreal.SystemLibrary.execute_console_command(None, "cb.zombie.FixRetarget")
            w("DONE")
        else:
            kind(Z["q"].pop(0))
    except Exception:  # noqa
        w("FAILED " + traceback.format_exc())
        if len([l for l in Z["log"] if "FAILED" in l]) > 3:
            Z["q"] = []
    Z["busy"] = False


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor():
    w("FAILED the game is running")
else:
    only = os.path.join(P, "Saved", "cb_zed_materials_only")
    if os.path.exists(only):
        os.remove(only)
        Z["orm"] = unreal.load_asset(DST + "/C_Worker/T_C_Worker_ORM")
        for nm, ct in (("M_Zed", False), ("M_Zed_Cut", True)):
            master(nm, ct)
        w("DONE materials only")
    else:
        f = os.path.join(P, "Saved", "cb_zed_ids.txt")
        Z["q"] = open(f).read().split() if os.path.exists(f) else sorted(d for d in os.listdir(SRC) if os.path.exists(os.path.join(SRC, d, d + ".fbx")))
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX False")
        Z["h"] = unreal.register_slate_post_tick_callback(tick)
