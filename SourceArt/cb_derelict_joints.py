"""A28: can a body (radius 36, up to 2 m, over 60 cm rubble) pass every joint of the larger corridor? Editor world. -> Saved/cb_joints.txt"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
J = {"A-B": (4864, -1024, 1, 0), "A-C": (7424, -3584, 1, 0), "A-E": (7168, -768, 0, 1), "E-D": (7168, 1280, 0, 1), "D-B": (2304, 1536, 1, 0), "A-F": (8704, -3776, 0, 1), "E-H1": (7424, 0, 1, 0), "D-H1": (7424, 1536, 1, 0), "B-H2": (2560, -1280, 0, 1), "H2s": (2560, -1792, 0, 1), "H2e": (3840, -3584, 1, 0), "H2-C": (4352, -3584, 1, 0), "C-H3": (9984, -6144, 1, 0), "H3s": (10240, -4352, 0, 1), "H3-A": (10240, -3840, 0, 1), "A-yel": (10240, -3328, 0, 1), "C-yel": (4608, -3840, 0, 1), "F-C": (8704, -4864, 0, 1)}
o = [w.get_name()]
for n, (x, y, dx, dy) in J.items():
    ok, why = [], {}
    for off in range(-180, 181, 20):
        a = unreal.Vector(x - dx * 230 + dy * off, y - dy * 230 + dx * off, 130)
        b = unreal.Vector(x + dx * 230 + dy * off, y + dy * 230 + dx * off, 130)
        h = unreal.SystemLibrary.capsule_trace_single_by_profile(w, a, b, 36, 70, "Pawn", False, [], unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h else None
        if t and t[0]:
            c = t[10]
            m = c.static_mesh.get_name() if c and hasattr(c, "static_mesh") and c.static_mesh else str(c)
            why[m] = why.get(m, 0) + 1
        else:
            ok.append(off)
    o.append("%s free lanes %s blocked by %s" % (n, ok, why))
open(os.path.join(P, "Saved", "cb_joints.txt"), "w").write("\n".join(o))
