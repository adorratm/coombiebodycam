"""A33: who references the broken demo blueprints of the village pack -> Saved/cb_who_uses.txt (changes nothing)"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ar = unreal.AssetRegistryHelpers.get_asset_registry()
opt = unreal.AssetRegistryDependencyOptions(True, True, True, True, True)
o, seen = [], set()


def up(p, d):
    if d > 6 or p in seen or p == "/Game/Maps/MedievalVillage_P_WP":
        return
    seen.add(p)
    for r in ar.get_referencers(p, opt) or []:
        o.append("%s%s <- %s" % ("  " * d, p, r))
        up(str(r), d + 1)


for n in ("/Game/Blueprints/Gameplay/BP_FPCharacterBase", "/Game/Blueprints/BP_GameMode_MainMenu"):
    up(n, 0)
o.append("--- village itself needs:")
for d in ar.get_dependencies("/Game/Maps/MedievalVillage_P_WP", opt) or []:
    if "/Maps/" in str(d) or "Blueprint" in str(d) or "/BP_" in str(d):
        o.append(str(d))
o.append("--- maps placed in the village:")
for r in ar.get_referencers("/Game/Maps/MedievalVillage_P_WP", opt) or []:
    for d in ar.get_dependencies(str(r), opt) or []:
        if ("/Game/Maps/" in str(d) and "MedievalVillage_P_WP" not in str(d)) or str(d) in seen:
            o.append("%s -> %s" % (r, d))
open(os.path.join(P, "Saved", "cb_who_uses.txt"), "w").write("\n".join(o[:400]))
