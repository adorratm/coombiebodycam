# Destroy floating window panes / thin glass cubes / leftover parapets on the CURRENT level.
# Also keep a single DirectionalLight and ensure SkyAtmosphere exists.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

destroyed = 0
hidden = 0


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


def _is_groundish(a, origin, extent, scale):
    folder = _folder(a)
    name = _label(a)
    if "ground" in folder or "asphalt" in name or "road" in name or "floor" in name:
        return True
    # Huge horizontal slab near ground
    if extent and extent.z < 40.0 and max(extent.x, extent.y) > 800.0 and origin.z < 80.0:
        return True
    # Flat ground scale pattern (tiny Z scale, huge XY)
    sx, sy, sz = abs(float(scale.x)), abs(float(scale.y)), abs(float(scale.z))
    if sz < 0.2 and max(sx, sy) > 80.0:
        return True
    return False


def _is_thin_pane(extent, scale):
    """Vertical or free-floating thin plates that read as window glass / frames."""
    if not extent:
        return False
    dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
    thin, mid, long = dims
    # Paper-thin relative to other axes
    if thin > 35.0:
        return False
    if mid < 40.0 or long < 40.0:
        return False
    if thin / max(mid, 1.0) > 0.18:
        return False
    # Skip giant slabs (roads / walls)
    if long > 2500.0:
        return False
    return True


# 1) Extra suns
lights = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.DirectionalLight)]
lights.sort(
    key=lambda a: float(
        a.get_component_by_class(unreal.DirectionalLightComponent).intensity
        if a.get_component_by_class(unreal.DirectionalLightComponent)
        else 0.0
    ),
    reverse=True,
)
for i, light in enumerate(lights):
    c = light.get_component_by_class(unreal.DirectionalLightComponent)
    if not c:
        continue
    if i == 0:
        c.set_visibility(True)
        c.set_cast_shadows(True)
        try:
            c.set_editor_property("atmosphere_sun_light", True)
            c.set_editor_property("forward_shading_priority", 1)
        except Exception:
            pass
        light.set_actor_label("Sun")
    else:
        unreal.log("[cb_fix] destroy rim: " + light.get_name())
        eas.destroy_actor(light)
        destroyed += 1

# 2) Named window / parapet leftovers
kill_tokens = (
    "window",
    "merged_windows",
    "parapet",
    "merged_parapets",
    "roof_frame",
    "awning_frame",
    "glass",
    "pane",
)
for a in list(eas.get_all_level_actors()):
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = _label(a)
    folder = _folder(a)
    if any(t in name or t in folder for t in kill_tokens):
        unreal.log("[cb_fix] destroy named: " + (a.get_actor_label() or a.get_name()))
        eas.destroy_actor(a)
        destroyed += 1

# 3) Geometry heuristic: thin elevated panes (unnamed Cube* glass)
for a in list(eas.get_all_level_actors()):
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = _label(a)
    folder = _folder(a)
    if any(t in folder for t in ("building", "buildings", "prop", "props", "vehicle", "tree", "fence", "light")):
        # still allow thin panes under buildings folder — those are often windows
        pass
    origin, extent = _extent(a)
    if origin is None:
        continue
    try:
        scale = a.get_actor_scale3d()
    except Exception:
        scale = unreal.Vector(1, 1, 1)
    if _is_groundish(a, origin, extent, scale):
        continue
    # Must be elevated enough to be a facade pane / floating frame
    if float(origin.z) < 90.0:
        continue
    if not _is_thin_pane(extent, scale):
        continue
    # Prefer cube/plane style leftovers; skip if clearly a thick wall remnant already filtered
    unreal.log(
        "[cb_fix] destroy thin: %s folder=%s z=%.0f ext=(%.0f,%.0f,%.0f)"
        % (
            a.get_actor_label() or a.get_name(),
            folder,
            float(origin.z),
            abs(float(extent.x)),
            abs(float(extent.y)),
            abs(float(extent.z)),
        )
    )
    eas.destroy_actor(a)
    destroyed += 1

# 4) Sky so openings aren't pure void
if not any(isinstance(a, unreal.SkyAtmosphere) for a in eas.get_all_level_actors()):
    atmo = eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    if atmo:
        atmo.set_folder_path("Lights")
        unreal.log("[cb_fix] spawned SkyAtmosphere")

for a in eas.get_all_level_actors():
    if isinstance(a, unreal.SkyLight):
        sc = a.get_component_by_class(unreal.SkyLightComponent)
        if sc:
            sc.set_visibility(True)
            if float(sc.intensity) < 0.5:
                sc.set_intensity(1.2)

els.save_current_level()
unreal.log("[cb_fix] done — destroyed=%d hidden=%d" % (destroyed, hidden))
