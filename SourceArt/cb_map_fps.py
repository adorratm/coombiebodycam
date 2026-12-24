"""A29: frame times at the start of a map, zombies on, turning on the spot. Level = first line of Saved/cb_tour.txt -> Saved/cb_map_fps_out.txt"""
import os
import time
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
    open(os.path.join(PROJECT, "Saved", "cb_map_fps_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(msg):
    out(msg)
    unreal.unregister_slate_post_tick_callback(handle)
    if perf:
        perf.set_editor_property(PROP, old_throttle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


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
        elif S["phase"] == 2 and w and el > 25:
            S["phase"], S["last"], S["ft"], S["t0"], S["part"] = 3, time.perf_counter(), [], time.perf_counter(), 0
        elif S["phase"] == 3 and w:
            n = time.perf_counter()
            S["ft"].append(n - S["last"])
            S["last"] = n
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pc.set_control_rotation(unreal.Rotator(0, -3, (n - S["t0"]) * 18.0))
            if n - S["t0"] > 20 * (S["part"] + 1):
                f = sorted(S["ft"])
                zs = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]
                out("%s part %d: avg %.0f fps, 99%% %.0f ms, worst %.0f ms, over 100 ms: %d, zombies %d, nav building %s, screen %s" % (
                    w.get_name(), S["part"], len(f) / sum(f), f[int(len(f) * 0.99)] * 1000, f[-1] * 1000, sum(x > 0.1 for x in f), len(zs),
                    unreal.NavigationSystemV1.is_navigation_being_built(w), unreal.WidgetLayoutLibrary.get_viewport_size(w)))
                S["part"], S["ft"] = S["part"] + 1, []
                if S["part"] >= 2:
                    finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
