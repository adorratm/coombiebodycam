import unreal
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
p = unreal.GameplayStatics.get_player_pawn(w, 0)
out = []
loc = p.get_actor_location()
out.append('pawn %s capsule half %.1f' % (loc, p.capsule_component.get_scaled_capsule_half_height()))
for dx, dy in ((0,0),(300,0),(0,300),(-300,0),(0,-300),(800,800)):
    s = unreal.Vector(loc.x+dx, loc.y+dy, loc.z+400)
    e = unreal.Vector(loc.x+dx, loc.y+dy, loc.z-600)
    # all objects, ignore collision: report every mesh along the ray (complex)
    hits = unreal.SystemLibrary.line_trace_multi_for_objects(w, s, e, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2], True, [p], unreal.DrawDebugTrace.NONE, True)
    for h in hits:
        t = h.to_tuple()
        objs = [x for x in t if hasattr(x, 'get_name')]
        vecs = [x for x in t if isinstance(x, unreal.Vector)]
        out.append('d(%d,%d) Z=%s objs=%s' % (dx, dy, ['%.1f' % v.z for v in vecs[:2]], [o.get_name() for o in objs][:3]))
# meshes overlapping that column without collision: bounds test
ground = []
for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.StaticMeshActor):
    o, ext = a.get_actor_bounds(False)
    if abs(o.x - loc.x) < ext.x and abs(o.y - loc.y) < ext.y and (o.z - ext.z) < loc.z and (o.z + ext.z) > loc.z - 200:
        c = a.static_mesh_component
        ground.append('%s top=%.1f bottom=%.1f coll=%s mesh=%s' % (a.get_name(), o.z + ext.z, o.z - ext.z, c.get_collision_enabled(), c.static_mesh.get_name() if c.static_mesh else None))
out += ground[:30]
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/groundprobe.txt','w').write('\n'.join(str(x) for x in out))
