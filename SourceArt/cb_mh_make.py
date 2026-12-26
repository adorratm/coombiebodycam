"""A31: MetaHuman operator. Saved/cb_mh_make.txt = "<operator id> <preset> <step>"; steps: rig | tex | build | state -> Saved/cb_mh_make_out.txt
rig and tex run on Epic's servers (the user signs in himself). Requests are not blocking: read the editor log, then run the next step."""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
OP, PRESET, STEP = open(os.path.join(P, "Saved", "cb_mh_make.txt")).read().split()
D = "/Game/CB/MetaHumans"
A = "%s/MH_%s" % (D, OP)
EAL = unreal.EditorAssetLibrary
o = []
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
if not EAL.does_asset_exist(A):
    o.append("duplicate %s" % EAL.duplicate_asset("/MetaHumanCharacter/Optional/Presets/" + PRESET, A))
    EAL.save_asset(A, False)
c = unreal.load_asset(A)
try:
    if not sub.is_object_added_for_editing(c):
        o.append("edit %s" % sub.try_add_object_to_edit(c))
    if STEP == "rig":
        r = unreal.MetaHumanCharacterAutoRiggingRequestParams()
        r.blocking, r.report_progress, r.rig_type = False, True, unreal.MetaHumanRigType.JOINTS_ONLY
        sub.request_auto_rigging(c, r)
    elif STEP == "tex":
        r = unreal.MetaHumanCharacterTextureRequestParams()
        r.blocking, r.report_progress = False, True
        sub.request_texture_sources(c, r)
    elif STEP == "build":
        EAL.save_asset(A, False)
        b = unreal.MetaHumanCharacterEditorBuildParameters()
        b.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        b.pipeline_quality = unreal.MetaHumanQualityLevel.HIGH
        b.absolute_build_path = D
        b.common_folder_path = D + "/Common"
        sub.build_meta_human(c, b)
        o += [str(x) for x in EAL.list_assets(D + "/MH_" + OP, True)]
    o.append("can build %s hires %s" % (sub.can_build_meta_human(c), c.has_high_resolution_textures))
    if STEP == "state":
        EAL.save_asset(A, False)
except Exception as ex:  # noqa
    o.append("FAILED %s" % ex)
o.append("END " + STEP)
open(os.path.join(P, "Saved", "cb_mh_make_out.txt"), "w", encoding="utf-8").write("\n".join(o))
