"""A32: first-person view of many guns. Saved/cb_fp_guns.txt: "<variant> [console command;...]" per line -> Saved/cb_fp_guns_out.txt + screenshots"""
import math
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
PROP = None
for _p in ("throttle_cpu_when_not_foreground", "bThrottleCPUWhenNotForeground"):
    try:
        old_throttle = perf.get_editor_property(_p)
        perf.set_editor_property(_p, False)
        PROP = _p
        break
    except Exception:  # noqa
        pass
ROWS = [l.strip().split(None, 2) for l in open(os.path.join(PROJECT, "Saved", "cb_fp_guns.txt")) if l.strip()]
GS = unreal.GameplayStatics
_o = os.path.join(PROJECT, "Saved", "cb_fp_op.txt")
OP = int(open(_o).read()) if os.path.exists(_o) else 0  # operator number
_r = os.path.join(PROJECT, "Saved", "cb_fp_reload.txt")
RELOAD = [float(v) for v in open(_r).read().split()] if os.path.exists(_r) and open(_r).read().strip() else []  # seconds into a reload at which more pictures are taken
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "mark": 0.0, "ft": []}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_fp_guns_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def dump(w, name):
    """A35: hand bones and gun parts in the gun's own frame -> Saved/cb_fp_hands.txt"""
    pawn = GS.get_player_pawn(w, 0)
    comps = pawn.get_components_by_class(unreal.SceneComponent)
    root = [c for c in comps if c.get_name().startswith("WeaponRoot")]
    if not root:
        return
    g = root[0].get_world_transform()
    lines = ["# %s" % name]
    for c in comps:
        n = c.get_name()
        if isinstance(c, unreal.PoseableMeshComponent) and c.is_visible():
            for i in range(c.get_num_bones()):
                b = str(c.get_bone_name(i))
                p = g.inverse_transform_location(c.get_socket_location(b))
                lines.append("B %s %s %.2f %.2f %.2f" % (n, b, p.x, p.y, p.z))
        elif isinstance(c, unreal.StaticMeshComponent) and c.is_visible() and c.static_mesh:
            t = c.get_world_transform()
            lo, hi = c.static_mesh.get_bounding_box().min, c.static_mesh.get_bounding_box().max
            ps = [g.inverse_transform_location(t.transform_location(unreal.Vector(x, y, z))) for x in (lo.x, hi.x) for y in (lo.y, hi.y) for z in (lo.z, hi.z)]
            lines.append("M %s %s min %.1f %.1f %.1f max %.1f %.1f %.1f" % (n, c.static_mesh.get_name(), min(p.x for p in ps), min(p.y for p in ps), min(p.z for p in ps), max(p.x for p in ps), max(p.y for p in ps), max(p.z for p in ps)))
            a = [t.transform_location(unreal.Vector(*v)) for v in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1))]
            lines.append("T " + " ".join("%.3f,%.3f,%.3f" % (p.x, p.y, p.z) for p in [g.inverse_transform_location(v) for v in a]))
    open(os.path.join(PROJECT, "Saved", "cb_fp_hands.txt"), "a").write("\n".join(lines) + "\n")


def finish(msg):
    if ues.get_game_world():
        cmd(ues.get_game_world(), 'cb.lobby.Op ""')
        cmd(ues.get_game_world(), 'cb.lobby.Gun ""')
        cmd(ues.get_game_world(), 'cb.lobby.Turn 999')
    unreal.unregister_slate_post_tick_callback(handle)
    if PROP:
        perf.set_editor_property(PROP, old_throttle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()
    out(msg)


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S["mark"]
        if S["t"] > 120 + 14 * len(ROWS):
            finish("timeout")
        elif S["phase"] == 0:
            les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 8:
            cmd(w, "open /Game/CB/Maps/L_City?play=1?diff=0")
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] >= 2 and w:
            for a in GS.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            if S["phase"] == 2 and GS.get_player_pawn(w, 0) and el > 14:
                GS.get_player_pawn(w, 0).set_actor_location(unreal.Vector(0, 930, 95), False, True)
                GS.get_player_controller(w, 0).set_control_rotation(unreal.Rotator(0, -4, 0))
                cmd(w, "CBOperator %d" % OP)
                S["phase"], S["mark"] = 3, S["t"]
            elif S["phase"] == 3 and el > 1.5:
                r = ROWS[S["i"]]
                cmd(w, "CBWeapon " + r[0])
                for c in (" ".join(r[1:]).split(";") if len(r) > 1 and "heavy" not in r else []):
                    cmd(w, c)
                S["phase"], S["mark"] = 4, S["t"]
            elif S["phase"] == 4 and el > 3.2:
                cmd(w, "HighResShot 1920x1080")
                try:
                    dump(w, ROWS[S["i"]][0])
                except Exception as ex:  # noqa
                    out("dump: %s" % ex)
                out(ROWS[S["i"]][0])
                if RELOAD:
                    S["phase"], S["mark"], S["n"] = 6, S["t"], -1
                else:
                    S["i"] += 1
                    S["phase"], S["mark"] = (3 if S["i"] < len(ROWS) else 5), S["t"]
            elif S["phase"] == 6:
                if S["n"] < 0 and el > 0.6:
                    cmd(w, "cb.test.Reload 2" if any("heavy" in x for x in ROWS[S["i"]]) else "cb.test.Reload 1")
                    S["n"], S["mark"] = 0, S["t"]
                elif 0 <= S["n"] < len(RELOAD) and el > RELOAD[S["n"]]:
                    cmd(w, "HighResShot 1920x1080")
                    S["n"] += 1
                elif S["n"] >= len(RELOAD) and el > RELOAD[-1] + 1.5:
                    S["i"] += 1
                    S["phase"], S["mark"] = (3 if S["i"] < len(ROWS) else 5), S["t"]
            elif S["phase"] == 5 and el > 3:
                finish("DONE")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
