"""Import the minigun body/barrel parts (editor job: py:cb_import_minigun_parts.py).
Edit NAMES when a weapon glb changes."""
import os
import unreal

# importing while Play-In-Editor runs turns the new materials into MaterialInstanceDynamic and nothing saves
_les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if _les and _les.is_in_play_in_editor():
    unreal.log_error("[COOMBIE] PIE is running - stop the game, then run this import again")
    raise SystemExit

NAMES = ["sfw_minigun_body", "sfw_minigun_barrel"]
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
tasks = []
for n in NAMES:  # drop the half-saved first attempt (MID material / empty mesh) before importing again
    d = "/Game/CB/Weapons/Parts/" + n
    if unreal.EditorAssetLibrary.does_directory_exist(d):
        unreal.EditorAssetLibrary.delete_directory(d)
for n in NAMES:
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(PROJECT, "SourceArt", "Weapons", "Parts", n + ".glb"))
    t.set_editor_property("destination_path", "/Game/CB/Weapons/Parts/" + n)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    unreal.log("[COOMBIE] reimported %s -> %s" % (t.get_editor_property("filename"), list(t.get_editor_property("imported_object_paths"))))
