"""A29: walk through any map: Saved/cb_tour.txt says which level and where. -> Saved/cb_map_tour_out.txt + screenshots"""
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
# Saved/cb_tour.txt: first line the level path, then "x y z yaw [pitch]" per shot ("start" = where the game puts you)
_L = [l.strip() for l in open(os.path.join(PROJECT, "Saved", "cb_tour.txt")) if l.strip()]
LEVEL = _L[0]
SPOTS = [None if l == "start" else tuple(float(v) for v in l.split()) for l in _L[1:]]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_map_tour_out.txt"), "w").write("\n".join(S["log"]))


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
            cmd(w, "open %s?play=1?diff=0" % LEVEL)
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
                    pawn.set_actor_location(unreal.Vector(p[0], p[1], p[2]), False, True)
                    pc.set_control_rotation(unreal.Rotator(0, p[4] if len(p) > 4 else -4, p[3]))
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
