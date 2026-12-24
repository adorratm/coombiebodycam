"""A29: our game mode + a nav mesh that is built in the editor and kept (it was rebuilt from nothing in every game).
Levels: Saved/cb_fix_maps_list.txt, one path per line -> Saved/cb_fix_maps_out.txt. Safe to run again."""
import collections
import os
import stat
import time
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


def unlock(path):
    """Fab copies some levels read-only: the editor then "saves" without writing. Only this level's own files."""
    rel = path[len("/Game/"):]
    files = [os.path.join(P, "Content", rel + ".umap")]
    for d in ("__ExternalActors__", "__ExternalObjects__"):
        for root, _, names in os.walk(os.path.join(P, "Content", d, rel)):
            files += [os.path.join(root, n) for n in names]
    n = 0
    for f in files:
        if os.path.exists(f) and not os.access(f, os.W_OK):
            os.chmod(f, stat.S_IREAD | stat.S_IWRITE)
            n += 1
    out("  %d files, %d were read-only" % (len(files), n))


def prepare(path):
    unlock(path)
    les.load_level(path)
    w = ues.get_editor_world()
    if path.split("/")[-1] != w.get_name():
        raise RuntimeError("wrong level %s" % w.get_name())
    ws = w.get_world_settings()
    ws.modify()
    out("%s: %s" % (w.get_name(), prop(ws, "default_game_mode", unreal.load_class(None, "/Script/coombiebodycam.CBGameMode"))))
    unreal.SystemLibrary.execute_console_command(w, "cb.wp.Static")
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
    F["tries"] = 0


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
        elif F["phase"] == 1 and el > 20:
            w = ues.get_editor_world()
            busy = unreal.NavigationSystemV1.is_navigation_being_built(w)
            st = [a.get_actor_location() for a in eas.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
            r = [unreal.NavigationSystemV1.get_random_reachable_point_in_radius(w, s - unreal.Vector(0, 0, 90), 6000.0) for s in st]
            good = bool(r) and r[0] is not None and not busy and F["tries"] > 0
            if good or F["tries"] >= 6:
                out("  nav after %d tries: busy %s reach %s" % (F["tries"], busy, r))
                f = os.path.join(P, "Content", LEVELS[F["i"]][len("/Game/"):] + ".umap")
                unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
                age = time.time() - os.path.getmtime(f)
                out("  %s, file written %.0f s ago, %.1f MB" % ("saved" if age < 90 else "NOT SAVED", age, os.path.getsize(f) / 1e6))
                F["i"], F["phase"] = F["i"] + 1, 0
            else:
                if not busy:
                    unreal.SystemLibrary.execute_console_command(w, "RebuildNavigation")      # refused while assets still compile: ask again
                    F["tries"] += 1
                F["mark"] = F["t"]
    except Exception:  # noqa
        out("FAILED " + traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(h)
    F["busy"] = False


if les.is_in_play_in_editor():
    out("FAILED the game is running")
else:
    h = unreal.register_slate_post_tick_callback(tick)
