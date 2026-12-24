"""A29: the project builds nav only around invokers (player, zombies), at run time. A saved, empty mesh whose size fits is taken as
finished, so: engine default tile settings back, old mesh data thrown away. Levels: Saved/cb_fix_maps_list.txt -> Saved/cb_nav_reset.txt"""
import os
import time
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
log = []


def w(m):
    log.append(str(m))
    open(os.path.join(P, "Saved", "cb_nav_reset.txt"), "w", encoding="utf-8").write("\n".join(log))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running")
    for path in open(os.path.join(P, "Saved", "cb_fix_maps_list.txt")).read().split():
        les.load_level(path)
        world = ues.get_editor_world()
        for a in eas.get_all_level_actors():
            if isinstance(a, unreal.RecastNavMesh):
                a.modify()
                for k, v in (("fixed_tile_pool_size", False), ("tile_pool_size", 1024), ("tile_size_uu", 1000.0), ("force_rebuild_on_load", True)):
                    a.set_editor_property(k, v)
                w("%s nav: rebuild on load %s tile %s" % (world.get_name(), a.get_editor_property("force_rebuild_on_load"), a.get_editor_property("tile_size_uu")))
            if isinstance(a, unreal.PlayerStart) and "Frost" in path:
                h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(420, 380, 3000), unreal.Vector(420, 380, -3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
                t = h.to_tuple() if h else None
                if t and t[0] and t[9] and t[9].get_actor_label().startswith("Ground"):
                    a.modify()
                    a.set_actor_location(unreal.Vector(420, 380, t[5].z + 100), False, False)
                    w("start moved to %s" % (a.get_actor_location().to_tuple(),))
                else:
                    w("start left, trace %s" % (t[9].get_actor_label() if t and t[9] else None))
        les.save_current_level()
        w("  file written %.0f s ago" % (time.time() - os.path.getmtime(os.path.join(P, "Content", path[len("/Game/"):] + ".umap"))))
    les.load_level("/Game/CB/Maps/L_City")
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
