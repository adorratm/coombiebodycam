"""A28: play the Derelict Corridor map: zombies on the nav mesh? shots from several corners. -> Saved/cb_derelict_zombies.txt"""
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
SPOTS = [None, (6500, -1000, 0), (8700, -1000, 180), (10240, -1700, -90), (9900, -2900, 90), (9000, -3600, 180), (8900, -2300, 0)]  # x, y, yaw
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_derelict_zombies.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 120:
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open /Game/DerelictCorridor/Maps/DerelictCorridor?play=1?diff=0")
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and w and el > 8:
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pawn.set_actor_location(unreal.Vector(10240, -1700, 130), False, True)
            S["phase"], S["mark"], S["n"] = 3, S["t"], 0
        elif S["phase"] == 3 and w:
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            here = pawn.get_actor_location()
            zs = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]
            zs.sort(key=lambda a: a.get_distance_to(pawn))
            if zs:
                d = zs[0].get_actor_location() - here
                pc.set_control_rotation(unreal.Rotator(0, -4, unreal.MathLibrary.conv_vector_to_rotator(d).yaw))
            if el > 2.5:
                S["mark"] = S["t"]
                S["n"] += 1
                out("zombies " + ", ".join("%.0f cm %.0f/s z%.0f" % (z.get_distance_to(pawn), z.get_velocity().length(), z.get_actor_location().z) for z in zs[:8]))
                if zs and zs[0].get_distance_to(pawn) < 900:
                    cmd(w, "HighResShot 1920x1080")
                    S["i"] += 1
                if S["i"] >= 4 or S["n"] > 22:
                    finish("done, shots %d" % S["i"])
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
