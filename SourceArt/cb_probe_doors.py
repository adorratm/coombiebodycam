"""Why can't the player walk into buildings? For every ACBDoor in the open level, sweep a player-sized capsule from
2 m outside the doorway to 2 m inside (door leaf ignored) and log what blocks it. Editor job: py:cb_probe_doors.py
-> Saved/cb_doors.txt"""
import os
import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLevelLibrary.get_editor_world()
door_cls = unreal.load_class(None, "/Script/coombiebodycam.CBDoor")
doors = [a for a in eas.get_all_level_actors() if door_cls and isinstance(a, door_cls)]
out = ["level %s  doors %d" % (world.get_name(), len(doors))]
blocked = 0
counts = {}
for d in doors[:60]:
    loc = d.get_actor_location()
    fwd = d.get_actor_forward_vector()   # door actor X = outward normal (make_rot_from_xz(outward, up))
    right = d.get_actor_right_vector()
    # hinge is at the left jamb, the opening centre is half a door width along the leaf (actor Y)
    centre = loc + right * 67.0 + unreal.Vector(0, 0, 100.0)
    a = centre + fwd * 200.0
    b = centre - fwd * 200.0
    hit = unreal.SystemLibrary.capsule_trace_single(world, a, b, 34.0, 60.0, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                                    False, [d], unreal.DrawDebugTrace.NONE, True)
    hr = hit.to_tuple() if hasattr(hit, "to_tuple") else None
    if hr and hr[0]:
        blocked += 1
        actor = hr[9] if len(hr) > 9 else None
        comp = hr[10] if len(hr) > 10 else None
        name = actor.get_actor_label() if actor else "?"
        counts[name] = counts.get(name, 0) + 1
        out.append("BLOCK at %s by %s / %s  dist %.0f" % (centre, name, comp.get_name() if comp else "?", hr[3] if len(hr) > 3 else -1))
    else:
        out.append("clear at %s" % centre)
out.insert(1, "blocked %d / %d  by %s" % (blocked, min(len(doors), 60), counts))
open(os.path.join(PROJECT, "Saved", "cb_doors.txt"), "w").write("\n".join(out))
unreal.log("[COOMBIE] doors probe: " + out[1])
