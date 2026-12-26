"""A31: one PIE session: lobby shots, then each map: start view, zombies gathered in front of the camera, frame times.
Optional Saved/cb_maps59.txt = level paths, one per line. -> Saved/cb_maps59_out.txt"""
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
LEVELS = ["/Game/CB/Maps/L_Derelict", "/Game/CB/Maps/L_Castle", "/Game/CB/Maps/L_FrostForest", "/Game/CB/Maps/L_Village"]
_f = os.path.join(PROJECT, "Saved", "cb_maps59.txt")
if os.path.exists(_f):
    LEVELS = [l.strip() for l in open(_f) if l.strip()]
GS = unreal.GameplayStatics
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "mark": 0.0, "ft": []}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_maps59_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(msg):
    unreal.unregister_slate_post_tick_callback(handle)
    if PROP:
        perf.set_editor_property(PROP, old_throttle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()
    out(msg)


def zombies(w):
    return [a for a in GS.get_all_actors_of_class(w, unreal.Character) if a.get_class().get_name() == "CBZombie"]


def go(p):
    S["phase"], S["mark"] = p, S["t"]


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S["mark"]
        p = S["phase"]
        if S["t"] > 1200:
            finish("timeout in phase %s" % p)
        elif p == 0:
            les.editor_request_begin_play()
            go(1)
        elif p == 1 and w and el > 25:
            cmd(w, "HighResShot 1920x1080")
            out("lobby")
            go(2)
        elif p == 2 and w and el > 3:
            cmd(w, "open %s?play=1?diff=0" % LEVELS[S["i"]])
            S["ft"] = []
            out("open " + LEVELS[S["i"]])
            go(3)
        elif p == 3 and w and el > 5 and GS.get_player_pawn(w, 0) and GS.get_time_seconds(w) > 22:
            cmd(w, "HighResShot 1920x1080")
            go(4)
        elif p == 4 and w:
            if el > 2:
                S["ft"].append(dt)
            if el > 20:
                f = sorted(S["ft"])
                pawn = GS.get_player_pawn(w, 0)
                zs = zombies(w)
                out("  fps avg %.0f  1%%low %.0f  worst %.0f ms  zombies %d %s" % (len(f) / sum(f), 1 / f[int(len(f) * .99)], f[-1] * 1000, len(zs), ["%.0fm" % (z.get_distance_to(pawn) / 100) for z in zs[:8]]))
                go(5)
        elif p == 5 and w:
            pc, pawn = GS.get_player_controller(w, 0), GS.get_player_pawn(w, 0)
            if not S.get("put"):
                S["put"] = True
                pc.set_control_rotation(unreal.Rotator(0, -4, pc.get_control_rotation().yaw))
                y = math.radians(pc.get_control_rotation().yaw)
                o = pawn.get_actor_location()
                for k, z in enumerate(zombies(w)[:5]):
                    a = y + (k - 2) * 0.28
                    d = 330 + 40 * (k % 2)
                    ok = z.set_actor_location(unreal.Vector(o.x + math.cos(a) * d, o.y + math.sin(a) * d, o.z + 5), False, True)
                    m = z.get_component_by_class(unreal.SkeletalMeshComponent)
                    out("  z%d %s %s" % (k, m.get_skeletal_mesh_asset().get_path_name(), [str(x.get_base_material().get_name()) for x in m.get_materials() if x][:3]))
            if el > 0.8:
                cmd(w, "HighResShot 1920x1080")
                S["put"] = False
                go(6)
        elif p == 6 and w and el > 2:
            S["i"] += 1
            if S["i"] >= len(LEVELS):
                finish("DONE")
            else:
                go(2)
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


out("throttle property %s" % PROP)
handle = unreal.register_slate_post_tick_callback(tick)
