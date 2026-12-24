"""A29: turns levels of the added Fab packs into game maps (saved as our own copy, the pack's level stays untouched).
Saved/cb_setup_packs.txt may be chosen with Saved/cb_pack_ids.txt (castle frost). Safe to run again."""
import os
import time
import traceback
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
EAL = unreal.EditorAssetLibrary
T0, out = time.time(), []


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_setup_packs.txt"), "w", encoding="utf-8").write("\n".join(out))


# id: source level, our level, start (x, y, z, yaw) or None = the pack's, nav box (x0, y0, z0, x1, y1, z1), meshes that never block, nanite
PACKS = {
    "castle": ("/Game/MedCastle/Maps/MedievalCastle", "/Game/CB/Maps/L_Castle", None, (4000, 5500, 4500, 17000, 21500, 8500),
               ("Grass", "Straw", "Branch", "StoneSmall", "spoon", "Candle", "Banner", "Torch", "Rope", "Plate", "Cup", "Bush", "Ivy", "WoodenBar", "Flower"), True),
    "frost": ("/Game/Frostscape/Maps/HemlockForest", "/Game/CB/Maps/L_FrostForest", None, (-25500, 3200, -600, -14000, 14600, 1600),
              ("Grass", "Fern", "Branch"), False),
}


def setup(key):
    src, dst, start, nav, soft, nanite = PACKS[key]
    les.load_level(src)
    world = ues.get_editor_world()
    ok = unreal.EditorLoadingAndSavingUtils.save_map(world, dst)
    w("%s saved copy %s" % (key, ok))
    les.load_level(dst)
    world = ues.get_editor_world()
    if "L_" not in world.get_name():
        raise RuntimeError("wrong level open: %s" % world.get_name())
    world.get_world_settings().set_editor_property("default_game_mode", None)
    acts = eas.get_all_level_actors()
    done, changed, nan, lights = set(), 0, 0, 0
    has_start = None
    for a in acts:
        cn = a.get_class().get_name()
        if a.get_actor_label().startswith("CB_") or cn in ("CineCameraActor", "LevelSequenceActor", "SphereReflectionCapture"):
            eas.destroy_actor(a)
            continue
        if isinstance(a, unreal.PlayerStart):
            has_start = a
        if isinstance(a, unreal.PostProcessVolume) and key == "castle":
            a.set_editor_property("blend_weight", 0.45)      # its teal / orange grade is heavy under the bodycam look
        for c in a.get_components_by_class(unreal.LocalLightComponent):
            # torches: a hundred shadowed point lights are the whole frame; keep the glow, only the big ones cast
            c.set_editor_property("cast_shadows", False)
            c.set_editor_property("max_draw_distance", 4500.0)
            c.set_editor_property("max_distance_fade_range", 1200.0)
            lights += 1
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.static_mesh
            if not m:
                continue
            n = m.get_name()
            if any(k in n for k in soft) and c.get_collision_profile_name() != "NoCollision":
                c.set_collision_profile_name("NoCollision")
            if n in done or not m.get_path_name().startswith("/Game/"):
                continue
            done.add(n)
            dirty = False
            b = m.get_bounding_box()
            s = b.max - b.min
            if sme.get_simple_collision_count(m) == 0 and not any(k in n for k in soft) and max(s.x, s.y, s.z) > 60:
                body = m.get_editor_property("body_setup")
                if body and body.get_editor_property("collision_trace_flag") != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE:
                    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                    changed += 1
                    dirty = True
            if nanite and not any(k in n for k in ("Grass", "Tree", "Bush", "Ivy", "Branch", "Straw", "Glass", "Flag", "Banner", "Water")):
                ns = m.get_editor_property("nanite_settings")
                if not ns.enabled and m.get_num_triangles(0) > 1500:
                    mats = [x.material_interface for x in m.static_materials]
                    if all((not x) or x.get_blend_mode() == unreal.BlendMode.BLEND_OPAQUE for x in mats):
                        ns.enabled = True
                        sme.set_nanite_settings(m, ns, True)
                        nan += 1
                        dirty = True
            if dirty:
                EAL.save_loaded_asset(m, False)
    w("%s meshes %d, collision %d, nanite %d, lights %d" % (key, len(done), changed, nan, lights))
    if start or not has_start:
        s = start or (0, 0, 200, 0)
        if has_start:
            eas.destroy_actor(has_start)
        ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(*s[:3]), unreal.Rotator(0, 0, s[3]))
        ps.set_actor_label("CB_PlayerStart")
    x0, y0, z0, x1, y1, z1 = nav
    v = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), unreal.Vector((x0 + x1) / 2.0, (y0 + y1) / 2.0, (z0 + z1) / 2.0), unreal.Rotator(0, 0, 0))
    v.set_actor_scale3d(unreal.Vector((x1 - x0) / 200.0, (y1 - y0) / 200.0, (z1 - z0) / 200.0))
    v.set_actor_label("CB_NavBounds")
    les.save_current_level()
    w("%s ready, actors %d" % (key, len(eas.get_all_level_actors())))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    f = os.path.join(P, "Saved", "cb_pack_ids.txt")
    for k in (open(f).read().split() if os.path.exists(f) else list(PACKS)):
        setup(k)
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
