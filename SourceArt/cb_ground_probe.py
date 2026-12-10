# A15.1 — map-wide floating StaticMesh probe (+ optional snap).
# Usage via editor queue:
#   Saved/cb_run_build.flag  ->  py:cb_ground_probe.py
# Optional second line "fix" (or env CB_GROUND_FIX=1) snaps Props/Street/Ground actors down.
import os
import unreal

PROJECT = "C:/Users/adorr/Downloads/coombiebodycam"
OUT_PATH = os.path.join(PROJECT, "Saved", "floating_report.txt")
PROBE_PATH = os.path.join(PROJECT, "Saved", "groundprobe.txt")
FLAG_PATH = os.path.join(PROJECT, "Saved", "cb_run_build.flag")

GAP_MIN = 8.0
GAP_MAX = 2500.0
TRACE_DOWN = 4000.0

FIX_FOLDERS = ("props", "street", "ground", "trees", "foliage", "rubble", "debris")
SKIP_FOLDERS = ("buildings", "lights", "blockers", "sky", "atmosphere", "nav", "volumes")
# A15.7 — disable collision on small clutter when fix is on (existing maps without rebuild)
NO_COLLIDE_KEYS = (
    "trash", "trashcan", "trashbag", "foodcan", "rustcan", "jerrycan", "hydrant",
    "cardboard", "cementbag", "ammo_box", "wetfloor", "wetsign", "lifebuoy",
    "wheelchair", "handtruck", "compost", "plastic_crate", "powerbox", "lpg",
)


def _label(a):
    return (a.get_actor_label() or a.get_name() or "")


def _folder(a):
    return str(a.get_folder_path() or "").lower()


def _want_fix(folder):
    if any(s in folder for s in SKIP_FOLDERS):
        return False
    return any(f in folder for f in FIX_FOLDERS) or folder == ""


def _read_fix_flag():
    if os.environ.get("CB_GROUND_FIX", "").strip() in ("1", "true", "yes"):
        return True
    try:
        with open(FLAG_PATH, "r", encoding="utf-8") as f:
            lines = [ln.strip().lower() for ln in f.read().splitlines() if ln.strip()]
        return any(ln in ("fix", "snap", "fix=1") or ln.endswith(" fix") for ln in lines)
    except Exception:
        return False


def _hit_location(hit):
    if hit is None:
        return None
    if isinstance(hit, tuple):
        hit = hit[-1]
    try:
        t = hit.to_tuple()
    except Exception:
        return None
    if not t or not t[0]:
        return None
    for item in t:
        if isinstance(item, unreal.Vector):
            return item
    return None


def main():
    ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = ue_sub.get_editor_world()
    if world is None:
        world = ue_sub.get_game_world()
    if world is None:
        open(OUT_PATH, "w", encoding="utf-8").write("no world\n")
        return

    do_fix = _read_fix_flag()
    actors = list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor) or [])
    floating = []
    snapped = 0
    skipped = 0
    coll_off = 0

    for a in actors:
        try:
            origin, extent = a.get_actor_bounds(False)
        except Exception:
            skipped += 1
            continue
        if extent is None:
            skipped += 1
            continue

        name_l = _label(a).lower()
        folder = _folder(a)
        if do_fix and _want_fix(folder) and any(k in name_l for k in NO_COLLIDE_KEYS):
            try:
                smc = a.static_mesh_component
                if smc and smc.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION:
                    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
                    coll_off += 1
            except Exception:
                pass

        # skip huge horizontal ground slabs
        if extent.z < 40.0 and max(extent.x, extent.y) > 1200.0 and origin.z < 120.0:
            continue
        bottom = origin.z - extent.z
        loc = a.get_actor_location()
        start = unreal.Vector(loc.x, loc.y, bottom + 5.0)
        end = unreal.Vector(loc.x, loc.y, bottom - TRACE_DOWN)
        hit = unreal.SystemLibrary.line_trace_single(
            world, start, end,
            unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
            False, [a], unreal.DrawDebugTrace.NONE, True,
        )
        ground = _hit_location(hit)
        if ground is None:
            floating.append("%s folder=%s bottom=%.1f NO_GROUND" % (_label(a), folder, bottom))
            continue
        gap = bottom - ground.z
        if gap <= GAP_MIN or gap >= GAP_MAX:
            continue
        floating.append("%s folder=%s bottom=%.1f ground=%.1f gap=%.1f" % (_label(a), folder, bottom, ground.z, gap))
        if do_fix and _want_fix(folder):
            try:
                a.add_actor_world_offset(unreal.Vector(0, 0, -gap), False, False)
                snapped += 1
            except Exception as ex:
                floating.append("  SNAP_FAIL %s" % ex)

    # legacy pawn column probe (PIE / editor pawn)
    pawn_lines = []
    try:
        game = ue_sub.get_game_world() or world
        pawn = unreal.GameplayStatics.get_player_pawn(game, 0)
        if pawn:
            loc = pawn.get_actor_location()
            pawn_lines.append("pawn %s" % loc)
            for dx, dy in ((0, 0), (300, 0), (0, 300), (-300, 0), (0, -300)):
                s = unreal.Vector(loc.x + dx, loc.y + dy, loc.z + 400)
                e = unreal.Vector(loc.x + dx, loc.y + dy, loc.z - 600)
                hits = unreal.SystemLibrary.line_trace_multi_for_objects(
                    game, s, e,
                    [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2],
                    True, [pawn], unreal.DrawDebugTrace.NONE, True,
                )
                for h in hits or []:
                    t = h.to_tuple()
                    objs = [x for x in t if hasattr(x, "get_name")]
                    vecs = [x for x in t if isinstance(x, unreal.Vector)]
                    pawn_lines.append(
                        "d(%d,%d) Z=%s objs=%s"
                        % (dx, dy, ["%.1f" % v.z for v in vecs[:2]], [o.get_name() for o in objs][:3])
                    )
    except Exception as ex:
        pawn_lines.append("pawn probe failed: %s" % ex)

    header = [
        "floating_scan actors=%d floating=%d snapped=%d coll_off=%d skipped=%d fix=%s"
        % (len(actors), len(floating), snapped, coll_off, skipped, do_fix),
        "",
    ]
    report = "\n".join(header + floating[:2000])
    open(OUT_PATH, "w", encoding="utf-8").write(report + "\n")
    open(PROBE_PATH, "w", encoding="utf-8").write("\n".join(pawn_lines + ["", report]) + "\n")
    unreal.log("[cb_ground_probe] %s" % header[0])


main()
