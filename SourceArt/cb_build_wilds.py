"""A43: builds L_WildForest / L_WildCanyon / L_WildVolcano from Saved/Wilds/<kind> (make_wilds.py). Sun, sky, cloud and exposure come from L_FrostForest.
Saved/cb_wilds.txt = kinds, one per line ("forest ground" = only the materials). Editor job: py:cb_build_wilds.py -> Saved/cb_build_wilds.txt"""
import json
import os
import stat
import time
import traceback
import unreal

P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
LIKE, OURS = "/Game/CB/Maps/L_FrostForest", "/Game/CB/Env/Wilds"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
EAL, MEL = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
V, R, T = unreal.Vector, unreal.Rotator, unreal.Transform
T0, out = time.time(), []
MS, MI = "/Game/Megascans/Surfaces/", "/Game/Scene_OldMine/Assets/Megascans/Surfaces/"


def w(m):
    out.append("%.0f %s" % (time.time() - T0, m))
    open(os.path.join(P, "Saved", "cb_build_wilds.txt"), "w", encoding="utf-8").write("\n".join(out))


def mine(n):
    return (MI + "%s/T_%s_D" % (n, n), MI + "%s/T_%s_N" % (n, n), MI + "%s/T_%s_ORDp" % (n, n), "G")


def cb(n):
    q = "/Game/CB/Env/Textures/%s/%s_" % (n, n)
    return (q + "diff_2k", q + "nor_gl_2k", q + "arm_2k", "G")


SAND, ASPHALT = cb("coast_sand_01"), cb("road_damaged")
GRAVEL, COAL, STONES, ROCK = mine("Desert_Western_Ground_Gravel_Slate_01"), mine("Floor_Mine_Coal_01"), mine("Ground_Stone_Coal_01"), mine("Wall_Mine_Rock_01")
FOREST = (MS + "ForestGround/T_ForestGround_A", MS + "ForestGround/T_ForestGround_N", MS + "ForestGround/T_ForestGround_R", "R")
MOSS = (MS + "MossyGround/T_MossyGround_A", MS + "MossyGround/T_MossyGround_N", None, 0.92)
MUD = (MS + "HeavyMud/T_HeavyMud_A", MS + "HeavyMud/T_HeavyMud_N", MS + "HeavyMud/T_HeavyMud_R", "R")
# base, second ground in patches, trodden way, rock: texture set, tiling (1 = 3 m), tint
LOOK = {"forest": [(FOREST, 1.4, (0.55, 0.55, 0.52)), (MOSS, 1.3, (0.46, 0.54, 0.38)), (MUD, 1.2, (0.24, 0.225, 0.205)), (ROCK, 300, (0.62, 0.66, 0.60))],
        "canyon": [(GRAVEL, 1.2, (0.84, 0.72, 0.60)), (GRAVEL, 0.55, (0.98, 0.86, 0.72)), (GRAVEL, 1.6, (1.00, 0.90, 0.78)), (ROCK, 420, (1.45, 0.98, 0.72))],
        "desert": [(SAND, 1.0, (0.92, 0.74, 0.52)), (SAND, 0.45, (1.02, 0.84, 0.60)), (ASPHALT, 0.75, (0.62, 0.56, 0.50)), (ROCK, 420, (1.20, 0.90, 0.66))],
        "river": [(MOSS, 1.3, (0.52, 0.60, 0.38)), (FOREST, 1.4, (0.55, 0.54, 0.48)), (MUD, 1.2, (0.36, 0.34, 0.30)), (ROCK, 300, (0.62, 0.66, 0.60))],
        "highway": [(FOREST, 1.4, (0.55, 0.55, 0.50)), (MOSS, 1.3, (0.46, 0.54, 0.38)), (cb("asphalt_02"), 0.9, (0.62, 0.63, 0.64)), (ROCK, 300, (0.62, 0.66, 0.60))],
        "maze": [(MOSS, 1.3, (0.44, 0.52, 0.36)), (FOREST, 1.4, (0.50, 0.50, 0.44)), ((MS + "Cobblestone/T_Cobblestone_A", MS + "Cobblestone/T_Cobblestone_N", MS + "Cobblestone/T_Cobblestone_R", "R"), 1.3, (0.52, 0.52, 0.50)), (ROCK, 300, (0.62, 0.66, 0.60))],
        "military": [(cb("dry_ground_rocks"), 0.9, (0.62, 0.58, 0.50)), (SAND, 0.8, (0.66, 0.58, 0.46)), (cb("cracked_concrete"), 0.7, (0.56, 0.60, 0.66)), (ROCK, 420, (0.95, 0.88, 0.78))],
        "airport": [(MOSS, 1.3, (0.52, 0.60, 0.38)), (FOREST, 1.4, (0.55, 0.54, 0.48)), (cb("asphalt_02"), 0.9, (0.60, 0.61, 0.62)), (ROCK, 300, (0.62, 0.66, 0.60))],
        "harbor": [(MOSS, 1.3, (0.46, 0.52, 0.36)), (FOREST, 1.4, (0.50, 0.50, 0.44)), (cb("cracked_concrete"), 0.7, (0.46, 0.51, 0.58)), (cb("concrete_wall_006"), 400, (0.80, 0.80, 0.77))],
        "volcano": [(STONES, 1.1, (0.24, 0.235, 0.235)), (COAL, 1.0, (0.42, 0.40, 0.40)), (COAL, 1.5, (0.26, 0.25, 0.25)), (ROCK, 380, (0.26, 0.245, 0.245))]}


class Nodes:
    def __init__(self, name):
        path = OURS + "/" + name
        if EAL.does_asset_exist(path):
            self.m = unreal.load_asset(path)
            MEL.delete_all_material_expressions(self.m)
        else:
            self.m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, OURS, unreal.Material, unreal.MaterialFactoryNew())

    def e(self, cls, **k):
        x = MEL.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + cls), -800, 0)
        for n, v in k.items():
            x.set_editor_property(n, v)
        return x

    def link(self, a, b, pin):
        a, o = a if isinstance(a, tuple) else (a, "")
        if not MEL.connect_material_expressions(a, o, b, pin):
            w("not connected %s.%s -> %s.%s" % (a.get_name(), o, b.get_name(), pin))

    def c(self, v):
        if isinstance(v, (int, float)):
            return self.e("Constant", r=float(v))
        return self.e("Constant3Vector", constant=unreal.LinearColor(v[0], v[1], v[2], 1))

    def op(self, cls, a, b=None):
        x = self.e(cls)
        pins = ("A", "B") if b is not None else ("",)
        for pin, v in zip(pins, (a, b)):
            self.link(self.c(v) if isinstance(v, (int, float)) or isinstance(v, tuple) and isinstance(v[0], (int, float)) else v, x, pin)
        return x

    def mul(self, a, b):
        return self.op("Multiply", a, b)

    def add(self, a, b):
        return self.op("Add", a, b)

    def sub(self, a, b):
        return self.op("Subtract", a, b)

    def sat(self, a):
        return self.op("Saturate", a)

    def lerp(self, a, b, t):
        x = self.e("LinearInterpolate")
        for pin, v in (("A", a), ("B", b), ("Alpha", t)):
            self.link(self.c(v) if isinstance(v, (int, float)) or isinstance(v, tuple) and isinstance(v[0], (int, float)) else v, x, pin)
        return x

    def mask(self, a, chans):
        x = self.e("ComponentMask", r="r" in chans, g="g" in chans, b="b" in chans, a=False)
        self.link(a, x, "")
        return x

    def tex(self, path, uv):
        t = unreal.load_asset(path)
        if not t:
            raise RuntimeError("no texture " + path)
        vt, cs = t.get_editor_property("virtual_texture_streaming"), t.get_editor_property("compression_settings")
        TC = unreal.TextureCompressionSettings
        kind = "NORMAL" if cs == TC.TC_NORMALMAP else ("MASKS" if cs == TC.TC_MASKS else ("GRAYSCALE" if cs == TC.TC_GRAYSCALE and t.get_editor_property("srgb") else ("LINEAR_GRAYSCALE" if cs == TC.TC_GRAYSCALE else ("ALPHA" if cs == TC.TC_ALPHA else ("COLOR" if t.get_editor_property("srgb") else "LINEAR_COLOR")))))
        x = self.e("TextureSample", texture=t, sampler_type=getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + ("VIRTUAL_" if vt else "") + kind))
        try:
            x.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        except Exception:  # noqa
            pass
        self.link(uv, x, "UVs")
        return x

    def done(self, col, nor, rough, emi=None, spec=0.35):
        MP = unreal.MaterialProperty
        for a, prop in ((col, MP.MP_BASE_COLOR), (nor, MP.MP_NORMAL), (rough, MP.MP_ROUGHNESS), (self.c(spec), MP.MP_SPECULAR), (emi, MP.MP_EMISSIVE_COLOR)):
            if a is not None:
                a, o = a if isinstance(a, tuple) else (a, "")
                MEL.connect_material_property(a, o, prop)
        MEL.layout_material_expressions(self.m)
        MEL.recompile_material(self.m)
        EAL.save_loaded_asset(self.m, False)
        return self.m


def tri(n, tset, size, tint):
    """rock from the two sides, by the direction the surface faces"""
    wp, nv = n.e("WorldPosition"), n.op("Abs", n.e("VertexNormalWS"))
    k = n.sat(n.add(n.mul(n.sub(n.mask(nv, "r"), n.mask(nv, "g")), 3.0), 0.5))
    s = []
    for pin in ("gb", "rb"):
        uv = n.mul(n.mask(wp, pin), 1.0 / size)
        s.append((n.tex(tset[0], uv), n.tex(tset[1], uv), n.tex(tset[2], uv)))
    col = n.mul(n.lerp(s[1][0], s[0][0], k), tint)
    return col, n.lerp(s[1][1], s[0][1], k), n.lerp((s[1][2], tset[3]), (s[0][2], tset[3]), k), wp


def bands(n, col, wp, kind):
    if kind != "canyon":
        return col
    z = n.mask(wp, "b")                                              # layers of red stone
    wob = n.e("Noise", scale=0.0011, levels=2, output_min=0.0, output_max=1.0, quality=1)
    x = n.add(n.mul(z, 1.0 / 190.0), n.mul(wob, 1.4))
    a = n.e("Sine", period=1.0)
    n.link(x, a, "")
    b = n.e("Sine", period=0.37)
    n.link(x, b, "")
    k = n.sat(n.add(n.add(n.mul(a, 0.32), n.mul(b, 0.18)), 0.5))
    return n.mul(col, n.lerp((0.62, 0.55, 0.52), (1.22, 1.16, 1.06), k))


def ground(kind):
    n = Nodes("M_CBWild_" + kind)
    n.m.set_editor_property("used_with_nanite", True)
    L = LOOK[kind]
    vc = n.e("VertexColor")
    fine = n.e("Noise", scale=0.012, levels=3, output_min=0.0, output_max=1.0, quality=1)
    lay = []
    for tset, til, tint in L[:3]:
        uv = n.e("TextureCoordinate", u_tiling=til, v_tiling=til)
        far = n.e("TextureCoordinate", u_tiling=til * 0.19, v_tiling=til * 0.19)
        a = n.tex(tset[0], uv)
        col = n.mul(n.lerp(a, n.tex(tset[0], far), 0.38), tint)
        lay.append((col, n.tex(tset[1], uv), (n.tex(tset[2], uv), tset[3]) if tset[2] else n.c(tset[3]), (a, "G")))
    mixk = lambda v, h, sharp: n.sat(n.mul(n.sub(n.add(v, n.mul(fine, 0.5)), n.add(n.mul(h, 0.5), 0.62)), sharp))
    k1 = mixk((vc, "A"), lay[0][3], 3.0)
    k2 = mixk(n.mul((vc, "R"), 1.15), lay[0][3], 2.6)
    col, nor, rou = lay[0][:3]
    for q, k in ((lay[1], k1), (lay[2], k2)):
        col, nor, rou = n.lerp(col, q[0], k), n.lerp(nor, q[1], k), n.lerp(rou, q[2], k)
    rc, rn, rr, wp = tri(n, *L[3])
    rc = bands(n, rc, wp, kind)
    kr = n.sat(n.mul((vc, "G"), n.add(0.75, n.mul(fine, 0.5))))
    col, nor, rou = n.lerp(col, rc, kr), n.lerp(nor, rn, kr), n.lerp(rou, rr, kr)
    col = n.mul(col, n.lerp(0.82, 1.14, (vc, "A")))
    flat = n.sat(n.mul(n.sub(n.mask(n.e("VertexNormalWS"), "b"), 0.93), 16.0))      # not up the long triangles of a cliff
    emi, sp = None, n.mul((vc, "B"), flat)
    if kind in ("forest", "river"):                                   # wet bed; the water itself is its own surface
        sp = n.sat((vc, "B"))
        col, rou = n.mul(col, n.lerp(1.0, (0.62, 0.57, 0.50), sp)), n.lerp(rou, 0.45, sp)
    elif kind == "volcano":                                           # black crust with glowing cracks
        uv = n.e("TextureCoordinate", u_tiling=0.34, v_tiling=0.34)
        pan = n.e("Panner", speed_x=0.0022, speed_y=0.0009)
        n.link(uv, pan, "Coordinate")
        vor = n.tex("/Game/Frostscape/Textures/T_VariationVoronoi", pan)
        slow = n.e("Noise", scale=0.0045, levels=3, output_min=0.0, output_max=1.0, quality=1)
        hot = n.sat(n.mul(n.sub(n.add(n.mul((vor, "R"), 0.55), n.mul(slow, 1.0)), 0.66), 3.4))
        glow = n.mul(n.lerp((0.55, 0.030, 0.002), (3.0, 0.62, 0.06), hot), n.add(n.mul(hot, hot), 0.05))
        emi = n.mul(n.mul(glow, sp), 1.7)
        col, rou = n.lerp(col, (0.015, 0.013, 0.012), sp), n.lerp(rou, 0.8, sp)
    return n.done(col, nor, rou, emi)


# what the plain boxes are made of: texture set, size in cm, tint, metal
BOXES = {"brick": (cb("brick_wall_10"), 220, (0.62, 0.62, 0.58), 0), "stone": (cb("concrete_wall_008"), 200, (0.50, 0.52, 0.47), 0), "concrete": (cb("concrete_wall_006"), 320, (1.45, 1.45, 1.42), 0),
         "steel": (cb("rust_coarse_01"), 160, (0.50, 0.74, 0.86), 0), "iron": (cb("corrugated_iron"), 200, (0.80, 0.82, 0.82), 0), "roof": (cb("rusty_corrugated_iron"), 220, (0.75, 0.75, 0.75), 0), "sack": (cb("hessian_230"), 90, (0.95, 0.84, 0.66), 0),
         "boxred": (cb("corrugated_iron"), 180, (0.62, 0.13, 0.08), 0), "boxblue": (cb("corrugated_iron"), 180, (0.10, 0.24, 0.46), 0), "boxgreen": (cb("corrugated_iron"), 180, (0.17, 0.30, 0.18), 0), "boxsand": (cb("corrugated_iron"), 180, (0.72, 0.60, 0.42), 0),
         "hull": (cb("metal_plate"), 300, (0.10, 0.13, 0.18), 0), "white": (cb("corrugated_iron"), 1400, (1.05, 1.05, 1.02), 0), "crane": (cb("corrugated_iron"), 900, (0.95, 0.36, 0.05), 0), "glass": (cb("metal_plate"), 900, (0.02, 0.03, 0.035), 0),
         "paint": (cb("concrete_floor_worn_001"), 130, (1.05, 1.05, 1.0), 0)}


def wire():
    """chain link: cut-out, both sides, laid along x + y (the fences run straight)"""
    src = OURS + "/T_CBChainlink"
    if not EAL.does_asset_exist(src):
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(P, "SourceArt", "chainlink.png")), ("destination_path", OURS), ("destination_name", "T_CBChainlink"), ("automated", True), ("save", True), ("replace_existing", True)):
            t.set_editor_property(k, v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    n = Nodes("M_CBWildBox_wire")
    n.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    n.m.set_editor_property("two_sided", True)
    n.m.set_editor_property("opacity_mask_clip_value", 0.28)
    n.m.set_editor_property("used_with_instanced_static_meshes", True)
    wp = n.e("WorldPosition")
    a = n.e("AppendVector")
    n.link(n.add(n.mask(wp, "r"), n.mask(wp, "g")), a, "A")
    n.link(n.mask(wp, "b"), a, "B")
    t = n.tex(src, n.mul(a, 1.0 / 24.0))
    MEL.connect_material_property(t, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    return n.done(n.mul(t, (0.55, 0.56, 0.55)), None, n.c(0.5), None, 0.5)


def boxmat(name):
    if name == "wire":
        return wire()
    n = Nodes("M_CBWildBox_" + name)
    tset, size, tint, _ = BOXES[name]
    wp, nv = n.e("WorldPosition"), n.op("Abs", n.e("VertexNormalWS"))
    k = n.sat(n.mul(n.sub(n.mask(nv, "r"), n.mask(nv, "g")), 50.0))
    top = n.sat(n.mul(n.sub(n.mask(nv, "b"), 0.7), 50.0))
    q = []
    for pin, flip in (("gb", True), ("rb", True), ("rg", False)):
        uv = n.mul(n.mask(wp, pin), (1.0 / size))
        if flip:                                                      # the picture's up is the world's up
            a = n.e("AppendVector")
            n.link(n.mask(uv, "r"), a, "A")
            n.link(n.mul(n.mask(uv, "g"), -1.0), a, "B")
            uv = a
        q.append((n.tex(tset[0], uv), n.tex(tset[1], uv), n.tex(tset[2], uv)))
    pick = lambda i, o=None: n.lerp(n.lerp((q[1][i], o) if o else q[1][i], (q[0][i], o) if o else q[0][i], k), (q[2][i], o) if o else q[2][i], top)
    dirt = n.e("Noise", scale=0.006, levels=4, output_min=0.0, output_max=1.0, quality=1)
    col = n.mul(n.mul(pick(0), tint), n.lerp(0.80 if name == "concrete" else (0.55 if name in ("brick", "stone", "steel") else 0.90), 1.10 if name in ("brick", "stone", "steel", "concrete") else 1.04, dirt))
    if name in ("brick", "stone"):                                    # green where it stays wet
        low = n.sat(n.sub(1.0, n.mul(n.mask(wp, "b"), 1.0 / 150.0)))
        g = n.sat(n.mul(n.sub(n.add(dirt, n.mul(low, 0.45)), 0.62), 3.5))
        col = n.lerp(col, n.mul(col, (0.42, 0.56, 0.26)), g)
    n.m.set_editor_property("used_with_instanced_static_meshes", True)
    n.m.set_editor_property("used_with_nanite", True)
    if name == "glass":
        return n.done(n.c((0.012, 0.016, 0.018)), n.c((0.0, 0.0, 1.0)), n.c(0.06), None, 0.6)
    return n.done(col, pick(1), pick(2, tset[3]))


def water(flow):
    """single layer water: bed seen through it, two sets of ripples sliding over each other"""
    name = "M_CBWild_Water" + ("Flow" if flow else "Still")
    src = OURS + "/T_CBRipples_N"
    if not EAL.does_asset_exist(src):
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(P, "SourceArt", "water_ripples_n.png")), ("destination_path", OURS), ("destination_name", "T_CBRipples_N"), ("automated", True), ("save", True), ("replace_existing", True)):
            t.set_editor_property(k, v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        x = unreal.load_asset(src)
        x.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        x.set_editor_property("srgb", False)
        EAL.save_loaded_asset(x, False)
    n = Nodes(name)
    n.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    wp = n.mask(n.e("WorldPosition"), "rg")
    fast = 1.0 if flow else 0.18
    nn = []
    for size, sx, sy in ((520, 0.012, 0.085), (230, -0.02, 0.15), (1700, 0.004, 0.02)):
        pan = n.e("Panner", speed_x=sx * fast, speed_y=-sy * fast)
        n.link(n.mul(wp, 1.0 / size), pan, "Coordinate")
        nn.append(n.tex(src, pan))
    s = n.add(n.add(n.mask(nn[0], "rg"), n.mask(nn[1], "rg")), n.mask(nn[2], "rg"))
    app = n.e("AppendVector")
    n.link(n.mul(s, 0.22 if flow else 0.07), app, "A")
    n.link(n.c(1.0), app, "B")
    o = n.e("SingleLayerWaterMaterialOutput")
    for v, pin in (((0.00035, 0.00048, 0.00036), "ScatteringCoefficients"), ((0.0085, 0.0042, 0.0052), "AbsorptionCoefficients"), (0.1, "PhaseG")):
        n.link(n.c(v), o, pin)
    return n.done(n.c((0.0, 0.0, 0.0)), n.op("Normalize", app), n.c(0.07 if flow else 0.04), None, 0.255)


def waters(J):
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("Water_"):
            eas.destroy_actor(a)
    for k, (x, y, z, sx, sy, yaw) in enumerate(J.get("water", [])):
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(x, y, z), R(0, 0, yaw))
        a.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
        a.static_mesh_component.set_material(0, water(J["kind"] in ("river", "harbor")))
        a.static_mesh_component.set_collision_profile_name("NoCollision")
        a.static_mesh_component.set_editor_property("cast_shadow", False)
        a.set_actor_scale3d(V(sx / 100.0, sy / 100.0, 1))
        a.set_actor_label("Water_%d" % k)
        a.tags = ["CBWater"]


def rock(kind):
    n = Nodes("M_CBWildRock_" + kind)
    rc, rn, rr, wp = tri(n, *LOOK[kind][3])
    rc = bands(n, rc, wp, kind)
    tset, til, tint = LOOK[kind][0]                                   # dust on top
    uv = n.mul(n.mask(wp, "rg"), til / 300.0)
    up = n.sat(n.mul(n.sub(n.mask(n.e("VertexNormalWS"), "b"), 0.72), 3.5))
    top = n.mul(n.tex(tset[0], uv), tint)
    for flag in ("used_with_instanced_static_meshes", "used_with_nanite"):
        try:
            n.m.set_editor_property(flag, True)
        except Exception:  # noqa
            pass
    return n.done(n.lerp(rc, top, n.mul(up, 0.75)), rn, rr)


def tiles(kind, F, J, mat):
    ts, res = [], {}
    names = ["tile_%d_%d" % (a, b) for a, b, _, _ in J["tiles"]]
    for f in names:
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(F, f + ".glb")), ("destination_path", "%s/%s/%s" % (OURS, kind, f)), ("automated", True), ("save", False), ("replace_existing", True)):
            t.set_editor_property(k, v)
        ts.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(ts)
    for f in names:
        for a in EAL.list_assets("%s/%s/%s" % (OURS, kind, f), True, False):
            m = unreal.load_asset(a)
            if isinstance(m, unreal.StaticMesh):
                m.set_material(0, mat)
                m.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                if kind not in ("forest", "river", "highway", "maze"):
                    ns = sme.get_nanite_settings(m)
                    ns.enabled = True
                    sme.set_nanite_settings(m, ns, True)
                res[f] = m
                EAL.save_loaded_asset(m, False)
    return res


HOLD, PROPS = {}, {}


def ism(folder, mesh, ts, block, shadow=True, cull=0, mats=None, hidden=False):
    key = folder
    if key not in HOLD or HOLD[key][1] > 120:
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), R(0, 0, 0))
        a.set_actor_label("Wild_" + folder)
        a.set_mobility(unreal.ComponentMobility.STATIC)
        HOLD[key] = [a, 0]
    HOLD[key][1] += 1
    root = sds.k2_gather_subobject_data_for_instance(HOLD[key][0])[0]
    h, _ = sds.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.InstancedStaticMeshComponent, blueprint_context=None))
    c = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(sds.k2_find_subobject_data_from_handle(h))
    c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
    c.set_editor_property("static_mesh", mesh)
    for i, q in enumerate(mats or []):
        c.set_material(i, q)
    c.set_editor_property("cast_shadow", shadow and not hidden)
    c.set_collision_profile_name("BlockAll" if block else "NoCollision")
    if hidden:
        c.set_editor_property("visible", False)
        c.set_editor_property("hidden_in_game", True)
    for k, v in (("world_position_offset_disable_distance", 2500), ("shadow_cache_invalidation_behavior", unreal.ShadowCacheInvalidationBehavior.STATIC)):
        try:
            c.set_editor_property(k, v)
        except Exception:  # noqa
            pass
    if cull:
        c.set_cull_distances(int(cull * 0.75), int(cull))
    c.add_instances(ts, False, True, False)


def parts(name, only=None):
    """our own prop: every part (they share one origin); a path: that mesh"""
    if name.startswith("/"):
        m = unreal.load_asset(name)
        return [m] if m else []
    if not PROPS:
        for a in EAL.list_assets("/Game/CB/Env/Props", True, False):
            if "/StaticMeshes/" in a:
                PROPS.setdefault(a.split("/")[5], []).append(a.split(".")[0])
    ms = [unreal.load_asset(a) for a in PROPS.get(name, []) if not only or a.split("/")[-1].startswith(only)]
    return [m for m in ms if isinstance(m, unreal.StaticMesh)]


def solid(m):
    if sme.get_simple_collision_count(m) == 0:
        b = m.get_editor_property("body_setup")
        if b and b.get_editor_property("collision_trace_flag") != unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE:
            b.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            f = os.path.join(P, "Content", *m.get_path_name().split(".")[0].split("/")[2:]) + ".uasset"
            if os.path.exists(f):
                os.chmod(f, stat.S_IWRITE | stat.S_IREAD)             # the Fab files come read only: the setting was lost at the next start
            EAL.save_loaded_asset(m, False)


KEEP = (unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere, unreal.ExponentialHeightFog, unreal.VolumetricCloud, unreal.PostProcessVolume, unreal.WorldSettings)


def build(kind):
    F = os.path.join(P, "Saved", "Wilds", kind)
    J = json.load(open(os.path.join(F, "scatter.json")))
    HOLD.clear()
    mat, rk = ground(kind), rock(kind)
    w("materials")
    tm = tiles(kind, F, J, mat)
    w("tiles %d of %d" % (len(tm), len(J["tiles"])))
    les.load_level(LIKE)
    if not unreal.EditorLoadingAndSavingUtils.save_map(ues.get_editor_world(), J["dst"]):
        raise RuntimeError("could not save " + J["dst"])
    les.load_level(J["dst"])
    if J["dst"].split("/")[-1] not in ues.get_editor_world().get_name():
        raise RuntimeError("wrong level open")
    eas.destroy_actors([a for a in eas.get_all_level_actors() if not isinstance(a, KEEP) and a.get_class().get_name() != "Brush"])
    w("left %s" % sorted({a.get_class().get_name() for a in eas.get_all_level_actors()}))
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.PostProcessVolume):                  # the snow map's grade is not ours
            a.set_editor_property("settings", unreal.PostProcessSettings())
        if isinstance(a, unreal.ExponentialHeightFog):
            c = a.get_component_by_class(unreal.ExponentialHeightFogComponent)
            w("fog was %.4f %.4f" % (c.get_editor_property("fog_density"), c.get_editor_property("fog_height_falloff")))
            c.set_editor_property("fog_density", J["fog"]["density"])
            c.set_editor_property("fog_height_falloff", J["fog"]["falloff"])
            a.set_actor_location(V(0, 0, 0), False, True)
    acts = []
    for a, b, cx, cy in J["tiles"]:
        g = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(cx, cy, 0), R(0, 0, 0))
        g.static_mesh_component.set_static_mesh(tm["tile_%d_%d" % (a, b)])
        g.static_mesh_component.set_collision_profile_name("BlockAll")
        g.set_actor_label("Ground_%d_%d" % (a, b))
        g.set_folder_path("Ground")
        acts.append(g)
    world, best = ues.get_editor_world(), None
    for yaw in (0, 90, 180, 270):
        for sy in (1, -1):
            for g in acts:
                g.set_actor_rotation(R(0, 0, yaw), False)
                g.set_actor_scale3d(V(1, sy, 1))
            err = []
            for x, y, z in J["probe"]:
                h = unreal.SystemLibrary.line_trace_single(world, V(x, y, 12000), V(x, y, -8000), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
                t = h.to_tuple() if h else None
                err.append(abs(t[5].z - z) if t and t[0] else 9999)
            err.sort()
            if best is None or err[len(err) // 2] < best[0]:
                best = (err[len(err) // 2], yaw, sy)
    w("ground fits within %.0f cm, yaw %d sy %d" % best)
    for g in acts:
        g.set_actor_rotation(R(0, 0, best[1]), False)
        g.set_actor_scale3d(V(1, best[2], 1))
    if best[0] > 40:
        raise RuntimeError("ground does not fit")
    cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")
    for fam, S in J["scatter"].items():
        if S.get("box"):
            bm, cube = boxmat(S["box"]), unreal.load_asset("/Engine/BasicShapes/Cube")
            groups = {}
            for x, y, z, sx, sy, sz, ya, pi, ro in S["rows"]:
                groups.setdefault((int(x // 60), int(y // 60)), []).append(T(V(x * 100, y * 100, z * 100), R(ro, pi, ya), V(sx, sy, sz)))
            for ts in groups.values():
                ism(fam, cube, ts, S["block"], S["shadow"], 0, [bm])
            continue
        ms = []
        for q in S["models"]:
            m = (parts(*q[5:].split(":")) or [None])[0] if q.startswith("PROP:") else unreal.load_asset(q)
            if isinstance(m, unreal.StaticMesh):
                b = m.get_bounding_box()
                ms.append((m, b.max - b.min, b.min, (b.max + b.min) * 0.5 if q.count(":") > 1 else None))
                if S["block"]:
                    solid(m)
            else:
                w("missing " + q)
        if not ms:
            continue
        if fam in ("spruce", "rocks", "cliff", "ferns", "fallen"):
            w("%s %s" % (fam, [(m.get_name(), int(e.x), int(e.y), int(e.z), m.get_num_triangles(0), m.get_num_lods(), sme.get_nanite_settings(m).enabled) for m, e, _, _ in ms]))
        cell = 4000 if S["cull"] and S["cull"] < 5000 else (7000 if S["cull"] else 14000)
        groups, trunks = {}, {}
        for pick, x, y, z, pi, ya, ro, size in S["rows"]:
            m, e, lo, mid = ms[pick % len(ms)]
            s = size / max(1.0, e.z if S["by"] == "z" else max(e.x, e.y, e.z))
            zz = z - lo.z * s - S["sink"] * e.z * s
            if mid:                                                   # a part that lies beside its own zero
                off = unreal.MathLibrary.greater_greater_vector_rotator(V(mid.x * s, mid.y * s, 0), R(0, 0, ya))
                x, y = x - off.x, y - off.y
            groups.setdefault((pick % len(ms), int(x // cell), int(y // cell)), []).append(T(V(x, y, zz), R(ro, pi, ya), V(s, s, s)))
            if S["trunk"]:
                d = S["trunk"] * 2 * size / 2000.0
                trunks.setdefault((int(x // 14000), int(y // 14000)), []).append(T(V(x, y, z + 190), R(0, 0, 0), V(d, d, 4.6)))
        for (i, _, _), ts in groups.items():
            m = ms[i][0]
            ism(fam, m, ts, S["block"], S["shadow"], S["cull"], [rk] * max(1, m.get_num_sections(0)) if S["mat"] else None)
        for ts in trunks.values():
            ism("trunks", cyl, ts, True, False, 0, None, True)
    w("scatter %d" % sum(len(S["rows"]) for S in J["scatter"].values()))
    bad = []
    for name, x, y, z, pi, ya, ro, size, block, part in J["things"]:
        ms = parts(name, part)
        if not ms:
            bad.append(name)
            continue
        bs = [m.get_bounding_box() for m in ms]
        lo = [min(getattr(b.min, k) for b in bs) for k in "xyz"]
        hi = [max(getattr(b.max, k) for b in bs) for k in "xyz"]
        s = size * 100.0 / max(h - l for h, l in zip(hi, lo)) if size else 1.0
        low = lo[2] * s                                              # our props stand on their own zero; a few hang high above it or far below
        if not name.startswith("/") and -45 < low < 8:
            low = 0
        rot = R(ro, pi, ya)
        if abs(pi) > 45:                                              # laid on its side: the lowest corner after turning
            low = min(unreal.MathLibrary.greater_greater_vector_rotator(V(a * s, b * s, c * s), rot).z for a in (lo[0], hi[0]) for b in (lo[1], hi[1]) for c in (lo[2], hi[2]))
        mid = unreal.MathLibrary.greater_greater_vector_rotator(V((lo[0] + hi[0]) / 2 * s, (lo[1] + hi[1]) / 2 * s, 0), rot)
        for k, m in enumerate(ms):
            a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(x - mid.x, y - mid.y, z - low), rot)
            a.static_mesh_component.set_static_mesh(m)
            a.set_actor_scale3d(V(s, s, s))
            if block:
                solid(m)
            a.static_mesh_component.set_collision_profile_name("BlockAll" if block else "NoCollision")
            a.set_actor_label("%s_%d" % (name.split("/")[-1], k))
            a.set_folder_path("Things")
    w("things %d, missing %s" % (len(J["things"]), bad))
    for x, y, z, cd, rad, rgb in J.get("lights", []):
        a = eas.spawn_actor_from_class(unreal.PointLight, V(x, y, z), R(0, 0, 0))
        a.set_actor_label("Lamp")
        a.set_folder_path("Lights")
        c = a.get_component_by_class(unreal.PointLightComponent)
        for k, v in (("mobility", unreal.ComponentMobility.MOVABLE), ("intensity_units", unreal.LightUnits.CANDELAS), ("intensity", cd), ("attenuation_radius", float(rad)), ("source_radius", 12.0), ("cast_shadows", True), ("volumetric_scattering_intensity", 2.0), ("max_draw_distance", 7000.0), ("max_distance_fade_range", 1500.0)):
            c.set_editor_property(k, v)
        c.set_light_color(unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    if kind == "volcano":
        for x, y, z, rx, ry, yaw in J["pools"]:
            a = eas.spawn_actor_from_class(unreal.PointLight, V(x, y, z + 230), R(0, 0, 0))
            a.set_actor_label("LavaGlow")
            a.set_folder_path("Lights")
            c = a.get_component_by_class(unreal.PointLightComponent)
            for k, v in (("mobility", unreal.ComponentMobility.MOVABLE), ("intensity_units", unreal.LightUnits.CANDELAS), ("intensity", 30.0), ("attenuation_radius", 2600.0), ("source_radius", 250.0), ("cast_shadows", False), ("specular_scale", 0.2), ("max_draw_distance", 12000.0), ("max_distance_fade_range", 2500.0)):
                c.set_editor_property(k, v)
            c.set_light_color(unreal.LinearColor(1.0, 0.30, 0.06, 1.0))
            v = eas.spawn_actor_from_object(unreal.PainCausingVolume.static_class(), V(x, y, z + 20), R(0, 0, yaw))
            v.set_actor_scale3d(V(rx * 1.5 / 200, ry * 1.5 / 200, 0.9))
            v.set_editor_property("pain_causing", True)
            v.set_editor_property("damage_per_sec", 45.0)
            v.set_actor_label("LavaBurn")
    waters(J)
    s = J["start"]
    eas.spawn_actor_from_class(unreal.PlayerStart, V(s[0], s[1], s[2] + 110), R(0, 0, 30)).set_actor_label("CB_PlayerStart")
    nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), V(0, 0, 1500), R(0, 0, 0))
    nav.set_actor_scale3d(V(J["nav"], J["nav"], 40))
    nav.set_actor_label("CB_NavBounds")
    les.save_current_level()
    EAL.save_directory(OURS, True, True)
    w("saved %s, actors %d" % (J["dst"], len(eas.get_all_level_actors())))


try:
    if les.is_in_play_in_editor():
        raise RuntimeError("the game is running - stop Play first")
    for row in open(os.path.join(P, "Saved", "cb_wilds.txt")).read().strip().split("\n"):
        q = row.split()
        w("--- " + row)
        if "boxes" in q[1:]:
            for b in BOXES:
                boxmat(b)
        elif "ground" in q[1:]:
            ground(q[0]), rock(q[0])
        elif "air" in q[1:]:                                          # materials and fog only
            ground(q[0]), rock(q[0])
            J = json.load(open(os.path.join(P, "Saved", "Wilds", q[0], "scatter.json")))
            les.load_level(J["dst"])
            for a in eas.get_all_level_actors():
                if isinstance(a, unreal.ExponentialHeightFog):
                    c = a.get_component_by_class(unreal.ExponentialHeightFogComponent)
                    c.set_editor_property("fog_density", float(q[2]))
                    c.set_editor_property("fog_height_falloff", float(q[3]))
            les.save_current_level()
        else:
            build(q[0])
    w("DONE")
except Exception:  # noqa
    w("FAILED " + traceback.format_exc())
