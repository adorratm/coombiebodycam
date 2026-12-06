# Find any actor still using glass / emissive / window-like materials, including ISM/HISM.
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

TOKENS = (
    "glass",
    "window",
    "emissive",
    "emisive",
    "transluc",
    "pane",
    "glow",
    "interior_light",
    "m_black",
    "mi_black",
    "op_window",
)


def mats_of(comp):
    out = []
    if not comp:
        return out
    try:
        mats = comp.get_materials()
    except Exception:
        mats = []
    for m in mats or []:
        if m:
            out.append((m.get_name() or "").lower())
    return out


hits = []
for a in eas.get_all_level_actors():
    name = a.get_actor_label() or a.get_name() or ""
    folder = str(a.get_folder_path() or "")
    comps = []
    try:
        comps = a.get_components_by_class(unreal.PrimitiveComponent)
    except Exception:
        try:
            comps = [a.static_mesh_component] if hasattr(a, "static_mesh_component") else []
        except Exception:
            comps = []
    for c in comps or []:
        if not c:
            continue
        mats = mats_of(c)
        if not any(any(t in m for t in TOKENS) for m in mats):
            continue
        try:
            origin = a.get_actor_location()
            z = float(origin.z)
        except Exception:
            z = -1
        ctype = c.get_class().get_name() if c.get_class() else "?"
        hits.append("%s | %s | z=%.0f | %s | mats=%s" % (name, folder, z, ctype, ",".join(mats[:4])))

unreal.log("[cb_glass] hits=%d" % len(hits))
for s in hits[:80]:
    unreal.log("[cb_glass] " + s)
unreal.log("[cb_glass] done")
