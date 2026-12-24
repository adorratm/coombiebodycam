"""Re-import repaired weapon glbs over the existing assets. Names in Saved/cb_reimport.txt (comma separated).
Editor job: py:cb_reimport_weapon.py -> Saved/cb_reimport_log.txt"""
import os
import unreal
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eal, out = unreal.EditorAssetLibrary, []
for n in open(os.path.join(PROJECT, "Saved", "cb_reimport.txt")).read().strip().split(","):
    path = "/Game/CB/Weapons/%s/%s/StaticMeshes/%s" % (n, n, n)
    old = unreal.load_asset(path)
    mats = [s.material_interface for s in old.static_materials] if old else []
    out.append("%s before %s mats %s" % (n, old.get_bounding_box() if old else None, [m.get_name() if m else None for m in mats]))
    t = unreal.AssetImportTask()
    t.filename = os.path.join(PROJECT, "SourceArt", "Weapons", n + ".glb")
    t.destination_path = "/Game/CB/Weapons/" + n
    t.automated, t.save, t.replace_existing = True, True, True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    new = unreal.load_asset(path)
    out.append("  imported %s" % [str(p) for p in t.get_editor_property("imported_object_paths")])
    for i, m in enumerate(mats):
        if m and i < len(new.static_materials):
            new.set_material(i, m)
    eal.save_loaded_asset(new, False)
    out.append("  after %s mats %s" % (new.get_bounding_box(), [s.material_interface.get_name() if s.material_interface else None for s in new.static_materials]))
open(os.path.join(PROJECT, "Saved", "cb_reimport_log.txt"), "w").write("\n".join(out))
