"""A28: the scanned building pieces ship without simple collision (characters walk through the walls).
Structure, furniture and big rubble collide with their own triangles; loose small debris stays walk-through.
Editor job: py:cb_derelict_collision.py -> Saved/cb_derelict_collision.txt. Safe to run again."""
import os
import unreal
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SMALL = ("Debris_Concrete_Pack", "Gravel_Patch", "Plank_Wood", "Water", "Cable", "Trash", "Paper", "Leaf", "Glass_Shard")
sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
out = []
try:
    n = 0
    for p in unreal.EditorAssetLibrary.list_assets("/Game/DerelictCorridor", True, False):
        d = unreal.EditorAssetLibrary.find_asset_data(p)
        if str(d.asset_class_path.asset_name) != "StaticMesh":
            continue
        m = d.get_asset()
        b = m.get_bounding_box()
        size = b.max - b.min
        big = max(size.x, size.y) > 45 and size.z > 25 or max(size.x, size.y, size.z) > 200
        simple = sub.get_simple_collision_count(m)
        name = m.get_name()
        want = simple == 0 and big and not any(k in name for k in SMALL)
        body = m.get_editor_property("body_setup")
        if want and body:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            unreal.EditorAssetLibrary.save_loaded_asset(m, False)
            n += 1
        out.append("%s simple %d size %.0f %.0f %.0f -> %s" % (name, simple, size.x, size.y, size.z, "COMPLEX" if want else "left"))
    out.insert(0, "changed %d" % n)
except Exception:  # noqa
    import traceback
    out.append(traceback.format_exc())
open(os.path.join(PROJECT, "Saved", "cb_derelict_collision.txt"), "w", encoding="utf-8").write("\n".join(out))
