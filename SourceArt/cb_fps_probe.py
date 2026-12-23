"""A27: what costs frame rate, day against night, one feature at a time. Editor job: py:cb_fps_probe.py -> Saved/cb_fps_probe.txt"""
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
STEPS = [  # (label, hour, console commands)
    ("day", 11.0, []), ("night", 1.0, []), ("day again", 11.0, []),
    ("day no vol fog", 11.0, ["r.VolumetricFog 0"]), ("day vol fog back", 11.0, ["r.VolumetricFog 1"]),
    ("day no HWRT", 11.0, ["r.Lumen.HardwareRayTracing 0"]), ("day HWRT back", 11.0, ["r.Lumen.HardwareRayTracing 1"]),
    ("day no VSM", 11.0, ["r.Shadow.Virtual.Enable 0"]), ("day VSM back", 11.0, ["r.Shadow.Virtual.Enable 1"]),
    ("day no rt sky", 11.0, ["r.SkyLight.RealTimeReflectionCapture 0"]), ("day end", 11.0, ["r.SkyLight.RealTimeReflectionCapture 1"]),
]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_fps_probe.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 200:
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open %s?play=1?diff=0" % MAP)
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
                label, hour, cmds = STEPS[S["i"]]
                pawn.set_actor_location(unreal.Vector(0, 930, 95), False, True)
                pc.set_control_rotation(unreal.Rotator(0, -4, 90))
                for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.load_class(None, "/Script/coombiebodycam.CBAtmosphere")):
                    a.set_editor_property("TimeOfDay", hour)
                if S["dts"] is None:
                    S["dts"] = []
                    for c in cmds:
                        cmd(w, c)
                if el > 5:
                    S["dts"].append(dt)
                if el > 9:
                    out("%-18s %.0f fps" % (label, len(S["dts"]) / sum(S["dts"])))
                    S["i"] += 1
                    S["mark"], S["dts"] = S["t"], None
                    if S["i"] >= len(STEPS):
                        finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
