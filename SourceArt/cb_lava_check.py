"""A43 check: stands in the first lava pool of L_WildVolcano and reads the health. Editor job: py:cb_lava_check.py -> Saved/cb_lava_check.txt"""
import json
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les, ues = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
POOL = json.load(open(os.path.join(P, "Saved", "Wilds", "volcano", "scatter.json")))["pools"][0]
S = {"t": 0.0, "k": 0, "log": []}


def done(m):
    S["log"].append(m)
    open(os.path.join(P, "Saved", "cb_lava_check.txt"), "w").write("\n".join(S["log"]))
    unreal.unregister_slate_post_tick_callback(handle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def tick(dt):
    S["t"] += dt
    try:
        w = ues.get_game_world()
        if S["k"] == 0:
            les.editor_request_begin_play()
            S["k"] = 1
        elif S["k"] == 1 and w and S["t"] > 8:
            unreal.SystemLibrary.execute_console_command(w, "open /Game/CB/Maps/L_WildVolcano?play=1?diff=0")
            S["k"], S["t"] = 2, 0.0
        elif S["k"] == 2 and w and S["t"] > 15:
            unreal.SystemLibrary.execute_console_command(w, "cb.world.Bounds 0")
            unreal.GameplayStatics.get_player_pawn(w, 0).set_actor_location(unreal.Vector(POOL[0], POOL[1], POOL[2] + 120), False, True)
            S["k"], S["t"], S["n"] = 3, 0.0, 0
        elif S["k"] == 3 and w and S["t"] > S["n"]:
            p = unreal.GameplayStatics.get_player_pawn(w, 0)
            S["log"].append("%.1f s z %.0f, lava at %.0f" % (S["t"], p.get_actor_location().z if p else 0, POOL[2]))
            if S["n"] in (0, 2):                                      # the health stands bottom left in the picture
                unreal.SystemLibrary.execute_console_command(w, "HighResShot 1920x1080")
            S["n"] += 1
            if S["n"] > 6:
                unreal.SystemLibrary.execute_console_command(w, "cb.world.Bounds 1")
                done("DONE")
    except Exception as ex:  # noqa
        done("FAILED %s" % ex)


handle = unreal.register_slate_post_tick_callback(tick)
