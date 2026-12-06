"""COOMBIE: set the usage flags our master materials need (skeletal mesh, Nanite, ISM) and resave them,
otherwise UE swaps in the grey default material at runtime. Safe to run any time."""
import unreal
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
FLAGS = ["used_with_skeletal_mesh", "used_with_nanite", "used_with_instanced_static_meshes", "used_with_static_lighting"]
n = 0
for p in eal.list_assets("/Game/CB/Materials", recursive=True, include_folder=False):
    a = eal.load_asset(p)
    if not isinstance(a, unreal.Material):
        continue
    changed = False
    for f in FLAGS:
        try:
            if not a.get_editor_property(f):
                a.set_editor_property(f, True)
                changed = True
        except Exception as ex:
            unreal.log_warning("COOMBIE flag %s on %s: %s" % (f, p, ex))
    if changed:
        mel.recompile_material(a)
        eal.save_loaded_asset(a)
        n += 1
        unreal.log("COOMBIE: usage flags fixed on %s" % p)
for p in eal.list_assets("/Game/CB/Materials/Operators", recursive=True, include_folder=False):
    a = eal.load_asset(p)
    if isinstance(a, unreal.MaterialInstanceConstant):
        eal.save_loaded_asset(a, False)
unreal.log("COOMBIE: material usage pass done (%d masters updated)" % n)
