# Diagnostic: list remaining thin elevated StaticMeshActors that look like floating glass.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
hits = []
named = []

for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or a.get_name() or "")
    folder = str(a.get_folder_path() or "")
    low = (name + " " + folder).lower()
    if any(t in low for t in ("window", "parapet", "glass", "pane", "roof_frame", "awning")):
        named.append("%s | %s" % (name, folder))
    try:
        origin, extent = a.get_actor_bounds(False)
    except Exception:
        continue
    dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
    thin, mid, long = dims
    if thin > 35.0 or mid < 40.0 or long < 40.0 or long > 2500.0:
        continue
    if thin / max(mid, 1.0) > 0.18:
        continue
    if float(origin.z) < 90.0:
        continue
    if "ground" in folder.lower():
        continue
    hits.append(
        "z=%.0f thin=%.0f mid=%.0f long=%.0f | %s | %s"
        % (float(origin.z), thin, mid, long, name, folder)
    )

unreal.log("[cb_scan] named window/parapet leftovers=%d" % len(named))
for s in named[:40]:
    unreal.log("[cb_scan] named: " + s)
unreal.log("[cb_scan] thin elevated panes=%d" % len(hits))
for s in hits[:60]:
    unreal.log("[cb_scan] thin: " + s)
unreal.log("[cb_scan] done")
