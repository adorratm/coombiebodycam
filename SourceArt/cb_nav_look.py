"""A29: why does a map have no nav mesh? Levels from Saved/cb_fix_maps_list.txt -> Saved/cb_nav_look.txt (changes nothing)"""
import os
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
log = []


def w(m):
    log.append(str(m))
    open(os.path.join(P, "Saved", "cb_nav_look.txt"), "w", encoding="utf-8").write("\n".join(log))


def g(o, k):
    try:
        return o.get_editor_property(k)
    except Exception:  # noqa
        return "?"


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running")
    for path in open(os.path.join(P, "Saved", "cb_fix_maps_list.txt")).read().split():
        les.load_level(path)
        world = ues.get_editor_world()
        w("== %s" % path)
        for a in eas.get_all_level_actors():
            n = a.get_class().get_name()
            if "Nav" in n:
                o, e = a.get_actor_bounds(False)
                w("%s %s loc %s scale %s bounds %s +- %s" % (n, a.get_actor_label(), a.get_actor_location().to_tuple(), a.get_actor_scale3d().to_tuple(), o.to_tuple(), e.to_tuple()))
                if isinstance(a, unreal.RecastNavMesh):
                    w("  " + ", ".join("%s=%s" % (k, g(a, k)) for k in ("tile_size_uu", "cell_size", "cell_height", "tile_pool_size", "fixed_tile_pool_size", "tile_number_hard_limit", "agent_radius", "agent_height", "agent_max_slope", "runtime_generation", "force_rebuild_on_load", "min_region_area", "is_world_partitioned")))
                    try:
                        w("  res %s" % [str(x)[-160:] for x in g(a, "nav_mesh_resolution_params")])
                    except Exception as ex:  # noqa
                        w("  res %s" % ex)
            if isinstance(a, unreal.PlayerStart):
                w("start %s" % (a.get_actor_location().to_tuple(),))
                h = unreal.SystemLibrary.line_trace_single(world, a.get_actor_location(), a.get_actor_location() - unreal.Vector(0, 0, 1000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
                if h:
                    c = h.to_tuple()[10]
                    w("  stands on %s affects nav %s profile %s mesh %s" % (c.get_owner().get_actor_label(), g(c, "can_ever_affect_navigation"), c.get_collision_profile_name(), c.static_mesh.get_path_name() if hasattr(c, "static_mesh") and c.static_mesh else None))
                    if hasattr(c, "static_mesh") and c.static_mesh:
                        w("  nav collision %s has_navigation_data %s flag %s" % (g(c.static_mesh, "nav_collision"), g(c.static_mesh, "has_navigation_data"), g(g(c.static_mesh, "body_setup"), "collision_trace_flag")))
    les.load_level("/Game/CB/Maps/L_City")
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
