"""A29: builds /Game/CB/Maps/L_FrostForest (400 x 400 m) from Saved/Frost (make_frost_forest.py) and the Frostscape pack.
Light, sky and fog come from the pack's own level. Editor job: py:cb_build_frost.py -> Saved/cb_build_frost.txt"""
import json
import os
import time
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
F = os.path.join(P, "Saved", "Frost")
PACK, OURS, DST = "/Game/Frostscape", "/Game/CB/Env/Frost", "/Game/CB/Maps/L_FrostForest"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
EAL, MEL = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
V, R, T = unreal.Vector, unreal.Rotator, unreal.Transform
T0, out = time.time(), []


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_build_frost.txt"), "w", encoding="utf-8").write("\n".join(out))


def ground():
    path = OURS + "/M_CBFrostGround"
    if EAL.does_asset_exist(path):
        m = unreal.load_asset(path)
        MEL.delete_all_material_expressions(m)
    else:
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_CBFrostGround", OURS, unreal.Material, unreal.MaterialFactoryNew())
    E = lambda c, x, y: MEL.create_material_expression(m, c, x, y)

    def con(a, ao, b, bi):
        if not MEL.connect_material_expressions(a, ao, b, bi):
            w("not connected: %s.%s -> %s.%s" % (a.get_name(), ao, b.get_name(), bi))

    def uv(k):
        e = E(unreal.MaterialExpressionTextureCoordinate, -1700, 0)
        e.set_editor_property("u_tiling", k)
        e.set_editor_property("v_tiling", k)
        return e

    def tex(name, u):
        t = unreal.load_asset("%s/Textures/%s" % (PACK, name))
        e = E(unreal.MaterialExpressionTextureSample, -1400, 0)
        e.set_editor_property("texture", t)
        vt = t.get_editor_property("virtual_texture_streaming")
        cs = t.get_editor_property("compression_settings")
        kind = "NORMAL" if cs == unreal.TextureCompressionSettings.TC_NORMALMAP else ("MASKS" if cs == unreal.TextureCompressionSettings.TC_MASKS else ("COLOR" if t.get_editor_property("srgb") else "LINEAR_COLOR"))
        e.set_editor_property("sampler_type", getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + ("VIRTUAL_" if vt else "") + kind))
        con(u, "", e, "UVs")
        return e

    def op(cls, a, ao, b, bo, **k):
        e = E(cls, -700, 0)
        con(a, ao, e, "A")
        if b is not None:
            con(b, bo, e, "B")
        for n, v in k.items():
            e.set_editor_property(n, v)
        return e

    def lerp(a, b, al, ao="", aa="", bb=""):
        e = E(unreal.MaterialExpressionLinearInterpolate, -500, 0)
        con(a, aa, e, "A"), con(b, bb, e, "B"), con(al, ao, e, "Alpha")
        return e

    def c3(r, g, b):
        e = E(unreal.MaterialExpressionConstant3Vector, -900, 0)
        e.set_editor_property("constant", unreal.LinearColor(r, g, b, 1))
        return e

    def c1(v):
        e = E(unreal.MaterialExpressionConstant, -900, 0)
        e.set_editor_property("r", v)
        return e
    vc = E(unreal.MaterialExpressionVertexColor, -1700, 600)
    u1, u2, ug, ur = uv(1.0), uv(0.21), uv(1.35), uv(0.5)
    crack = tex("T_VariationVoronoi", uv(0.09))

    def cloud(scale, levels):
        e = E(unreal.MaterialExpressionNoise, -1700, 300)
        for n, v in (("scale", scale), ("levels", levels), ("output_min", 0.0), ("output_max", 1.0), ("quality", 1)):
            e.set_editor_property(n, v)
        return e
    var, fine = cloud(0.0016, 3), cloud(0.011, 3)
    s1, s2, sn, so = tex("T_Snow_BaseColor", u1), tex("T_Snow_BaseColor", u2), tex("T_Snow_Normal", u1), tex("T_Snow_ORM", u1)
    g1, gn, go = tex("T_Ground_Basecolor", ug), tex("T_Ground_Normal", ug), tex("T_Ground_ORM", ug)
    r1, rn, ro = tex("T_Rocks_Basecolor", ur), tex("T_Rocks_Normal", ur), tex("T_Rocks_ORM", ur)
    snow = lerp(s1, s2, c1(0.4))
    snow = op(unreal.MaterialExpressionMultiply, snow, "", lerp(c3(0.82, 0.86, 0.92), c3(1, 1, 1), var), "")
    # trodden trail: earth through the snow, broken up by the ground's own height (ORM / colour) and a large noise
    k = op(unreal.MaterialExpressionMultiply, vc, "R", c1(1.25), "")
    k = op(unreal.MaterialExpressionAdd, k, "", op(unreal.MaterialExpressionMultiply, fine, "", c1(0.55), ""), "")
    k = op(unreal.MaterialExpressionSubtract, k, "", op(unreal.MaterialExpressionMultiply, s1, "G", c1(0.35), ""), "")
    k = op(unreal.MaterialExpressionSubtract, k, "", c1(0.72), "")
    wear = E(unreal.MaterialExpressionSaturate, -600, 700)
    con(op(unreal.MaterialExpressionMultiply, k, "", c1(2.4), ""), "", wear, "")
    rock = op(unreal.MaterialExpressionMultiply, vc, "G", c1(0.85), "")
    ice = E(unreal.MaterialExpressionSaturate, -600, 900)
    con(op(unreal.MaterialExpressionMultiply, vc, "B", op(unreal.MaterialExpressionAdd, op(unreal.MaterialExpressionMultiply, crack, "R", c1(0.22), ""), "", op(unreal.MaterialExpressionAdd, fine, "", c1(0.30), ""), ""), ""), "", ice, "")
    base = lerp(lerp(lerp(snow, g1, wear), r1, rock), c3(0.10, 0.17, 0.20), ice)
    nor = lerp(lerp(lerp(sn, gn, wear), rn, rock), c3(0, 0, 1), ice)
    rough = lerp(lerp(lerp(so, go, wear, "", "G", "G"), ro, rock, "", "", "G"), c1(0.12), ice)
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(nor, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(c1(0.35), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.layout_material_expressions(m)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m, False)
    return m


def tiles(mat):
    ts = []
    for f in sorted(os.listdir(F)):
        if f.endswith(".glb"):
            t = unreal.AssetImportTask()
            for k, v in (("filename", os.path.join(F, f)), ("destination_path", OURS + "/Tiles/" + f[:-4]), ("automated", True), ("save", False), ("replace_existing", True)):
                t.set_editor_property(k, v)
            ts.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(ts)
    res = {}
    for f in sorted(os.listdir(F)):
        if not f.endswith(".glb"):
            continue
        for a in EAL.list_assets(OURS + "/Tiles/" + f[:-4], True, False):
            m = unreal.load_asset(a)
            if isinstance(m, unreal.StaticMesh):
                m.set_material(0, mat)
                m.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                res[f[:-4]] = m
                EAL.save_loaded_asset(m, False)
    return res


HOLD = {}


def ism(folder, mesh, ts, solid, shadow, cull, wpo):
    if folder not in HOLD:
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), R(0, 0, 0))
        a.set_actor_label("Frost_" + folder)
        a.set_mobility(unreal.ComponentMobility.STATIC)
        HOLD[folder] = a
    root = sds.k2_gather_subobject_data_for_instance(HOLD[folder])[0]
    h, _ = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.InstancedStaticMeshComponent, blueprint_context=None))
    c = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
    c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
    c.set_editor_property("static_mesh", mesh)
    c.set_editor_property("cast_shadow", shadow)
    c.set_collision_profile_name("BlockAll" if solid else "NoCollision")
    for k, v in (("world_position_offset_disable_distance", wpo), ("shadow_cache_invalidation_behavior", unreal.ShadowCacheInvalidationBehavior.STATIC)):
        try:
            c.set_editor_property(k, v)
        except Exception as ex:  # noqa
            w("%s: %s" % (k, str(ex)[:90]))
    if cull:
        c.set_cull_distances(int(cull * 0.75), cull)
    c.add_instances(ts, False, True, False)


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    J = json.load(open(os.path.join(F, "scatter.json")))
    mat = ground()
    w("ground material")
    if os.path.exists(os.path.join(P, "Saved", "cb_frost_ground_only")):
        w("DONE ground only")
        raise SystemExit
    tm = tiles(mat)
    w("tiles %d" % len(tm))
    les.load_level(DST)
    if "L_FrostForest" not in ues.get_editor_world().get_name():
        raise RuntimeError("run cb_setup_packs.py (frost) first")
    kill = [a for a in eas.get_all_level_actors() if isinstance(a, (unreal.StaticMeshActor, unreal.PlayerStart, unreal.BlockingVolume, unreal.NavMeshBoundsVolume, unreal.InstancedFoliageActor)) or "Landscape" in a.get_class().get_name() or a.get_actor_label().startswith("Frost_")]
    eas.destroy_actors(kill)
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.InstancedFoliageActor) or "Landscape" in a.get_class().get_name():
            eas.destroy_actor(a)
    w("removed %d, left %s" % (len(kill), [a.get_class().get_name() for a in eas.get_all_level_actors()][:20]))
    acts = []
    for a, b, cx, cy in J["tiles"]:
        g = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(cx, cy, 0), R(0, 0, 0))
        g.static_mesh_component.set_static_mesh(tm["tile_%d_%d" % (a, b)])
        g.static_mesh_component.set_collision_profile_name("BlockAll")
        g.set_actor_label("Ground_%d_%d" % (a, b))
        g.set_folder_path("Ground")
        acts.append(g)
    # which way did the importer turn the tiles? compare the ground with heights we know
    world = ues.get_editor_world()
    pts = [r[:3] for r in J["scatter"]["SM_Branch_A"][:60]]
    best = None
    for yaw in (0, 90, 180, 270):
        for sy in (1, -1):
            for g in acts:
                g.set_actor_rotation(R(0, 0, yaw), False)
                g.set_actor_scale3d(V(1, sy, 1))
            err = []
            for x, y, z in pts:
                h = unreal.SystemLibrary.line_trace_single(world, V(x, y, 12000), V(x, y, -8000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
                t = h.to_tuple() if h else None
                err.append(abs(t[5].z - z) if t and t[0] else 9999)
            err.sort()
            w("yaw %d sy %d median error %.0f cm" % (yaw, sy, err[len(err) // 2]))
            if best is None or err[len(err) // 2] < best[0]:
                best = (err[len(err) // 2], yaw, sy)
    for g in acts:
        g.set_actor_rotation(R(0, 0, best[1]), False)
        g.set_actor_scale3d(V(1, best[2], 1))
    if best[0] > 40:
        raise RuntimeError("ground does not fit: %s" % (best,))
    n = 0
    for name, rows in J["scatter"].items():
        mesh = unreal.load_asset("%s/Meshes/%s" % (PACK, name))
        soft = any(k in name for k in ("Grass", "Fern", "Branch", "Bush"))
        cell = 4000 if "Grass" in name else (8000 if soft else 15000)
        groups = {}
        for x, y, z, p, yw, r, s in rows:
            groups.setdefault((int(x // cell), int(y // cell)), []).append(T(V(x, y, z), R(r, p, yw), V(s, s, s)))
        for ts in groups.values():
            ism(name, mesh, ts, not soft, "Grass" not in name, 4200 if "Grass" in name else (9000 if soft else 0), 1500 if soft else 2500)
            n += 1
    w("instances %d in %d components" % (sum(len(v) for v in J["scatter"].values()), n))
    x, y, z = J["start"]
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(x, y, z + 110), R(0, 0, 30))
    ps.set_actor_label("CB_PlayerStart")
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), V(0, 0, 0), R(0, 0, 0))
    nav.set_actor_scale3d(V(198, 198, 40))
    nav.set_actor_label("CB_NavBounds")
    les.save_current_level()
    EAL.save_directory(OURS, True, True)
    w("DONE actors %d" % len(eas.get_all_level_actors()))
except SystemExit:
    pass
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
