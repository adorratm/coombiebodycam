"""Lobby pictures: Saved/thumbs/<map id>.jpg -> /Game/CB/UI/Maps/<map id>"""
import glob
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
n = []
for f in glob.glob(os.path.join(P, "Saved", "thumbs", "*.jpg")):
    k = os.path.splitext(os.path.basename(f))[0]
    t = unreal.AssetImportTask()
    for a, b in (("filename", f), ("destination_path", "/Game/CB/UI/Maps"), ("destination_name", k), ("automated", True), ("save", True), ("replace_existing", True)):
        t.set_editor_property(a, b)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    a = unreal.load_asset("/Game/CB/UI/Maps/" + k)
    if a:
        a.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        unreal.EditorAssetLibrary.save_loaded_asset(a)
        n.append(k)
open(os.path.join(P, "Saved", "cb_thumb.txt"), "w").write("done %s" % n)
