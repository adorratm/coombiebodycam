import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
merged = 0
windowish = 0
thin_elev = 0
for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or a.get_name() or "")
    folder = str(a.get_folder_path() or "")
    low = (name + " " + folder).lower()
    if "merged_" in low:
        merged += 1
        unreal.log("[cb_count] merged: " + name + " | " + folder)
    if any(t in low for t in ("window", "parapet", "glass", "pane")):
        windowish += 1
        unreal.log("[cb_count] windowish: " + name + " | " + folder)
    try:
        origin, extent = a.get_actor_bounds(False)
    except Exception:
        continue
    dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
    thin, mid, long = dims
    if (
        float(origin.z) >= 90.0
        and thin <= 35.0
        and mid >= 40.0
        and long <= 1800.0
        and thin / max(mid, 1.0) <= 0.18
        and "ground" not in folder.lower()
        and "prop" not in folder.lower()
    ):
        thin_elev += 1
        unreal.log("[cb_count] thin_elev: %s z=%.0f" % (name, float(origin.z)))

unreal.log(
    "[cb_count] SUMMARY merged=%d windowish=%d thin_elev=%d total=%d"
    % (merged, windowish, thin_elev, len(eas.get_all_level_actors()))
)
