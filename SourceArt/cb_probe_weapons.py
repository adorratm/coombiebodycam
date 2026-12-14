"""Print vertex counts / bounds of weapon static meshes (editor job: py:cb_probe_weapons.py). Edit NAMES."""
import unreal
NAMES = ["sfw_mac10", "sfw_barrett", "sfw_ump", "sfw_uzi", "melee_katana", "melee_balyoz", "sfw_double_barrel"]
for n in NAMES:
    found = False
    for a in unreal.EditorAssetLibrary.list_assets("/Game/CB/Weapons/" + n, recursive=True):
        m = unreal.EditorAssetLibrary.load_asset(a)
        if isinstance(m, unreal.StaticMesh):
            found = True
            b = m.get_bounding_box()
            unreal.log("[COOMBIE] PROBE %s verts=%d mats=%d min=%s max=%s" % (a, m.get_num_vertices(0), len(m.static_materials), b.min, b.max))
    if not found:
        unreal.log("[COOMBIE] PROBE %s NO STATIC MESH" % n)
