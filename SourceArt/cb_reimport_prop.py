"""Re-import one Sketchfab prop from scratch (editor job: py:cb_reimport_prop.py). Edit NAMES (file stems in SourceArt/Sketchfab)."""
import os
import unreal

NAMES = ["mrap", "technical", "minibus", "ambulance", "firetruck", "harvester", "bucket_truck"]
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eal = unreal.EditorAssetLibrary
for n in NAMES:
    dest = "/Game/CB/Env/Props/sf_" + n
    if eal.does_directory_exist(dest):
        eal.delete_directory(dest)
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(PROJECT, "SourceArt", "Sketchfab", n + ".glb"))
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    unreal.log("[COOMBIE] prop %s -> %s" % (n, list(t.get_editor_property("imported_object_paths"))))

# report bounds (nose axis check: vehicles are normalised nose +Z in glTF)
for n in NAMES + ["huey"]:
    for a in unreal.EditorAssetLibrary.list_assets("/Game/CB/Env/Props/sf_" + n, recursive=True):
        m = unreal.EditorAssetLibrary.load_asset(a)
        if isinstance(m, unreal.StaticMesh):
            b = m.get_bounding_box()
            print("BOUNDS", a, b.min, b.max)
