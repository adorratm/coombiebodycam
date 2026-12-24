"""A29: light, exposure, start point and collision of the added packs' levels -> Saved/cb_scan_light.txt"""
import collections
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
out = []


def w(m):
    out.append(m)
    open(os.path.join(P, "Saved", "cb_scan_light.txt"), "w", encoding="utf-8").write("\n".join(out))


def g(o, n):
    try:
        return str(o.get_editor_property(n))[:70]
    except Exception:  # noqa
        return "-"


for m in ("/Game/MedCastle/Maps/MedievalCastle", "/Game/Scene_OldMine/Maps/Industrial_OldMine", "/Game/Frostscape/Maps/HemlockForest"):
    les.load_level(m)
    w("==== " + m)
    ws = ues.get_editor_world().get_world_settings()
    w("gamemode %s staticlight-off %s killz %s" % (g(ws, "default_game_mode"), g(ws, "force_no_precomputed_lighting"), g(ws, "kill_z")))
    n = collections.Counter()
    col = {}
    for a in eas.get_all_level_actors():
        cn = a.get_class().get_name()
        l = a.get_actor_location()
        if isinstance(a, unreal.PlayerStart):
            w("start %.0f %.0f %.0f yaw %.0f" % (l.x, l.y, l.z, a.get_actor_rotation().yaw))
        for c in a.get_components_by_class(unreal.LightComponentBase):
            k = c.get_class().get_name()
            n[k] += 1
            if n[k] <= 4:
                w("%s %s (%.0f %.0f %.0f) int %s units %s mob %s color %s temp %s/%s atten %s shadows %s" % (cn, k, l.x, l.y, l.z, g(c, "intensity"), g(c, "intensity_units"), g(c, "mobility"), g(c, "light_color")[-45:], g(c, "use_temperature"), g(c, "temperature"), g(c, "attenuation_radius"), g(c, "cast_shadows")))
        if isinstance(a, unreal.PostProcessVolume):
            s = a.settings
            w("PPV unbound %s " % a.unbound + " ".join("%s=%s/%s" % (k, g(s, k), g(s, "override_" + k)) for k in ("auto_exposure_method", "auto_exposure_bias", "auto_exposure_min_brightness", "auto_exposure_max_brightness", "dynamic_global_illumination_method")))
        if isinstance(a, unreal.ExponentialHeightFog):
            c = a.component
            w("fog dens %s falloff %s vol %s inscat %s" % (g(c, "fog_density"), g(c, "fog_height_falloff"), g(c, "enable_volumetric_fog"), g(c, "fog_inscattering_luminance")))
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            sm = c.static_mesh
            if sm:
                k = sm.get_name()
                if k not in col:
                    b = sm.get_bounding_box()
                    s = b.max - b.min
                    col[k] = [0, sme.get_simple_collision_count(sm), str(sme.get_collision_complexity(sm)).split(".")[-1][:22], str(c.get_collision_profile_name()), "%.0fx%.0fx%.0f" % (s.x, s.y, s.z), sm.get_editor_property("nanite_settings").enabled]
                col[k][0] += c.get_instance_count() if isinstance(c, unreal.InstancedStaticMeshComponent) else 1
    w("lights %s" % dict(n))
    bad = sorted([(k, v) for k, v in col.items() if v[1] == 0 and "COMPLEX_AS" not in v[2]], key=lambda x: -x[1][0])
    w("meshes %d nanite %d; without simple collision %d:" % (len(col), sum(1 for v in col.values() if v[5]), len(bad)))
    for k, v in bad[:45]:
        w("   %s %s" % (k, v))
w("DONE")
