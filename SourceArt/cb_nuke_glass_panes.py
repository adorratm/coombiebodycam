# Aggressive cleanup: destroy leftover glass / thin facade panes that still float after name-based kills.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

destroyed = 0
kept_samples = []


def _mat_names(actor):
    smc = actor.static_mesh_component
    if not smc:
        return []
    names = []
    try:
        mats = smc.get_materials()
    except Exception:
        mats = []
    for m in mats or []:
        if not m:
            continue
        names.append((m.get_name() or "").lower())
    return names


def _looks_glass(mat_names):
    tokens = (
        "glass",
        "window",
        "emissive",
        "emisive",
        "transluc",
        "pane",
        "m_window",
        "mi_window",
        "glow",
        "interior",
        "black",
    )
    for n in mat_names:
        if any(t in n for t in tokens):
            return True
    return False


for a in list(eas.get_all_level_actors()):
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or a.get_name() or "")
    folder = str(a.get_folder_path() or "")
    low = (name + " " + folder).lower()

    # Never touch marked ground / roads / vehicles / trees
    if any(
        t in low
        for t in (
            "ground",
            "asphalt",
            "road",
            "sidewalk",
            "vehicle",
            "car",
            "tree",
            "foliage",
            "prop",
            "barrel",
            "barrier",
            "sandbag",
            "fence",
            "curb",
            "lamp",
            "light",
        )
    ):
        continue

    try:
        origin, extent = a.get_actor_bounds(False)
        scale = a.get_actor_scale3d()
    except Exception:
        continue

    dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
    thin, mid, long = dims
    sx, sy, sz = abs(float(scale.x)), abs(float(scale.y)), abs(float(scale.z))
    min_scale = min(sx, sy, sz)
    mat_names = _mat_names(a)
    glassish = _looks_glass(mat_names)

    # Huge ground-like slabs
    if thin < 40.0 and max(abs(float(extent.x)), abs(float(extent.y))) > 800.0 and float(origin.z) < 80.0:
        continue

    kill = False
    reason = ""

    # Named leftovers
    if any(t in low for t in ("window", "parapet", "glass", "pane", "roof_frame", "awning", "merged_windows", "merged_parapets")):
        kill = True
        reason = "named"

    # Thin elevated facade plate
    elif (
        float(origin.z) >= 60.0
        and thin <= 40.0
        and mid >= 35.0
        and long <= 1800.0
        and thin / max(mid, 1.0) <= 0.22
    ):
        kill = True
        reason = "thin_elev"

    # Very thin scaled cube with glass/emissive material anywhere above knee height
    elif min_scale <= 0.08 and float(origin.z) >= 40.0 and glassish and long <= 1200.0:
        kill = True
        reason = "glass_mat"

    # Small black/emissive plates sitting off walls (common leftover window cubes)
    elif glassish and thin <= 50.0 and mid <= 400.0 and long <= 800.0 and float(origin.z) >= 80.0:
        kill = True
        reason = "glass_elev"

    if kill:
        unreal.log(
            "[cb_nuke] %s %s z=%.0f thin=%.0f mats=%s"
            % (reason, name, float(origin.z), thin, ",".join(mat_names[:3]))
        )
        eas.destroy_actor(a)
        destroyed += 1
    elif thin <= 40.0 and float(origin.z) >= 60.0 and len(kept_samples) < 25:
        kept_samples.append(
            "KEEP %s z=%.0f thin=%.0f mid=%.0f long=%.0f folder=%s mats=%s"
            % (name, float(origin.z), thin, mid, long, folder, ",".join(mat_names[:3]))
        )

for s in kept_samples:
    unreal.log("[cb_nuke] " + s)

els.save_current_level()
unreal.log("[cb_nuke] done destroyed=%d" % destroyed)
