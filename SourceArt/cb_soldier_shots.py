"""A27: the soldier in the lobby and his arms in first person. Editor job: py:cb_soldier_shots.py -> Saved/cb_soldier_shots.txt"""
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
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_soldier_shots.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 150:
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 12 + 6 * S.get("n", 0):  # the stage turns by itself: a few sides
            cmd(w, "HighResShot 1920x1080")
            S["n"] = S.get("n", 0) + 1
            out("lobby shot %d" % S["n"])
            if S["n"] >= 4:
                S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and w and el > 3:
            cmd(w, "open %s?play=1?diff=0" % MAP)
            S["phase"], S["mark"] = 3, S["t"]
        elif S["phase"] >= 3 and w:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            if S["phase"] == 3 and pawn and el > 14:
                pawn.set_actor_location(unreal.Vector(0, 930, 95), False, True)
                pc.set_control_rotation(unreal.Rotator(0, -4, 0))
                S["phase"], S["mark"] = 4, S["t"]
            elif S["phase"] == 4:
                what = ("CBWeapon pistol", "CBWeapon rifle", "CBWeapon smg", "CBWeapon sniper")
                if el > 0.2 and S.get("sent") != S["i"]:
                    S["sent"] = S["i"]
                    cmd(w, what[S["i"]])
                if el > 4:
                    cmd(w, "HighResShot 1920x1080")
                    out(what[S["i"]])
                    S["i"] += 1
                    S["mark"] = S["t"] + 1.0
                    if S["i"] >= len(what):
                        S["phase"], S["mark"] = 5, S["t"]
            elif S["phase"] == 5 and el > 4:
                finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
