"""Shortens a running cb_bounds_check: only the maps named in Saved/cb_bounds_keep.txt stay in its list (those already done are kept)."""
import gc
import os
import unreal

P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
keep = open(os.path.join(P, "Saved", "cb_bounds_keep.txt")).read().split()
for d in gc.get_objects():
    if isinstance(d, dict) and d.get("__name__") == "cb_bounds_check" and "ROWS" in d:
        i = d["S"]["i"]
        d["ROWS"][i + 1:] = [r for r in d["ROWS"][i + 1:] if r[0].split("/")[-1] in keep]
        d["MAPS"][:] = [r[0] for r in d["ROWS"]]
        print("left", d["MAPS"][i:])
