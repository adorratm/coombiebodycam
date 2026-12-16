"""A25.4: doorways were sealed by DECOR. The merged 'windows' group (frames, plates, the grime band that runs along
the wall foot straight across every doorway) kept its collision although the merge asked for NoCollision. Strip the
collision from the merged decor meshes themselves (no simple shapes, no complex-as-simple) and set the actors to the
NoCollision profile, in every map, then save. Editor job: py:cb_fix_decor_collision.py -> Saved/cb_decor_fix.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor():
    unreal.log_error("[COOMBIE] PIE is running - stop the game, then run this again")
    raise SystemExit
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
eal = unreal.EditorAssetLibrary
DECOR = ("merged_windows", "merged_dashes", "merged_patches", "merged_setpieces", "merged_sandbags")
log = []
maps = sorted(p.split(".")[0] for p in eal.list_assets("/Game/CB/Maps", recursive=False) if "/L_" in p)
done_meshes = set()
for m in maps:
    if not les.load_level(m):
        log.append("%s: load failed" % m)
        continue
    n = 0
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.StaticMeshActor):
            continue
        label = (a.get_actor_label() or "").lower()
        if not label.startswith(DECOR):
            continue
        c = a.static_mesh_component
        c.set_collision_profile_name("NoCollision")
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_editor_property("can_character_step_up_on", unreal.CanBeCharacterBase.ECB_NO)
        mesh = c.static_mesh
        if mesh and mesh.get_path_name() not in done_meshes:
            done_meshes.add(mesh.get_path_name())
            try:
                sms.remove_collisions(mesh)
                bs = mesh.get_editor_property("body_setup")
                if bs:
                    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
                eal.save_loaded_asset(mesh)
            except Exception as ex:  # noqa
                log.append("  mesh %s: %s" % (mesh.get_name(), ex))
        n += 1
    les.save_current_level()
    log.append("%s: %d decor actors set to NoCollision" % (m.split("/")[-1], n))
open(os.path.join(PROJECT, "Saved", "cb_decor_fix.txt"), "w").write("\n".join(log))
les.load_level("/Game/CB/Maps/L_City")
unreal.log("[COOMBIE] decor collision fix: " + "; ".join(log))
