"""A29: the forest ground and the nav mesh. First run opens the level, the next one looks -> Saved/cb_nav_ground.txt"""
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
    open(os.path.join(P, "Saved", "cb_nav_ground.txt"), "w", encoding="utf-8").write("\n".join(log))


try:
    world = ues.get_editor_world()
    if world.get_name() != "L_FrostForest":
        les.load_level("/Game/CB/Maps/L_FrostForest")
        w("opened")
    else:
        V, ST, DN = unreal.Vector, unreal.SystemLibrary, unreal.DrawDebugTrace.NONE
        for x, y in ((0, 0), (3000, 0), (0, 5000), (-9000, 7000)):
            for cx in (True, False):
                h = ST.line_trace_single(world, V(x, y, 6000), V(x, y, -6000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, cx, [], DN, True)
                t = h.to_tuple() if h else None
                w("%s complex %s -> %s" % ((x, y), cx, (t[9].get_actor_label() if t[9] else None, round(t[5].z), t[7].to_tuple()) if t else None))
            w("  nav point %s" % unreal.NavigationSystemV1.project_point_to_navigation(world, V(x, y, t[5].z if t else 0), None, None, V(500, 500, 1000)))
        n = 0
        for a in eas.get_all_level_actors():
            if a.get_actor_label().startswith("Ground_") and n < 2 and isinstance(a, unreal.StaticMeshActor):
                n += 1
                c = a.static_mesh_component
                m = c.static_mesh
                bs = m.get_editor_property("body_setup")
                w("%s comp nav %s profile %s has_nav_data %s navcoll %s flag %s simple %d tris %d box %s nanite %s" % (
                    a.get_actor_label(), c.get_editor_property("can_ever_affect_navigation"), c.get_collision_profile_name(), m.get_editor_property("has_navigation_data"), m.get_editor_property("nav_collision"),
                    bs.get_editor_property("collision_trace_flag") if bs else None, unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_simple_collision_count(m), m.get_num_triangles(0), m.get_bounding_box().max.to_tuple(), m.get_editor_property("nanite_settings").enabled))
        w("LOOKED")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
