"""A28: builds /Game/CB/Maps/L_Derelict from the Derelict Corridor sample, three times the size.

The sample is a World Partition map of 3800 loose actors: walking through it streams rooms in and out (hitches of
3-6 s). Here everything static becomes instanced meshes in an ordinary, always loaded level.

Layout (the sample sits on a 512 cm grid, rooms join door to door):
  A  the sample itself
  B  A turned 180 deg about its west door (4864,-1024)
  C  A turned 180 deg about its north-west door (7424,-3584)
  D  copy of the long blue hallway, from B's far door (2304,1536) eastwards to (7424,1536)
  E  copy of the yellow hallway, from D up to A's south door (7168,-768)     -> loop A-B-D-E
  F  copy of a side room as a passage between C and A at x 8448..8960        -> loop A-C
  H1 big hall 30 x 25 m east of E, doors from E and D                       -> loop D-E-H1
  H2 big hall 30 x 20 m between B and C, one passage to each                -> loop A-B-H2-C
  H3 big hall 25 x 25 m east of C, doors from C and (passage) A             -> loop A-C-H3
  The halls are new rooms: rows of floor / ceiling / debris modules cut from the corridors, walls and windows from the
  blue hallway's south side, pillars on a 10 m grid. Every wing has its own wall colour.
Editor job: py:cb_build_derelict.py -> Saved/cb_build_derelict.txt (about 5 minutes)"""
import os
import random
import time
import traceback
import unreal

P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = "/Game/DerelictCorridor/Maps/DerelictCorridor"
DST = "/Game/CB/Maps/L_Derelict"
T0 = time.time()
LOG = []
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
ML = unreal.MathLibrary
V, R, T = unreal.Vector, unreal.Rotator, unreal.Transform


def log(m):
    LOG.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_build_derelict.txt"), "w", encoding="utf-8").write("\n".join(LOG))


# ------------------------------------------------------------------ wings
def turn(cx, cy):
    return T(V(2 * cx, 2 * cy, 0), R(0, 0, 180), V(1, 1, 1))  # x' = 2cx - x, y' = 2cy - y


def shift(x, y):
    return T(V(x, y, 0), R(0, 0, 0), V(1, 1, 1))


def compose(a, b):
    return ML.compose_transforms(a, b)


C_T = turn(7424, -3584)
F_T = compose(C_T, shift(0, 1024))
# name, transform, source window (x0,y0,x1,y1) or None = everything
WINGS = [
    ("A", shift(0, 0), None),
    ("B", turn(4864, -1024), None),
    ("C", C_T, None),
    ("D", shift(-2560, 2560), (4840, -1290, 9995, -540)),
    ("E", shift(-3072, 2560), (9974, -3350, 10520, -1290)),
    ("F", F_T, (5740, -2320, 6420, -1290)),
]
# source pieces left out per wing: (x, y, radius, substrings) in SOURCE coordinates
DOORLEAF = ("ASY_DoubleDoor", "ASY_SingleDoor", "SM_Door_01", "SM_Door_Glass")
FRAME = ("SM_Door", "SM_DoubleDoor", "SM_Wall", "SM_Window", "ASY_DoubleDoor", "ASY_SingleDoor", "Cube")
SKIP = {
    "A": [(4864, -1024, 140, DOORLEAF), (4785, -1074, 60, ("Cube",)),          # west door open (to B)
          (7424, -3584, 140, DOORLEAF), (7406, -3545, 60, ("Cube",)),          # north-west door open (to C)
          (7463, -567, 60, ("Cube",)),                                         # 54 m shell across the new south door: re-made in two
          (7168, -768, 215, ("Beam_Metal_Rusty", "SM_Cage")),                   # blinds and window struts of the old door
          (7168, -768, 160, FRAME), (7265, -736, 60, ("Cube",)),               # south door -> frame placed below (to E)
          (10240, -3840, 60, ("SM_Wall",)), (10243, -3874, 60, ("Cube",)),     # way to H3
          (10240, -3328, 140, DOORLEAF),
          (10240, -3130, 270, ("Shelf", "Plank", "Rubble_Pile", "Pile_Rubble", "Pallet", "Beam", "Chair", "Cabinet")),
          (8704, -3712, 60, ("SM_Wall",)), (8171, -3733, 60, ("Cube",))],      # way to F
    "B": [(7168, -768, 215, ("Beam_Metal_Rusty", "SM_Cage", "Rubble_Pile")), (7168, -768, 160, FRAME), (7265, -736, 60, ("Cube",)),
          (7463, -567, 60, ("Cube",)),                                         # its south door -> H2
          (4864, -1024, 200, FRAME), (4785, -1074, 60, ("Cube",)),             # A's frame stands there
          (7424, -3584, 140, DOORLEAF), (7406, -3545, 60, ("Cube",))],         # door to D open
    "C": [(4864, -1024, 140, DOORLEAF), (4785, -1074, 60, ("Cube",)),          # its west door -> H3
          (7463, -567, 60, ("Cube",)), (5316, -1571, 60, ("Cube",)),
          (10496, -3584, 60, ("SM_Wall",)), (10513, -3614, 60, ("Cube",)),     # its far room -> H2
          (10240, -3328, 140, DOORLEAF),
          (10240, -3130, 270, ("Shelf", "Plank", "Rubble_Pile", "Pile_Rubble", "Pallet", "Beam", "Chair", "Cabinet")),
          (7424, -3584, 200, FRAME), (7406, -3545, 60, ("Cube",)),
          (6144, -1800, 540, ("Shelf", "Cabinet", "Locker", "Chair", "Pallet", "Beam", "Table", "Crate", "Cage", "Container_", "Beam", "Toolbox", "Sheet_")),  # the passage itself is cleared
          (6144, -2304, 60, ("SM_Wall",)), (6144, -2350, 140, ("SM_Wall", "Cube"))],  # end of the side room open (to F)
    "D": [(4864, -1024, 200, FRAME), (4785, -1074, 60, ("Cube",)),
          (10257, -1253, 60, ("Cube",)),
          (9984, -1024, 150, ("SM_Door_01", "ASY_DoubleDoor", "SM_Door_Glass", "Rubble_Pile", "Pile_Rubble")), (10010, -1000, (30, 330), ("Cube",))],  # end door -> H1
    "E": [(10505, -2300, (30, 1100), ("Cube",)),                               # wall shared with H1: no black shell on it
          (10496, -1536, (60, 250), ("SM_Window", "Glass", "Shutter", "Blind")),
          (10240, -3328, 200, FRAME),
          (10240, -3130, 270, ("Shelf", "Plank", "Rubble_Pile", "Pile_Rubble", "Pallet", "Beam", "Chair", "Cabinet"))],  # a rack had fallen across the door
    "F": [(6144, -1800, 540, ("Shelf", "Cabinet", "Locker", "Chair", "Pallet", "Beam", "Table", "Crate", "Cage", "Container_", "Beam", "Toolbox", "Sheet_")),
          (6144, -2304, 60, ("SM_Wall",)), (6144, -2350, 140, ("SM_Wall", "Cube"))],
}
# black outer shells are one 54 m box in the sample: they would stand in the new passages
BIGSHELL_CUT = {"D": True, "E": False}

# collision: only what can really stop a body; loose debris, pipes, cables and everything hanging is walk-through
SOLID = ("SM_Wall", "SM_Floor", "SM_Door_Center", "SM_DoubleDoor", "SM_Door_Window", "SM_Window", "SM_Pillar", "SM_Ceiling_0", "Cube", "SM_Door_01",
         "Shelf", "Radiator", "Chair", "Table", "Cage", "Cabinet", "Locker", "ElectricalBox", "Pile_Rubble", "Rubble_Pile", "Bench", "Barrel", "Crate", "Box")
NEVER = ("SM_Cable", "WallVent", "WallFan", "CeilingVent", "Light", "Glass", "Pipe", "Pebble", "Decal", "Water", "Bracket", "Bits")
GRAFFITI = ("raffiti", "Tag", "Spray", "Paint")

meshes, lights, decals, volumes, single = [], [], [], [], []
LIGHT_PROPS = ["intensity_units", "light_color", "attenuation_radius", "use_temperature", "temperature", "cast_shadows", "indirect_lighting_intensity",
               "volumetric_scattering_intensity", "source_width", "source_height", "barn_door_angle", "barn_door_length", "inner_cone_angle", "outer_cone_angle",
               "source_radius", "soft_source_radius", "source_length", "light_function_material", "ies_texture", "use_ies_brightness", "ies_brightness_scale", "specular_scale",
               "cast_volumetric_shadow", "source_texture", "affect_translucent_lighting", "inverse_exposure_blend", "intensity"]  # units first: changing them converts the intensity


def props(o, names):
    d = {}
    for n in names:
        try:
            v = o.get_editor_property(n)
            d[n] = v.copy() if isinstance(v, unreal.StructBase) else v  # a struct points into the source map, gone after the switch
        except Exception:  # noqa
            pass
    return d


def put(o, d):
    for k, v in d.items():
        try:
            o.set_editor_property(k, v)
        except Exception as ex:  # noqa
            log("prop %s: %s" % (k, str(ex)[:80]))


def read_component(c, owner):
    m = c.static_mesh if hasattr(c, "static_mesh") else c.get_editor_property("static_mesh")
    if not m or not c.get_editor_property("visible"):
        return
    mats = tuple(c.get_material(i) for i in range(c.get_num_materials()))
    sh = c.get_editor_property("cast_shadow")
    if isinstance(c, unreal.InstancedStaticMeshComponent):
        for i in range(c.get_instance_count()):
            t = c.get_instance_transform(i, True)
            t = t[1] if isinstance(t, tuple) else t
            if t:
                meshes.append((m, mats, t, sh, owner))
    else:
        meshes.append((m, mats, c.get_world_transform(), sh, owner))


def read_source():
    les.load_level(SRC)
    w = ues.get_editor_world()
    acts = eas.get_all_level_actors()
    pipe_ref = None
    for a in acts:
        cn, lab = a.get_class().get_name(), a.get_actor_label()
        if lab.startswith("CB_") or cn in ("CineCameraActor", "LevelSequenceActor"):
            continue
        if isinstance(a, unreal.PostProcessVolume):
            o, e = a.get_actor_bounds(False)
            volumes.append((lab, a.settings.copy(), a.unbound, a.priority, a.blend_radius, a.blend_weight, o, e))
            continue
        if isinstance(a, unreal.Light) or isinstance(a, unreal.SkyLight):
            c = a.get_component_by_class(unreal.LightComponentBase)
            if isinstance(a, unreal.SkyLight):
                single.append((unreal.SkyLight, props(c, ["intensity", "source_type", "cubemap", "source_cubemap_angle", "light_color", "lower_hemisphere_is_black", "lower_hemisphere_color", "real_time_capture", "cast_shadows", "indirect_lighting_intensity", "volumetric_scattering_intensity"]), a.get_actor_transform()))
            else:
                lights.append((type(a), props(c, LIGHT_PROPS), c.get_world_transform(), lab))
            continue
        if isinstance(a, unreal.ExponentialHeightFog):
            c = a.component if hasattr(a, "component") else a.get_component_by_class(unreal.ExponentialHeightFogComponent)
            single.append((unreal.ExponentialHeightFog, props(c, ["fog_density", "fog_height_falloff", "fog_inscattering_luminance", "fog_max_opacity", "start_distance", "volumetric_fog", "volumetric_fog_scattering_distribution", "volumetric_fog_albedo", "volumetric_fog_emissive", "volumetric_fog_extinction_scale", "volumetric_fog_distance", "sky_atmosphere_ambient_contribution_color_scale", "second_fog_data", "fog_cutoff_distance", "volumetric_fog_start_distance", "volumetric_fog_near_fade_in_distance", "volumetric_fog_static_lighting_scattering_intensity"]), a.get_actor_transform()))
            continue
        for c in a.get_components_by_class(unreal.DecalComponent):
            decals.append((c.get_decal_material() if hasattr(c, "get_decal_material") else c.get_editor_property("decal_material"), c.get_editor_property("decal_size").copy(), c.get_editor_property("sort_order"), c.get_editor_property("fade_screen_size"), c.get_world_transform(), lab))
        for c in a.get_components_by_class(unreal.LightComponent):
            lights.append(({"RectLightComponent": unreal.RectLight, "SpotLightComponent": unreal.SpotLight}.get(c.get_class().get_name(), unreal.PointLight), props(c, LIGHT_PROPS), c.get_world_transform(), lab))
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            read_component(c, lab if not isinstance(a, unreal.StaticMeshActor) else a.static_mesh_component.static_mesh.get_name() if a.static_mesh_component.static_mesh else lab)
        if cn == "ASY_DarkPipe_01_C" and pipe_ref is None:
            pipe_ref = a
    # the two level instances are the same pipe assembly
    if pipe_ref:
        inv = pipe_ref.get_actor_transform()
        for a in acts:
            if a.get_class().get_name() == "LevelInstance":
                n0 = len(meshes)
                for c in pipe_ref.get_components_by_class(unreal.StaticMeshComponent):
                    read_component(c, "ASY_DarkPipe_01")
                for k in range(n0, len(meshes)):
                    m, mats, t, sh, o = meshes[k]
                    meshes[k] = (m, mats, compose(ML.make_relative_transform(t, inv), a.get_actor_transform()), sh, o)
    log("source: %d mesh instances, %d decals, %d lights, %d volumes" % (len(meshes), len(decals), len(lights), len(volumes)))


def inside(win, l, pad=0.0):
    return win is None or (win[0] - pad <= l.x <= win[2] + pad and win[1] - pad <= l.y <= win[3] + pad)


def skipped(wing, l, name, names2=""):
    for x, y, r, subs in SKIP.get(wing, []):
        rx, ry = r if isinstance(r, tuple) else (r, r)
        if abs(l.x - x) <= rx and abs(l.y - y) <= ry and any(s in name or s in names2 for s in subs):
            return True
    return False


HOLD = {}


def add_ism(actor, cls):
    root = sds.k2_gather_subobject_data_for_instance(actor)[0]
    h, fail = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=cls, blueprint_context=None))
    return unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))


def solid(name, t, m):
    if any(k in name for k in NEVER):
        return False
    if not any(k in name for k in SOLID):
        return False
    b = m.get_bounding_box()
    zs = [t.transform_location(V(x, y, z)).z for x in (b.min.x, b.max.x) for y in (b.min.y, b.max.y) for z in (b.min.z, b.max.z)]
    if name.startswith(("SM_Wall", "SM_Floor", "SM_Door_Center", "SM_DoubleDoor", "SM_Door_Window", "SM_Window", "Cube")):
        return True
    if min(zs) > 70 and max(zs) < 370:   # hangs in head height: tall zombies caught on it
        return False
    return max(zs) > 45                  # flat plates and low rubble: the ground slab carries you


PAINT = {"B": {"MI_Walls_03": "MI_Walls_02", "MI_Walls_02": "MI_Walls_01", "MI_Walls_01": "MI_Walls_03", "MI_Walls_03_Pillars": "MI_Walls_02"},
         "C": {"MI_Walls_03": "MI_Walls_01", "MI_Walls_02": "MI_Walls_03", "MI_Walls_01": "MI_Walls_02", "MI_Walls_03_Pillars": "MI_Walls_01"},
         "D": {"MI_Walls_03": "MI_Walls_01", "MI_Walls_02": "MI_Walls_01", "MI_Walls_03_Pillars": "MI_Walls_01"},
         "E": {"MI_Walls_02": "MI_Walls_03", "MI_Walls_01": "MI_Walls_03"},
         "H1": {"MI_Walls_03": "MI_Walls_02", "MI_Walls_03_Pillars": "MI_Walls_02"},
         "H2": {},
         "H3": {"MI_Walls_03": "MI_Walls_01", "MI_Walls_02": "MI_Walls_01", "MI_Walls_03_Pillars": "MI_Walls_01"}}
# halls: grid edges x0, y0, x1, y1; doors = modules (side, centre) left open, shared = modules whose wall belongs to a neighbour
HALLS = [("H1", 7424, -256, 10496, 2304, [("W", 0), ("W", 1536)], [("W", 512)]),
         ("H2", 768, -3840, 3840, -1792, [("S", 2560), ("E", -3584)], []),
         ("H3", 9984, -6912, 12544, -4352, [("W", -6144), ("S", 10240)], [])]
PASSAGES = [(2560, -1536, "Y", "H2"), (4096, -3584, "X", "H2"), (10240, -4096, "Y", "H3")]


def build():
    random.seed(7)
    if unreal.EditorAssetLibrary.does_asset_exist(DST):
        les.load_level(DST)
        gone = [a for a in eas.get_all_level_actors() if not isinstance(a, (unreal.WorldSettings, unreal.Brush)) or isinstance(a, unreal.Volume)]
        eas.destroy_actors(gone)
        log("cleared %d actors" % len(gone))
    else:
        les.new_level(DST, False)
    groups, loose = {}, []
    wall = next(x for x in meshes if x[0].get_name() == "SM_Wall_Center_01")
    quarter = next(x for x in meshes if x[0].get_name() == "SM_Wall_Quarter_01")
    ceil = next(x for x in meshes if x[0].get_name() == "SM_Ceiling_01")
    cube = next(x for x in meshes if x[0].get_name() == "Cube")
    frame = next(x for x in meshes if x[0].get_name() == "SM_Door_Center_02")

    painted = {}
    for x in meshes:
        for mt in x[1]:
            if mt:
                painted[mt.get_name()] = mt

    def give(wing, m, mats, t, sh, name):
        if wing in PAINT:
            mats = tuple(painted.get(PAINT[wing].get(mt.get_name(), ""), mt) if mt else mt for mt in mats)
        s = t.scale3d
        neg = s.x * s.y * s.z < 0
        ok = solid(name, t, m)
        l = t.translation
        nan = sme.get_nanite_settings(m).enabled if hasattr(sme, "get_nanite_settings") else m.get_editor_property("nanite_settings").enabled
        if neg and not nan:   # Nanite flips mirrored instances by itself, ordinary instancing does not
            loose.append((m, mats, t, sh, ok, wing))
            return
        cell = "" if nan else "_%d_%d" % (l.x // 2048, l.y // 2048)
        groups.setdefault((wing + cell, m.get_path_name(), tuple(x.get_path_name() if x else "" for x in mats), sh, ok), [m, mats, []])[2].append(t)

    for wing, wt, win in WINGS:
        n = 0
        for m, mats, t, sh, owner in meshes:
            l, name = t.translation, m.get_name()
            if not inside(win, l) or skipped(wing, l, name, owner):
                continue
            ext = m.get_bounding_box()
            if name == "Cube" and win is not None:
                sx, sy = abs(t.scale3d.x), abs(t.scale3d.y)
                if max(sx, sy) > 12:   # one-piece shells / slabs of the whole hall: replaced by slabs below
                    continue
            # copies are not carbon copies: a fifth of the loose debris is missing
            if wing != "A" and any(k in name for k in ("Debris", "Plank", "Chair", "Tile_0")) and random.random() < 0.2:
                continue
            give(wing, m, mats, compose(t, wt), sh, name)
            n += 1
        log("%s: %d instances" % (wing, n))

    # ---- joints
    def piece(src, x, y, yaw, z=0.0, scale=None, name=None):
        give("J", src[0], src[1], T(V(x, y, z), R(0, 0, yaw), scale or V(1, 1, 1)), src[3], name or src[0].get_name())
    piece(frame, 7168, -768, 0)                                   # A's south door, open frame
    for x in (8448, 8960):                                        # F-A: the last 1.28 m
        piece(quarter, x, -3776, 90)
    piece(wall, 3584, 1280, 0)                                    # D: opening of the old side room
    piece(wall, 6912, 1024, 90)                                   # E: opening of the old green hall
    piece(wall, 6912, 512, 90), piece(wall, 6912, 0, 90)          # E: doors into nowhere -> walls behind the frames
    piece(wall, 6912, -512, 90)
    black = [c for c in meshes if c[0].get_name() == "Cube" and c[2].scale3d.x > 50]
    blk = black[0] if black else cube
    # floor slabs under D, E, F and the A-F gap; roof slabs above them; black shells outside (x0,y0,x1,y1)
    for x0, y0, x1, y1 in ((2280, 1250, 7460, 1830), (6880, -790, 7460, 1300), (8420, -4890, 8990, -3690)):
        cx, cy, sx, sy = (x0 + x1) / 2.0, (y0 + y1) / 2.0, (x1 - x0) / 100.0, (y1 - y0) / 100.0
        give("J", cube[0], floor_mats, T(V(cx, cy, -40), R(0, 0, 0), V(sx, sy, 0.8)), True, "Cube")
        give("J", blk[0], blk[1], T(V(cx, cy, 480), R(0, 0, 0), V(sx, sy, 0.6)), True, "Cube")
    for x0, y0, x1, y1 in ((2280, 1812, 7460, 1840), (2280, 1236, 6880, 1262), (7440, -760, 7468, -300), (7440, 1812, 7468, 1840), (6868, -760, 6896, 1262),
                           (8416, -4864, 8436, -3740), (8972, -4864, 8992, -3740),
                           (-440, -1508, 2280, -1454), (2840, -1508, 4965, -1454), (4683, -6628, 9960, -6574), (8963, -5624, 9960, -5570),
                           (4763, -594, 6880, -540), (7460, -594, 10165, -540),
                           (7396, -3744, 8440, -3723), (8968, -3744, 8990, -3723)):
        give("J", blk[0], blk[1], T(V((x0 + x1) / 2.0, (y0 + y1) / 2.0, 200), R(0, 0, 0), V((x1 - x0) / 100.0, (y1 - y0) / 100.0, 5.4)), True, "Cube")
    piece(ceil, 8704, -3776, 0, z=ceil[2].translation.z, scale=V(1, 0.27, 1))

    # ---- halls
    ctr = []
    for m, mats, t, sh, owner in meshes:
        b = m.get_bounding_box()
        lo = [t.transform_location(V(x, y, z)) for x in (b.min.x, b.max.x) for y in (b.min.y, b.max.y) for z in (b.min.z, b.max.z)]
        c = t.transform_location((b.min + b.max) * 0.5)
        ctr.append((c.x, c.y, min(q.z for q in lo), max(q.z for q in lo)))
    STRUCT = ("SM_Wall_Center", "SM_Wall_Quarter", "SM_Door", "SM_DoubleDoor", "SM_Window", "SM_Pillar", "Cube", "SM_Water")
    ROWS = {"blue": ([(x, -1024) for x in (7680, 8192, 8704, 9216, 9728, 5120)], 0),
            "green": ([(x, -3584) for x in (7680, 8192, 8704, 9216, 9728)] + [(9216, -2048)], 0),
            "yellow": ([(10240, y) for y in (-1536, -2048, -2560, -3072)], 90)}
    WALLS = [5120, 7680, 8192, 8704, 9728]
    WINS = [9216, 6656]
    extra_d, extra_l = [], []

    def module(wing, src, dst, yaw, drop):
        """floor, ceiling and what lies in the middle of one 5 m corridor module, turned about its centre"""
        tr = compose(shift(-src[0], -src[1]), T(V(dst[0], dst[1], 0), R(0, 0, yaw), V(1, 1, 1)))
        for (m, mats, t, sh, owner), (cx, cy, z0, z1) in zip(meshes, ctr):
            dx, dy = abs(cx - src[0]), abs(cy - src[1])
            if dx > 256 or dy > 256:
                continue
            name = m.get_name()
            if name.startswith(STRUCT) or "Shelf" in name:
                continue
            flat = z0 > 300 or z1 < 45
            if z0 > 45 and z1 < 300:
                continue            # hung on a wall: would float in the open
            if not flat and (dx > 175 or dy > 175):
                continue            # hangs on a wall that is not there
            if not flat and any(k in name for k in ("Container_", "Toolbox", "Bracket", "Electric", "Vent", "Fan")):
                continue
            if any(k in name for k in ("Debris", "Plank", "Chair", "Rubble", "Tile_0")) and random.random() < drop:
                continue
            give(wing, m, mats, compose(t, tr), sh, name)
        for d in decals:
            l = d[4].translation
            if abs(l.x - src[0]) <= 256 and abs(l.y - src[1]) <= 256 and abs(ML.get_forward_vector(d[4].rotation.rotator()).z) > 0.7:
                extra_d.append((wing, d, compose(d[4], tr)))
        for g in lights:
            l = g[2].translation
            if abs(l.x - src[0]) <= 256 and abs(l.y - src[1]) <= 170 and l.z > 200:
                extra_l.append((wing, g, compose(g[2], tr)))

    def edge(wing, sx, x, y, yaw):
        """one 5 m piece of the blue hallway's south side: wall, pillars, pipes, windows with their light"""
        tr = compose(shift(-sx, 768), T(V(x, y, 0), R(0, 0, yaw), V(1, 1, 1)))
        for (m, mats, t, sh, owner), (cx, cy, z0, z1) in zip(meshes, ctr):
            if abs(cx - sx) <= 262 and -870 <= cy <= -690 and not (m.get_name() == "Cube" and abs(t.scale3d.x) > 12):
                give(wing, m, mats, compose(t, tr), sh, m.get_name())
        for d in decals:
            l = d[4].translation
            if abs(l.x - sx) <= 256 and -800 <= l.y <= -700 and abs(ML.get_forward_vector(d[4].rotation.rotator()).z) < 0.5:
                extra_d.append((wing, d, compose(d[4], tr)))
        for g in lights:
            l = g[2].translation
            if abs(l.x - sx) <= 256 and l.y > -800:
                extra_l.append((wing, g, compose(g[2], tr)))

    def black_box(wing, x0, y0, x1, y1, z=200, h=5.4):
        give(wing, blk[0], blk[1], T(V((x0 + x1) / 2.0, (y0 + y1) / 2.0, z), R(0, 0, 0), V((x1 - x0) / 100.0, (y1 - y0) / 100.0, h)), True, "Cube")

    def slabs(wing, x0, y0, x1, y1):
        give(wing, cube[0], floor_mats, T(V((x0 + x1) / 2.0, (y0 + y1) / 2.0, -40), R(0, 0, 0), V((x1 - x0) / 100.0, (y1 - y0) / 100.0, 0.8)), True, "Cube")
        black_box(wing, x0, y0, x1, y1, 480, 0.6)

    pillar = next(x for x in meshes if x[0].get_name() == "SM_Pillar_01")
    dbl = next(x for x in meshes if x[0].get_name() == "SM_DoubleDoor_Center_02")
    for wing, x0, y0, x1, y1, doors, shared in HALLS:
        nx, ny = (x1 - x0) // 512, (y1 - y0) // 512
        slabs(wing, x0 - 40, y0 - 40, x1 + 40, y1 + 40)
        kinds = {"H1": ["blue", "yellow", "blue", "green", "yellow"], "H2": ["green", "blue", "green", "yellow"], "H3": ["yellow", "blue", "blue", "green", "blue"]}[wing]
        for j in range(ny):
            srcs, turn90 = ROWS[kinds[j % len(kinds)]]
            flip = 180 if j % 2 else 0
            off = random.randrange(len(srcs))
            for i in range(nx):
                k = (off + (nx - 1 - i if flip else i)) % len(srcs)
                module(wing, srcs[k], (x0 + 256 + 512 * i, y0 + 256 + 512 * j), flip - turn90, 0.35)
        for i in range(2, nx, 2):
            for j in range(2, ny, 2) if ny > 4 else (2,):
                give(wing, pillar[0], pillar[1], T(V(x0 + 512 * i, y0 + 512 * j, 0), R(0, 0, 0), V(1.7, 1.7, 1)), True, "SM_Pillar_01")
        sides = [("S", x0 + 256 + 512 * i, None) for i in range(nx)] + [("N", x0 + 256 + 512 * i, None) for i in range(nx)] + [("E", None, y0 + 256 + 512 * j) for j in range(ny)] + [("W", None, y0 + 256 + 512 * j) for j in range(ny)]
        for n, (sd, x, y) in enumerate(sides):
            c = x if x is not None else y
            px, py, yaw = {"S": (x, y1, 0), "N": (x, y0, 180), "E": (x1, y, -90), "W": (x0, y, 90)}[sd]
            if (sd, c) in shared:
                continue
            if (sd, c) in doors:
                if not (sd == "W"):          # west doors are the neighbour's own frames
                    give(wing, dbl[0], dbl[1], T(V(px, py, 0), R(0, 0, yaw), V(1, 1, 1)), True, dbl[0].get_name())
                continue
            edge(wing, WINS[n % 2] if n % 3 == 1 else WALLS[(n * 3) % len(WALLS)], px, py, yaw)
            ox, oy = {"S": (0, 75), "N": (0, -75), "E": (75, 0), "W": (-75, 0)}[sd]
            hx, hy = (262, 6) if sd in "SN" else (6, 262)
            black_box(wing, px + ox - hx, py + oy - hy, px + ox + hx, py + oy + hy)
    for cx, cy, axis, wing in PASSAGES:
        slabs(wing, cx - 300, cy - 300, cx + 300, cy + 300)
        module(wing, (10240, -2048) if axis == "Y" else (8192, -1024), (cx, cy), 0, 0.5)
        for sg in (-1, 1):
            if axis == "Y":
                give(wing, wall[0], wall[1], T(V(cx + sg * 256, cy, 0), R(0, 0, 90), V(1, 1, 1)), True, "SM_Wall_Center_01")
                black_box(wing, cx + sg * 290 - 8, cy - 262, cx + sg * 290 + 8, cy + 262)
            else:
                give(wing, wall[0], wall[1], T(V(cx, cy + sg * 256, 0), R(0, 0, 0), V(1, 1, 1)), True, "SM_Wall_Center_01")
                black_box(wing, cx - 262, cy + sg * 290 - 8, cx + 262, cy + sg * 290 + 8)
    piece(frame, 2560, -1280, 0)                                  # B's south door
    piece(dbl, 4352, -3584, 90)                                   # C's far room
    piece(dbl, 10240, -3840, 0)                                   # A's far room
    piece(wall, 7424, 1024, 90)                                   # E: its window on the shared wall
    log("halls: %d decals %d lights" % (len(extra_d), len(extra_l)))

    # ---- instanced meshes
    n = 0
    for (cell, mp, _, sh, ok), (m, mats, ts) in groups.items():
        wing = cell.split("_")[0]
        if wing not in HOLD:
            a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), R(0, 0, 0))
            a.set_actor_label("Derelict_" + wing)
            a.set_mobility(unreal.ComponentMobility.STATIC)
            HOLD[wing] = a
        c = add_ism(HOLD[wing], unreal.InstancedStaticMeshComponent)
        c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        c.set_editor_property("static_mesh", m)
        for i, mt in enumerate(mats):
            if mt:
                c.set_material(i, mt)
        c.set_editor_property("cast_shadow", sh)
        c.set_collision_profile_name("BlockAll" if ok else "NoCollision")
        c.add_instances(ts, False, True, False)
        n += 1
        if n % 100 == 0:
            log("components %d / %d" % (n, len(groups)))
    for m, mats, t, sh, ok, wing in loose:
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, t.translation, t.rotation.rotator())
        a.set_actor_transform(t, False, True)
        c = a.static_mesh_component
        c.set_static_mesh(m)
        for i, mt in enumerate(mats):
            if mt:
                c.set_material(i, mt)
        c.set_editor_property("cast_shadow", sh)
        c.set_collision_profile_name("BlockAll" if ok else "NoCollision")
        a.set_folder_path("Mirrored")
    log("components %d, mirrored actors %d" % (n, len(loose)))

    # ---- decals, lights, volumes
    nd = nl = 0
    for wing, wt, win in WINGS:
        for mat, size, order, fade, t, lab in decals:
            if not mat or not inside(win, t.translation, 12):
                continue
            gname = mat.get_name()
            if wing != "A" and random.random() < (0.55 if any(k in gname or k in lab for k in GRAFFITI) else 0.12):
                continue
            w = compose(t, wt)
            a = eas.spawn_actor_from_class(unreal.DecalActor, w.translation, w.rotation.rotator())
            a.set_actor_transform(w, False, True)
            a.set_folder_path("Decals/" + wing)
            c = a.get_component_by_class(unreal.DecalComponent)
            c.set_decal_material(mat)
            c.set_editor_property("decal_size", size)
            c.set_editor_property("sort_order", order)
            c.set_editor_property("fade_screen_size", max(fade, 0.012))
            nd += 1
        for cls, d, t, lab in lights:
            if not inside(win, t.translation, 12):
                continue
            w = compose(t, wt)
            a = eas.spawn_actor_from_class(cls, w.translation, w.rotation.rotator())
            a.set_actor_transform(w, False, True)
            a.set_actor_label("L_%s_%s" % (wing, lab))
            a.set_folder_path("Lights/" + wing)
            c = a.get_component_by_class(unreal.LightComponent)
            put(c, d)
            c.set_editor_property("mobility", unreal.ComponentMobility.STATIONARY if False else unreal.ComponentMobility.MOVABLE)
            c.set_editor_property("max_draw_distance", 4200.0)
            c.set_editor_property("max_distance_fade_range", 900.0)
            if wing in ("B", "D") and random.random() < 0.25:
                c.set_editor_property("intensity", c.get_editor_property("intensity") - 1.0)  # EV units: a dying wing
            if wing == "A":
                log("light %s %s src %s -> %s %s" % (lab, d.get("intensity_units"), d.get("intensity"), c.get_editor_property("intensity_units"), c.get_editor_property("intensity")))
            nl += 1
    for wing, (mat, size, order, fade, t, lab), w in extra_d:
        if not mat or random.random() < 0.25:
            continue
        a = eas.spawn_actor_from_class(unreal.DecalActor, w.translation, w.rotation.rotator())
        a.set_actor_transform(w, False, True)
        a.set_folder_path("Decals/" + wing)
        c = a.get_component_by_class(unreal.DecalComponent)
        c.set_decal_material(mat)
        c.set_editor_property("decal_size", size)
        c.set_editor_property("sort_order", order)
        c.set_editor_property("fade_screen_size", max(fade, 0.012))
        nd += 1
    for n, (wing, (cls, d, t, lab), w) in enumerate(extra_l):
        a = eas.spawn_actor_from_class(cls, w.translation, w.rotation.rotator())
        a.set_actor_transform(w, False, True)
        a.set_actor_label("L_%s_%d_%s" % (wing, n, lab))
        a.set_folder_path("Lights/" + wing)
        c = a.get_component_by_class(unreal.LightComponent)
        put(c, d)
        c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        c.set_editor_property("max_draw_distance", 4200.0)
        c.set_editor_property("max_distance_fade_range", 900.0)
        nl += 1
    for wing, wt, win in WINGS:
        for lab, st, unb, prio, br, bw, o, e in volumes:
            if unb and wing != "A":
                continue
            if win is not None and not inside(win, o, 60):
                continue
            w = compose(T(o, R(0, 0, 0), V(1, 1, 1)), wt)
            a = eas.spawn_actor_from_object(unreal.PostProcessVolume.static_class(), w.translation, R(0, 0, 0))
            a.set_actor_scale3d(V(e.x / 100.0, e.y / 100.0, e.z / 100.0) if not unb else V(1, 1, 1))
            a.set_actor_label("%s_%s" % (lab, wing))
            a.set_folder_path("PostProcess")
            a.set_editor_property("settings", st)
            for k, v in (("unbound", unb), ("priority", prio), ("blend_radius", br), ("blend_weight", bw)):
                a.set_editor_property(k, v)
    for cls, d, t in single:
        a = eas.spawn_actor_from_class(cls, t.translation, R(0, 0, 0))
        c = a.get_component_by_class(unreal.SkyLightComponent if cls is unreal.SkyLight else unreal.ExponentialHeightFogComponent)
        if cls is unreal.SkyLight:
            c.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        put(c, d)
        log("%s src %s -> %s" % (cls.__name__, {k: str(v)[:110] for k, v in d.items()}, {k: str(c.get_editor_property(k))[:110] for k in d}))
    log("decals %d, lights %d" % (nd, nl))

    ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(7750, 1010, 120), R(0, 0, 0))
    ps.set_actor_label("CB_PlayerStart")
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), V(5650, -2300, 200), R(0, 0, 0))
    nav.set_actor_scale3d(V(74, 50, 5))
    nav.set_actor_label("CB_NavBounds")
    les.save_current_level()
    log("saved %s, actors %d" % (DST, len(eas.get_all_level_actors())))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    read_source()
    if len(meshes) < 10000:
        raise RuntimeError("source map not read, nothing touched")
    fl = [x for x in meshes if x[0].get_name() == "Cube" and abs(x[2].scale3d.x) > 12 and x[2].translation.z < 60 and abs(x[2].scale3d.z) < 2]
    log("floor slabs: %s" % [(round(x[2].translation.x), round(x[2].translation.y), round(x[2].translation.z), [mm.get_name() if mm else None for mm in x[1]]) for x in fl][:8])
    floor_mats = fl[0][1] if fl else (None,)
    build()
    log("DONE")
except Exception:  # noqa
    log("FAILED " + traceback.format_exc())
