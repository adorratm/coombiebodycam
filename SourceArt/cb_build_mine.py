"""A37: builds /Game/CB/Maps/L_Mine from Saved/Mine (make_mine.py) and the Scene_OldMine pack. Exposure and fog come from L_Derelict,
so lamps, muzzle flashes and the torch keep the strength they have there. Editor job: py:cb_build_mine.py -> Saved/cb_build_mine.txt"""
import json
import os
import time
import traceback
import unreal

P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
F = os.path.join(P, "Saved", "Mine")
OURS, DST, LIKE = "/Game/CB/Env/Mine", "/Game/CB/Maps/L_Mine", "/Game/CB/Maps/L_Derelict"
PACK = "/Game/Scene_OldMine/Assets/Megascans"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
EAL = unreal.EditorAssetLibrary
V, R, T = unreal.Vector, unreal.Rotator, unreal.Transform
T0, out = time.time(), []
MOV = unreal.ComponentMobility.MOVABLE


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_build_mine.txt"), "w", encoding="utf-8").write("\n".join(out))


def props(o, names):
    d = {}
    for n in names:
        try:
            v = o.get_editor_property(n)
            d[n] = v.copy() if isinstance(v, unreal.StructBase) else v
        except Exception:  # noqa
            pass
    return d


def put(o, d):
    for k, v in d.items():
        try:
            o.set_editor_property(k, v)
        except Exception as ex:  # noqa
            w("prop %s: %s" % (k, str(ex)[:80]))


def air():
    les.load_level(LIKE)
    pp, fog, sky = None, {}, {}
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.PostProcessVolume) and a.unbound:
            pp = a.settings.copy()
        elif isinstance(a, unreal.ExponentialHeightFog):
            fog = props(a.get_component_by_class(unreal.ExponentialHeightFogComponent), ["fog_density", "fog_height_falloff", "fog_inscattering_luminance", "fog_max_opacity", "start_distance", "volumetric_fog", "volumetric_fog_scattering_distribution", "volumetric_fog_albedo", "volumetric_fog_emissive", "volumetric_fog_extinction_scale", "volumetric_fog_distance"])
        elif isinstance(a, unreal.SkyLight):
            sky = props(a.get_component_by_class(unreal.SkyLightComponent), ["intensity", "source_type", "cubemap", "light_color", "lower_hemisphere_is_black", "lower_hemisphere_color", "real_time_capture"])
    w("air: pp %s fog %s sky %s" % (pp is not None, {k: str(v)[:60] for k, v in fog.items()}, {k: str(v)[:60] for k, v in sky.items()}))
    return pp, fog, sky


def dressed():
    """the sample gives many pieces another material than the piece's own (the ground patches are near white by themselves)"""
    les.load_level("/Game/Scene_OldMine/Maps/Industrial_OldMine")
    res = {}
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh and a.get_actor_location().x > 9900:
            c = a.static_mesh_component
            ms = [c.get_material(i) for i in range(c.get_num_materials())]
            own = [c.static_mesh.get_material(i) for i in range(len(ms))]
            k = c.static_mesh.get_name()
            res.setdefault(k, []).append(ms)
            if ms != own:
                w("%s wears %s, not %s" % (k, [m.get_name() for m in ms if m], [m.get_name() for m in own if m]))
    return {k: max(v, key=v.count) for k, v in res.items()}


def solid(m):
    m.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    EAL.save_loaded_asset(m, False)


def tiles(names):
    rock = unreal.load_asset(PACK + "/Surfaces/Wall_Mine_Rock_01/MI_Wall_Mine_Rock_01_A")
    floor = unreal.load_asset(PACK + "/Surfaces/Floor_Mine_Coal_01/MI_Floor_Mine_Coal_01")
    if not rock or not floor:
        raise RuntimeError("pack materials missing")
    ts = []
    for n in names:
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(F, n + ".glb")), ("destination_path", OURS + "/Tiles/" + n), ("automated", True), ("save", False), ("replace_existing", True)):
            t.set_editor_property(k, v)
        ts.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(ts)
    res = {}
    for n in names:
        for a in EAL.list_assets(OURS + "/Tiles/" + n, True, False):
            m = unreal.load_asset(a)
            if not isinstance(m, unreal.StaticMesh):
                continue
            for i, sm in enumerate(m.get_editor_property("static_materials")):
                m.set_material(i, floor if "Floor" in str(sm.get_editor_property("material_slot_name")) or "Floor" in str(sm.get_editor_property("imported_material_slot_name")) else rock)
            ns = sme.get_nanite_settings(m)
            ns.enabled = True
            sme.set_nanite_settings(m, ns, True)
            solid(m)
            res[n] = m
            if len(res) == 1:
                w("slots %s" % [str(x.get_editor_property("material_slot_name")) for x in m.get_editor_property("static_materials")])
    return res


HOLD = {}


def ism(folder, mesh, ts, block, mats=None):
    if folder not in HOLD:
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), R(0, 0, 0))
        a.set_actor_label("Mine_" + folder)
        a.set_mobility(unreal.ComponentMobility.STATIC)
        HOLD[folder] = a
    root = sds.k2_gather_subobject_data_for_instance(HOLD[folder])[0]
    h, _ = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.InstancedStaticMeshComponent, blueprint_context=None))
    c = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
    c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
    c.set_editor_property("static_mesh", mesh)
    for i, mt in enumerate(mats or []):
        if mt:
            c.set_material(i, mt)
    c.set_collision_profile_name("BlockAll" if block else "NoCollision")
    c.add_instances(ts, False, True, False)


BLOCK = ("Tunnel_Wall", "Cart_Metal", "Cart_Log", "His_Med_Beam")


def build():
    J = json.load(open(os.path.join(F, "scatter.json")))
    wear = dressed()
    pp, fog, sky = air()
    if pp is None:
        raise RuntimeError("no exposure found in L_Derelict")
    tm = tiles([t[0] for t in J["tiles"]])
    w("tiles %d of %d" % (len(tm), len(J["tiles"])))
    index = {}
    for a in EAL.list_assets("/Game/Scene_OldMine/Assets", True, False):
        index[a.split(".")[-1]] = a
    if EAL.does_asset_exist(DST):
        les.load_level(DST)
        eas.destroy_actors([a for a in eas.get_all_level_actors() if not isinstance(a, (unreal.WorldSettings, unreal.Brush)) or isinstance(a, unreal.Volume)])
    else:
        les.new_level(DST, False)
    for n, cx, cy, _ in J["tiles"]:
        g = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(cx, cy, 0), R(0, 0, 0))
        g.static_mesh_component.set_static_mesh(tm[n])
        g.static_mesh_component.set_collision_profile_name("BlockAll")
        g.set_actor_label("Rock_" + n)
        g.set_folder_path("Rock")
    nm = 0
    for k, rows in J["scatter"].items():
        m = unreal.load_asset(index["SM_" + k])
        block = any(q in k for q in BLOCK)
        if block:
            solid(m)
        ism("Wood" if "Beam" in k or "Tunnel" in k or "Board" in k else ("Stone" if "Rock" in k or "Ground" in k else "Things"), m, [T(V(x, y, z), R(ro, pi, ya), V(a, b, c)) for x, y, z, pi, ya, ro, a, b, c in rows], block, wear.get("SM_" + k))
        nm += len(rows)
    w("%d pieces" % nm)
    COL = {"arch": (1.0, 0.66, 0.36), "box": (1.0, 0.70, 0.42), "rock": (1.0, 0.80, 0.58), "room": (1.0, 0.72, 0.45), "fill": (0.80, 0.86, 1.0)}
    for i, (x, y, z, kind, ev, rad, sh) in enumerate(J["lights"]):
        a = eas.spawn_actor_from_class(unreal.PointLight, V(x, y, z), R(0, 0, 0))
        a.set_actor_label("Lamp_%s_%d" % (kind, i))
        a.set_folder_path("Lights")
        c = a.get_component_by_class(unreal.PointLightComponent)
        c.set_editor_property("mobility", MOV)
        put(c, {"intensity_units": unreal.LightUnits.EV, "intensity": ev, "attenuation_radius": float(rad), "source_radius": 6.0 if kind != "fill" else 60.0, "specular_scale": 1.0 if kind != "fill" else 0.0, "cast_shadows": sh, "volumetric_scattering_intensity": 1.6 if kind != "fill" else 0.4, "max_draw_distance": 5200.0, "max_distance_fade_range": 1000.0})
        c.set_light_color(unreal.LinearColor(*COL[kind], 1.0))
    for i, (x, y, z) in enumerate(J["shafts"]):                      # pale daylight through a hole in the roof
        a = eas.spawn_actor_from_class(unreal.SpotLight, V(x, y, z), R(0, -86, 20))
        a.set_actor_label("Shaft_%d" % i)
        a.set_folder_path("Lights")
        c = a.get_component_by_class(unreal.SpotLightComponent)
        c.set_editor_property("mobility", MOV)
        put(c, {"intensity_units": unreal.LightUnits.EV, "intensity": 12.5, "attenuation_radius": 1600.0, "outer_cone_angle": 21.0, "inner_cone_angle": 9.0, "source_radius": 25.0, "cast_shadows": True, "volumetric_scattering_intensity": 5.0})
        c.set_light_color(unreal.LinearColor(0.62, 0.80, 1.0, 1.0))
    a = eas.spawn_actor_from_object(unreal.PostProcessVolume.static_class(), V(0, 0, 0), R(0, 0, 0))
    a.set_editor_property("settings", pp)
    a.set_editor_property("unbound", True)
    a = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 0), R(0, 0, 0))
    put(a.get_component_by_class(unreal.ExponentialHeightFogComponent), fog)
    if sky:
        a = eas.spawn_actor_from_class(unreal.SkyLight, V(0, 0, 300), R(0, 0, 0))
        c = a.get_component_by_class(unreal.SkyLightComponent)
        c.set_editor_property("mobility", MOV)
        put(c, sky)
    s = J["start"]
    eas.spawn_actor_from_class(unreal.PlayerStart, V(s[0], s[1], s[2] + 20), R(0, 0, 60)).set_actor_label("CB_PlayerStart")
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), V(0, 100, 350), R(0, 0, 0))
    nav.set_actor_scale3d(V(66, 60, 6))
    nav.set_actor_label("CB_NavBounds")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    err = []
    for x, y, z in J["floor"]:
        h = unreal.SystemLibrary.line_trace_single(world, V(x, y, 200), V(x, y, -300), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h else None
        err.append(round(t[5].z - z) if t and t[0] else 9999)
    w("floor against plan (cm): %s" % sorted(err))
    les.save_current_level()
    w("saved, actors %d" % len(eas.get_all_level_actors()))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    build()
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
