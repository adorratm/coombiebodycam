"""A31: which MetaHuman presets exist, are they rigged / textured, and the editor API names -> Saved/cb_mh_presets.txt (changes nothing)"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
o = []
ar = unreal.AssetRegistryHelpers.get_asset_registry()
ar.scan_paths_synchronous(["/MetaHumanCharacter/Optional/Presets"], True)
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
for a in ar.get_assets_by_path("/MetaHumanCharacter/Optional/Presets", True):
    n = str(a.package_name)
    l = "%s %s" % (n, a.asset_class_path.asset_name)
    if str(a.asset_class_path.asset_name) == "MetaHumanCharacter":
        c = a.get_asset()
        try:
            l += " hires %s" % c.has_high_resolution_textures
            s = c.skin_settings.skin
            l += " skin u%.2f v%.2f face%d body%d" % (s.u, s.v, s.face_texture_index, s.body_texture_index)
            l += " rig %s" % sub.get_rigging_state(c) if hasattr(sub, "get_rigging_state") else ""
        except Exception as ex:  # noqa
            l += " ERR %s" % ex
    o.append(l)
o.append("SUB %s" % [n for n in dir(sub) if not n.startswith("_")])
c = unreal.MetaHumanCharacter
o.append("CHAR %s" % [n for n in dir(c) if not n.startswith("_")])
for n in ("MetaHumanCharacterBodyConstraint", "MetaHumanCharacterHeadModelSettings", "MetaHumanCharacterEditorBuildParameters", "MetaHumanCharacterTextureRequestParams", "MetaHumanCharacterAutoRiggingRequestParams"):
    k = getattr(unreal, n, None)
    o.append("%s %s" % (n, (k.__doc__ or "")[:900] if k else None))
ar.scan_paths_synchronous(["/MetaHumanCharacter/Optional/Grooms/Bindings", "/MetaHumanCharacter/Optional/Clothing"], True)
for d in ("Grooms/Bindings", "Clothing"):
    o.append("%s %s" % (d, [str(a.asset_name) for a in ar.get_assets_by_path("/MetaHumanCharacter/Optional/" + d, True) if "Wardrobe" in str(a.asset_class_path.asset_name)]))
open(os.path.join(P, "Saved", "cb_mh_presets.txt"), "w", encoding="utf-8").write("\n".join(o))
