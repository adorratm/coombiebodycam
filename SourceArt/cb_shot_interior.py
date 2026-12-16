"""Check shots of the A25.3 building interiors: puts the editor viewport inside a few lit rooms of the open level and
takes a HighResShot of each (Saved/Screenshots/WindowsEditor/). Editor job: py:cb_shot_interior.py.
Log: Saved/cb_shots.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
lights = [a for a in eas.get_all_level_actors()
          if isinstance(a, unreal.PointLight) and "Interiors" in str(a.get_folder_path())]
log = ["interior lights: %d" % len(lights)]
shots = []
for i, la in enumerate(lights[:40:10]):
    p = la.get_actor_location()
    cam = unreal.Vector(p.x, p.y, p.z - 120.0)
    for yaw in (0.0, 135.0):
        shots.append((cam, unreal.Rotator(-8.0, yaw, 0.0)))
    log.append("room %d at %s" % (i, cam))

state = {"i": 0, "wait": 0}


def tick(dt):
    if state["i"] >= len(shots):
        unreal.unregister_slate_post_tick_callback(handle)
        open(os.path.join(PROJECT, "Saved", "cb_shots.txt"), "w").write("\n".join(log))
        return
    if state["wait"] == 0:
        cam, rot = shots[state["i"]]
        unreal.EditorLevelLibrary.set_level_viewport_camera_info(cam, rot)
    state["wait"] += 1
    if state["wait"] == 20:
        unreal.SystemLibrary.execute_console_command(None, "HighResShot 1280x720")
    if state["wait"] >= 45:
        state["wait"] = 0
        state["i"] += 1


handle = unreal.register_slate_post_tick_callback(tick)
