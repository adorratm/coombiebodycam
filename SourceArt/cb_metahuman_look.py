"""A31: is MetaHuman Creator (plugin + core data) on this machine, and what may Python call? -> Saved/cb_metahuman.txt (changes nothing)"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
E = unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_dir())
o = ["engine %s" % unreal.SystemLibrary.get_engine_version()]
base = os.path.join(E, "Plugins", "MetaHuman")
for d in sorted(os.listdir(base)) if os.path.isdir(base) else []:
    o.append("plugin %s" % d)
c = os.path.join(base, "MetaHumanCharacter", "Content")
if os.path.isdir(c):
    for d in sorted(os.listdir(c)):
        q = os.path.join(c, d)
        n = s = 0
        for r, _, fs in os.walk(q):
            for f in fs:
                n += 1
                s += os.path.getsize(os.path.join(r, f))
        o.append("  %s files %d %.0f MB" % (d, n, s / 1e6))
    py = os.path.join(c, "Python")
    for r, _, fs in os.walk(py):
        o += ["  py " + os.path.relpath(os.path.join(r, f), py) for f in fs]
o.append("api %s" % [n for n in dir(unreal) if n.startswith("MetaHuman")][:120])
o.append("mounted %s" % [str(x) for x in unreal.PluginBlueprintLibrary.get_enabled_plugin_names() if "MetaHuman" in str(x)])
open(os.path.join(P, "Saved", "cb_metahuman.txt"), "w", encoding="utf-8").write("\n".join(o))
