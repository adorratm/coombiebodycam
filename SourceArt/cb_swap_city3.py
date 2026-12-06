import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/CB/Maps/L_TmpRebuild")
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
ok = unreal.EditorLoadingAndSavingUtils.save_map(w, "/Game/CB/Maps/L_City")
unreal.log("COOMBIE SWAP3 saved_as_city=%s" % ok)
les.load_level("/Game/CB/Maps/L_City")
