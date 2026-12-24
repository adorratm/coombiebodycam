"""A28: GPU cost in the Derelict Corridor per graphics preset (ProfileGPU, independent of the editor window throttle) + shots.
Editor job: py:cb_derelict_perf.py -> Saved/cb_derelict_perf.txt, timings in the editor log after CB_GPU"""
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
STEPS = [("p%d_%s" % (p, n), p, x, y, yaw) for p in (4, 3, 2, 1) for n, x, y, yaw in (("yellow", 10240, -1700, -90), ("green", 9000, -3600, 180))]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_derelict_perf.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 160:
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open /Game/DerelictCorridor/Maps/DerelictCorridor?play=1?diff=0" % MAP)
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] >= 2 and w:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            if S["phase"] == 2 and pawn and el > 14:
                S["phase"], S["mark"], S["dts"] = 3, S["t"], None
            elif S["phase"] == 3:
                label, preset, x, y, yaw = STEPS[S["i"]]
                pawn.set_actor_location(unreal.Vector(x, y, 130), False, True)
                pc.set_control_rotation(unreal.Rotator(0, -4, yaw))
                if S.get("pr") != preset:
                    S["pr"] = preset
                    cmd(w, "cb.gfx.Preset %d" % preset)
                if el > 6 and S["dts"] is None:
                    S["dts"] = []
                    unreal.log("CB_GPU ==== %s" % label)
                    cmd(w, "ProfileGPU")
                if False:
                    S["shot"] = True
                    cmd(w, "HighResShot 1920x1080")
                if el > 9:
                    out(label)
                    S["i"] += 1
                    S["mark"], S["dts"], S["shot"] = S["t"], None, False
                    if S["i"] >= len(STEPS):
                        finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
