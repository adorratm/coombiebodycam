# Builds polyhaven_manifest3.json (realism pass, 2026-12): melee, ability props, world dressing. Run fetch_polyhaven.py polyhaven_manifest3.json after.
import json, urllib.request
HI = ["baseball_bat", "machete", "hatchet", "sledgehammer_01", "antique_katana_01", "wooden_axe",
      "old_gas_mask", "Megaphone_01", "vintage_radio_transceiver", "metal_jerrycan_green", "korean_fire_extinguisher_01",
      "binoculars", "crowbar_01", "metal_toolbox", "signal_flashlight", "plastic_jerrycan", "medical_tape", "modified_thermos"]
LO = ["modular_urban_apartments_facade", "modular_fire_escape", "rollershutter_window_01", "modular_airduct_rectangular_01",
      "modular_electric_cables", "modular_street_seating", "korean_public_payphone_01", "hand_truck", "industrial_storage_cart",
      "plastic_crate_02", "pine_tree_01", "fir_tree_01", "island_tree_01", "jacaranda_tree", "shrub_03", "grass_medium_01",
      "security_camera_01", "mounted_fluorescent_lights", "hanging_industrial_lamp", "compost_bags", "russian_food_cans_01",
      "long_life_food", "can_rusted", "old_military_compressor", "industrial_wall_lamp", "metal_jerrycan"]
out = {}
for names, res in ((HI, "2k"), (LO, "1k")):
    for n in names:
        req = urllib.request.Request("https://api.polyhaven.com/files/" + n, headers={"User-Agent": "coombie-bodycam-setup/1.0"})
        d = json.load(urllib.request.urlopen(req, timeout=60))
        g = d["gltf"].get(res) or d["gltf"][sorted(d["gltf"])[0]]
        g = g["gltf"]
        out[n] = ["model", res, g["url"], {k: v["url"] for k, v in g.get("include", {}).items()}]
json.dump(out, open("polyhaven_manifest3.json", "w"), indent=1)
print(len(out), "models")
