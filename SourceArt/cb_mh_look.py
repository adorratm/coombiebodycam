"""A31: what the built MetaHuman consists of (+ the soldier it must fit on) -> Saved/cb_mh_look.txt (changes nothing)"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
EAL = unreal.EditorAssetLibrary
o = []


def mesh(p):
    m = unreal.load_asset(p)
    b = m.get_bounds()
    o.append("MESH %s lods %d bounds o%s e%s skel %s" % (p, unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).get_lod_count(m), b.origin, b.box_extent, m.skeleton.get_path_name()))
    o.append("  slots %s" % [(str(x.material_slot_name), x.material_interface.get_path_name() if x.material_interface else None) for x in m.materials])
    try:
        import tempfile
        c = unreal.SkeletalMeshComponent()
        c.set_skeletal_mesh_asset(m)
        n = [str(c.get_bone_name(i)) for i in range(c.get_num_bones())]
        o.append("  bones %d %s" % (len(n), n[:30]))
        for k in ("pelvis", "spine_05", "neck_01", "neck_02", "head", "upperarm_l", "hand_l"):
            if k in n:
                o.append("  %s %s" % (k, c.get_ref_pose_transform(n.index(k)).translation if hasattr(c, "get_ref_pose_transform") else "?"))
    except Exception as ex:  # noqa
        o.append("  bones ERR %s" % ex)


for a in EAL.list_assets("/Game/CB/MetaHumans/", True):
    d = EAL.find_asset_data(a)
    k = str(d.asset_class_path.asset_name)
    if k in ("Blueprint", "GroomAsset", "GroomBindingAsset", "MetaHumanCharacter", "SkeletalMesh", "OutfitAsset", "StaticMesh"):
        o.append("%s %s" % (k, a))
for a in EAL.list_assets("/Game/CB/MetaHumans/", True):
    if str(EAL.find_asset_data(a).asset_class_path.asset_name) == "SkeletalMesh":
        mesh(str(a).split(".")[0])
mesh("/Game/CB/Quantum/SKM_Character")
for a in EAL.list_assets("/Game/CB/MetaHumans/", True):
    if str(EAL.find_asset_data(a).asset_class_path.asset_name) == "Blueprint" and "BP_" in str(a):
        s = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        for h in s.k2_gather_subobject_data_for_blueprint(unreal.load_asset(str(a))):
            x = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h) if hasattr(unreal.SubobjectDataBlueprintFunctionLibrary, "get_data") else s.k2_find_subobject_data_from_handle(h))
            l = "COMP %s %s" % (x.get_name(), x.get_class().get_name()) if x else "COMP none"
            if x and isinstance(x, unreal.GroomComponent):
                l += " groom %s bind %s" % (x.groom_asset.get_path_name() if x.groom_asset else None, x.binding_asset.get_path_name() if x.binding_asset else None)
            o.append(l)
open(os.path.join(P, "Saved", "cb_mh_look.txt"), "w", encoding="utf-8").write("\n".join(o))
