"""A27: materials for /Game/CB/Quantum (BaseColor + DirectX normal + ORM), skin with subsurface, compatible skeletons with the
Lyra mannequin so its rifle/pistol clips play on the soldier. Editor job: py:cb_quantum_materials.py -> Saved/cb_quantum_mat.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DST = "/Game/CB/Quantum"
mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MP, ST = unreal.MaterialProperty, unreal.MaterialSamplerType
rep = []


def tex(n):
    return unreal.load_asset("%s/Textures/%s" % (DST, n))


def master(name, kind):
    path = "%s/%s" % (DST, name)
    m = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, DST, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    ok = []

    def link(a, out, prop):
        ok.append(mel.connect_material_property(a, out, prop))

    def tp(p, sampler, default):
        t = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 300 * len(ok))
        t.set_editor_property("parameter_name", p)
        t.set_editor_property("texture", default)
        t.set_editor_property("sampler_type", sampler)
        return t

    base = tp("BaseColor", ST.SAMPLERTYPE_COLOR, tex("T_Jeans_Bege_BaseColor"))
    tint = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -700, -200)
    tint.set_editor_property("parameter_name", "ClothTint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, -50)
    ok.append(mel.connect_material_expressions(base, "RGB", mul, "A"))
    ok.append(mel.connect_material_expressions(tint, "", mul, "B"))
    link(mul, "", MP.MP_BASE_COLOR)
    link(tp("Normal", ST.SAMPLERTYPE_NORMAL, tex("T_Jeans_Normal")), "RGB", MP.MP_NORMAL)
    orm = tp("ORM", ST.SAMPLERTYPE_MASKS, tex("T_Jeans_OcclusionRoughnessMetallic"))
    link(orm, "R", MP.MP_AMBIENT_OCCLUSION)
    link(orm, "G", MP.MP_ROUGHNESS)
    link(orm, "B", MP.MP_METALLIC)
    if kind == "skin":
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
        one = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -350, 500)
        one.set_editor_property("r", 0.6)
        link(one, "", MP.MP_OPACITY)
    if kind == "masked":
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        link(base, "A", MP.MP_OPACITY_MASK)
    if kind == "hidden":
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        zero = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -350, 500)
        zero.set_editor_property("r", 0.0)
        link(zero, "", MP.MP_OPACITY_MASK)
    mel.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    rep.append("%s links %s" % (name, "all ok" if all(ok) else ok))
    return m


CLOTH, SKIN, MASK, HIDE = master("M_CB_QCloth", ""), master("M_CB_QSkin", "skin"), master("M_CB_QMasked", "masked"), master("M_CB_QHidden", "hidden")
SLOTS = {  # material slot: (master, base colour, normal/ORM prefix)
    "M_Cap": (CLOTH, "T_Cap_Bege_BaseColor", "T_Cap"),
    "M_Holster_Hard": (CLOTH, "M_Holster_Hard_Bege_BaseColor", "M_Holster_Hard"),
    "M_Eyeball": (CLOTH, "T_Eyeball_BaseColor", "T_Eyeball"),
    "M_Sclera": (HIDE, "T_Sclera_BaseColor", "T_Sclera"),
    "M_Eyelashesh": (MASK, "T_Eyelashesh_BaseColor", "T_Eyelashesh"),
    "M_Teeth": (CLOTH, "T_Teeth_BaseColor", "T_Teeth"),
    "M_Head": (SKIN, "T_Head_BaseColor", "T_Head"),
    "M_Shirt_RolledUp": (CLOTH, "T_Shirt_RolledUp_Blue_BaseColor", "T_Shirt_RolledUp"),
    "M_Pistol": (CLOTH, "Pistol_BaseColor", "Pistol"),
    "M_Patches": (CLOTH, "T_Patches_BaseColor", "T_Patches"),
    "M_Drops_Tactical": (CLOTH, "T_Drops_Tactical_Bege_BaseColor", "T_Drops_Tactical"),
    "M_Bulletproof_Light": (CLOTH, "T_Bulletproof_Bege_BaseColor", "T_Bulletproof_Light"),
    "M_Jeans": (CLOTH, "T_Jeans_Bege_BaseColor", "T_Jeans"),
    "M_Quantum_Arms": (SKIN, "T_Quantum_Basemesh_Arms_BaseColor", "T_Quantum_Basemesh_Arms"),
    "Rifle": (CLOTH, "Rifle_Olive_BaseColor", "Rifle_Olive"),
}
INST = {}
for slot, (par, bc, pre) in SLOTS.items():
    n = "MI_Q_" + slot.replace("M_", "", 1)
    path = "%s/%s" % (DST, n)
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(n, DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, par)
    for p, t in (("BaseColor", bc), ("Normal", pre + "_Normal"), ("ORM", pre + "_OcclusionRoughnessMetallic")):
        tx = tex(t)
        if tx:
            mel.set_material_instance_texture_parameter_value(mi, p, tx)
        else:
            rep.append("missing texture " + t)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    INST[slot] = mi

manny = unreal.load_asset("/Game/Characters/Heroes/Mannequin/Meshes/SK_Mannequin")
for name in ("SKM_Character", "SKM_Character_NoHead", "SKM_Arms"):
    a = unreal.load_asset(DST + "/" + name)
    ms = a.get_editor_property("materials")
    for i in range(len(ms)):  # array elements come out as copies: write each one back
        s = ms[i]
        mi = INST.get(str(s.get_editor_property("material_slot_name")))
        if mi:
            s.set_editor_property("material_interface", mi)
            ms[i] = s
        else:
            rep.append("no material for slot %s" % s.get_editor_property("material_slot_name"))
    a.set_editor_property("materials", ms)
    sk = a.get_editor_property("skeleton")
    try:
        sk.set_editor_property("compatible_skeletons", [manny])
        eal.save_loaded_asset(sk)
        rep.append("%s compatible with %s" % (sk.get_name(), manny.get_name()))
    except Exception as ex:  # noqa
        rep.append("compatible skeletons failed: %s" % ex)
    rep.append("%s now uses %s" % (name, [str(m.get_editor_property("material_interface").get_name()) if m.get_editor_property("material_interface") else None for m in a.get_editor_property("materials")]))
    eal.save_loaded_asset(a, False)  # not "dirty" after a struct write: force it, or the slots are lost on restart
for name in ("SM_Cap", "SM_Rifle"):
    a = unreal.load_asset(DST + "/" + name)
    for i, s in enumerate(a.static_materials):
        mi = INST.get(str(s.material_slot_name))
        if mi:
            a.set_material(i, mi)
    eal.save_loaded_asset(a, False)  # not "dirty" after a struct write: force it, or the slots are lost on restart
mm = unreal.load_asset("/Game/Characters/Heroes/Mannequin/Meshes/SKM_Manny")
for i in range(mm.num_sockets()):
    s = mm.get_socket_by_index(i)
    rep.append("socket %s on %s loc %s rot %s" % (s.socket_name, s.bone_name, s.relative_location, s.relative_rotation))
open(os.path.join(PROJECT, "Saved", "cb_quantum_mat.txt"), "w", encoding="utf-8").write("\n".join(rep))
