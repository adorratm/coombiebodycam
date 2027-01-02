"""A43 check: opens every map by its lobby id (CBMap, the same path as the menu) and writes which level came. Editor job: py:cb_map_ids.py -> Saved/cb_map_ids_out.txt"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
IDS = "forest canyon volcano mall desert river highway maze military airport harbor city".split()
les, ues = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
S = {"t": 0.0, "k": -1, "log": []}


def tick(dt):
    S["t"] += dt
    w = ues.get_game_world()
    try:
        if S["k"] == -1:
            les.editor_request_begin_play()
            S["k"], S["t"] = 0, 0.0
        elif w and S["t"] > 9:
            if S["k"] > 0:
                S["log"].append("%s -> %s" % (IDS[S["k"] - 1], unreal.GameplayStatics.get_current_level_name(w, True)))
            if S["k"] == len(IDS):
                raise StopIteration
            unreal.SystemLibrary.execute_console_command(w, "CBMap " + IDS[S["k"]], unreal.GameplayStatics.get_player_controller(w, 0))
            S["k"], S["t"] = S["k"] + 1, 0.0
        elif S["t"] > 60:
            raise RuntimeError("no world")
    except Exception as ex:  # noqa
        S["log"].append("DONE" if isinstance(ex, StopIteration) else "FAILED %s" % ex)
        open(os.path.join(P, "Saved", "cb_map_ids_out.txt"), "w").write("\n".join(S["log"]))
        unreal.unregister_slate_post_tick_callback(handle)
        les.editor_request_end_play()


handle = unreal.register_slate_post_tick_callback(tick)
