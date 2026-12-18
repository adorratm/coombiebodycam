"""A25.5: merged building chunks had Nanite on. A Nanite mesh's complex collision is built from its simplified
fallback mesh, which swallowed the low stair steps and closed the 1.2 m partition doorways (they still RENDER).
Building shells are plain boxes: turn Nanite off on the merged building / parapet meshes of every map so collision
comes from the full mesh again, and re-apply complex-as-simple. Editor job: py:cb_fix_building_nanite.py
-> Saved/cb_nanite_fix.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if les.is_in_play_in_editor():
    unreal.log_error("[COOMBIE] PIE is running - stop the game, then run this again")
    raise SystemExit
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
eal = unreal.EditorAssetLibrary
sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
GROUPS = ("merged_buildings", "merged_parapets")
log = []
maps = sorted(p.split(".")[0] for p in eal.list_assets("/Game/CB/Maps", recursive=False) if "/L_" in p)
seen = set()
for m in maps:
    if not les.load_level(m):
        log.append("%s: load failed" % m)
        continue
    n = 0
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.StaticMeshActor):
            continue
        if not (a.get_actor_label() or "").lower().startswith(GROUPS):
            continue
        mesh = a.static_mesh_component.static_mesh
        if not mesh or mesh.get_path_name() in seen:
            continue
        seen.add(mesh.get_path_name())
        try:
            ns = mesh.get_editor_property("nanite_settings")
            ns.set_editor_property("enabled", False)
            # apply_changes=True rebuilds the mesh (render + collision) from the full source geometry
            sms.set_nanite_settings(mesh, ns, True)
            bs = mesh.get_editor_property("body_setup")
            if bs:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            eal.save_loaded_asset(mesh)
            n += 1
        except Exception as ex:  # noqa
            log.append("  %s: %s" % (mesh.get_name(), ex))
    log.append("%s: %d building meshes without Nanite" % (m.split("/")[-1], n))
open(os.path.join(PROJECT, "Saved", "cb_nanite_fix.txt"), "w").write("\n".join(log))
les.load_level("/Game/CB/Maps/L_City")
unreal.log("[COOMBIE] building nanite fix: " + "; ".join(log))
