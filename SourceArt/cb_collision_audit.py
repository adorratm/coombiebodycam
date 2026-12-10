# A15.5 — wall / building collision audit (+ optional fix).
# Saved/cb_run_build.flag -> py:cb_collision_audit.py
# Optional second line "fix" enables QueryAndPhysics + simple collision on building-like meshes.
import os
import unreal

PROJECT = "C:/Users/adorr/Downloads/coombiebodycam"
OUT_PATH = os.path.join(PROJECT, "Saved", "collision_audit.txt")
FLAG_PATH = os.path.join(PROJECT, "Saved", "cb_run_build.flag")

KEEP_OFF = ("windows", "dashes", "patches", "setpieces", "sandbags", "lights", "sky")
MUST_BLOCK = ("buildings", "building", "merged_buildings", "geo", "containers", "blockers", "curb", "rail", "fence", "parapet")


def _label(a):
    return (a.get_actor_label() or a.get_name() or "").lower()


def _folder(a):
    return str(a.get_folder_path() or "").lower()


def _want_fix():
    if os.environ.get("CB_COLLISION_FIX", "").strip() in ("1", "true", "yes"):
        return True
    try:
        with open(FLAG_PATH, "r", encoding="utf-8") as f:
            lines = [ln.strip().lower() for ln in f.read().splitlines() if ln.strip()]
        return any(ln in ("fix", "fix=1") or ln.endswith(" fix") for ln in lines)
    except Exception:
        return False


def _is_keep_off(folder, name):
    blob = folder + " " + name
    return any(k in blob for k in KEEP_OFF)


def _is_must_block(folder, name):
    blob = folder + " " + name
    return any(k in blob for k in MUST_BLOCK) or name.startswith("merged_buildings")


def main():
    ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = ue_sub.get_editor_world() or ue_sub.get_game_world()
    if world is None:
        open(OUT_PATH, "w", encoding="utf-8").write("no world\n")
        return

    do_fix = _want_fix()
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    actors = list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor) or [])
    bad = []
    fixed = 0
    ok = 0

    for a in actors:
        try:
            smc = a.static_mesh_component
            mesh = smc.static_mesh if smc else None
        except Exception:
            continue
        if not smc or not mesh:
            continue
        folder = _folder(a)
        name = _label(a)
        if _is_keep_off(folder, name):
            continue
        if not _is_must_block(folder, name):
            # tall thin volumes near ground often walls even outside Buildings folder
            try:
                origin, extent = a.get_actor_bounds(False)
            except Exception:
                continue
            dims = sorted([abs(float(extent.x)), abs(float(extent.y)), abs(float(extent.z))])
            if not (dims[0] < 80.0 and dims[2] > 150.0 and origin.z < 600.0):
                continue

        enabled = smc.get_collision_enabled()
        simple_n = 0
        try:
            simple_n = int(sms.get_simple_collision_count(mesh))
        except Exception:
            pass
        blocking = enabled in (
            unreal.CollisionEnabled.QUERY_AND_PHYSICS,
            unreal.CollisionEnabled.PHYSICS_ONLY,
            unreal.CollisionEnabled.QUERY_ONLY,
        )
        # QueryOnly still blocks pawn traces in many setups; treat no-collision as bad
        no_coll = enabled == unreal.CollisionEnabled.NO_COLLISION
        if not no_coll and simple_n > 0:
            ok += 1
            continue
        bad.append("%s folder=%s coll=%s simple=%d" % (name, folder, enabled, simple_n))
        if do_fix:
            try:
                if simple_n == 0:
                    shape = None
                    for cand in ("NDOP26", "Box", "BOX"):
                        try:
                            shape = getattr(unreal.ScriptingCollisionShapeType, cand)
                            break
                        except Exception:
                            continue
                    if shape is not None:
                        sms.add_simple_collisions(mesh, shape)
                    try:
                        eal = unreal.get_editor_subsystem(unreal.EditorAssetLibrary)
                        eal.save_loaded_asset(mesh)
                    except Exception:
                        pass
                smc.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
                fixed += 1
            except Exception as ex:
                bad.append("  FIX_FAIL %s" % ex)

    # capsule sweep samples near player start / pawn
    sweep_notes = []
    try:
        game = ue_sub.get_game_world() or world
        pawn = unreal.GameplayStatics.get_player_pawn(game, 0)
        starts = []
        if pawn:
            starts.append(pawn.get_actor_location())
        for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PlayerStart) or []:
            starts.append(a.get_actor_location())
        for loc in starts[:3]:
            for yaw in (0, 90, 180, 270):
                rad = yaw * 3.14159265 / 180.0
                import math
                end = unreal.Vector(loc.x + math.cos(rad) * 400.0, loc.y + math.sin(rad) * 400.0, loc.z)
                hit = unreal.SystemLibrary.capsule_trace_single(
                    game, loc, end, 36.0, 90.0,
                    unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                    False, [pawn] if pawn else [], unreal.DrawDebugTrace.NONE, True)
                if isinstance(hit, tuple):
                    hit = hit[-1]
                ok_hit = False
                try:
                    t = hit.to_tuple()
                    ok_hit = bool(t and t[0])
                except Exception:
                    ok_hit = False
                sweep_notes.append("sweep yaw=%d hit=%s from=%s" % (yaw, ok_hit, loc))
    except Exception as ex:
        sweep_notes.append("sweep failed: %s" % ex)

    header = "collision_audit actors=%d bad=%d fixed=%d ok=%d fix=%s" % (
        len(actors), len(bad), fixed, ok, do_fix)
    body = "\n".join([header, ""] + bad[:1500] + ["", "--- sweeps ---"] + sweep_notes)
    open(OUT_PATH, "w", encoding="utf-8").write(body + "\n")
    unreal.log("[cb_collision_audit] %s" % header)


main()
