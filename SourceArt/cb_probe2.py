import unreal
for n in ["rifle_assault_west", "pistol_full_west", "pistol_compact_west", "smg_full_west", "shotgun_pump_west"]:
    for p in unreal.EditorAssetLibrary.list_assets("/Game/CB/Weapons/" + n, recursive=True, include_folder=False):
        a = unreal.EditorAssetLibrary.load_asset(p)
        if isinstance(a, unreal.StaticMesh):
            b = a.get_bounding_box()
            unreal.log("COOMBIE PROBE2 %s min=%s max=%s" % (n, b.min, b.max))
