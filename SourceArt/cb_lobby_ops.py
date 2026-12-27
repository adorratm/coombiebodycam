"""A31: operators in the lobby. Saved/cb_lobby_ops.txt: "<operator> <gun> [console command;...]" per line -> Saved/cb_lobby_ops_out.txt + screenshots (one front, one after the stage turned)"""
import math
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
PROP = None
for _p in ("throttle_cpu_when_not_foreground", "bThrottleCPUWhenNotForeground"):
    try:
        old_throttle = perf.get_editor_property(_p)
        perf.set_editor_property(_p, False)
        PROP = _p
        break
    except Exception:  # noqa
        pass
ROWS = [l.strip().split(None, 2) for l in open(os.path.join(PROJECT, "Saved", "cb_lobby_ops.txt")) if l.strip()]
GS = unreal.GameplayStatics
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "mark": 0.0, "ft": []}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_lobby_ops_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(msg):
    if ues.get_game_world():
        cmd(ues.get_game_world(), 'cb.lobby.Op ""')
        cmd(ues.get_game_world(), 'cb.lobby.Gun ""')
        cmd(ues.get_game_world(), 'cb.lobby.Turn 999')
    unreal.unregister_slate_post_tick_callback(handle)
    if PROP:
        perf.set_editor_property(PROP, old_throttle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()
    out(msg)


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S["mark"]
        if S["t"] > 170 + 25 * len(ROWS):
            finish("timeout")
        elif S["phase"] == 0:
            les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 14:
            r = ROWS[S["i"]]
            cmd(w, "cb.lobby.Op " + r[0])
            cmd(w, "cb.lobby.Gun " + r[1])
            cmd(w, "cb.lobby.Turn 0")
            for c in (r[2].split(";") if len(r) > 2 else []):
                cmd(w, c)
            S["phase"], S["mark"], S["n"] = 2, S["t"], 0
        elif S["phase"] == 2 and w and el > 8 + 2.5 * S["n"]:
            cmd(w, "HighResShot 2560x1440")
            out("%s shot %d" % (" ".join(ROWS[S["i"]][:2]), S["n"]))
            S["n"] += 1
            S["turn"] = S["t"] + 0.7
            if S["n"] >= 3:
                S["i"] += 1
                S["phase"], S["mark"] = (3 if S["i"] >= len(ROWS) else 1), S["t"] - (0 if S["i"] >= len(ROWS) else 12)
        elif S["phase"] == 2 and w and S.get("turn") and S["t"] > S["turn"]:
            S["turn"] = None
            cmd(w, "cb.lobby.Turn %d" % (0, 50, -50)[S["n"] % 3])
        elif S["phase"] == 3 and el > 3:
            finish("DONE")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
