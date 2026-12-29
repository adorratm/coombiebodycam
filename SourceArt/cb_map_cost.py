"""A33: what costs the frame time on a map: averages of the frame time while single features are switched off one after the other, zombies kept away
(first and last row = everything on), then crawler speed. Saved/cb_map_cost.txt = level path -> Saved/cb_map_cost_out.txt
Command py:shadowcache static|auto switches the shadow cache mode of all standing meshes."""
import os
import time
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
LEVEL = open(os.path.join(PROJECT, "Saved", "cb_map_cost.txt")).read().strip()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
GS = unreal.GameplayStatics
perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
perf.set_editor_property("bThrottleCPUWhenNotForeground", False)  # in the background the editor would run at a few fps
TESTS = [("all on", "", ""),
         ("lumen gi off", "r.Lumen.DiffuseIndirect.Allow 0", "r.Lumen.DiffuseIndirect.Allow 1"),
         ("lumen refl off", "r.Lumen.Reflections.Allow 0", "r.Lumen.Reflections.Allow 1"),
         ("hw ray tracing off", "r.Lumen.HardwareRayTracing 0", "r.Lumen.HardwareRayTracing 1"),
         ("shadows off", "r.ShadowQuality 0", "r.ShadowQuality 5"),
         ("vol fog off", "r.VolumetricFog 0", "r.VolumetricFog 1"),
         ("clouds off", "r.VolumetricCloud 0", "r.VolumetricCloud 1"),
         ("translucent off", "ShowFlag.Translucency 0", "ShowFlag.Translucency 2"),
         ("particles off", "ShowFlag.Niagara 0", "ShowFlag.Niagara 2"),
         ("foliage off", "ShowFlag.InstancedFoliage 0", "ShowFlag.InstancedFoliage 2"),
         ("grass off", "ShowFlag.InstancedGrass 0", "ShowFlag.InstancedGrass 2"),
         ("landscape off", "ShowFlag.Landscape 0", "ShowFlag.Landscape 2"),
         ("static meshes off", "ShowFlag.StaticMeshes 0", "ShowFlag.StaticMeshes 2"),
         ("nanite off", "ShowFlag.NaniteMeshes 0", "ShowFlag.NaniteMeshes 2"),
         ("skeletal off", "ShowFlag.SkeletalMeshes 0", "ShowFlag.SkeletalMeshes 2"),
         ("post off", "ShowFlag.PostProcessing 0", "ShowFlag.PostProcessing 2"),
         ("half screen %", "r.ScreenPercentage 35", "cb.gfx.Preset"),
         ("all on again", "", "")]
_x = os.path.join(PROJECT, "Saved", "cb_map_cost_tests.txt")  # own list: name | command;command | command;command (afterwards) - "shot" in the name takes a picture
if os.path.exists(_x) and open(_x).read().strip():
    TESTS = [[c.strip() for c in l.split("|")] for l in open(_x) if l.strip()]
S = {"t": 0.0, "mark": 0.0, "phase": 0, "i": 0, "ft": [], "log": [], "busy": False}


def out(m):
    S["log"].append("%.0f %s" % (S["t"], m))
    open(os.path.join(PROJECT, "Saved", "cb_map_cost_out.txt"), "w").write("\n".join(S["log"]))


def cmd(w, c):
    if c.startswith("py:shadowcache "):  # how the shadow maps of everything standing react to materials that sway in the wind
        mode = getattr(unreal.ShadowCacheInvalidationBehavior, c.split()[1].upper())
        n = 0
        for a in GS.get_all_actors_of_class(w, unreal.Actor):
            for k in a.get_components_by_class(unreal.StaticMeshComponent):
                k.set_editor_property("shadow_cache_invalidation_behavior", mode)
                n += 1
        out("shadow cache %s on %d components" % (c.split()[1], n))
        return
    unreal.SystemLibrary.execute_console_command(w, c)


def finish(m):
    unreal.unregister_slate_post_tick_callback(handle)
    perf.set_editor_property("bThrottleCPUWhenNotForeground", True)
    if les.is_in_play_in_editor():
        les.editor_request_end_play()
    out(m)


def tick(dt):
    if S["busy"]:
        return
    S["busy"] = True
    now = time.perf_counter()
    dt = now - S.get("last", now)  # Slate's own delta is cut off at 125 ms
    S["last"] = now
    try:
        S["t"] += dt
        w = ues.get_game_world()
        el = S["t"] - S["mark"]
        if S["t"] > 700:
            finish("timeout")
        elif S["phase"] == 0:
            les.editor_request_begin_play()
            S["phase"], S["mark"] = 1, S["t"]
        elif S["phase"] == 1 and w and el > 8:
            cmd(w, "open %s?play=1?diff=0" % LEVEL)
            S["phase"], S["mark"] = 2, S["t"]
        elif S["phase"] == 2 and w and el > 5 and GS.get_player_pawn(w, 0) and GS.get_time_seconds(w) > 25:
            S["preset"] = unreal.SystemLibrary.get_console_variable_int_value("cb.gfx.Preset")
            S["sp"] = unreal.SystemLibrary.get_console_variable_float_value("r.ScreenPercentage")
            v = ues.get_level_viewport_camera_info()
            out("preset %s screen %% %.0f lights %d prims %d" % (S["preset"], S["sp"], len(GS.get_all_actors_of_class(w, unreal.Light)), len(GS.get_all_actors_of_class(w, unreal.StaticMeshActor))))
            S["phase"], S["mark"] = 3, S["t"]
        elif S["phase"] >= 3 and w:
            for a in GS.get_all_actors_of_class(w, unreal.Character):
                if a.get_class().get_name() == "CBZombie":
                    a.destroy_actor()
            if S["phase"] == 3:
                if TESTS[S["i"]][1]:
                    for c in TESTS[S["i"]][1].split(";"):
                        cmd(w, c)
                S["ft"] = []
                S["phase"], S["mark"] = 4, S["t"]
            elif S["phase"] == 4:
                if el > 2.0:
                    S["ft"].append(dt)
                if el > 6.5:
                    n, _, off = TESTS[S["i"]]
                    f = sorted(S["ft"])
                    out("%-20s %.1f ms  median %.1f" % (n, 1000 * sum(f) / len(f), 1000 * f[len(f) // 2]))
                    if off == "cb.gfx.Preset":
                        off = "r.ScreenPercentage %.1f" % S["sp"]
                    if "shot" in n:
                        cmd(w, "HighResShot 1920x1080")
                    S["off"] = off
                    S["i"] += 1
                    S["phase"], S["mark"] = 6, S["t"]
            elif S["phase"] == 6 and el > (1.5 if "shot" in TESTS[S["i"] - 1][0] else 0.0):
                for c in (S["off"].split(";") if S["off"] else []):
                    cmd(w, c)
                S["phase"], S["mark"] = (3 if S["i"] < len(TESTS) else 5), S["t"]
            elif S["phase"] == 5:
                finish("DONE")
    except Exception as ex:  # noqa
        finish("FAILED %s" % ex)
    S["busy"] = False


handle = unreal.register_slate_post_tick_callback(tick)
