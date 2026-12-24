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
    try:
        wp = ws.get_editor_property("world_partition")
        w("wp %s streaming %s" % (wp, wp.get_editor_property("enable_streaming")))
        wp.set_editor_property("enable_streaming", False)
        w("streaming now %s" % wp.get_editor_property("enable_streaming"))
    except Exception as ex:  # noqa
        w("wp: %s" % str(ex)[:200])
    for a in acts:
        l = a.get_actor_location()
        if isinstance(a, (unreal.PlayerStart, unreal.DirectionalLight, unreal.SkyLight, unreal.CineCameraActor)) or "Landscape" in a.get_class().get_name():
            o, e = a.get_actor_bounds(False)
            w("%s %s (%.0f %.0f %.0f) yaw %.0f bounds %s %s" % (a.get_class().get_name(), a.get_actor_label(), l.x, l.y, l.z, a.get_actor_rotation().yaw, [round(o.x), round(o.y), round(o.z)], [round(e.x), round(e.y), round(e.z)]))
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
