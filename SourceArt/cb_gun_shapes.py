"""A32: side outline of every sfw_ gun (cm, mesh space: barrel axis + up) so the hand points can be read off the real shape -> Saved/cb_gun_shapes.json"""
import json
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o, err = {}, []
PML = unreal.ProceduralMeshLibrary
for a in unreal.EditorAssetLibrary.list_assets("/Game/CB/Weapons", True):
    n = str(a).split("/")[-1].split(".")[0]
    if not n.startswith("sfw_") or n in o:
        continue
    m = unreal.load_asset(str(a).split(".")[0])
    if not isinstance(m, unreal.StaticMesh):
        continue
    try:
        b = m.get_bounding_box()
        ax = 0 if (b.max.x - b.min.x) >= (b.max.y - b.min.y) else 1
        cells = {}
        for s in range(m.get_num_sections(0)):
            v = PML.get_section_from_static_mesh(m, 0, s)[0]
            t = PML.get_section_from_static_mesh(m, 0, s)[1]
            for i in range(0, len(t) - 2, 3):
                q = [v[t[i]], v[t[i + 1]], v[t[i + 2]]]
                pts = [((k.x, k.y)[ax], k.z, (k.x, k.y)[1 - ax]) for k in q]
                L = max(abs(pts[0][0] - pts[1][0]) + abs(pts[0][1] - pts[1][1]), abs(pts[1][0] - pts[2][0]) + abs(pts[1][1] - pts[2][1]), abs(pts[0][0] - pts[2][0]) + abs(pts[0][1] - pts[2][1]))
                N = min(60, max(1, int(L / 0.4)))
                for x in range(N + 1):
                    for y in range(N + 1 - x):
                        f, g = x / N, y / N
                        h = 1 - f - g
                        px, pz, py = (sum(w * p[c] for w, p in zip((f, g, h), pts)) for c in range(3))
                        k = (round(px * 2), round(pz * 2))
                        e = cells.get(k)
                        cells[k] = (min(e[0], py), max(e[1], py)) if e else (py, py)
        o[n] = {"axis": ax, "min": [b.min.x, b.min.y, b.min.z], "max": [b.max.x, b.max.y, b.max.z], "c": [[k[0], k[1], round(e[0], 1), round(e[1], 1)] for k, e in cells.items()]}
    except Exception as ex:  # noqa
        err.append("%s %s" % (n, ex))
o["_err"] = err
json.dump(o, open(os.path.join(P, "Saved", "cb_gun_shapes.json"), "w"), separators=(",", ":"))
