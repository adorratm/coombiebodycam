"""A28: copy the Derelict Corridor sample (Epic / Quixel, free, Fab Standard) into this project and describe its map.
Editor job: py:cb_import_derelict.py -> Saved/cb_derelict.txt. The pack is not in git (Content/ is ignored)."""
import os
import shutil
import time
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(os.path.dirname(os.path.normpath(PROJECT)), "DerelictCorridorMegascans", "Content")
DST = os.path.join(PROJECT, "Content")
out = []


def save():
    open(os.path.join(PROJECT, "Saved", "cb_derelict.txt"), "w", encoding="utf-8").write("\n".join(out))


try:
    t = time.time()
    for sub in ("DerelictCorridor", os.path.join("__ExternalActors__", "DerelictCorridor"), os.path.join("__ExternalObjects__", "DerelictCorridor")):
        a, b = os.path.join(SRC, sub), os.path.join(DST, sub)
        if os.path.isdir(a) and not os.path.isdir(b):
            shutil.copytree(a, b)
    out.append("copied in %.0f s" % (time.time() - t))
    save()
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.scan_paths_synchronous(["/Game/DerelictCorridor", "/Game/__ExternalActors__/DerelictCorridor"], True)
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    out.append("map loads: %s" % les.load_level("/Game/DerelictCorridor/Maps/DerelictCorridor"))
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    acts = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    kinds, lo, hi = {}, [1e9] * 3, [-1e9] * 3
    rows = []
    for a in acts:
        k = a.get_class().get_name()
        kinds[k] = kinds.get(k, 0) + 1
        o, e = a.get_actor_bounds(False)
        if 1 < e.length() < 20000 and ("Mesh" in k or "Packed" in k or "BP" in k):
            for i, (c, x) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
                lo[i], hi[i] = min(lo[i], c - x), max(hi[i], c + x)
            if e.length() > 150:
                rows.append("%s | %s | c %.0f %.0f %.0f | e %.0f %.0f %.0f" % (k, a.get_actor_label(), o.x, o.y, o.z, e.x, e.y, e.z))
        elif "Mesh" not in k and "Packed" not in k:
            rows.append("%s | %s | at %s" % (k, a.get_actor_label(), a.get_actor_location()))
    out.append("actors %d kinds %s" % (len(acts), kinds))
    out.append("bounds %s .. %s" % ([round(x) for x in lo], [round(x) for x in hi]))
    out += rows
except Exception as ex:  # noqa
    import traceback
    out.append(traceback.format_exc())
save()
