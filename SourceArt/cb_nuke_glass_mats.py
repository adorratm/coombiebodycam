# Destroy any StaticMeshActor still using CB glass / warm window materials.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
els = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

TOKENS = ("cb_glass", "m_cb_glass", "mi_cb_glass", "window_glass", "glass_pane")
destroyed = 0
logged = 0

for a in list(eas.get_all_level_actors()):
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    smc = a.static_mesh_component
    if not smc:
        continue
    try:
        mats = smc.get_materials() or []
    except Exception:
        mats = []
    names = [(m.get_name() or "").lower() for m in mats if m]
    if not any(any(t in n for t in TOKENS) or ("glass" in n) for n in names):
        continue
    # Keep legitimate props that somehow share glass naming
    folder = str(a.get_folder_path() or "").lower()
    name = (a.get_actor_label() or a.get_name() or "").lower()
    if any(t in folder or t in name for t in ("vehicle", "car", "weapon", "character")):
        continue
    unreal.log("[cb_glassnuke] destroy %s mats=%s" % (a.get_actor_label() or a.get_name(), ",".join(names[:4])))
    eas.destroy_actor(a)
    destroyed += 1

# Also kill Merged_patches if they contain leftover window-ish plates (optional soft check)
for a in list(eas.get_all_level_actors()):
    if not isinstance(a, unreal.StaticMeshActor):
        continue
    name = (a.get_actor_label() or a.get_name() or "").lower()
    if "merged_windows" in name or "merged_parapet" in name:
        unreal.log("[cb_glassnuke] destroy leftover merge " + name)
        eas.destroy_actor(a)
        destroyed += 1

els.save_current_level()
unreal.log("[cb_glassnuke] done destroyed=%d" % destroyed)

# Frame street-level downtown so facades can be checked visually
for a in eas.get_all_level_actors():
    name = (a.get_actor_label() or "").lower()
    if "merged_buildings" in name or (isinstance(a, unreal.StaticMeshActor) and "building" in str(a.get_folder_path() or "").lower()):
        origin, extent = a.get_actor_bounds(False)
        cam = unreal.Vector(float(origin.x) - 2200.0, float(origin.y) + 800.0, 280.0)
        try:
            unreal.EditorLevelLibrary.set_level_viewport_camera_info(cam, unreal.Rotator(-8.0, -25.0, 0.0))
            unreal.log("[cb_glassnuke] street frame near " + (a.get_actor_label() or a.get_name()))
        except Exception:
            pass
        break
