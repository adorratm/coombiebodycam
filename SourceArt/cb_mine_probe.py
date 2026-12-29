"""A36: what is in the Old Mine sample: every mesh with its places and size, lights, fog, post process -> Saved/cb_mine.json,
pictures from its own cameras and start point. Report: Saved/cb_mine_probe.txt"""
import collections
import json
import os
import time
import traceback
import unreal

MP = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
MSRC = "/Game/Scene_OldMine/Maps/Industrial_OldMine"
mles = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
meas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
mperf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
mperf.set_editor_property("bThrottleCPUWhenNotForeground", False)
M = {"log": [], "views": [], "i": 0, "next": 0.0, "shot": False}


def mlog(m):
    M["log"].append(m)
    open(os.path.join(MP, "Saved", "cb_mine_probe.txt"), "w", encoding="utf-8").write("\n".join(M["log"]))


def vec(v):
    return [round(v.x, 1), round(v.y, 1), round(v.z, 1)]


def read():
    mles.load_level(MSRC)
    mw = mues.get_editor_world()
    acts = meas.get_all_level_actors()
    meshes, lights, places, kinds = {}, [], [], collections.Counter()
    for a in acts:
        cn = a.get_class().get_name()
        kinds[cn] += 1
        r = a.get_actor_rotation()
        if isinstance(a, (unreal.CameraActor, unreal.PlayerStart)):
            M["views"].append((a.get_actor_label(), a.get_actor_location(), r))
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.static_mesh
            if not m:
                continue
            k = m.get_path_name().split(".")[0]
            if k not in meshes:
                b = m.get_bounding_box()
                body = m.get_editor_property("body_setup")
                meshes[k] = {"min": vec(b.min), "max": vec(b.max), "tris": m.get_num_triangles(0), "collision": str(body.get_editor_property("collision_trace_flag")) if body else None, "at": []}
            ts = [c.get_world_transform()]
            if isinstance(c, unreal.InstancedStaticMeshComponent):
                ts = [c.get_instance_transform(i, True) for i in range(c.get_instance_count())]
                ts = [t[1] if isinstance(t, tuple) else t for t in ts]
            for t in ts:
                q = t.rotation.rotator()
                meshes[k]["at"].append(vec(t.translation) + [round(q.pitch, 1), round(q.yaw, 1), round(q.roll, 1)] + [round(t.scale3d.x, 3), round(t.scale3d.y, 3), round(t.scale3d.z, 3)] + [a.get_actor_label()])
        for c in a.get_components_by_class(unreal.LightComponent):
            t = c.get_world_transform()
            q = t.rotation.rotator()
            lights.append([c.get_class().get_name(), a.get_actor_label(), vec(t.translation), [round(q.pitch), round(q.yaw)], c.get_editor_property("intensity"), c.get_editor_property("cast_shadows"), c.get_editor_property("attenuation_radius") if hasattr(c, "attenuation_radius") else None])
        if cn not in ("StaticMeshActor", "DecalActor"):
            o, e = a.get_actor_bounds(False)
            places.append([cn, a.get_actor_label(), vec(a.get_actor_location()), vec(o), vec(e)])
    own = os.path.join(MP, "Saved", "cb_mine_views.txt")  # x y z pitch yaw per line
    if os.path.exists(own):
        for line in open(own):
            f = [float(q) for q in line.split()]
            if len(f) == 5:
                M["views"].append(("own", unreal.Vector(*f[:3]), unreal.Rotator(0, f[3], f[4])))
    json.dump({"meshes": meshes, "lights": lights, "actors": places, "kinds": dict(kinds)}, open(os.path.join(MP, "Saved", "cb_mine.json"), "w"), indent=0)
    mlog("%d actors %s" % (len(acts), dict(kinds)))
    mlog("%d meshes, %d placed, %d lights, %d cameras" % (len(meshes), sum(len(v["at"]) for v in meshes.values()), len(lights), len(M["views"])))


def mdone(m):
    unreal.unregister_slate_post_tick_callback(mhandle)
    mlog(m)


def mtick(dt):
    now = time.time()
    if now < M["next"]:
        return
    try:
        if M["i"] >= min(16, len(M["views"])):
            mdone("DONE")
            return
        n, l, r = M["views"][M["i"]]
        if not M["shot"]:
            mues.set_level_viewport_camera_info(l, r)
            M["shot"], M["next"] = True, now + (25 if M["i"] == 0 else 6)  # the first picture waits for shaders and textures
        else:
            unreal.AutomationLibrary.take_high_res_screenshot(1280, 720, "mine_%02d.png" % M["i"])
            mlog("picture %d %s %s" % (M["i"], n, vec(l)))
            M["shot"], M["i"], M["next"] = False, M["i"] + 1, now + 5
    except Exception:  # noqa
        mlog(traceback.format_exc())
        mdone("FAILED")


try:
    read()
    M["next"] = time.time() + 2
    mhandle = unreal.register_slate_post_tick_callback(mtick)
except Exception:  # noqa
    mlog(traceback.format_exc())
    mlog("FAILED")
