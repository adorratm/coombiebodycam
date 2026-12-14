"""Reimport the given real (sfw_*) weapon glbs over their existing assets (editor job: py:cb_reimport_weapons.py).
Edit NAMES when a weapon glb changes."""
import os
import unreal

NAMES = ["sfw_mac10", "sfw_barrett", "sfw_double_barrel", "melee_balyoz", "melee_katana"]
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
tasks = []
for n in NAMES:
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(PROJECT, "SourceArt", "Weapons", n + ".glb"))
    t.set_editor_property("destination_path", "/Game/CB/Weapons/" + n)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    unreal.log("[COOMBIE] reimported %s -> %s" % (t.get_editor_property("filename"), list(t.get_editor_property("imported_object_paths"))))
