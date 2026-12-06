import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eal = unreal.EditorAssetLibrary
les.load_level("/Game/CB/Maps/L_Scratch")
unreal.log("COOMBIE SWAP2 cityExists=%s" % eal.does_asset_exist("/Game/CB/Maps/L_City"))
r = eal.rename_asset("/Game/CB/Maps/L_TmpRebuild", "/Game/CB/Maps/L_City")
unreal.log("COOMBIE SWAP2 renamed=%s" % r)
les.load_level("/Game/CB/Maps/L_City" if r else "/Game/CB/Maps/L_TmpRebuild")
