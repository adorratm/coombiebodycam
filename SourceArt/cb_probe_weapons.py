"""Print vertex counts / bounds of weapon static meshes (editor job: py:cb_probe_weapons.py). Edit NAMES."""
import unreal
NAMES = ["sfw_mac10", "sfw_barrett", "sfw_ump", "sfw_uzi", "melee_katana", "melee_balyoz", "sfw_double_barrel"]
for n in NAMES:
    found = False
    lst = unreal.EditorAssetLibrary.list_assets("/Game/CB/Weapons/" + n, recursive=True, include_folder=False)
    unreal.log("[COOMBIE] PROBE %s assets=%s" % (n, [str(x) for x in lst if "StaticMeshes" in str(x)]))
    for a in lst:
        m = unreal.EditorAssetLibrary.load_asset(str(a).split(".")[0])
        if isinstance(m, unreal.StaticMesh):
            found = True
            b = m.get_bounding_box()
            unreal.log("[COOMBIE] PROBE %s verts=%d mats=%d min=%s max=%s" % (a, m.get_num_vertices(0), len(m.static_materials), b.min, b.max))
    if not found:
        unreal.log("[COOMBIE] PROBE %s NO STATIC MESH" % n)
