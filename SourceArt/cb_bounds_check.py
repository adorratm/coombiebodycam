"""A41 check: every map's playable area and whether a player who gets out is brought back. Editor job: py:cb_bounds_check.py
Saved/cb_bounds.txt = level paths, one per line ("name explore" = first jump 14 times to the farthest known ground, so that the whole map is built) -> Saved/cb_bounds_out.txt + Saved/cb_bounds_<map>.pgm"""
import math
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ROWS = [x.split() for x in open(os.path.join(PROJECT, "Saved", "cb_bounds.txt")) if x.strip()]
MAPS = [r[0] for r in ROWS]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "mark": 0.0}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_bounds_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(m):
    out(m)
    unreal.unregister_slate_post_tick_callback(handle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def load(name):
    raw = open(os.path.join(PROJECT, "Saved", "cb_bounds_%s.pgm" % name), "rb").read()
    a = raw.split(b"\n", 4)
    mn = a[1].split()
    w, h = map(int, a[2].split())
    return int(mn[2]), int(mn[3]), w, h, a[4]


def go(p):
    S["phase"], S["mark"] = p, S["t"]


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S["mark"]
        name = MAPS[min(S["i"], len(MAPS) - 1)].split("/")[-1]
        if S["phase"] == 0:
            les.editor_request_begin_play()
            go(1)
        elif S["phase"] == 1 and w and el > 5:
            cmd(w, "open %s?play=1?diff=0?mode=defense" % MAPS[S["i"]])
            go(2)
        elif S["phase"] >= 2 and w and el > (14 if S["phase"] == 2 else 0):
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            if S["phase"] == 2 and pawn:
                f = os.path.join(PROJECT, "Saved", "cb_bounds_%s.pgm" % name)
                if os.path.exists(f):
                    os.remove(f)
                cmd(w, "cb.test.Bounds")
                S.setdefault("been", [])
                if len(ROWS[S["i"]]) > 1 and len(S["been"]) < 14:
                    if os.path.exists(f):
                        mx, my, W, H, px = load(name)
                        if not S.get("first"):
                            S["first"] = pawn.get_actor_location()
                        done = S["been"] + [(S["first"].x / 100, S["first"].y / 100)]
                        best, spot = 0, None
                        for j in range(3, H - 3, 2):
                            for i in range(3, W - 3, 2):
                                if px[j * W + i] == 255 and px[j * W + i + 2] == 255 and px[(j + 2) * W + i] == 255 and px[j * W + i - 2] == 255 and px[(j - 2) * W + i] == 255:
                                    d = min((i + mx - a) ** 2 + (j + my - b) ** 2 for a, b in done)
                                    if d > best:
                                        best, spot = d, (i + mx + 0.5, j + my + 0.5)
                        if spot and best > 900:
                            S["been"].append(spot)
                            z = pawn.get_actor_location().z
                            hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(spot[0] * 100, spot[1] * 100, z + 4000), unreal.Vector(spot[0] * 100, spot[1] * 100, z - 6000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
                            zz = hit.to_tuple()[4].z if hit else z
                            pawn.set_actor_location(unreal.Vector(spot[0] * 100, spot[1] * 100, zz + 120), False, True)
                            S["mark"] = S["t"] - 14 + 9
                            S["busy"] = False
                            return
                    if S["been"] and S.get("first"):
                        S["been"] = S["been"] + [None] * 14
                        S["busy"] = False
                        return
                S["been"], S["first"] = [], S.get("first")
                if S["first"]:
                    pawn.set_actor_location(S["first"], False, True)
                S["first"] = None
                go(3)
            elif S["phase"] == 3 and el > 0.5:
                # eight walks: from the start point straight outwards, 60 cm a frame through everything, high above the ground
                mx, my, W, H, px = load(name)
                S["map"] = (mx, my, W, H, px)
                S["home"], S["dir"], S["res"] = pawn.get_actor_location(), 0, []
                go(4)
            elif S["phase"] == 4:
                mx, my, W, H, px = S["map"]
                k = int(el / 1.2)
                if k >= 8:
                    out("%s %dx%d m walk %.0f%% in %.0f%% | out after a push: %s" % (name, W, H, 100.0 * px.count(b"\xff") / len(px), 100.0 * (px.count(b"\x6e") + px.count(b"\xb4")) / len(px), " ".join(S["res"])))
                    pawn.set_actor_location(S["home"], False, True)
                    S["i"] += 1
                    if S["i"] >= len(MAPS):
                        finish("DONE")
                    else:
                        go(1)
                else:
                    a = k * math.pi / 4
                    if S["dir"] != k + 1:
                        # last walkable-side cell on this ray, then 5 m further out
                        S["dir"] = k + 1
                        d = 0
                        for r in range(1, 1200):
                            x, y = int(math.floor(S["home"].x / 100 + r * math.cos(a))) - mx, int(math.floor(S["home"].y / 100 + r * math.sin(a))) - my
                            if 0 <= x < W and 0 <= y < H and px[y * W + x] > 100:
                                d = r
                        S["d"], S["sent"] = d, False
                        pawn.set_actor_location(unreal.Vector(S["home"].x + math.cos(a) * (d - 1) * 100, S["home"].y + math.sin(a) * (d - 1) * 100, S["home"].z + 900), False, True)
                    elif not S["sent"] and el - k * 1.2 > 0.35:
                        S["sent"] = True
                        p = pawn.get_actor_location()
                        pawn.set_actor_location(unreal.Vector(p.x + math.cos(a) * 500, p.y + math.sin(a) * 500, p.z), False, True)
                    elif S["sent"] and el - k * 1.2 > 0.8 and len(S["res"]) == k:
                        p = pawn.get_actor_location()
                        x, y = int(math.floor(p.x / 100)) - mx, int(math.floor(p.y / 100)) - my
                        ok = 0 <= x < W and 0 <= y < H and px[y * W + x] > 100
                        S["res"].append("%dm:%s" % (S["d"], "ok" if ok else "OUT"))
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
