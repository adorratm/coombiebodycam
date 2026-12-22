"""A26: M_CB_BodycamLens - barrel distortion of a chest-worn wide-angle camera, applied after tonemapping.
The corners stay in place and the centre is magnified, so no black border appears. Param: Strength (0 = off).
Editor job: py:cb_make_lens.py -> Saved/cb_lens.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
PATH = "/Game/CB/Materials/M_CB_BodycamLens"
log = []
try:
    if eal.does_asset_exist(PATH):
        mat = unreal.load_asset(PATH)
        mel.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_CB_BodycamLens", "/Game/CB/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    loc = None
    for n in ("BL_SCENE_COLOR_AFTER_TONEMAPPING", "BL_AFTER_TONEMAPPING"):
        loc = loc or getattr(unreal.BlendableLocation, n, None)
    if loc is None:
        raise RuntimeError("no after-tonemapping location in %s" % [x for x in dir(unreal.BlendableLocation) if x.startswith("BL")])
    mat.set_editor_property("blendable_location", loc)

    scr = mel.create_material_expression(mat, unreal.MaterialExpressionScreenPosition, -900, 0)
    k = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 200)
    k.set_editor_property("parameter_name", "Strength")
    k.set_editor_property("default_value", 0.2)
    cus = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
    ins = []
    for n in ("UV", "K"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    cus.set_editor_property("inputs", ins)
    cus.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    cus.set_editor_property("description", "BarrelUV")
    cus.set_editor_property("code", "float2 d = UV - 0.5;\nfloat2 a = d * float2(1.7778, 1.0);\n"
                            "float r2 = dot(a, a) / 1.0401;\nreturn 0.5 + d * (1.0 + K * r2) / (1.0 + K);")
    tex = mel.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -300, 0)
    tex.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    tex.set_editor_property("filtered", True)
    ok = [mel.connect_material_expressions(scr, "ViewportUV", cus, "UV"),
          mel.connect_material_expressions(k, "", cus, "K"),
          mel.connect_material_expressions(cus, "", tex, "Coordinates") or mel.connect_material_expressions(cus, "", tex, "UVs"),
          mel.connect_material_property(tex, "Color", unreal.MaterialProperty.MP_EMISSIVE_COLOR)]
    mel.recompile_material(mat)
    log.append("connections %s location %s" % (ok, loc))
    if all(ok):
        eal.save_loaded_asset(mat)
        log.append("saved")
    else:
        eal.delete_asset(PATH)  # a half-wired lens would black out the screen
        log.append("NOT saved: a connection failed")
except Exception as ex:  # noqa
    log.append("FAILED: %s" % ex)
open(os.path.join(PROJECT, "Saved", "cb_lens.txt"), "w").write("\n".join(log))
unreal.log("[COOMBIE] lens: " + "; ".join(log))
