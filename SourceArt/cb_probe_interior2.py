"""A25.5 diagnosis 2: re-derive the A25.3 interior layout of every multi-storey building in the open map from its
JSON (same maths as building_interior) and test, with the player's capsule (r 36, half 90):
  - each storey's partition doorway: sweep through it along the long axis
  - the stair: floor height under each step, and whether the capsule fits standing on each step (head room)
Editor job: py:cb_probe_interior2.py -> Saved/cb_interior2.txt"""
import json
import math
import os
import random
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
_sel = os.path.join(PROJECT, "Saved", "cb_shot_map.txt")  # optional: which map to test
if os.path.exists(_sel):
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/CB/Maps/" + open(_sel).read().strip())
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
LAYOUT, CM = 1.55, 100.0
VIS = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
mid = world.get_name().replace("L_", "").lower()
data = json.load(open(os.path.join(PROJECT, "SourceArt", "Maps", mid + ".json"), encoding="utf-8"))


def T(r):
    if r is None:
        return (False,)
    return r.to_tuple() if hasattr(r, "to_tuple") else r


def sc(v):
    return v * LAYOUT if v > 3.0 else v


def ue(px, y, pz):
    X, Z = px * LAYOUT, pz * LAYOUT
    return unreal.Vector(X * CM, Z * CM, y * CM)  # builder logs "glTF axis mode C"


out = ["map %s" % mid]
stats = {"part_ok": 0, "part_block": 0, "stair_ok": 0, "stair_head": 0, "stair_missing": 0}
n = 0
WALKS = []
for o in data["ops"]:
    if o["t"] != "building":
        continue
    x, z, w, d, h, rot = o["x"], o["z"], o["w"], o["d"], o["h"], o["rot"]
    rng = random.Random(int((x * 131 + z * 71 + w * 7 + h * 3) * 100) & 0xffffff)
    W, D = sc(w), sc(d)
    t = min(0.4, max(0.22, min(W, D) * 0.06))
    c, s_ = math.cos(rot), math.sin(rot)

    def P(lx, lz):
        return x + (lx * c + lz * s_) / LAYOUT, z + (-lx * s_ + lz * c) / LAYOUT

    floor_h = 3.1
    floors = max(1, int(h / floor_h + 0.2))
    if floors < 2:
        continue
    faces = [(0.0, D / 2, True, 1.0, W), (0.0, -D / 2, True, -1.0, W), (W / 2, 0.0, False, 1.0, D), (-W / 2, 0.0, False, -1.0, D)]
    shop = h < 9.5 and rng.random() < 0.45
    door_face = rng.randrange(4)
    flen = faces[door_face][4]
    bays = max(1, int((flen - 1.0) / 3.0))
    door_u = -flen / 2 + 0.5 + ((flen - 1.0) / bays) * (bays // 2 + 0.5)
    cx, cz, ax, sg, ln = faces[door_face]
    fdx, fdz = (door_u, cz) if ax else (cx, door_u)
    ix0, ix1, iz0, iz1 = -W / 2 + t, W / 2 - t, -D / 2 + t, D / 2 - t
    along_x = (ix1 - ix0) >= (iz1 - iz0)
    long0, long1 = (ix0, ix1) if along_x else (iz0, iz1)
    cross0, cross1 = (iz0, iz1) if along_x else (ix0, ix1)
    foot = 1.3
    L = min(long1 - long0 - 1.2 - foot, 4.6)
    sw = 1.15
    stairs = L >= 3.0 and (cross1 - cross0) >= 3.2
    front_cross = fdz if along_x else fdx
    side = 1.0 if front_cross < (cross0 + cross1) / 2 else -1.0
    sc_ = (cross1 - sw / 2 - 0.02) if side > 0 else (cross0 + sw / 2 + 0.02)
    a0 = long0 + foot
    part_at = a0 + L + 1.4 if stairs else (long0 + long1) / 2
    has_part = (long1 - part_at) > 2.6 and (part_at - long0) > 2.6 and (cross1 - cross0) > 3.0

    def W3(lng, y, crs):
        lx, lz = (lng, crs) if along_x else (crs, lng)
        px, pz = P(lx, lz)
        return ue(px, y, pz)

    # ground: interior floor top
    g = T(unreal.SystemLibrary.line_trace_single(world, W3((long0 + long1) / 2, 1.5, (cross0 + cross1) / 2),
                                                 W3((long0 + long1) / 2, -3.0, (cross0 + cross1) / 2), VIS, False, [], unreal.DrawDebugTrace.NONE, True))
    base = g[5].z if g[0] else 0.0
    line = "bld (%.0f,%.0f) %dfl W%.1f D%.1f stairs=%s part=%s" % (x, z, floors, W, D, stairs, has_part)
    if has_part:
        gap_c = (cross0 + cross1) / 2
        for fl in range(floors if stairs else 1):
            a = W3(part_at - 1.0, 0, gap_c)
            b = W3(part_at + 1.0, 0, gap_c)
            a.z = b.z = base + (fl * floor_h - (0.22 if fl > 0 else 0.0)) * CM + 93.0
            hit = T(unreal.SystemLibrary.capsule_trace_single(world, a, b, 36.0, 90.0, VIS, False, [], unreal.DrawDebugTrace.NONE, True))
            if hit[0]:
                stats["part_block"] += 1
                lbl = hit[9].get_actor_label() if len(hit) > 9 and hit[9] else "?"
                line += " | part fl%d BLOCK %.0f by %s" % (fl, hit[3], lbl)
            else:
                stats["part_ok"] += 1
    if stairs:
        nst = 14
        run, rise = L / nst, floor_h / nst
        tops, heads = [], 0
        for i in range(nst):
            p = W3(a0 + (i + 0.5) * run, 0, sc_)
            top = base + ((i + 1) * rise - 0.22) * CM
            hh = T(unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, top + 60.0), unreal.Vector(p.x, p.y, top - 120.0),
                                                          VIS, False, [], unreal.DrawDebugTrace.NONE, True))
            tops.append(int(hh[5].z - base) if hh[0] else -999)
            # capsule standing on the step: centre = step top + 91
            cap = unreal.Vector(p.x, p.y, top + 92.0)
            ov = T(unreal.SystemLibrary.capsule_trace_single(world, cap, cap + unreal.Vector(0, 0, 1.0), 34.0, 88.0, VIS, False, [], unreal.DrawDebugTrace.NONE, True))
            if ov[0]:
                heads += 1
        # A26.5: real head room above every step of every flight (the overlap test above also catches the next step)
        for fl in range(floors - 1):
            low = 999.0
            for i in range(nst):
                for dc in (-0.3, 0.0, 0.3):
                    p = W3(a0 + (i + 0.5) * run, 0, sc_ + dc)
                    top = base + (fl * floor_h + (i + 1) * rise - 0.22) * CM
                    u = T(unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, top + 12.0), unreal.Vector(p.x, p.y, top + 230.0),
                                                                 VIS, False, [], unreal.DrawDebugTrace.NONE, True))
                    if u[0]:
                        low = min(low, u[5].z - top)
            stats["flight_ok" if low >= 184.0 else "flight_low"] = stats.get("flight_ok" if low >= 184.0 else "flight_low", 0) + 1
            line += " | flight%d head %.0f" % (fl, low)
        A, B = W3(a0 - 0.55, 0, sc_), W3(a0 + L + 0.5, 0, sc_)
        N = W3(a0 - 0.55, 0, sc_ - 1.6 * side)  # in the room, beside the landing
        WALKS.append({"b": [x, z], "floors": floors, "base": base, "n": [N.x, N.y], "a": [A.x, A.y], "e": [B.x, B.y]})
        missing = sum(1 for v in tops if v == -999)
        if missing > 6:
            stats["stair_missing"] += 1
        elif heads:
            stats["stair_head"] += 1
        else:
            stats["stair_ok"] += 1
        line += " | step tops %s | capsule blocked on %d/14 steps" % (tops, heads)
        if n < 3:
            # fine profile along the stair line, 10 cm steps from 0.6 m before a0 to 1.6 m past it, three cross offsets
            for dc in (-0.35, 0.0, 0.35):
                prof = []
                k = -0.6
                while k <= 1.6:
                    p = W3(a0 + k, 0, sc_ + dc)
                    hh = T(unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, base + 250.0), unreal.Vector(p.x, p.y, base - 60.0),
                                                                  VIS, False, [], unreal.DrawDebugTrace.NONE, True))
                    prof.append(int(hh[5].z - base) if hh[0] else -99)
                    k += 0.1
                line += "\n   profile cross%+.2f from a0-0.6: %s" % (dc, prof)
    out.append(line)
    n += 1
    if n >= 40:
        break
json.dump(WALKS, open(os.path.join(PROJECT, "Saved", "cb_walks.json"), "w"))
out.insert(1, str(stats))
open(os.path.join(PROJECT, "Saved", "cb_interior2.txt"), "w", encoding="utf-8").write("\n".join(out))
unreal.log("[COOMBIE] interior probe2: %s" % stats)

# height map of the first multi-storey building (local metres, 0.5 m grid, first floor surface under 2.6 m)
for o in data["ops"]:
    if o["t"] != "building" or max(1, int(o["h"] / 3.1 + 0.2)) < 2:
        continue
    x, z, w, d, h, rot = o["x"], o["z"], o["w"], o["d"], o["h"], o["rot"]
    W, D = sc(w), sc(d)
    c, s_ = math.cos(rot), math.sin(rot)
    rows = ["heightmap bld (%.0f,%.0f) W%.1f D%.1f rot %.2f  (rows: lz from -D/2, cols: lx from -W/2; value = dm above ground floor, '#' > 26 dm)" % (x, z, W, D, rot)]
    g = T(unreal.SystemLibrary.line_trace_single(world, ue(x, 1.5, z), ue(x, -3.0, z), VIS, False, [], unreal.DrawDebugTrace.NONE, True))
    base = g[5].z if g[0] else 0.0
    lz = -D / 2 + 0.25
    while lz < D / 2:
        r = ""
        lx = -W / 2 + 0.25
        while lx < W / 2:
            px, pz = x + (lx * c + lz * s_) / LAYOUT, z + (-lx * s_ + lz * c) / LAYOUT
            p = ue(px, 0, pz)
            hh = T(unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, base + 260.0), unreal.Vector(p.x, p.y, base - 50.0),
                                                          VIS, False, [], unreal.DrawDebugTrace.NONE, True))
            if not hh[0]:
                r += " ."
            else:
                v = int((hh[5].z - base) / 10.0)
                r += "%2s" % ("#" if v > 26 else (str(v) if v < 10 else chr(ord("a") + v - 10)))
            lx += 0.5
        rows.append(r)
        lz += 0.5
    open(os.path.join(PROJECT, "Saved", "cb_heightmap.txt"), "w", encoding="utf-8").write("\n".join(rows))
    break
