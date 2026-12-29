"""A38: bounds, materials and Nanite state of our prop models and the Derelict kit -> Saved/cb_prop_sizes.json"""
import json
import os
import unreal
SP = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
res = {}
for root in ("/Game/CB/Env/Props", "/Game/DerelictCorridor/Assets"):
    for a in unreal.EditorAssetLibrary.list_assets(root, True, False):
        k = a.split(".")[0]
        if root.endswith("Props") and "/StaticMeshes/" not in k:
            continue
        if root.endswith("Assets") and "/SM_" not in k:
            continue
        m = unreal.load_asset(k)
        if isinstance(m, unreal.StaticMesh):
            b = m.get_bounding_box()
            res[k] = [[round(v, 1) for v in (b.min.x, b.min.y, b.min.z)], [round(v, 1) for v in (b.max.x, b.max.y, b.max.z)], m.get_num_triangles(0),
                      bool(unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_nanite_settings(m).enabled)]
json.dump(res, open(os.path.join(SP, "Saved", "cb_prop_sizes.json"), "w"), indent=0)
