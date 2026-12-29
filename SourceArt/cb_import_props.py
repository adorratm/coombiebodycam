"""A42: our own props from SourceArt/Props/*.glb -> /Game/CB/Env/Props/<name>. Editor job: py:cb_import_props.py -> Saved/cb_import_props.txt"""
import glob
import os
import unreal

P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = []
try:
    if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
        raise RuntimeError("the game is running")
    for f in glob.glob(os.path.join(P, "SourceArt", "Props", "*.glb")):
        n = os.path.splitext(os.path.basename(f))[0]
        dest = "/Game/CB/Env/Props/" + n
        if unreal.EditorAssetLibrary.does_directory_exist(dest):
            o.append("%s is there already" % n)
            continue
        t = unreal.AssetImportTask()
        for k, v in (("filename", f), ("destination_path", dest), ("automated", True), ("replace_existing", True), ("save", True)):
            t.set_editor_property(k, v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        for a in unreal.EditorAssetLibrary.list_assets(dest, True):
            m = unreal.load_asset(a)
            if isinstance(m, unreal.StaticMesh):
                b = m.get_bounding_box()
                o.append("%s size %.1f %.1f %.1f" % (a, b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z))
            else:
                o.append(a)
    o.append("DONE")
except Exception as ex:  # noqa
    o.append("FAILED %s" % ex)
open(os.path.join(P, "Saved", "cb_import_props.txt"), "w", encoding="utf-8").write("\n".join(o))
