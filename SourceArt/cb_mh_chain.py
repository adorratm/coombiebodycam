"""A32: several MetaHuman operators one after the other. Saved/cb_mh_chain.txt: "<operator id> <preset>" per line -> Saved/cb_mh_chain_out.txt
The user has to be signed in to Epic already. The editor stands still for some minutes at every "build"."""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
D = "/Game/CB/MetaHumans"
EAL = unreal.EditorAssetLibrary
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
ROWS = [l.split()[:2] for l in open(os.path.join(P, "Saved", "cb_mh_chain.txt")) if l.strip()]
S = {"i": 0, "phase": 0, "t": 0.0, "mark": 0.0, "log": [], "busy": False, "c": None}


def out(m):
    S["log"].append("%.0f %s" % (S["t"], m))
    open(os.path.join(P, "Saved", "cb_mh_chain_out.txt"), "w", encoding="utf-8").write("\n".join(S["log"]))


def nxt():
    if S["c"] and sub.is_object_added_for_editing(S["c"]):
        sub.remove_object_to_edit(S["c"])
    S["c"] = None
    S["i"] += 1
    S["phase"], S["mark"] = 0, S["t"]


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    S["t"] += min(dt, 5.0)
    el = S["t"] - S["mark"]
    try:
        if S["i"] >= len(ROWS):
            unreal.unregister_slate_post_tick_callback(handle)
            out("DONE")
        elif S["phase"] == 0 and el > 2:
            op, preset = ROWS[S["i"]]
            a = "%s/MH_%s" % (D, op)
            if not EAL.does_asset_exist(a):
                EAL.duplicate_asset("/MetaHumanCharacter/Optional/Presets/" + preset, a)
                EAL.save_asset(a, False)
            S["c"] = unreal.load_asset(a)
            if not sub.is_object_added_for_editing(S["c"]):
                sub.try_add_object_to_edit(S["c"])
            r = unreal.MetaHumanCharacterAutoRiggingRequestParams()
            r.blocking, r.report_progress, r.rig_type = False, True, unreal.MetaHumanRigType.JOINTS_ONLY
            sub.request_auto_rigging(S["c"], r)
            out("%s rig asked" % op)
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and el > 60:
            r = unreal.MetaHumanCharacterTextureRequestParams()
            r.blocking, r.report_progress = False, True
            sub.request_texture_sources(S["c"], r)
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and el > 15 and sub.can_build_meta_human(S["c"]):
            op = ROWS[S["i"]][0]
            EAL.save_asset("%s/MH_%s" % (D, op), False)
            out("%s building" % op)
            S["phase"] = 3
        elif S["phase"] == 2 and el > 240:
            out("%s FAILED: no rig / textures after 5 minutes" % ROWS[S["i"]][0])
            nxt()
        elif S["phase"] == 3:
            op = ROWS[S["i"]][0]
            b = unreal.MetaHumanCharacterEditorBuildParameters()
            b.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
            b.pipeline_quality = unreal.MetaHumanQualityLevel.HIGH
            b.absolute_build_path = D
            b.common_folder_path = D + "/Common"
            try:
                sub.build_meta_human(S["c"], b)
            except Exception as ex:  # noqa
                out("%s note: %s" % (op, str(ex)[:160]))
            EAL.save_directory(D, True, True)
            out("%s built: %s" % (op, EAL.does_asset_exist("%s/MH_%s/BP_MH_%s" % (D, op, op))))
            nxt()
    except Exception as ex:  # noqa
        out("%s FAILED %s" % (ROWS[S["i"]], ex))
        nxt()
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
