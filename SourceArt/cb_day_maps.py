"""A27: one daylight shot from the spawn point of every map. Editor job: py:cb_day_maps.py -> Saved/cb_day_maps_log.txt + Screenshots"""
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
_sel = os.path.join(PROJECT, "Saved", "cb_day_maps.txt")  # optional subset, comma separated
NAMES = (open(_sel).read().strip().split(",") if os.path.exists(_sel) else
         ["Airport", "Campus", "Canyon", "Desert", "Forest", "Fortress", "Harbor", "Highway", "Hospital", "Industrial",
          "Lab", "Lunapark", "Mall", "Maze", "Military", "River", "Snow", "Village", "Volcano"])
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_day_maps_log.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 60 + 45 * len(NAMES):
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > (6 if S["i"] == 0 else 1):
            cmd(w, "open /Game/CB/Maps/L_%s?play=1?diff=0" % NAMES[S["i"]])
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and w and el > 12:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.load_class(None, "/Script/coombiebodycam.CBAtmosphere")):
                a.set_editor_property("TimeOfDay", 11.0)
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            if pawn and pc and el > 13 and not S.get("aim"):
                S["aim"] = True
                pc.set_control_rotation(unreal.Rotator(0, -3, pc.get_control_rotation().yaw))
            if el > 20 and not S.get("shot"):
                S["shot"] = True
                cmd(w, "HighResShot 1920x1080")
                out("%s at %s" % (NAMES[S["i"]], pawn.get_actor_location() if pawn else None))
            if el > 23:
                S["i"] += 1
                S["phase"], S["mark"], S["shot"], S["aim"] = 1, S["t"], False, False
                if S["i"] >= len(NAMES):
                    finish("done")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
