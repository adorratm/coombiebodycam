"""A34: single zombie kinds walking at the player: speed and pictures. Saved/cb_kinds.txt = one kind per line -> Saved/cb_kinds_out.txt"""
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
ROWS = [l.strip().split(None, 2) for l in open(os.path.join(PROJECT, "Saved", "cb_kinds.txt")) if l.strip()]
GS = unreal.GameplayStatics
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "mark": 0.0, "ft": []}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_kinds_out.txt"), "w").write("\n".join(S["log"]))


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
        if S["t"] > 100 + 14 * len(ROWS):
            finish("timeout")
        elif S["phase"] == 0:
            les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 8:
            cmd(w, "open /Game/CB/Maps/L_City?play=1?diff=0")
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] >= 2 and w:
            p = GS.get_player_pawn(w, 0)
            zs = [a for a in GS.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]
            if S["phase"] == 2 and p and el > 14:
                S["phase"], S["mark"] = 3, S["t"]
            elif S["phase"] == 3:
                for z in zs:
                    z.destroy_actor()
                if el > 1.0:
                    p.set_actor_location(unreal.Vector(0, 930, 95), False, True)
                    GS.get_player_controller(w, 0).set_control_rotation(unreal.Rotator(0, -10, 0))
                    cmd(w, "cb.zombie.Put %s 1800" % ROWS[S["i"]][0])
                    S["v"], S["n"] = [], 0
                    S["phase"], S["mark"] = 4, S["t"]
            elif S["phase"] == 4:
                kind = [z for z in zs if z.get_distance_to(p) < 2600]
                for z in zs:
                    if z not in kind[:1]:
                        z.destroy_actor()
                if kind:
                    z = kind[0]
                    if el > 1.0:
                        S["v"].append(z.get_velocity().length())
                    d = z.get_distance_to(p)
                    if (d < 700 and S["n"] == 0) or (d < 430 and S["n"] == 1):
                        cmd(w, "HighResShot 1280x720")
                        S["n"] += 1
                if el > 9.0 or S["n"] > 1:
                    v = [q for q in S["v"] if q > 5] or [0]
                    out("%s mean speed %.0f cm/s, top %.0f, shots %d, after %.1f s" % (ROWS[S["i"]][0], sum(v) / len(v), max(v), S["n"], el))
                    S["i"] += 1
                    S["phase"], S["mark"] = (3 if S["i"] < len(ROWS) else 5), S["t"]
            elif S["phase"] == 5 and el > 2:
                finish("DONE")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
