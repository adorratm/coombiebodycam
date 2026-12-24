"""A28: play the Derelict Corridor map: zombies on the nav mesh? shots from several corners. -> Saved/cb_derelict_shots.txt"""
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
SPOTS = [(7700, 0, 20), (10200, 2000, -150), (8960, 1000, 180), (2560, -2000, -90), (1100, -3500, 30), (3500, -2100, 200), (10250, -6144, 20), (12200, -4700, -140), (10240, -4500, -90), (3700, -1000, 0), (2560, -1000, -90), (7848, -6168, 0)]  # x, y, yaw
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_derelict_shots.txt"), "w").write("\n".join(S["log"]))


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
            cmd(w, "open /Game/CB/Maps/L_Derelict?play=1?diff=0")
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and w and el > 25:
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            zs = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]
            out("map %s pawn %s zombies %d" % (w.get_name(), pawn.get_actor_location() if pawn else None, len(zs)))
            for z in zs[:12]:
                l = z.get_actor_location()
                out("  zombie %.0f %.0f %.0f speed %.0f" % (l.x, l.y, l.z, z.get_velocity().length()))
            for a in zs:
                a.destroy_actor()
            S["phase"], S["mark"] = 3, S["t"]
        elif S["phase"] == 3 and w:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            p = SPOTS[S["i"]]
            if not S.get("aim"):
                S["aim"] = True
                if p:
                    pawn.set_actor_location(unreal.Vector(p[0], p[1], 130), False, True)
                    pc.set_control_rotation(unreal.Rotator(0, -4, p[2]))
            if el > 3.5 and not S.get("shot"):
                S["shot"] = True
                cmd(w, "HighResShot 1920x1080")
                out("shot %s at %s" % (p, pawn.get_actor_location()))
            if el > 5.5:
                S["i"] += 1
                S["mark"], S["shot"], S["aim"] = S["t"], False, False
                if S["i"] >= len(SPOTS):
                    finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
