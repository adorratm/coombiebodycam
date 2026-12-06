# Fix Z-fighting (pırpırlanma): remove coplanar dark interior fills,
# lift ground patches / dashes off the ground plane, nudge overlapping walls.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

destroyed = 0
raised = 0
nudged = 0


def _label(a):
    return (a.get_actor_label() or a.get_name() or "").lower()


def _folder(a):
    return str(a.get_folder_path() or "").lower()


def _extent(a):
    try:
        origin, extent = a.get_actor_bounds(False)
        return origin, extent
    except Exception:
        return None, None


def _smc(a):
    return a.get_component_by_class(unreal.StaticMeshComponent)


def _collision_on(smc):
    try:
        return smc.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION
    except Exception:
        return True


def _mat_name(smc):
    try:
        m = smc.get_material(0)
        return (m.get_name() if m else "").lower()
    except Exception:
        return ""


def _is_dark_fill(smc, origin, extent):
    """Hollow-building interior volumes: big box, no collision, near-black / color MI."""
    if _collision_on(smc):
        return False
    if not extent:
        return False
    dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
    # Roof slabs are thin; interiors are chunky volumes.
    if dims[0] < 40.0 and dims[2] > 200.0 and dims[0] / max(dims[1], 1.0) < 0.12:
        return False  # thin roof / panel
    if dims[2] < 120.0:
        return False
    if max(dims[0], dims[1]) < 80.0:
        return False
    mat = _mat_name(smc)
    if any(t in mat for t in ("color", "black", "dark", "090a0c", "m_cb_color", "basicshapematerial")):
        return True
    # Unmerged hollow fill often uses mats.color → MI with very dark look; also kill anonymous no-collide building volumes.
    folder = _folder(smc.get_owner()) if hasattr(smc, "get_owner") else ""
    return "building" in folder


actors = list(eas.get_all_level_actors())
for a in actors:
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    smc = _smc(a)
    if not smc:
        continue
    origin, extent = _extent(a)
    folder = _folder(a)
    name = _label(a)

    # 1) Dark interior fills fighting wall faces
    if "building" in folder or name.startswith("cube"):
        if _is_dark_fill(smc, origin, extent):
            # Prefer destroy for true interiors (chunky + no collision)
            if not _collision_on(smc) and extent and min(abs(extent.x), abs(extent.y), abs(extent.z)) > 35.0:
                a.destroy_actor()
                destroyed += 1
                continue

    # 2) Ground patches / dashes / Merged_patches — lift clear of ground plane
    if (
        "patch" in name
        or "merged_patches" in name
        or "dash" in name
        or "merged_dashes" in name
        or (("ground" in folder) and extent and abs(extent.z) < 25.0 and max(abs(extent.x), abs(extent.y)) > 60.0)
    ):
        if origin and origin.z < 80.0:
            loc = a.get_actor_location()
            # Put top of thin plate ~8–20 cm above Z=0
            a.set_actor_location(unreal.Vector(loc.x, loc.y, max(loc.z, 12.0) + 8.0), False, False)
            raised += 1
            continue

    # 3) Named leftover window / parapet plates still coplanar with walls
    if any(t in name for t in ("window", "parapet", "awning_frame", "roof_frame")):
        a.destroy_actor()
        destroyed += 1

# 4) Nudge near-coplanar Building walls that share the same center Z and nearly same plane
#    (cheap pass: if two colliding wall-ish cubes are < 8cm apart on thinnest axis, push the smaller one inward)
walls = []
for a in eas.get_all_level_actors():
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    if "building" not in _folder(a):
        continue
    smc = _smc(a)
    if not smc or not _collision_on(smc):
        continue
    origin, extent = _extent(a)
    if not extent:
        continue
    dims = [abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))]
    thin = min(dims)
    if thin > 80.0:
        continue  # not a wall slab
    walls.append((a, origin, extent, thin))

# Spatial hash by rough cell
from collections import defaultdict

cells = defaultdict(list)
for i, (a, o, e, t) in enumerate(walls):
    cells[(int(o.x / 400.0), int(o.y / 400.0), int(o.z / 400.0))].append(i)

seen = set()
for idxs in cells.values():
    for ii in range(len(idxs)):
        for jj in range(ii + 1, len(idxs)):
            i, j = idxs[ii], idxs[jj]
            key = (min(i, j), max(i, j))
            if key in seen:
                continue
            seen.add(key)
            a, oa, ea, ta = walls[i]
            b, ob, eb, tb = walls[j]
            # Same height band
            if abs(oa.z - ob.z) > max(ea.z, eb.z) * 0.6:
                continue
            dx, dy = abs(oa.x - ob.x), abs(oa.y - ob.y)
            # Nearly coplanar centers along one axis, overlapping on the other
            if dx < 12.0 and dy < max(ea.y, eb.y) + 20.0:
                # push the thinner/smaller actor away along X
                victim = a if ta <= tb else b
                loc = victim.get_actor_location()
                sign = 1.0 if loc.x >= (oa.x + ob.x) * 0.5 else -1.0
                victim.set_actor_location(unreal.Vector(loc.x + sign * 6.0, loc.y, loc.z), False, False)
                nudged += 1
            elif dy < 12.0 and dx < max(ea.x, eb.x) + 20.0:
                victim = a if ta <= tb else b
                loc = victim.get_actor_location()
                sign = 1.0 if loc.y >= (oa.y + ob.y) * 0.5 else -1.0
                victim.set_actor_location(unreal.Vector(loc.x, loc.y + sign * 6.0, loc.z), False, False)
                nudged += 1

els.save_current_level()
unreal.log("[cb_zfight] destroyed=%d raised=%d nudged=%d" % (destroyed, raised, nudged))
print("SUMMARY destroyed=%d raised=%d nudged=%d" % (destroyed, raised, nudged))
