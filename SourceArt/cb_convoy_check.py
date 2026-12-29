"""A39 check: the convoy cart on the closed maps follows the walkable way. Editor job: py:cb_convoy_check.py -> Saved/cb_convoy_out.txt"""
import os
import time
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
MAPS = ["/Game/CB/Maps/" + x for x in ("L_DerelictHospital", "L_DerelictLab", "L_Mine")]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "worst": 0.0}
perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
PROP = "bThrottleCPUWhenNotForeground"
old = perf.get_editor_property(PROP)
perf.set_editor_property(PROP, False)


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_convoy_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(m):
    out(m)
    unreal.unregister_slate_post_tick_callback(handle)
    perf.set_editor_property(PROP, old)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def go(p):
    S["phase"], S["mark"] = p, S["t"]


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S.get("mark", 0.0)
        if S["phase"] == 0:
            les.editor_request_begin_play()
            go(1)
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open %s?play=1?diff=0?mode=convoy" % MAPS[S["i"]])
            go(2)
        elif S["phase"] == 2 and w and el > 12:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            props = [a for a in unreal.GameplayStatics.get_all_actors_with_tag(w, "cb_objective")]
            if not props or not pawn:
                raise RuntimeError("no cart")
            o, e = props[0].get_actor_bounds(False)
            if S["next"] <= S["t"]:
                S["next"] = S["t"] + 1.0
                last = S.get("last")
                hit = None
                if last:
                    a, b = unreal.Vector(last.x, last.y, last.z + 40), unreal.Vector(o.x, o.y, o.z + 40)
                    if (b - a).length() > 5:
                        hit = unreal.SystemLibrary.line_trace_single(w, a, b, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [props[0], pawn], unreal.DrawDebugTrace.NONE, True)
                    S["way"] += (b - a).length()
                S["last"] = o
                if hit:
                    S["walls"] += 1
                S["n"] += 1
                # one step behind the cart, so that it never stands in the player
                back = last if last and (last - o).length() > 5 else unreal.Vector(o.x - 200, o.y, o.z)
                d = (back - o)
                d = d * (200.0 / max(d.length(), 1.0))
                pawn.set_actor_location(unreal.Vector(o.x + d.x, o.y + d.y, o.z - e.z + 100), False, True)
                if S["n"] % 8 == 0:
                    out("%s way %.0f at %.0f %.0f base %.0f walls %d" % (MAPS[S["i"]][-8:], S["way"], o.x, o.y, o.z - e.z, S["walls"]))
            if el > 80:
                S.update(way=0.0, walls=0, last=None, i=S["i"] + 1)
                if S["i"] >= len(MAPS):
                    finish("DONE")
                else:
                    go(1)
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


S.update(way=0.0, walls=0, n=0, next=0.0)
handle = unreal.register_slate_post_tick_callback(tick)
