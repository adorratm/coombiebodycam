"""One screenshot with the UI of whatever is on screen (starts the lobby first if nothing is playing). -> Saved/cb_ui_shot.txt"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
S = {"t": 0.0, "mine": not les.is_in_play_in_editor(), "shot": False}
if S["mine"]:
    les.editor_request_begin_play()


def tick(dt):
    S["t"] += dt
    w = ues.get_game_world()
    if w and not S["shot"] and S["t"] > (3.5 if S["mine"] else 1):
        unreal.SystemLibrary.execute_console_command(w, "Shot showui")
        S["shot"], S["at"] = True, S["t"]
    if (S["shot"] and S["t"] > S["at"] + 3) or S["t"] > 60:
        unreal.unregister_slate_post_tick_callback(h)
        open(os.path.join(P, "Saved", "cb_ui_shot.txt"), "w").write("done %s mine %s world %s" % (S["shot"], S["mine"], w.get_name() if w else None))
        if S["mine"] and les.is_in_play_in_editor():
            les.editor_request_end_play()


h = unreal.register_slate_post_tick_callback(tick)
