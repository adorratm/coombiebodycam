"""A26 check: start Play In Editor, open a real run on the current map, take in-game shots in a few directions,
measure FPS, stop. Editor job: py:cb_play_shots.py -> Saved/cb_play_shots.txt + Saved/Screenshots/WindowsEditor"""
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
S = {"t": 0.0, "phase": 0, "i": 0, "dts": [], "log": [], "busy": False}
YAWS = (0.0, 90.0, 180.0, 270.0)


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_play_shots.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 260:
            finish("timeout in phase %d" % S["phase"])
        # keep the operator alive: no zombies until the last shot
        if S["phase"] in (2, 3) and w and S["i"] < len(YAWS) - 1:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
        if S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
            out("begin play requested (background throttle off: %s)" % (perf_msg if not perf else "yes"))
        elif S["phase"] == 1 and w and S["t"] - S["mark"] > 8:
            cmd(w, "open %s?play=1?diff=0" % MAP)
            S["phase"], S["mark"] = 2, S["t"]
            out("run opened from %s" % w.get_name())
        elif S["phase"] == 2 and w and S["t"] - S["mark"] > 25:  # let shaders / streaming settle
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            out("pawn %s at %s" % (pawn.get_class().get_name() if pawn else None, pawn.get_actor_location() if pawn else None))
            if pawn:  # what stands around the operator (finds untextured / odd meshes)
                for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
                    try:
                        dist = a.get_distance_to(pawn)
                        if dist > 1500 or a == pawn:
                            continue
                        for c in a.get_components_by_class(unreal.StaticMeshComponent):
                            m = c.static_mesh
                            if m and c.is_visible():
                                mt = c.get_material(0)
                                l = c.get_world_location()
                                out("NEAR %.0f %s | %s | %s | (%.0f %.0f %.0f)" % (dist, a.get_name(), m.get_name(), mt.get_name() if mt else None, l.x, l.y, l.z))
                    except Exception:  # noqa
                        pass
            S["phase"], S["mark"] = 3, S["t"]
        elif S["phase"] == 3 and w:
            el = S["t"] - S["mark"]
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            if pc:
                pc.set_control_rotation(unreal.Rotator(0.0, -2.0, YAWS[S["i"]]))
            if el < 4:
                S["dts"].append(dt)
            elif not S.get("shot"):
                S["shot"] = True
                cmd(w, "HighResShot 1920x1080")
            elif el > 9:
                S["shot"] = False
                d = sorted(S["dts"]); S["dts"] = []
                out("shot %d yaw %.0f  avg fps %.0f" % (S["i"], YAWS[S["i"]], len(d) / max(0.001, sum(d))))
                S["i"] += 1
                S["mark"] = S["t"]
                if S["i"] >= len(YAWS):
                    finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
