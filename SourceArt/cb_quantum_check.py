"""A27: what the soldier's materials look like after an editor restart -> Saved/cb_quantum_check.txt"""
import os
import unreal
D, out = "/Game/CB/Quantum/", []
mel = unreal.MaterialEditingLibrary
for n in ("M_CB_QCloth", "M_CB_QSkin", "M_CB_QMasked", "M_CB_QHidden"):
    m = unreal.load_asset(D + n)
    out.append("%s shading %s usage skel %s exprs %d base %s" % (n, m.get_editor_property("shading_model"), m.get_editor_property("used_with_skeletal_mesh"),
               mel.get_num_material_expressions(m), mel.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)))
    try:
        st = mel.get_statistics(m)
        out.append("   ps instr %s samplers %s" % (st.num_pixel_shader_instructions, st.num_samplers))
    except Exception as ex:  # noqa
        out.append("   stats %s" % ex)
for n in ("SKM_Arms", "SKM_Character"):
    a = unreal.load_asset(D + n)
    for s in a.get_editor_property("materials"):
        i = s.get_editor_property("material_interface")
        line = "%s %s -> %s" % (n, s.get_editor_property("material_slot_name"), i.get_path_name() if i else None)
        if isinstance(i, unreal.MaterialInstanceConstant):
            par = i.get_editor_property("parent")
            t = mel.get_material_instance_texture_parameter_value(i, "BaseColor")
            line += " parent %s tex %s" % (par.get_name() if par else None, t.get_name() if t else None)
        out.append(line)
open(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Saved", "cb_quantum_check.txt"), "w").write("\n".join(out))
