"""A29: the village's lamps were made for a 12000 lux sun; ours is 9. Dims each lamp once (actor tag) -> Saved/cb_village_lamps.txt"""
import os
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
log = []


def w(m):
    log.append(str(m))
    open(os.path.join(P, "Saved", "cb_village_lamps.txt"), "w", encoding="utf-8").write("\n".join(log))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running")
    les.load_level("/Game/Maps/MedievalVillage_P_WP")
    n, back = 0, 0
    for a in eas.get_all_level_actors():
        cs = a.get_components_by_class(unreal.LocalLightComponent)
        if not cs or "CB_Dimmed" in [str(t) for t in a.tags]:
            continue
        a.modify()
        for c in cs:
            c.modify()
            v = min(c.get_editor_property("intensity") * 0.04, 40.0)
            c.set_editor_property("intensity", v)
            n += 1
        a.set_editor_property("tags", list(a.tags) + ["CB_Dimmed"])
        for c in a.get_components_by_class(unreal.LocalLightComponent):
            back += c.get_editor_property("intensity") > 41      # a construction script may put the old value back
    w("dimmed %d, put back by blueprint %d" % (n, back))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    les.load_level("/Game/CB/Maps/L_City")
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
