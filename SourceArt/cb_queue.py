"""A36: several editor jobs one after the other. Saved/cb_queue.json = [{"script": "x.py", "files": {"cb_a.txt": "text"}, "out": "cb_x_out.txt", "keep": "name.txt", "max": 900}, ...]
files = written to Saved/ before the job, out = the job's report (done when it holds DONE / FAILED / timeout), keep = copy of the report. -> Saved/cb_queue.txt
Waits until the editor has settled and nobody is playing."""
import json
import os
import time
import traceback
import unreal

QP = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
QS = os.path.join(QP, "Saved")
QJ = json.load(open(os.path.join(QS, "cb_queue.json"), encoding="utf-8"))
QL = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
Q = {"i": 0, "state": "wait", "t": time.time(), "ready": time.time() + 45, "log": []}


def qlog(m):
    Q["log"].append("%s %s" % (time.strftime("%H:%M:%S"), m))
    open(os.path.join(QS, "cb_queue.txt"), "w", encoding="utf-8").write("\n".join(Q["log"]))


def qtick(dt):
    try:
        now = time.time()
        if now < Q["ready"]:
            return
        Q["ready"] = now + 1.0
        if Q["i"] >= len(QJ):
            unreal.unregister_slate_post_tick_callback(qhandle)
            qlog("ALL DONE")
            return
        job = QJ[Q["i"]]
        rep = os.path.join(QS, job["out"])
        if Q["state"] == "wait":
            if QL.is_in_play_in_editor():
                return
            for k, v in job.get("files", {}).items():
                open(os.path.join(QS, k), "w", encoding="utf-8").write(v)
            if os.path.exists(rep):
                os.remove(rep)
            qlog("start %s" % job["script"])
            Q["state"], Q["t"] = "run", now
            src = open(os.path.join(QP, "SourceArt", job["script"]), encoding="utf-8").read()
            exec(compile(src, job["script"], "exec"), {"__name__": os.path.splitext(job["script"])[0]})
        else:
            txt = open(rep, encoding="utf-8", errors="replace").read() if os.path.exists(rep) else ""
            last = txt.strip().split("\n")[-1] if txt.strip() else ""
            over = now - Q["t"] > job.get("max", 900)
            if over or any(k in last for k in ("DONE", "FAILED", "timeout")):
                if job.get("keep"):
                    open(os.path.join(QS, job["keep"]), "w", encoding="utf-8").write(txt)
                qlog("%s: %s" % (job["script"], "too long" if over else last))
                Q["i"], Q["state"], Q["ready"] = Q["i"] + 1, "wait", now + 12
    except Exception:  # noqa
        qlog(traceback.format_exc())
        Q["i"], Q["state"], Q["ready"] = Q["i"] + 1, "wait", time.time() + 12


qhandle = unreal.register_slate_post_tick_callback(qtick)
