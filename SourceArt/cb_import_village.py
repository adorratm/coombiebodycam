"""A29: brings the Medieval Village Megascans sample (Epic / Quixel, free) into Content/. Finishes _village_stage, then moves it.
Editor job -> Saved/cb_import_village.txt"""
import os
import shutil
import time
import unreal
P = os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SRC = os.path.join(os.path.dirname(P), "MedievalVillageMegascansS", "Content")
ST, DST = os.path.join(P, "_village_stage"), os.path.join(P, "Content")
T0, out = time.time(), []


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_import_village.txt"), "w").write("\n".join(out))


try:
    n = k = 0
    for d, subs, files in os.walk(SRC):
        rel = os.path.relpath(d, SRC)
        if rel.split(os.sep)[0] in ("Cinematics", "Audio"):
            continue
        for sub in (ST, DST):
            pass
        os.makedirs(os.path.join(ST, rel), exist_ok=True)
        have = {e.name: e.stat().st_size for e in os.scandir(os.path.join(ST, rel)) if e.is_file()}
        for e in os.scandir(d):
            if e.is_file():
                n += 1
                if have.get(e.name) != e.stat().st_size:
                    shutil.copyfile(e.path, os.path.join(ST, rel, e.name))
                    k += 1
    w("files %d copied now %d" % (n, k))

    def move(a, b):
        if not os.path.exists(b):
            os.rename(a, b)
        elif os.path.isdir(a):
            for x in os.listdir(a):
                move(os.path.join(a, x), os.path.join(b, x))
    for x in os.listdir(ST):
        move(os.path.join(ST, x), os.path.join(DST, x))
    w("DONE moved, left in stage: %s" % os.listdir(ST))
except Exception as ex:  # noqa
    w("FAILED %s" % ex)
