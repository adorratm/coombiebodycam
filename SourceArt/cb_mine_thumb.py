"""A37: lobby picture of the mine, taken in the editor (no HUD) -> Saved/Screenshots/WindowsEditor/thumb_mine.png, report Saved/cb_mine_thumb.txt"""
import os
import time
import unreal
TP = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/CB/Maps/L_Mine")
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(2420, -1530, 165), unreal.Rotator(0, 2, 147))
tperf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
tperf.set_editor_property("bThrottleCPUWhenNotForeground", False)
TS = {"t": time.time(), "n": 0}


def ttick(_):
    e = time.time() - TS["t"]
    if TS["n"] == 0 and e > 12:
        unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, "thumb_mine.png")
        TS["n"] = 1
    elif TS["n"] == 1 and e > 20:
        unreal.unregister_slate_post_tick_callback(thandle)
        open(os.path.join(TP, "Saved", "cb_mine_thumb.txt"), "w").write("DONE")


thandle = unreal.register_slate_post_tick_callback(ttick)
