"""A38: everything that stands in a level -> Saved/cb_level_dump.json (instances with their materials, decals, lights). Saved/cb_dump_level.txt = level path.
Report: Saved/cb_dump_out.txt"""
import json
import os
import traceback
import unreal
DP = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
LV = open(os.path.join(DP, "Saved", "cb_dump_level.txt")).read().strip()


def rep(m):
    open(os.path.join(DP, "Saved", "cb_dump_out.txt"), "a", encoding="utf-8").write(m + "\n")


def tr(t):
    q, l, s = t.rotation.rotator(), t.translation, t.scale3d
    return [round(l.x, 1), round(l.y, 1), round(l.z, 1), round(q.pitch, 2), round(q.yaw, 2), round(q.roll, 2), round(s.x, 3), round(s.y, 3), round(s.z, 3)]


def path(o):
    return o.get_path_name().split(".")[0] if o else None


def run():
    open(os.path.join(DP, "Saved", "cb_dump_out.txt"), "w").close()
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LV)
    M, I, D, L = {}, [], [], []
    for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.static_mesh
            if not m or not c.get_editor_property("visible"):
                continue
            k = path(m)
            if k not in M:
                b = m.get_bounding_box()
                M[k] = {"min": [round(v, 1) for v in (b.min.x, b.min.y, b.min.z)], "max": [round(v, 1) for v in (b.max.x, b.max.y, b.max.z)], "tris": m.get_num_triangles(0),
                        "mats": [path(m.get_material(i)) for i in range(c.get_num_materials())]}
            mats = [path(c.get_material(i)) for i in range(c.get_num_materials())]
            ts = [c.get_world_transform()]
            if isinstance(c, unreal.InstancedStaticMeshComponent):
                ts = [c.get_instance_transform(i, True) for i in range(c.get_instance_count())]
                ts = [t[1] if isinstance(t, tuple) else t for t in ts]
            for t in ts:
                I.append([k, tr(t), None if mats == M[k]["mats"] else mats, bool(c.get_editor_property("cast_shadow")), a.get_actor_label()])
        for c in a.get_components_by_class(unreal.DecalComponent):
            s = c.get_editor_property("decal_size")
            D.append([path(c.get_decal_material()), tr(c.get_world_transform()), [round(s.x, 1), round(s.y, 1), round(s.z, 1)], c.get_editor_property("sort_order")])
        for c in a.get_components_by_class(unreal.LightComponent):
            p = {}
            for n in ("intensity", "attenuation_radius", "source_width", "source_height", "barn_door_angle", "barn_door_length", "inner_cone_angle", "outer_cone_angle", "use_temperature", "temperature", "cast_shadows"):
                try:
                    p[n] = c.get_editor_property(n)
                except Exception:  # noqa
                    pass
            col = c.get_editor_property("light_color")
            L.append([c.get_class().get_name(), tr(c.get_world_transform()), p, [col.r, col.g, col.b], str(c.get_editor_property("intensity_units")), a.get_actor_label()])
    json.dump({"meshes": M, "inst": I, "decals": D, "lights": L}, open(os.path.join(DP, "Saved", "cb_level_dump.json"), "w"))
    rep("%d meshes %d instances %d decals %d lights" % (len(M), len(I), len(D), len(L)))


try:
    run()
    rep("DONE")
except Exception:  # noqa
    rep("FAILED " + traceback.format_exc())
