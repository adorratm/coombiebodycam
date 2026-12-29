"""A38: builds a level from a list of pieces made offline (make_wards.py). Saved/cb_scatter.txt = json files in Saved/Scatter, one per line.
Exposure and fog come from the level named in the file. Editor job: py:cb_build_scatter.py -> Saved/cb_build_scatter.txt"""
import json
import os
import time
import traceback
import unreal

P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
V, R, T = unreal.Vector, unreal.Rotator, unreal.Transform
T0, out = time.time(), []
MOV = unreal.ComponentMobility.MOVABLE
CLS = {"RectLightComponent": unreal.RectLight, "SpotLightComponent": unreal.SpotLight, "PointLightComponent": unreal.PointLight}


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_build_scatter.txt"), "w", encoding="utf-8").write("\n".join(out))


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


def air(like):
    les.load_level(like)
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


def tf(t):
    return T(V(*t[:3]), R(t[5], t[3], t[4]), V(*t[6:9]))


def build(name):
    J = json.load(open(os.path.join(P, "Saved", "Scatter", name)))
    pp, fog, sky = air(J["like"])
    if pp is None:
        raise RuntimeError("no exposure found in " + J["like"])
    if unreal.EditorAssetLibrary.does_asset_exist(J["dst"]):
        les.load_level(J["dst"])
        eas.destroy_actors([a for a in eas.get_all_level_actors() if not isinstance(a, (unreal.WorldSettings, unreal.Brush)) or isinstance(a, unreal.Volume)])
    else:
        les.new_level(J["dst"], False)
    MT = {}
    n = comps = 0
    hold = {}
    for mesh, mats, sh, solid, rows in J["inst"]:
        m = unreal.load_asset(mesh)
        if not m:
            w("missing " + mesh)
            continue
        cells = {}
        nan = sme.get_nanite_settings(m).enabled
        for t in rows:
            cells.setdefault("" if nan else (int(t[0] // 2048), int(t[1] // 2048)), []).append(tf(t))
        for ts in cells.values():
            k = "Solid" if solid else "Loose"
            if k not in hold or hold[k][1] >= 150:
                a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), R(0, 0, 0))
                a.set_actor_label("%s_%d" % (k, comps))
                a.set_mobility(unreal.ComponentMobility.STATIC)
                hold[k] = [a, 0]
            hold[k][1] += 1
            root = sds.k2_gather_subobject_data_for_instance(hold[k][0])[0]
            h, _ = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.InstancedStaticMeshComponent, blueprint_context=None))
            c = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
            c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
            c.set_editor_property("static_mesh", m)
            for i, q in enumerate(mats or []):
                if q:
                    if q not in MT:
                        MT[q] = unreal.load_asset(q)
                    if MT[q]:
                        c.set_material(i, MT[q])
            c.set_editor_property("cast_shadow", sh)
            c.set_collision_profile_name("BlockAll" if solid else "NoCollision")
            c.add_instances(ts, False, True, False)
            comps += 1
            n += len(ts)
    w("%d pieces in %d components" % (n, comps))
    for mt, t, size, order in J["decals"]:
        if mt not in MT:
            MT[mt] = unreal.load_asset(mt)
        a = eas.spawn_actor_from_class(unreal.DecalActor, V(*t[:3]), R(t[5], t[3], t[4]))
        a.set_actor_transform(tf(t), False, True)
        a.set_folder_path("Decals")
        c = a.get_component_by_class(unreal.DecalComponent)
        c.set_decal_material(MT[mt])
        put(c, {"decal_size": V(*size), "sort_order": order, "fade_screen_size": 0.02})
    for i, (k, t, p, col) in enumerate(J["lights"]):
        a = eas.spawn_actor_from_class(CLS[k], V(*t[:3]), R(t[5], t[3], t[4]))
        a.set_actor_label("Lamp_%d" % i)
        a.set_folder_path("Lights")
        c = a.get_component_by_class(unreal.LightComponent)
        c.set_editor_property("mobility", MOV)
        c.set_editor_property("intensity_units", unreal.LightUnits.EV)
        put(c, p)
        put(c, {"max_draw_distance": 4600.0, "max_distance_fade_range": 900.0})
        c.set_light_color(unreal.LinearColor((col[0] / 255.0) ** 2.2, (col[1] / 255.0) ** 2.2, (col[2] / 255.0) ** 2.2, 1.0))
    w("%d decals %d lights" % (len(J["decals"]), len(J["lights"])))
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
    eas.spawn_actor_from_class(unreal.PlayerStart, V(*s[:3]), R(0, 0, s[3])).set_actor_label("CB_PlayerStart")
    b = J["nav"]
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), V(*b[:3]), R(0, 0, 0))
    nav.set_actor_scale3d(V(*b[3:]))
    nav.set_actor_label("CB_NavBounds")
    les.save_current_level()
    w("saved %s, actors %d" % (J["dst"], len(eas.get_all_level_actors())))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    for f in open(os.path.join(P, "Saved", "cb_scatter.txt")).read().split():
        w("--- " + f)
        build(f)
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
