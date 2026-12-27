"""A35: bounds of the melee props -> log (their long axis is Z, head or tip up, edge towards +Y; katana edge towards -X)"""
import unreal
for n in ("baseball_bat", "machete", "antique_katana_01", "sledgehammer_01", "hatchet", "wooden_axe"):
    m = unreal.load_asset("/Game/CB/Env/Props/%s/%s/StaticMeshes/%s" % (n, n, n))
    unreal.log("CB melee %s %s" % (n, m.get_bounding_box() if m else None))
