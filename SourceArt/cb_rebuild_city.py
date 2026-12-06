"""Rebuild only the city map with the new facades / street furniture (runs cb_build_world.py with overrides)."""
import os, unreal
here = "C:/Users/adorr/Downloads/coombiebodycam/SourceArt"
src = open(os.path.join(here, "cb_build_world.py"), encoding="utf-8").read()
src = src.replace("ONLY_MAPS = []", 'ONLY_MAPS = ["city"]', 1).replace("REBUILD_MAPS = False", "REBUILD_MAPS = True", 1)
# step off the level we are about to delete
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level("/Game/CB/Maps/L_TmpRebuild")
g = {"__name__": "__main__", "__file__": os.path.join(here, "cb_build_world.py")}
exec(compile(src, "cb_build_world.py", "exec"), g)
try:
    unreal.EditorAssetLibrary.delete_asset("/Game/CB/Maps/L_TmpRebuild")
except Exception:
    pass
