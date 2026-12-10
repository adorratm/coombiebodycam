# Editor Python startup script (Config/DefaultEngine.ini -> PythonScriptPluginSettings.StartupScripts).
# Runs a queued job when Saved/cb_run_build.flag exists - at editor start AND while the editor is open
# (polled every 3 s from a Slate tick), so builds can be queued without clicking in the editor.
# Flag content: comma separated tokens
#   <map id>   rebuild that map (cb_build_world.py with ONLY_MAPS / REBUILD_MAPS)
#   nomaps     run cb_build_world.py imports only (no map rebuild)
#   mixamo     retarget SourceArt/Mixamo/Player clips onto the operators (cb_mixamo_myretarget.py)
#   py:<file>  run SourceArt/<file>
import os, sys, traceback, unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
FLAG = os.path.join(P, "Saved", "cb_run_build.flag")
LOG = os.path.join(P, "Saved", "cb_run_build.log")


def _log(msg, mode="a"):
    with open(LOG, mode, encoding="utf-8") as f:
        f.write(msg + "\n")


def _run_file(name, argv=None):
    path = os.path.join(P, "SourceArt", name)
    sys.argv = [name] + (argv or [])
    exec(compile(open(path, encoding="utf-8").read(), name, "exec"), {"__name__": os.path.splitext(name)[0]})


def run_job():
    if not os.path.exists(FLAG):
        return
    tokens = [m.strip() for m in open(FLAG, encoding="utf-8").read().split(",") if m.strip()]
    os.remove(FLAG)
    _log("start %s" % tokens, "w")
    try:
        if "mixamo" in tokens:
            _run_file("cb_mixamo_myretarget.py")
            _log("mixamo retarget done")
        for t in tokens:
            if t.startswith("py:"):
                _run_file(t[3:])
                _log("ran %s" % t[3:])
        maps = [t for t in tokens if t not in ("mixamo", "nomaps", "sfreimport") and not t.startswith("py:")]
        if maps or "nomaps" in tokens or "sfreimport" in tokens:
            src = open(os.path.join(P, "SourceArt", "cb_build_world.py"), encoding="utf-8").read()
            src = src.replace("ONLY_MAPS = []", "ONLY_MAPS = %r" % (maps or ["__none__"]), 1)
            src = src.replace("REBUILD_MAPS = False", "REBUILD_MAPS = True", 1)
            if "sfreimport" in tokens:
                src = src.replace("REIMPORT_SKETCHFAB = False", "REIMPORT_SKETCHFAB = True", 1)
            exec(compile(src, "cb_build_world.py", "exec"), {"__name__": "cb_build_world"})
            if maps:
                fix = os.path.join(P, "SourceArt", "cb_fix_materials.py")
                if os.path.exists(fix):
                    _run_file("cb_fix_materials.py")
        _log("DONE")
    except Exception:
        _log(traceback.format_exc())


run_job()

_acc = [0.0]


def _poll(dt):
    _acc[0] += dt
    if _acc[0] < 3.0:
        return
    _acc[0] = 0.0
    if os.path.exists(FLAG):
        run_job()


try:
    unreal.register_slate_post_tick_callback(_poll)
except Exception:  # noqa
    pass
