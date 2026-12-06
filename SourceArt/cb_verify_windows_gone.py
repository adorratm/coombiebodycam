# Verify leftovers + reframe camera toward downtown buildings for visual check.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# Clear selection so giant ground outlines don't look like floating glass.
try:
    eas.set_selected_level_actors([])
except Exception:
    pass

merged = []
thin_any = []
for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = a.get_actor_label() or a.get_name() or ""
    folder = str(a.get_folder_path() or "")
    low = (name + " " + folder).lower()
    if "merged_" in low or "window" in low or "parapet" in low:
        merged.append("%s | %s" % (name, folder))
    try:
        origin, extent = a.get_actor_bounds(False)
    except Exception:
        continue
    dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
    thin, mid, long = dims
    if thin <= 35.0 and mid >= 40.0 and 40.0 <= long <= 1500.0 and thin / max(mid, 1.0) <= 0.2:
        thin_any.append(
            "z=%.0f %s | %s thin=%.0f long=%.0f" % (float(origin.z), name, folder, thin, long)
        )

unreal.log("[cb_verify] merged/window/parapet actors=%d" % len(merged))
for s in merged[:50]:
    unreal.log("[cb_verify] m: " + s)
unreal.log("[cb_verify] any thin panes (all heights)=%d" % len(thin_any))
for s in thin_any[:40]:
    unreal.log("[cb_verify] t: " + s)

# Aim editor camera at a dense building cluster if present
buildings = []
for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or "").lower()
    folder = str(a.get_folder_path() or "").lower()
    if "building" in name or "building" in folder or "merged_buildings" in name:
        buildings.append(a)

if buildings:
    b = buildings[len(buildings) // 2]
    loc = b.get_actor_location()
    # Place camera back and up looking at building
    cam = unreal.Vector(float(loc.x) - 1800.0, float(loc.y) - 900.0, float(loc.z) + 600.0)
    look = unreal.Vector(float(loc.x), float(loc.y), float(loc.z) + 200.0)
    try:
        unreal.EditorLevelLibrary.pilot_level_actor(None)
    except Exception:
        pass
    try:
        unreal.EditorLevelLibrary.set_level_viewport_camera_info(cam, unreal.Rotator(-12.0, 35.0, 0.0))
        unreal.log("[cb_verify] framed building cluster at %s" % (b.get_actor_label() or b.get_name()))
    except Exception as e:
        unreal.log_warning("[cb_verify] camera move failed: %s" % str(e))
else:
    unreal.log_warning("[cb_verify] no building actors found to frame")

unreal.log("[cb_verify] done actors=%d" % len(eas.get_all_level_actors()))
