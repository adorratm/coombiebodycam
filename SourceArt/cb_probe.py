import unreal, collections
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/CB/Maps/L_City")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.log("COOMBIE PROBE world=%s" % w.get_path_name())
acts = unreal.EditorLevelLibrary.get_all_level_actors()
m = [a for a in acts if str(a.get_folder_path()) == "Merged"]
unreal.log("COOMBIE PROBE merged=%s" % [a.get_actor_label() for a in m])
g = 0
for a in acts:
    if isinstance(a, unreal.StaticMeshActor):
        mt = a.static_mesh_component.get_material(0)
        if mt and "Glass" in mt.get_name():
            g += 1
unreal.log("COOMBIE PROBE glass actors=%d total=%d" % (g, len(acts)))
