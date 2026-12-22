"""A26.5 check: walk the player up real staircases in PIE (needs Saved/cb_walks.json from cb_probe_interior2).
Editor job: py:cb_walk_stairs.py -> Saved/cb_walk_stairs.txt"""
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
MAP = "/Game/CB/Maps/" + (open(os.path.join(PROJECT, "Saved", "cb_shot_map.txt")).read().strip() if os.path.exists(os.path.join(PROJECT, "Saved", "cb_shot_map.txt")) else "L_City")
import json
WALKS = json.load(open(os.path.join(PROJECT, "Saved", "cb_walks.json")))
WALKS = sorted(WALKS, key=lambda q: -q["floors"])[:3] + WALKS[:3]
LEGS = [(q, f) for q in WALKS for f in range(min(q["floors"] - 1, 3))]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_walk_stairs.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 400:
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open %s?play=1?diff=0" % MAP)
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] in (2, 3) and w:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            q, f = LEGS[S["i"]]
            if S["phase"] == 2 and el > (12 if S["i"] == 0 else 0.1) and pawn:
                z = q["base"] + (f * 310.0 - (22.0 if f else 0.0)) + 97.0
                pawn.set_actor_location(unreal.Vector(q["n"][0], q["n"][1], z), False, True)
                S["in"] = False
                S["z0"], S["top"], S["hit"] = z, z, None
                S["phase"], S["mark"] = 3, S["t"]
            elif S["phase"] == 3 and pawn:
                l = pawn.get_actor_location()
                S["top"] = max(S["top"], l.z)
                if not S["in"]:  # from the room onto the landing
                    v = unreal.Vector(q["a"][0] - l.x, q["a"][1] - l.y, 0.0)
                    if v.length() < 25.0 or el > 3.0:
                        S["in"], S["mark"], S["entry"] = True, S["t"], v.length()
                    else:
                        pawn.add_movement_input(unreal.Vector(v.x / v.length(), v.y / v.length(), 0.0), 1.0, True)
                    S["busy"] = False
                    return
                d = unreal.Vector(q["e"][0] - q["a"][0], q["e"][1] - q["a"][1], 0.0)
                n = d.length()
                left = ((q["e"][0] - l.x) * d.x + (q["e"][1] - l.y) * d.y) / n
                if pc:
                    pc.set_control_rotation(unreal.MathLibrary.make_rot_from_x(d))
                if el > 0.6 and left > 10.0:
                    pawn.add_movement_input(unreal.Vector(d.x / n, d.y / n, 0.0), 1.0, True)
                if left <= 10.0 or el > 7.0:
                    want = 288.0 if f == 0 else 310.0
                    out("bld %s %dfl flight %d: climbed %.0f / %.0f cm, %.0f cm left, %.1f s -> %s" % (q["b"], q["floors"], f, l.z - S["z0"], want, left, el, ("entry %.0f " % S["entry"]) + "OK" if l.z - S["z0"] > want - 25 else ("entry %.0f " % S["entry"]) + "STUCK"))
                    if S["i"] == 1:
                        cmd(w, "HighResShot 1920x1080")
                    S["i"] += 1
                    S["phase"], S["mark"] = 2, S["t"]
                    if S["i"] >= len(LEGS):
                        finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
