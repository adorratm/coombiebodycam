"""A28: lobby picture of the Derelict Corridor map (Saved/derelict.jpg -> /Game/CB/UI/Maps/derelict)."""
import os, unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
t = unreal.AssetImportTask()
for k, v in (("filename", os.path.join(P, "Saved", "derelict.jpg")), ("destination_path", "/Game/CB/UI/Maps"), ("destination_name", "derelict"), ("automated", True), ("save", True), ("replace_existing", True)):
    t.set_editor_property(k, v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
a = unreal.load_asset("/Game/CB/UI/Maps/derelict")
if a:
    a.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    unreal.EditorAssetLibrary.save_loaded_asset(a)
open(os.path.join(P, "Saved", "cb_thumb.txt"), "w").write(str(a))
