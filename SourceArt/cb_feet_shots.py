"""A27 check: a daylight shot and a zombie's feet on the road. Editor job: py:cb_feet_shots.py -> Saved/cb_feet_shots.txt"""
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
    open(os.path.join(PROJECT, "Saved", "cb_feet_shots.txt"), "w").write("\n".join(S["log"]))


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
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open %s?play=1?diff=0" % MAP)
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] >= 2 and w:
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            zs = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]
            if S["phase"] == 2 and pawn and el > 12 and not S.get("day"):
                S["day"] = True
                pawn.set_actor_location(unreal.Vector(0, 930, 95), False, True)
                pc.set_control_rotation(unreal.Rotator(0, -4, 40))
                cmd(w, "HighResShot 1920x1080")
            if S["phase"] == 2 and pawn and el > 16 and zs:
                S["z"] = zs[0]
                for a in zs[1:]:
                    a.destroy_actor()
                # a road: the first merged patch centre line is not known, so use the crossing next to the plaza
                S["at"] = pawn.get_actor_location()
                S["phase"], S["mark"] = 3, S["t"]
                pawn.set_actor_location(unreal.Vector(-3300, 0, 95), False, True)
                S["z"].set_actor_location(unreal.Vector(-3000, 0, 100), False, True)
            elif S["phase"] == 3:
                for a in zs:
                    if a != S["z"]:
                        a.destroy_actor()
                z = S["z"]
                l, p = z.get_actor_location(), pawn.get_actor_location()
                pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(p + unreal.Vector(0, 0, 60), l - unreal.Vector(0, 0, 60)))
                if el > 0.9 and not S.get("shot"):
                    S["shot"] = True
                    cmd(w, "HighResShot 1920x1080")
                    for b in ("LeftToeBase", "RightToeBase", "LeftFoot", "RightFoot"):
                        out("%s z %.1f" % (b, z.mesh.get_socket_location(b).z))
                    out("zombie %s capsule bottom %.1f | player %s" % (l, l.z - z.capsule_component.get_scaled_capsule_half_height(), p))
                    for a in unreal.GameplayStatics.get_all_actors_with_tag(w, "cb_seated"):
                        o, e = a.get_actor_bounds(False)
                        out("road mesh %s z %.1f..%.1f" % (a.get_actor_label(), o.z - e.z, o.z + e.z))
                elif el > 5:
                    finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
