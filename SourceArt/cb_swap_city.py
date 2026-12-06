"""The city rebuild landed in L_TmpRebuild (L_City was open, so it could not be deleted). Swap it in.
Old L_City is backed up at Saved/MapBackup/L_City_before_rebuild.umap."""
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eal = unreal.EditorAssetLibrary
les.load_level("/Game/CB/Maps/L_Scratch")
d = eal.delete_asset("/Game/CB/Maps/L_City")
r = eal.rename_asset("/Game/CB/Maps/L_TmpRebuild", "/Game/CB/Maps/L_City") if d else False
unreal.log("COOMBIE SWAP deleted=%s renamed=%s" % (d, r))
les.load_level("/Game/CB/Maps/L_City" if r or not d else "/Game/CB/Maps/L_TmpRebuild")
