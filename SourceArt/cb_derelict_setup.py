"""A28: make the Derelict Corridor sample map playable: player start + nav mesh bounds, always loaded. Safe to run again.
Editor job: py:cb_derelict_setup.py -> Saved/cb_derelict_setup.txt"""
import os
import unreal
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
out = []
MAP = "/Game/DerelictCorridor/Maps/DerelictCorridor"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
try:
    w = ues.get_editor_world()
    if "DerelictCorridor" not in w.get_path_name():
        les.load_level(MAP)
        w = ues.get_editor_world()
    acts = eas.get_all_level_actors()
    for a in acts:
        if a.get_actor_label().startswith("CB_"):
            eas.destroy_actor(a)
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(6000, -1000, 120), unreal.Rotator(0, 0, 0))
    ps.set_actor_label("CB_PlayerStart")
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), unreal.Vector(7900, -2200, 200), unreal.Rotator(0, 0, 0))
    nav.set_actor_scale3d(unreal.Vector(38, 22, 5))
    nav.set_actor_label("CB_NavBounds")
    for a in (ps, nav):
        try:
            a.set_editor_property("is_spatially_loaded", False)
        except Exception as ex:  # noqa
            out.append("spatial flag: %s" % ex)
    gm = w.get_world_settings().get_editor_property("default_game_mode")
    out.append("world settings game mode: %s" % gm)
    if gm:
        w.get_world_settings().set_editor_property("default_game_mode", None)
    # floor under the start and a look at the collision of the structural meshes
    VIS = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
    for x, y in ((6000, -1000), (7000, -1000), (8000, -1000), (9000, -1000), (10240, -2000), (10240, -3000), (9000, -3600), (8300, -3400), (7000, -2100), (8500, -2100)):
        h = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x, y, 200), unreal.Vector(x, y, -500), VIS, False, [], unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h else None
        out.append("floor %d %d: %s" % (x, y, ("z %.0f %s" % (t[5].z, t[9].get_actor_label() if t[9] else None)) if t and t[0] else "NONE"))
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    seen = set()
    for a in acts:
        if isinstance(a, unreal.StaticMeshActor):
            m = a.static_mesh_component.static_mesh
            if m and m.get_name() not in seen:
                seen.add(m.get_name())
                if any(k in m.get_name() for k in ("Wall", "Floor", "Ceiling", "Pillar", "Door", "Window", "Rubble", "Cube", "Cage", "Shelf")) and "Cable" not in m.get_name():
                    out.append("%s simple %d complex %s col %s" % (m.get_name(), sub.get_simple_collision_count(m), sub.get_collision_complexity(m), a.static_mesh_component.get_collision_profile_name()))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    out.append("saved; still dirty: %s" % [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
except Exception:  # noqa
    import traceback
    out.append(traceback.format_exc())
open(os.path.join(PROJECT, "Saved", "cb_derelict_setup.txt"), "w", encoding="utf-8").write("\n".join(out))
