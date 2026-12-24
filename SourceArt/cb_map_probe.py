"""A29: what lights a map in game, and do zombies come? Level = first line of Saved/cb_tour.txt -> Saved/cb_map_probe_out.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
perf, old_throttle, perf_msg = None, None, "ok"
for prop in ("throttle_cpu_when_not_foreground", "bThrottleCPUWhenNotForeground"):
    try:
        perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
        old_throttle = perf.get_editor_property(prop)
        perf.set_editor_property(prop, False)
        PROP = prop
        break
    except Exception as ex:  # noqa
        perf, perf_msg = None, str(ex)
MAP = "/Game/CB/Maps/L_City"
# Saved/cb_tour.txt: first line the level path, then "x y z yaw [pitch]" per shot ("start" = where the game puts you)
_L = [l.strip() for l in open(os.path.join(PROJECT, "Saved", "cb_tour.txt")) if l.strip()]
LEVEL = _L[0]
SPOTS = [None if l == "start" else tuple(float(v) for v in l.split()) for l in _L[1:]]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_map_probe_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(msg):
    out(msg)
    unreal.unregister_slate_post_tick_callback(handle)
    if perf:
        perf.set_editor_property(PROP, old_throttle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def probe(w):
    GS = unreal.GameplayStatics
    gm = GS.get_game_mode(w)
    out("game mode %s pawn %s atmosphere %s" % (gm.get_class().get_path_name() if gm else None, GS.get_player_pawn(w, 0).get_class().get_name(), [a.get_name() for a in GS.get_all_actors_of_class(w, unreal.load_class(None, "/Script/coombiebodycam.CBAtmosphere"))]))
    for cls in (unreal.DirectionalLight, unreal.SkyLight):
        for a in GS.get_all_actors_of_class(w, cls):
            c = a.get_component_by_class(unreal.LightComponentBase)
            out("%s %s int %.2f vis %s hidden %s rot %s mob %s" % (a.get_class().get_name(), a.get_name(), c.get_editor_property("intensity"), c.is_visible(), a.get_editor_property("hidden"), a.get_actor_rotation(), c.get_editor_property("mobility")))
    for a in GS.get_all_actors_of_class(w, unreal.Actor):
        n = a.get_class().get_name()
        if n not in ("DirectionalLight", "SkyLight") and a.get_components_by_class(unreal.DirectionalLightComponent) + a.get_components_by_class(unreal.SkyLightComponent):
            out("extra light in %s: %s" % (a.get_name(), [(c.get_name(), c.get_editor_property("intensity"), c.is_visible()) for c in a.get_components_by_class(unreal.LightComponentBase)]))
        for c in a.get_components_by_class(unreal.ExponentialHeightFogComponent):
            out("fog %s vis %s: %s" % (a.get_name(), c.is_visible(), {k: str(getattr(c, k, None))[-70:] for k in ("fog_density", "fog_height_falloff", "fog_max_opacity", "fog_inscattering_luminance", "directional_inscattering_luminance", "volumetric_fog_emissive")}))
        if "Atmosphere" in n or "Cloud" in n or "HDRI" in n:
            out("sky actor %s hidden %s" % (a.get_name(), a.get_editor_property("hidden")))
    def pp(tag, s):
        ks = [k for k in dir(s) if k.startswith("override_") and s.get_editor_property(k) is True]
        out("PP %s: %s" % (tag, {k[9:]: str(s.get_editor_property(k[9:]))[:60] for k in ks if any(q in k for q in ("exposure", "bloom_int", "camera", "tint", "gain", "gamma", "film", "local", "color_offset"))}))
    for a in GS.get_all_actors_of_class(w, unreal.PostProcessVolume):
        out("volume %s pri %s w %s on %s unbound %s" % (a.get_name(), a.get_editor_property("priority"), a.get_editor_property("blend_weight"), a.get_editor_property("enabled"), a.get_editor_property("unbound")))
        pp(a.get_name(), a.settings)
    for c in GS.get_player_pawn(w, 0).get_components_by_class(unreal.CameraComponent):
        out("camera %s weight %s" % (c.get_name(), c.get_editor_property("post_process_blend_weight")))
        pp(c.get_name(), c.get_editor_property("post_process_settings"))
    for v in ("r.EyeAdaptationQuality", "r.EyeAdaptation.ExposureCompensation", "r.ExposureOffset", "r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange", "r.UsePreExposure"):
        out("%s = %s" % (v, unreal.SystemLibrary.get_console_variable_float_value(v)))


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S.get("mark", 0.0)
        if S["t"] > 175:
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open %s?play=1?diff=0" % LEVEL)
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and w and el > 12:
            probe(w)
            S["phase"], S["mark"], S["next"] = 3, S["t"], 0.0
        elif S["phase"] == 3 and w:
            if el > S["next"]:
                S["next"] += 8.0
                pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
                p = pawn.get_actor_location()
                zs = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]
                out("game %.0f zombies %d %s" % (unreal.GameplayStatics.get_time_seconds(w), len(zs), ["%.0fm v%.0f" % (z.get_actor_location().distance(p) / 100, z.get_velocity().length()) for z in zs[:8]]))
                nav = unreal.NavigationSystemV1.get_navigation_system(w)
                r = unreal.NavigationSystemV1.get_random_reachable_point_in_radius(w, p, 6000.0)
                out("  nav %s building %s reach %s" % (nav is not None, unreal.NavigationSystemV1.is_navigation_being_built(w), r))
            if el > 60:
                finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
