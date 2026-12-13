"""Print vertex count + bounds of every static mesh in some prop folders (editor job: py:cb_probe_meshes.py)."""
import unreal
for n in ["apache", "huey", "mrap"]:
    for a in sorted(unreal.EditorAssetLibrary.list_assets("/Game/CB/Env/Props/sf_" + n, recursive=True)):
        m = unreal.EditorAssetLibrary.load_asset(a)
        if not isinstance(m, unreal.StaticMesh): continue
        b = m.get_bounds()
        o, e = b.origin, b.box_extent
        print("MESH %s verts=%d origin=(%.1f,%.1f,%.1f) ext=(%.1f,%.1f,%.1f)" % (a.split('/')[-1], m.get_num_vertices(0), o.x, o.y, o.z, e.x, e.y, e.z))
