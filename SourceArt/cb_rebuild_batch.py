"""Rebuild several maps one after another, unattended. For each id in Saved/cb_batch_ids.txt (comma separated):
open the scratch map, move the old .umap to _to_delete/<name>_<stamp>.umap, rebuild, and put the old file back if the
rebuild failed. Editor job: py:cb_rebuild_batch.py -> Saved/cb_batch.txt. Create Saved/cb_batch.stop to stop after the current map."""
import os
import time
import traceback
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SAVED = os.path.join(PROJECT, "Saved")
MAPS = os.path.join(PROJECT, "Content", "CB", "Maps")
BACK = os.path.join(PROJECT, "_to_delete")
STAMP = time.strftime("%m%d_%H%M")
STOP = os.path.join(SAVED, "cb_batch.stop")
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
Q = {"ids": [i.strip() for i in open(os.path.join(SAVED, "cb_batch_ids.txt")).read().split(",") if i.strip()], "busy": False, "wait": 0.0}


def note(m, mode="a"):
    with open(os.path.join(SAVED, "cb_batch.txt"), mode, encoding="utf-8") as f:
        f.write(time.strftime("%H:%M:%S ") + m + "\n")


def names(mid):
    name = "L_%s.umap" % mid.capitalize()
    cur, bak = os.path.join(MAPS, name), os.path.join(BACK, name.replace(".umap", "_%s.umap" % STAMP))
    return cur, bak


def move_away(mid):
    cur, bak = names(mid)
    if not les.load_level("/Game/CB/Maps/L_Scratch"):
        raise RuntimeError("scratch map did not open")
    unreal.SystemLibrary.collect_garbage()
    old = os.path.getsize(cur) if os.path.exists(cur) else 0
    if old:
        os.replace(cur, bak)
    return old


def build(mid, old):
    cur, bak = names(mid)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/CB/Maps"], True)
    t = time.time()
    try:
        src = open(os.path.join(PROJECT, "SourceArt", "cb_build_world.py"), encoding="utf-8").read()
        src = src.replace("ONLY_MAPS = []", "ONLY_MAPS = %r" % [mid], 1).replace("REBUILD_MAPS = False", "REBUILD_MAPS = True", 1)
        exec(compile(src, "cb_build_world.py", "exec"), {"__name__": "cb_build_world"})
        new = os.path.getsize(cur) if os.path.exists(cur) else 0
        if new < 100000:
            raise RuntimeError("map file is only %d bytes" % new)
        note("%s OK %.1f min, %d -> %d KB" % (mid, (time.time() - t) / 60.0, old // 1024, new // 1024))
    except Exception:
        note("%s FAILED\n%s" % (mid, traceback.format_exc()))
        if old:
            les.load_level("/Game/CB/Maps/L_Scratch")
            unreal.SystemLibrary.collect_garbage()
            os.replace(bak, cur)
            note("%s: old map restored" % mid)


def tick(dt):
    if Q["busy"]:
        return
    Q["wait"] += dt
    if Q["wait"] < 3.0 or les.is_in_play_in_editor():
        return
    Q["busy"], Q["wait"] = True, 0.0
    try:
        if not Q.get("cur") and (not Q["ids"] or os.path.exists(STOP)):
            unreal.unregister_slate_post_tick_callback(handle)
            note("BATCH DONE, left: %s" % Q["ids"])
            fix = os.path.join(PROJECT, "SourceArt", "cb_fix_materials.py")
            if os.path.exists(fix):
                exec(compile(open(fix, encoding="utf-8").read(), "cb_fix_materials.py", "exec"), {"__name__": "cb_fix_materials"})
            return
        if Q.get("cur"):
            mid, old = Q.pop("cur")
            build(mid, old)
        else:
            mid = Q["ids"].pop(0)
            note("%s start" % mid)
            Q["cur"] = (mid, move_away(mid))
            Q["wait"] = -15.0  # the editor must notice that the old file is gone, or it refuses to rebuild
    except Exception:
        note("batch error\n" + traceback.format_exc())
    finally:
        Q["busy"] = False


if os.path.exists(STOP):
    os.remove(STOP)
note("BATCH %s" % Q["ids"], "w")
handle = unreal.register_slate_post_tick_callback(tick)
