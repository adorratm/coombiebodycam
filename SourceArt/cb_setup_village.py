"""A29: the Medieval Village sample (World Partition) as a game map: streaming off (no hitches), start, nav, light care.
Saved/cb_setup_village.txt"""
import collections
import os
import time
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
MAP = "/Game/Maps/MedievalVillage_P_WP"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
T0, out = time.time(), []


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_setup_village.txt"), "w", encoding="utf-8").write("\n".join(out))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.scan_paths_synchronous(["/Game/Maps", "/Game/Meshes", "/Game/Megascans", "/Game/Materials", "/Game/Blueprints", "/Game/__ExternalActors__/Maps"], True)
    w("scanned")
    les.load_level(MAP)
    world = ues.get_editor_world()
    w("loaded %s" % world.get_name())
    ws = world.get_world_settings()
    w("game mode %s" % ws.get_editor_property("default_game_mode"))
    acts = eas.get_all_level_actors()
    c = collections.Counter(a.get_class().get_name() for a in acts)
    w("actors %d %s" % (len(acts), c.most_common(45)))
    unreal.SystemLibrary.execute_console_command(world, "cb.wp.Static")      # C++ (CBTypes.cpp), see the log line
    ws.set_editor_property("default_game_mode", None)
    KILL = ("CineCameraActor", "CameraActor", "LevelSequenceActor", "BP_TimeOfDay_C", "BP_TimeOfDayTrigger_C", "BP_PerfAnalysis_C", "BP_ScarecrowTrigger_C", "BP_CreepyScarecrow_C",
            "ScarecrowNavPoint_C", "TriggerBox", "PlayerStart", "NavMeshBoundsVolume", "BP_LanternCinematic_C", "AmbientSound")
    gone = [a for a in acts if a.get_class().get_name() in KILL or a.get_actor_label().startswith("CB_")]
    n = len(gone)
    eas.destroy_actors(gone)
    left = eas.get_all_level_actors()
    lights = 0
    for a in left:
        o, e = a.get_actor_bounds(False)
        if e.length() > 30000 and "Landscape" not in a.get_class().get_name():
            m = a.static_mesh_component.static_mesh if isinstance(a, unreal.StaticMeshActor) else None
            w("huge: %s %s %s extent %.0f hidden %s mats %s" % (a.get_class().get_name(), a.get_actor_label(), m.get_name() if m else "", e.length(), a.get_editor_property("hidden"), [x.get_name() if x else None for x in a.static_mesh_component.get_materials()] if m else ""))
    for a in left:
        for c in a.get_components_by_class(unreal.LocalLightComponent):
            c.set_editor_property("cast_shadows", False)
            c.set_editor_property("max_draw_distance", 5000.0)
            c.set_editor_property("max_distance_fade_range", 1500.0)
            lights += 1
        if isinstance(a, (unreal.DirectionalLight, unreal.SkyLight)):
            c = a.get_component_by_class(unreal.LightComponentBase)
            w("%s intensity %s mobility %s" % (a.get_actor_label(), c.get_editor_property("intensity"), c.get_editor_property("mobility")))
        if isinstance(a, unreal.PostProcessVolume):
            s = a.settings
            w("PPV %s" % {k: str(s.get_editor_property(k))[:40] for k in ("auto_exposure_method", "auto_exposure_bias", "auto_exposure_min_brightness", "auto_exposure_max_brightness")})
    x, y, z = 2300.0, -3000.0, 0.0
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 3000), unreal.Vector(x, y, -3000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    if t and t[0]:
        z = t[5].z
        w("start stands on %s at %.0f" % (t[9].get_actor_label() if t[9] else None, z))
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(x, y, z + 110), unreal.Rotator(0, 0, 135))
    ps.set_actor_label("CB_PlayerStart")
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), unreal.Vector(1500, -3000, 500), unreal.Rotator(0, 0, 0))
    nav.set_actor_scale3d(unreal.Vector(150, 150, 40))
    nav.set_actor_label("CB_NavBounds")
    w("removed %d, lights %d, saving" % (n, lights))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    les.load_level("/Game/CB/Maps/L_City")      # the pack's level blueprint has errors: with it open every Play asks a question
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
