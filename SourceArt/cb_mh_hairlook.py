"""A31: names of the hair colour switches on a MetaHuman -> Saved/cb_mh_hairlook.txt (changes nothing)"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = []
c = unreal.load_asset("/Game/CB/MetaHumans/MH_ironclad")
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
try:
    if not sub.is_object_added_for_editing(c):
        o.append("edit %s" % sub.try_add_object_to_edit(c))
    col = c.internal_collection
    inst = col.default_instance
    o.append("COL %s" % [n for n in dir(col) if not n.startswith("_")])
    o.append("INST %s" % [n for n in dir(inst) if not n.startswith("_")])
    sub.assemble_for_preview(character=c)
    for s in inst.get_slot_selections() if hasattr(inst, "get_slot_selections") else []:
        o.append("SEL %s %s" % (s.slot_name, s.selected_item))
        p = unreal.MetaHumanPaletteItemPath(item_key=s.selected_item)
        for q in inst.get_instance_parameters(item_path=p):
            v = None
            for g in ("get_float", "get_color", "get_bool"):
                try:
                    v = getattr(q, g)()
                    if v is not None:
                        break
                except Exception:  # noqa
                    pass
            o.append("   %s %s %s" % (q.name, getattr(q, "type", ""), v))
except Exception as ex:  # noqa
    o.append("FAILED %s" % ex)
open(os.path.join(P, "Saved", "cb_mh_hairlook.txt"), "w", encoding="utf-8").write("\n".join(o))
