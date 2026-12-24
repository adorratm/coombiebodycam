"""A29: which levels do the added Fab packs hold? classes, bounds, lights, World Partition. -> Saved/cb_scan.txt + cb_scan_<n>.json"""
import collections
import json
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
out = []


def w(m):
    out.append(m)
    open(os.path.join(P, "Saved", "cb_scan.txt"), "w", encoding="utf-8").write("\n".join(out))


sel = os.path.join(P, "Saved", "cb_scan_roots.txt")
roots = open(sel).read().split() if os.path.exists(sel) else ["/Game/MedCastle", "/Game/Scene_OldMine", "/Game/Frostscape"]
maps = []
for r in roots:
    for p in unreal.EditorAssetLibrary.list_assets(r, True, False):
        d = unreal.EditorAssetLibrary.find_asset_data(p)
        if str(d.asset_class_path.asset_name) == "World":
            maps.append(p.split(".")[0])
w("maps: %s" % maps)
for k, m in enumerate(maps):
    try:
        les.load_level(m)
        acts = eas.get_all_level_actors()
        c = collections.Counter(a.get_class().get_name() for a in acts)
        rows = []
        for a in acts:
            try:
                o, e = a.get_actor_bounds(False)
                l = a.get_actor_location()
                n = a.static_mesh_component.static_mesh.get_name() if isinstance(a, unreal.StaticMeshActor) and a.static_mesh_component.static_mesh else ""
                rows.append([a.get_actor_label(), a.get_class().get_name(), n, [round(l.x), round(l.y), round(l.z)], [round(v) for v in (o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z)]])
            except Exception:  # noqa
                pass
        json.dump(rows, open(os.path.join(P, "Saved", "cb_scan_%d.json" % k), "w"))
        b = [r[4] for r in rows if r[2]]
        w("%d %s actors %d bounds %s\n   %s" % (k, m, len(acts), [min(x[0] for x in b), min(x[1] for x in b), min(x[2] for x in b), max(x[3] for x in b), max(x[4] for x in b), max(x[5] for x in b)] if b else None, c.most_common(22)))
    except Exception as ex:  # noqa
        w("%d %s FAILED %s" % (k, m, ex))
w("DONE")
