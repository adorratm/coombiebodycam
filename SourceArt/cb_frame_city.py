import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
try:
    eas.set_selected_level_actors([])
except Exception:
    pass

target = None
for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or a.get_name() or "").lower()
    if "merged_buildings" in name or name.startswith("merged_building"):
        target = a
        break
if not target:
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.StaticMeshActor):
            continue
        folder = str(a.get_folder_path() or "").lower()
        if "building" in folder:
            target = a
            break

if not target:
    unreal.log_warning("[cb_frame] no building found")
else:
    eas.set_selected_level_actors([target])
    loc = target.get_actor_location()
    origin, extent = target.get_actor_bounds(False)
    # Pull back based on building size
    dist = max(abs(float(extent.x)), abs(float(extent.y)), 800.0) * 2.2
    cam = unreal.Vector(float(origin.x) - dist, float(origin.y) - dist * 0.55, float(origin.z) + max(400.0, abs(float(extent.z)) * 0.6))
    # Look roughly toward building center
    dx = float(origin.x) - float(cam.x)
    dy = float(origin.y) - float(cam.y)
    dz = float(origin.z) - float(cam.z)
    import math
    yaw = math.degrees(math.atan2(dy, dx))
    horiz = math.sqrt(dx * dx + dy * dy) + 1.0
    pitch = math.degrees(math.atan2(dz, horiz))
    try:
        unreal.EditorLevelLibrary.set_level_viewport_camera_info(cam, unreal.Rotator(pitch, yaw, 0.0))
    except Exception as e:
        unreal.log_warning("[cb_frame] camera: %s" % str(e))
    unreal.log("[cb_frame] framed %s" % (target.get_actor_label() or target.get_name()))
