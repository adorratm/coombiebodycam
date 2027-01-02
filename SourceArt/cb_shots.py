"""A37: play a map and take pictures from given places. Saved/cb_shots.txt: level path, then "x y yaw [console command;...]" per line (cm; the height is found by a trace).
-> Saved/cb_shots_out.txt with zombies seen, how far they came, frame time"""
import os
import time
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
GS = unreal.GameplayStatics
perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
perf.set_editor_property("bThrottleCPUWhenNotForeground", False)
L = [l.strip() for l in open(os.path.join(PROJECT, "Saved", "cb_shots.txt")) if l.strip()]
LEVEL, ROWS = L[0], [l.split(None, 3) for l in L[1:]]
INSIDE = "Derelict" in LEVEL or "L_Mine" in LEVEL
S = {"phase": 0, "mark": time.perf_counter(), "t0": time.perf_counter(), "i": 0, "log": [], "busy": False, "ft": [], "last": time.perf_counter()}


def out(m):
    S["log"].append("%.0f %s" % (time.perf_counter() - S["t0"], m))
    open(os.path.join(PROJECT, "Saved", "cb_shots_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(m):
    unreal.unregister_slate_post_tick_callback(handle)
    perf.set_editor_property("bThrottleCPUWhenNotForeground", True)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()
    out(m)


def go(p):
    S["phase"], S["mark"] = p, time.perf_counter()


def zombies(w):
    return [a for a in GS.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]


def tick(_):
    if S["busy"]:
        return
    S["busy"] = True
    now = time.perf_counter()
    el, dt = now - S["mark"], now - S["last"]
    S["last"] = now
    try:
        w = ues.get_game_world()
        if now - S["t0"] > 170 + 8 * len(ROWS):
            finish("timeout in phase %s" % S["phase"])
        elif S["phase"] == 0:
            les.editor_request_begin_play()
            go(1)
        elif S["phase"] == 1 and w and el > 8:
            cmd(w, "open %s?play=1?diff=0" % LEVEL)
            go(2)
        elif S["phase"] == 2 and w and el > 5 and GS.get_player_pawn(w, 0) and GS.get_time_seconds(w) > 20:
            p = GS.get_player_pawn(w, 0)
            l = p.get_actor_location()
            out("%s pawn %.0f %.0f %.0f" % (w.get_name(), l.x, l.y, l.z))
            for z in zombies(w)[:12]:
                q = z.get_actor_location()
                out("  zombie %.0f %.0f %.0f, %.0f m away, speed %.0f" % (q.x, q.y, q.z, z.get_distance_to(p) / 100, z.get_velocity().length()))
            cmd(w, "cb.world.Bounds 0")                          # jumps about: the map edge would bring the player back
            cmd(w, "HighResShot 1920x1080")
            go(3)
        elif S["phase"] == 3 and w and el > 1.5:
            for z in zombies(w):
                z.destroy_actor()
            r = ROWS[S["i"]]
            x, y, yaw = [float(q) for q in r[:3]]
            h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, 220 if INSIDE else 9000), unreal.Vector(x, y, -300 if INSIDE else -6000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
            t = h.to_tuple() if h else None
            GS.get_player_pawn(w, 0).set_actor_location(unreal.Vector(x, y, (t[5].z if t and t[0] else 0) + 95), False, True)
            GS.get_player_controller(w, 0).set_control_rotation(unreal.Rotator(0, -2, yaw))
            for c in (r[3].split(";") if len(r) > 3 else []):
                cmd(w, c)
            S["ft"] = []
            go(4)
        elif S["phase"] == 4 and w:
            for z in zombies(w):
                z.destroy_actor()
            if el > 2.0:
                S["ft"].append(dt)
            if el > 4.5:
                f = sorted(S["ft"])
                out("%s  %.1f ms" % (" ".join(ROWS[S["i"]][:3]), 1000 * f[len(f) // 2]))
                cmd(w, "HighResShot 1920x1080")
                S["i"] += 1
                go(3 if S["i"] < len(ROWS) else 5)
        elif S["phase"] == 5 and el > 3:
            cmd(w, "cb.world.Bounds 1")
            finish("DONE")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
