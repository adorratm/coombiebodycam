"""A33: takes the pack's Cinematics_WP instance out of the village (it loads the pack's broken menu blueprints) -> Saved/cb_drop_cinematics.txt
The removed actor file is moved to Saved/removed_actors, not deleted."""
import os
import shutil
import stat
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = []
ar = unreal.AssetRegistryHelpers.get_asset_registry()
opt = unreal.AssetRegistryDependencyOptions(True, True, True, True, True)
for r in ar.get_referencers("/Game/Maps/Cinematics_WP", opt) or []:
    r = str(r)
    deps = [str(d) for d in ar.get_dependencies(r, opt) or []]
    o.append("%s deps %s" % (r, deps[:8]))
    if "/__ExternalActors__/Maps/MedievalVillage_P_WP/" not in r:
        continue
    cls = [str(a.asset_class_path.asset_name) for a in ar.get_assets_by_package_name(r)]
    f = os.path.join(P, "Content", r[len("/Game/"):] + ".uasset")
    o.append("  class %s file %s %s" % (cls, os.path.exists(f), os.path.getsize(f) if os.path.exists(f) else 0))
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if "MedievalVillage" in w.get_path_name():
        o.append("  village is open, not touched")
        continue
    if cls and all("LevelInstance" in c or "PackedLevel" in c for c in cls):
        d = os.path.join(P, "Saved", "removed_actors")
        os.makedirs(d, exist_ok=True)
        os.chmod(f, os.stat(f).st_mode | stat.S_IWRITE)
        shutil.move(f, os.path.join(d, os.path.basename(f)))
        ar.scan_paths_synchronous(["/Game/__ExternalActors__/Maps/MedievalVillage_P_WP"], True)
        o.append("  moved")
o.append("level holds: %s" % [str(d) for d in (ar.get_dependencies("/Game/Maps/Cinematics_WP", opt) or [])][:40])
open(os.path.join(P, "Saved", "cb_drop_cinematics.txt"), "w").write("\n".join(o))
