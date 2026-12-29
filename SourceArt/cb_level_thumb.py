"""A38: lobby pictures, taken in the editor (no HUD). Saved/cb_level_thumb.txt = "id level x y z pitch yaw" per line -> Saved/Screenshots/WindowsEditor/thumb_<id>.png, report Saved/cb_mine_thumb.txt"""
import os
import time
import unreal
TP = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
tperf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
tperf.set_editor_property("bThrottleCPUWhenNotForeground", False)
ROWS = [l.split() for l in open(os.path.join(TP, "Saved", "cb_level_thumb.txt")) if l.strip()]
TS = {"t": time.time(), "n": 0, "i": 0, "lv": ""}


def ttick(_):
    e = time.time() - TS["t"]
    if TS["i"] >= len(ROWS):
        unreal.unregister_slate_post_tick_callback(thandle)
        open(os.path.join(TP, "Saved", "cb_mine_thumb.txt"), "w").write("DONE")
        return
    r = ROWS[TS["i"]]
    if TS["n"] == 0:
        TS["n"] = 1
        if TS["lv"] != r[1]:
            unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(r[1])
            TS["lv"] = r[1]
        unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(unreal.Vector(*[float(q) for q in r[2:5]]), unreal.Rotator(0, float(r[5]), float(r[6])))
        TS["t"] = time.time()
    elif TS["n"] == 1 and e > 10:
        unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, "thumb_%s.png" % r[0])
        TS["n"] = 2
    elif TS["n"] == 2 and e > 15:
        TS["n"], TS["i"] = 0, TS["i"] + 1


thandle = unreal.register_slate_post_tick_callback(ttick)
