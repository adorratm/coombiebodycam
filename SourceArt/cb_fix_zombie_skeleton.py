"""Load every zombie skeletal mesh so the engine merges any bones a mesh needs into its skeleton
(e.g. Parasite's JawDowm/JawUp on the common Copzombie skeleton), then save every zombie skeleton.
Editor job: py:cb_fix_zombie_skeleton.py. Log: Saved/zskel.txt."""
import os
import unreal

_les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if _les and _les.is_in_play_in_editor():
    unreal.log_error("[COOMBIE] PIE is running - stop the game, then run this again")
    raise SystemExit

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eal = unreal.EditorAssetLibrary
log = []
skels = {}
for p in eal.list_assets("/Game/CB/Zombies", recursive=True):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.SkeletalMesh):
        s = a.get_editor_property("skeleton")
        if s is not None:
            skels[s.get_path_name()] = s
for path, s in skels.items():
    ok = eal.save_loaded_asset(s, only_if_is_dirty=False)
    log.append("%s saved=%s" % (path, ok))
open(os.path.join(PROJECT, "Saved", "zskel.txt"), "w").write("\n".join(log))
unreal.log("[COOMBIE] zombie skeletons: " + "; ".join(log))
