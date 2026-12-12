import unreal
w = unreal.EditorLoadingAndSavingUtils.load_map("/Game/CB/Maps/L_City")
out = []
for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor):
    lab = a.get_actor_label()
    if not lab.startswith("Merged_"): continue
    m = a.static_mesh_component.static_mesh
    out.append("%s mesh=%s" % (lab, m.get_path_name() if m else "NONE"))
open(unreal.Paths.project_saved_dir() + "probe_spawn.txt", "w", encoding="utf-8").write("\n".join(out))
