"""Open the empty scratch map so the .umap files of the real maps are unlocked (needed before moving one away for a rebuild)."""
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
if dirty:
    unreal.log_warning("CB_SCRATCH unsaved maps, not switching: %s" % dirty)
else:
    unreal.log("CB_SCRATCH opened: %s" % les.load_level("/Game/CB/Maps/L_Scratch"))
    unreal.SystemLibrary.collect_garbage()
