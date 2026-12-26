"""A31: MetaHuman optional core data present? copies Epic's example scripts to Saved/mh_examples for reading -> Saved/cb_metahuman2.txt"""
import os
import shutil
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
E = unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_dir())
b = os.path.join(E, "Plugins", "MetaHuman", "MetaHumanCharacter")
o = ["top %s" % sorted(os.listdir(b)), "content %s" % sorted(os.listdir(os.path.join(b, "Content")))]
for r, ds, fs in os.walk(b):
    low = r.lower()
    if any(k in low for k in ("optional", "preset", "groom", "wardrobe")) and fs:
        o.append("%s : %d files %.0f MB" % (r[len(b):], len(fs), sum(os.path.getsize(os.path.join(r, f)) for f in fs) / 1e6))
u = shutil.disk_usage(P); o.append("project disk free GB %.0f" % (u.free / 1e9))
u = shutil.disk_usage(E); o.append("engine disk free GB %.0f" % (u.free / 1e9))
d = os.path.join(P, "Saved", "mh_examples")
shutil.copytree(os.path.join(b, "Content", "Python"), d, dirs_exist_ok=True)
open(os.path.join(P, "Saved", "cb_metahuman2.txt"), "w", encoding="utf-8").write("\n".join(o))
