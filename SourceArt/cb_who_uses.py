"""A33: who references the broken demo blueprints of the village pack -> Saved/cb_who_uses.txt (changes nothing)"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ar = unreal.AssetRegistryHelpers.get_asset_registry()
opt = unreal.AssetRegistryDependencyOptions(True, True, True, True, True)
o, seen = [], set()


def up(p, d):
    if d > 4 or p in seen:
        return
    seen.add(p)
    for r in ar.get_referencers(p, opt) or []:
        o.append("%s%s <- %s" % ("  " * d, p, r))
        up(str(r), d + 1)


for n in ("/Game/Blueprints/Gameplay/BP_FPCharacterBase", "/Game/Blueprints/BP_GameMode_MainMenu"):
    up(n, 0)
open(os.path.join(P, "Saved", "cb_who_uses.txt"), "w").write("\n".join(o[:200]))
