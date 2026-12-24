"""A28: SourceArt/Sfx/player/{step_*,footstep*}.wav -> /Game/CB/Audio/player. Saved/cb_steps.txt"""
import glob
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
tasks = []
for f in sorted(glob.glob(os.path.join(P, "SourceArt", "Sfx", "zombie", "*.wav"))):   # voices and bare feet
    t = unreal.AssetImportTask()
    for k, v in (("filename", f), ("destination_path", "/Game/CB/Audio/zombie"), ("automated", True), ("save", True), ("replace_existing", True)):
        t.set_editor_property(k, v)
    tasks.append(t)
for f in sorted(glob.glob(os.path.join(P, "SourceArt", "Sfx", "player", "*step*.wav"))):
    t = unreal.AssetImportTask()
    for k, v in (("filename", f), ("destination_path", "/Game/CB/Audio/player"), ("automated", True), ("save", True), ("replace_existing", True)):
        t.set_editor_property(k, v)
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
n = len([a for a in unreal.EditorAssetLibrary.list_assets("/Game/CB/Audio/player") if "step" in a])
open(os.path.join(P, "Saved", "cb_steps.txt"), "w").write("files %d assets %d zombie %d" % (len(tasks), n, len(unreal.EditorAssetLibrary.list_assets("/Game/CB/Audio/zombie"))))
