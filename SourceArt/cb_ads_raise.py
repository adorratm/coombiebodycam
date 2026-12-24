"""A28: the ADS raise in slow motion (does the gun slide while zooming?). py:cb_ads_raise.py -> Saved/cb_ads_raise.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
perf, old_throttle, perf_msg = None, None, "ok"
for prop in ("throttle_cpu_when_not_foreground", "bThrottleCPUWhenNotForeground"):
    try:
        perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
        old_throttle = perf.get_editor_property(prop)
        perf.set_editor_property(prop, False)
        PROP = prop
        break
    except Exception as ex:  # noqa
        perf, perf_msg = None, str(ex)
MAP = "/Game/CB/Maps/L_City"
_sel = os.path.join(PROJECT, "Saved", "cb_ads_guns.txt")  # optional subset, comma separated
GUNS = open(_sel).read().strip().split(",") if os.path.exists(_sel) else ['toxin_smg'] or ['pistol', 'viper9', 'magnum44', 'flare', 'arc_pistol', 'smg', 'vector', 'thumper_gl', 'compact_mp', 'cryo_smg', 'bulldog_pdw', 'toxin_smg', 'carbine_m4', 'ak_ravager', 'bullpup_f2', 'dmr_burst', 'inferno_ar', 'shotgun', 'double_barrel', 'saiga_auto', 'dragons_breath', 'sniper', 'hunter_bolt', 'anti_materiel', 'lmg', 'shredder', 'sirt_pompasi', 'civi_tabancasi', 'boru_havan', 'kara_tufek', 'sahin_karabina', 'mezbaha', 'nazar_puskurtucu', 'altin_kartal', 'sok_pdw', 'buzul_bullpup', 'g3_avci', 'frag12', 'rail_tufegi', 'cehennem_m60']
S = {"t": 0.0, "phase": 0, "i": 0, "log": [], "busy": False}


def out(m):
    S["log"].append("%.1f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_ads_raise.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(msg):
    out(msg)
    unreal.unregister_slate_post_tick_callback(handle)
    if perf:
        perf.set_editor_property(PROP, old_throttle)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S.get("mark", 0.0)
        if S["t"] > 60 + 45 * len(GUNS):
            finish("timeout in phase %d" % S["phase"])
        elif S["phase"] == 0:
            if not les.is_in_play_in_editor():
                les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 6:
            cmd(w, "open /Game/CB/Maps/L_City?play=1?diff=0")
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] >= 2 and w:
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
            pc = unreal.GameplayStatics.get_player_controller(w, 0)
            if S["phase"] == 2 and pawn and el > 13:
                pawn.set_actor_location(unreal.Vector(0, 930, 95), False, True)
                pc.set_control_rotation(unreal.Rotator(0, 0, 0))
                cmd(w, "CBWeapon " + GUNS[S["i"]])
                S["phase"], S["mark"], S["n"] = 3, S["t"], 0
            elif S["phase"] == 3 and el > 3:
                cmd(w, "slomo 0.06")
                cmd(w, "cb.fp.ForceAim 1")
                S["phase"], S["mark"] = 4, S["t"]
            elif S["phase"] == 4:
                if S["n"] >= 9:  # settled: turn slowly, does the sight stay put?
                    r = pc.get_control_rotation()
                    pc.set_control_rotation(unreal.Rotator(0, r.pitch, r.yaw + 90.0 * dt * 0.06))
                if el > 0.75:
                    cmd(w, "HighResShot 960x540")
                    out("%s frame %d game %.3f" % (GUNS[S["i"]], S["n"], unreal.GameplayStatics.get_time_seconds(w)))
                    S["n"] += 1
                    S["mark"] = S["t"]
                    if S["n"] == 9:
                        cmd(w, "slomo 1")
                        S["mark"] = S["t"] + 1.5
                    if S["n"] == 10:
                        cmd(w, "slomo 0.06")
                    if S["n"] >= 14:
                        cmd(w, "slomo 1")
                        cmd(w, "cb.fp.ForceAim 0")
                        S["i"] += 1
                        if S["i"] >= len(GUNS):
                            finish("done")
                        else:
                            S["phase"], S["mark"] = 2, S["t"] - 11
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
