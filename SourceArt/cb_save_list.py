"""A43: saves the assets named in Saved/cb_ro.txt ("Content/....uasset" per line: files that were read only when a job changed them) -> Saved/cb_save_list.txt"""
import os
import stat
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
r = []
for l in open(os.path.join(P, "Saved", "cb_ro.txt")):
    f = l.strip()
    a = "/Game/" + f[len("Content/"):].rsplit(".", 1)[0]
    try:
        os.chmod(os.path.join(P, f), stat.S_IWRITE | stat.S_IREAD)
        m = unreal.load_asset(a)
        if isinstance(m, unreal.StaticMesh) and unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_simple_collision_count(m) == 0:
            m.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        r.append("%s %s" % (a, unreal.EditorAssetLibrary.save_asset(a, False)))
    except Exception as ex:  # noqa
        r.append("%s FAIL %s" % (a, ex))
open(os.path.join(P, "Saved", "cb_save_list.txt"), "w").write("\n".join(r) + "\nDONE")
