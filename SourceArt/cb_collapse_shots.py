"""A39 check: heavy fire on a closed map. Editor job: py:cb_collapse_shots.py
Saved/cb_collapse.txt: line 1 = level path, then "x y z yaw | command" lines -> two shots each (1.2 s and 7 s after). Report Saved/cb_collapse_out.txt"""
import os
import time
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
L = [x.strip() for x in open(os.path.join(PROJECT, "Saved", "cb_collapse.txt")) if x.strip()]
MAP, JOBS = L[0], [(list(map(float, a.split("|")[0].split())), a.split("|")[1].strip()) for a in L[1:]]
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False, "worst": 0.0}
perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
PROP = "bThrottleCPUWhenNotForeground"
old = perf.get_editor_property(PROP)
perf.set_editor_property(PROP, False)


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_collapse_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(m):
    out(m)
    unreal.unregister_slate_post_tick_callback(handle)
    perf.set_editor_property(PROP, old)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def ways(w, pawn, tag):
    """length of the walkable way from the player to 12 points round him: shorter afterwards = the hole in the wall can be walked"""
    import math
    a, r = pawn.get_actor_location(), []
    for i in range(12):
        b = unreal.Vector(a.x + 900 * math.cos(i * math.pi / 6), a.y + 900 * math.sin(i * math.pi / 6), a.z - 60)
        q = unreal.NavigationSystemV1.find_path_to_location_synchronously(w, a, b)
        r.append("%.0f%s" % (q.get_path_length(), "p" if q.is_partial() else "") if q and q.is_valid() else "-")
    out("ways %s %s" % (tag, " ".join(r)))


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
        if S["t"] > 400:
            finish("timeout")
        elif S["phase"] == 0:
            les.editor_request_begin_play()
            go(1)
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open %s?play=1?diff=0?mode=defense" % MAP)
            go(2)
        elif S["phase"] >= 2 and w and el > (16 if S["phase"] == 2 else 0):
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            p, c = JOBS[S["i"]]
            if S["phase"] == 2 and pawn:
                pawn.set_actor_location(unreal.Vector(p[0], p[1], p[2] + 95), False, True)
                go(3)
            elif S["phase"] == 3 and el > 2.5:
                pc.set_control_rotation(unreal.Rotator(0, 4, p[3]))
                if el > 3.0:
                    ways(w, pawn, "before")
                    for one in c.split(";"):
                        cmd(w, one.strip())
                    S["worst"], S["n"], S["shot"] = 0.0, 0, 0
                    go(4)
            elif S["phase"] == 4:
                S["n"] += 1
                S["worst"] = max(S["worst"], dt)
                if el < 9:
                    S.setdefault("ms", []).append(int((time.time() - S.get("wall", time.time())) * 1000))
                S["wall"] = time.time()
                wait = 5.0 if "Support" in c else 1.2  # the radio call takes its time
                if S["shot"] == 0 and el > wait:
                    S["shot"] = 1
                    out("%s: %.0f fps, worst frame %.0f ms" % (c, S["n"] / el, S["worst"] * 1000))
                    cmd(w, "HighResShot 1600x900")
                elif S["shot"] == 1 and el > wait + 7:
                    S["shot"] = 2
                    ways(w, pawn, "after")
                    out("frame ms " + " ".join(map(str, S.pop("ms", []))))
                    cmd(w, "HighResShot 1600x900")
                elif el > wait + 9:
                    S["i"] += 1
                    if S["i"] >= len(JOBS):
                        finish("DONE")
                    else:
                        S["phase"], S["mark"] = 2, S["t"] - 17
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
