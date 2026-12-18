"""A25.5 diagnosis: what does a player meet inside the A25.3 interiors? For the first doors of the open level:
- sweep a player capsule from just inside the doorway 7 m deep into the building and log what stops it
- drop vertical multi-traces on a grid across the inside and log the distinct floor heights hit (slabs / stairs)
- count the furniture / lights in the Interiors folders
Editor job: py:cb_probe_interior.py -> Saved/cb_interior.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = eas.get_all_level_actors()
doors = [a for a in actors if a.get_class().get_name() == "CBDoor"]
furn = [a for a in actors if str(a.get_folder_path()).startswith("Interiors") and isinstance(a, unreal.StaticMeshActor)]
lights = [a for a in actors if isinstance(a, unreal.PointLight) and "Interiors" in str(a.get_folder_path())]
out = ["level %s doors %d interior props %d interior lights %d" % (world.get_name(), len(doors), len(furn), len(lights))]
VIS = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1


def T(r):
    """trace results come back as a HitResult, or None when nothing was hit"""
    if r is None:
        return (False,)
    return r.to_tuple() if hasattr(r, "to_tuple") else r


def name_of(hr):
    a = hr[9] if len(hr) > 9 else None
    return a.get_actor_label() if a else "?"


for d in doors[:12]:
    loc = d.get_actor_location()
    fwd = d.get_actor_forward_vector()
    right = d.get_actor_right_vector()
    base = loc + right * 67.0
    # 1) walk in
    a = base - fwd * 60.0 + unreal.Vector(0, 0, 125.0)
    b = base - fwd * 760.0 + unreal.Vector(0, 0, 125.0)
    hit = T(unreal.SystemLibrary.capsule_trace_single(world, a, b, 34.0, 60.0, VIS, False, [d], unreal.DrawDebugTrace.NONE, True))
    line = "door %s: walk-in %s" % ("(%.0f,%.0f)" % (base.x, base.y),
                                    ("BLOCK %.0fcm by %s" % (hit[3], name_of(hit))) if hit[0] else "clear 7m")
    # 2) floor heights inside: grid 1 m, 8 x 7 m
    zs = {}
    for i in range(1, 9):
        for j in range(-3, 4):
            p = base - fwd * (i * 100.0) + right * (j * 100.0)
            # a multi line trace stops at the first blocking hit, so walk down: trace, restart 5 cm under the hit
            top = p.z + 3000.0
            for _k in range(10):
                ht = T(unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, top), unreal.Vector(p.x, p.y, p.z - 200.0),
                                                            VIS, False, [d], unreal.DrawDebugTrace.NONE, True))
                if not ht[0]:
                    break
                z = round((ht[5].z - loc.z) / 10.0) * 10
                zs[z] = zs.get(z, 0) + 1
                top = ht[5].z - 5.0
    line += " | heights(cm above door base: count) " + ", ".join("%d:%d" % (z, n) for z, n in sorted(zs.items())[:24])
    out.append(line)
open(os.path.join(PROJECT, "Saved", "cb_interior.txt"), "w").write("\n".join(out))
unreal.log("[COOMBIE] interior probe: " + out[0])
