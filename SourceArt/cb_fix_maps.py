"""A29: our game mode + a nav mesh that is built in the editor and kept (it was rebuilt from nothing in every game).
Levels: Saved/cb_fix_maps_list.txt, one path per line -> Saved/cb_fix_maps_out.txt. Safe to run again."""
import collections
import os
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = [l.strip() for l in open(os.path.join(P, "Saved", "cb_fix_maps_list.txt")) if l.strip()]
F = {"t": 0.0, "i": 0, "phase": 0, "mark": 0.0, "log": [], "busy": False}


def out(m):
    F["log"].append("%.0f %s" % (F["t"], m))
    open(os.path.join(P, "Saved", "cb_fix_maps_out.txt"), "w", encoding="utf-8").write("\n".join(F["log"]))


def prop(o, k, v):
    try:
        old = o.get_editor_property(k)
        o.set_editor_property(k, v)
        return "%s %s->%s" % (k, old, o.get_editor_property(k))
    except Exception as ex:  # noqa
        return "%s: %s" % (k, str(ex)[:90])


def prepare(path):
    les.load_level(path)
    w = ues.get_editor_world()
    if path.split("/")[-1] != w.get_name():
        raise RuntimeError("wrong level %s" % w.get_name())
    ws = w.get_world_settings()
    ws.modify()
    out("%s: %s" % (w.get_name(), prop(ws, "default_game_mode", unreal.load_class(None, "/Script/coombiebodycam.CBGameMode"))))
    acts = eas.get_all_level_actors()
    if "MedievalVillage" in path:
        for a in acts:
            for c in a.get_components_by_class(unreal.ExponentialHeightFogComponent):
                out("  fog: " + prop(c, "volumetric_fog_emissive", unreal.LinearColor(0, 0, 0, 0)))
        cnt = collections.Counter()
        for a in acts:
            for c in a.get_components_by_class(unreal.LocalLightComponent):
                cnt[(a.get_class().get_name(), type(c).__name__, str(c.get_editor_property("intensity_units")).split(".")[-1][:12], round(c.get_editor_property("intensity"), 1))] += 1
        out("  local lights %s" % cnt.most_common(12))
        for a in acts:
            if a.get_actor_label() == "CB_NavBounds":
                a.set_actor_scale3d(unreal.Vector(80, 80, 25))      # 160 m around the houses; 300 m never finished building
    navs = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
    if not navs:
        navs = list(unreal.GameplayStatics.get_all_actors_of_class(w, unreal.RecastNavMesh))
    for n in navs:
        n.modify()
        out("  nav %s: %s" % (n.get_name(), "; ".join(prop(n, k, v) for k, v in (
            ("fixed_tile_pool_size", True), ("tile_pool_size", 4096), ("tile_size_uu", 2000.0), ("is_world_partitioned", False)))))
        out("  runtime %s" % [str(n.get_editor_property(k)) for k in ("runtime_generation",)])
    out("  navs %d" % len(navs))
    unreal.SystemLibrary.execute_console_command(w, "RebuildNavigation")


def tick(dt):
    if F["busy"]:
        return
    F["busy"] = True
    try:
        F["t"] += min(dt, 5.0)
        el = F["t"] - F["mark"]
        if F["phase"] == 0:
            if F["i"] >= len(LEVELS):
                les.load_level("/Game/CB/Maps/L_City")
                out("DONE")
                unreal.unregister_slate_post_tick_callback(h)
            else:
                prepare(LEVELS[F["i"]])
                F["phase"], F["mark"] = 1, F["t"]
        elif F["phase"] == 1 and el > 4:
            w = ues.get_editor_world()
            busy = unreal.NavigationSystemV1.is_navigation_being_built(w)
            if not busy or el > 400:
                st = [a.get_actor_location() for a in eas.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
                r = [unreal.NavigationSystemV1.get_random_reachable_point_in_radius(w, s, 6000.0) for s in st]
                out("  built in %.0f s, still busy %s, start %s reaches %s" % (el, busy, st, r))
                unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
                out("  saved")
                F["i"], F["phase"] = F["i"] + 1, 0
    except Exception:  # noqa
        out("FAILED " + traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(h)
    F["busy"] = False


if les.is_in_play_in_editor():
    out("FAILED the game is running")
else:
    h = unreal.register_slate_post_tick_callback(tick)
