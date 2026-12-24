"""A28: every actor of the open level: label, class, mesh, transform, bounds -> Saved/cb_plan.json"""
import json
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
rows = []
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    try:
        l, r, s = a.get_actor_location(), a.get_actor_rotation(), a.get_actor_scale3d()
        o, e = a.get_actor_bounds(False)
        m = None
        if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh:
            m = a.static_mesh_component.static_mesh.get_name()
        p = a.get_attach_parent_actor()
        rows.append([a.get_actor_label(), a.get_class().get_name(), m, [round(v, 1) for v in (l.x, l.y, l.z, r.pitch, r.yaw, r.roll)], [round(v, 2) for v in (s.x, s.y, s.z)],
                     [round(v) for v in (o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z)], str(a.get_folder_path()), p.get_actor_label() if p else None])
    except Exception as ex:  # noqa
        rows.append([str(a), str(ex)])
json.dump(rows, open(os.path.join(P, "Saved", "cb_plan.json"), "w"))
