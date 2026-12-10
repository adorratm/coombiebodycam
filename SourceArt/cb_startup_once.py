# Runs from the editor's Python startup scripts (Config/DefaultEngine.ini). Does nothing unless
# Saved/cb_run_build.flag exists; then it deletes the flag and runs the world build once, so a build can be
# queued without clicking in the editor. Flag content (optional): comma separated map ids to rebuild, e.g. "city".
import os, traceback, unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
FLAG = os.path.join(P, "Saved", "cb_run_build.flag")
LOG = os.path.join(P, "Saved", "cb_run_build.log")
if os.path.exists(FLAG):
    tokens = [m.strip() for m in open(FLAG, encoding="utf-8").read().split(",") if m.strip()]
    os.remove(FLAG)
    do_mixamo = "mixamo" in tokens
    no_maps = "nomaps" in tokens
    maps = [t for t in tokens if t not in ("mixamo", "nomaps")]
    with open(LOG, "w", encoding="utf-8") as log:
        log.write("start maps=%s\n" % maps)
    try:
        if do_mixamo:
            import sys
            sys.argv = ["cb_mixamo_myretarget.py"]
            exec(compile(open(os.path.join(P, "SourceArt", "cb_mixamo_myretarget.py"), encoding="utf-8").read(), "cb_mixamo_myretarget.py", "exec"), {"__name__": "cb_mixamo_myretarget"})
            with open(LOG, "a", encoding="utf-8") as log:
                log.write("mixamo retarget done\n")
        if do_mixamo and not maps and not no_maps:
            raise SystemExit
        src = open(os.path.join(P, "SourceArt", "cb_build_world.py"), encoding="utf-8").read()
        src = src.replace("ONLY_MAPS = []", "ONLY_MAPS = %r" % (["__none__"] if no_maps else (maps or ["city"])), 1)
        src = src.replace("REBUILD_MAPS = False", "REBUILD_MAPS = True", 1)
        exec(compile(src, "cb_build_world.py", "exec"), {"__name__": "cb_build_world"})
        fix = os.path.join(P, "SourceArt", "cb_fix_materials.py")
        if os.path.exists(fix):
            exec(compile(open(fix, encoding="utf-8").read(), "cb_fix_materials.py", "exec"), {"__name__": "cb_fix_materials"})
        with open(LOG, "a", encoding="utf-8") as log:
            log.write("DONE\n")
    except SystemExit:
        pass
    except Exception:
        with open(LOG, "a", encoding="utf-8") as log:
            log.write(traceback.format_exc())
