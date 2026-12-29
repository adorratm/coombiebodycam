"""A26 check: one in-game shot of the objective prop per game mode. Editor job: py:cb_mode_shots.py
-> Saved/cb_mode_shots.txt + Saved/Screenshots/WindowsEditor"""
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
_map = os.path.join(PROJECT, "Saved", "cb_shot_map.txt")  # optional other map
MAP = open(_map).read().strip() if os.path.exists(_map) else "/Game/CB/Maps/L_City"
_sel = os.path.join(PROJECT, "Saved", "cb_shot_modes.txt")  # optional subset, comma separated
MODES = tuple(open(_sel).read().strip().split(",")) if os.path.exists(_sel) else ("convoy", "nests", "rescue", "evac", "supply", "delivery")
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_mode_shots.txt"), "w").write("\n".join(S["log"]))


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
            cmd(w, "open %s?play=1?diff=0?mode=%s" % (MAP, MODES[S["i"]]))
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] in (2, 3) and w:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            if S["phase"] == 2 and el > 14 and pawn:
                props = [a for a in unreal.GameplayStatics.get_all_actors_with_tag(w, "cb_objective")]
                if not props:
                    out("%s: no objective prop" % MODES[S["i"]])
                else:
                    o, ext = props[0].get_actor_bounds(False)
                    d = max(260.0, max(ext.x, ext.y) * 2.0 + 120.0)
                    pawn.set_actor_location(unreal.Vector(o.x - d, o.y, o.z - ext.z + 100.0), False, True)
                    S["aim"] = o
                    out("%s: %d props, first bounds %.0f x %.0f x %.0f base z %.0f" % (MODES[S["i"]], len(props), ext.x * 2, ext.y * 2, ext.z * 2, o.z - ext.z))
                S["phase"], S["mark"], S["shot"] = 3, S["t"], False
            elif S["phase"] == 3:
                if pc and pawn and S.get("aim"):
                    pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(pawn.get_actor_location() + unreal.Vector(0, 0, 60), S["aim"]))
                if el > 4 and not S["shot"]:
                    S["shot"] = True
                    cmd(w, "HighResShot 1920x1080")
                elif el > 8:
                    S["i"] += 1
                    S["phase"], S["mark"] = 1, S["t"]
                    if S["i"] >= len(MODES):
                        finish("DONE")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
