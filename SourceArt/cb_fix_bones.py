"""A32: puts the Soldier zombie's missing bones into its skeleton and saves it -> Saved/cb_fix_bones.txt"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = []
for n in ("Soldier",):
    p = "/Game/CB/Zombies/Zed/%s/%s" % (n, n)
    if not unreal.EditorAssetLibrary.does_asset_exist(p):
        continue
    unreal.SystemLibrary.execute_console_command(None, "cb.fix.Bones %s.%s" % (p, n))
    sk = unreal.load_asset(p).skeleton.get_path_name()
    unreal.EditorAssetLibrary.save_asset(p, False)
    o.append("%s skeleton %s saved %s" % (n, sk, unreal.EditorAssetLibrary.save_asset(sk.split(".")[0], False)))
open(os.path.join(P, "Saved", "cb_fix_bones.txt"), "w").write("\n".join(o))
