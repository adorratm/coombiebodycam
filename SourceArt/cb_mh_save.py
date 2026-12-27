"""A31: saves /Game/CB/MetaHumans and reports the project switches MetaHuman needs -> Saved/cb_mh_save.txt"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = ["saved %s" % unreal.EditorAssetLibrary.save_directory("/Game/CB/MetaHumans", False, True)]
for v in ("r.VirtualTextures", "r.SkinCache.CompileShaders", "r.GPUSkin.Support16BitBoneIndex", "r.GPUSkin.UnlimitedBoneInfluences", "r.SkinCache.Mode", "r.HairStrands.Enable", "r.HairStrands.Cards", "r.VT.EnableAutoImport", "r.Substrate"):
    o.append("%s = %s" % (v, unreal.SystemLibrary.get_console_variable_int_value(v)))
open(os.path.join(P, "Saved", "cb_mh_save.txt"), "w", encoding="utf-8").write("\n".join(o))
