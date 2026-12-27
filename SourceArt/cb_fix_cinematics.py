"""A33: the village contains the pack's Cinematics_WP map, which drags the pack's own broken menu game mode in ("Blueprint Asset Compilation Errors"
at every Play). Takes the game mode off that map -> Saved/cb_fix_cinematics.txt"""
import os
import stat
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = []
f = os.path.join(P, "Content", "Maps", "Cinematics_WP.umap")
os.chmod(f, os.stat(f).st_mode | stat.S_IWRITE)
w = unreal.load_asset("/Game/Maps/Cinematics_WP")
s = w.get_world_settings()
o.append("was %s" % s.get_editor_property("default_game_mode"))
s.set_editor_property("default_game_mode", None)
o.append("now %s saved %s" % (s.get_editor_property("default_game_mode"), unreal.EditorAssetLibrary.save_asset("/Game/Maps/Cinematics_WP", False)))
open(os.path.join(P, "Saved", "cb_fix_cinematics.txt"), "w").write("\n".join(o))
