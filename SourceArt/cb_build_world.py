# COOMBIE BODYCAM - asset import + builds all 20 COOMBIE maps as real Unreal levels (Editor Python)
#
# Run inside the editor:  Tools > Execute Python Script...  -> SourceArt/cb_build_world.py
#
#   1. Imports Poly Haven CC0 textures / props / weapons / HDRIs (SourceArt/PolyHaven)
#   2. Builds materials: world-projected PBR surfaces, blended ground, glass, chain-link, lava, FX glow
#   3. Imports Mixamo zombies + animations (SourceArt/Mixamo)
#   4. Writes DefaultGame.ini so the C++ classes find weapons / zombies
#   5. Builds /Game/CB/Maps/L_<Map> for every map exported from the web game (SourceArt/Maps/*.json):
#      same layout, buildings, roads, props, lights and anchors as COOMBIE, at real-world scale.
#
# Safe to re-run: imported assets are reused, existing maps are skipped unless REBUILD_MAPS is True.
import json
import math
import os
import re

import unreal

ONLY_MAPS = []          # e.g. ["city", "harbor"]  -> empty = all 20 maps
REBUILD_MAPS = False    # True = delete and rebuild (set True after building/glass/fog generator changes)
DEFAULT_MAP = "city"
LAYOUT = 1.55           # spreads the web layout: positions and big structures x1.55, props stay real size
OUTSKIRTS = 70.0        # metres of filler terrain around the playable area, closed by an invisible wall
EXTRA_BARREL_CHANCE = 0.45
REIMPORT_SKETCHFAB = False  # True = delete /Game/CB/Env/Props/sf_* and import again  # share of plain barrel props that become shootable explosive barrels

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
PH = os.path.join(PROJECT, "SourceArt", "PolyHaven")
MIXAMO = os.path.join(PROJECT, "SourceArt", "Mixamo")
SFX = os.path.join(PROJECT, "SourceArt", "Sfx")
OPERATORS = os.path.join(PROJECT, "SourceArt", "Operators")
UI_MAPS = os.path.join(PROJECT, "SourceArt", "UI", "Maps")
WEAPONS = os.path.join(PROJECT, "SourceArt", "Weapons")
VFX = os.path.join(PROJECT, "SourceArt", "VFX")
MAPS_JSON = os.path.join(PROJECT, "SourceArt", "Maps")
ROOT = "/Game/CB"
CM = 100.0  # web metres -> Unreal cm

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(msg):
    unreal.log("[COOMBIE] " + str(msg))


# ============================================================================ helpers

def assets_in(path, cls=None):
    out = []
    if not eal.does_directory_exist(path):
        return out
    for p in eal.list_assets(path, recursive=True, include_folder=False):
        a = eal.load_asset(p)
        if a and (cls is None or isinstance(a, cls)):
            out.append(a)
    return out


def import_files(files, dest, options=None):
    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", f)
        t.set_editor_property("destination_path", dest)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", True)
        if options is not None:
            t.set_editor_property("options", options)
        tasks.append(t)
    if tasks:
        asset_tools.import_asset_tasks(tasks)


def collision_enum(name):
    for enum_name in ("ScriptCollisionShapeType", "ScriptingCollisionShapeType"):
        e = getattr(unreal, enum_name, None)
        if e is not None and hasattr(e, name):
            return getattr(e, name)
    return None


def ensure_collision(mesh, shape="NDOP26"):
    try:
        sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        if sms.get_simple_collision_count(mesh) == 0:
            sms.add_simple_collisions(mesh, collision_enum(shape))
            eal.save_loaded_asset(mesh)
    except Exception as ex:  # noqa
        log("collision failed for %s: %s" % (mesh.get_name(), ex))


def use_exact_collision(mesh):
    """merged chunks: keep merged per-part simple shapes; if none came through, collide per triangle"""
    try:
        sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        n = sms.get_simple_collision_count(mesh)
        bs = mesh.get_editor_property("body_setup")
        if bs:
            bs.set_editor_property("collision_trace_flag",
                                   unreal.CollisionTraceFlag.CTF_USE_DEFAULT if n > 0 else unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_loaded_asset(mesh)
        log("merged collision %s: %d simple shapes%s" % (mesh.get_name(), n, "" if n else " -> complex as simple"))
    except Exception as ex:  # noqa
        log("exact collision failed for %s: %s" % (mesh.get_name(), ex))


def safe_name(s):
    return re.sub(r"[^A-Za-z0-9_]", "_", s)


def hex_color(h, a=1.0):
    h = int(h)
    return unreal.LinearColor(((h >> 16) & 255) / 255.0, ((h >> 8) & 255) / 255.0, (h & 255) / 255.0, a)


def srgb_to_linear(c):
    f = lambda v: v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4  # noqa: E731
    return unreal.LinearColor(f(c.r), f(c.g), f(c.b), c.a)


def get_or_create(name, folder, cls, factory):
    path = folder + "/" + name
    if eal.does_asset_exist(path):
        return eal.load_asset(path), False
    return asset_tools.create_asset(name, folder, cls, factory), True


# ============================================================================ 1. textures

def import_textures():
    textures = {}
    tex_root = os.path.join(PH, "textures")
    names = sorted(os.listdir(tex_root))
    with unreal.ScopedSlowTask(len(names), "COOMBIE: textures") as task:
        task.make_dialog(True)
        for tex_name in names:
            task.enter_progress_frame(1, tex_name)
            dest = ROOT + "/Env/Textures/" + tex_name
            folder = os.path.join(tex_root, tex_name)
            if not assets_in(dest, unreal.Texture2D):
                import_files([os.path.join(folder, f) for f in sorted(os.listdir(folder)) if not f.endswith(".part")], dest)
            found = {}
            for t in assets_in(dest, unreal.Texture2D):
                n = t.get_name().lower()
                if "nor" in n:
                    if t.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_NORMALMAP:
                        t.set_editor_property("srgb", False)
                        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                        eal.save_loaded_asset(t)
                    found["normal"] = t
                elif "arm" in n:
                    if t.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_MASKS:
                        t.set_editor_property("srgb", False)
                        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
                        eal.save_loaded_asset(t)
                    found["arm"] = t
                else:
                    found["color"] = t
            textures[tex_name] = found
    return textures


# ============================================================================ 2. materials

class Graph(object):
    """Tiny helper around MaterialEditingLibrary."""

    def __init__(self, mat):
        self.mat = mat

    def e(self, cls, **props):
        n = mel.create_material_expression(self.mat, cls, 0, 0)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def c(self, a, a_out, b, b_in):
        mel.connect_material_expressions(a, a_out, b, b_in)

    def mask(self, src, r, g, b, a=False, out=""):
        m = self.e(unreal.MaterialExpressionComponentMask, r=r, g=g, b=b, a=a)
        self.c(src, out, m, "")
        return m

    def op(self, cls, a, b, a_out="", b_out=""):
        n = self.e(cls)
        self.c(a, a_out, n, "A")
        if isinstance(b, (int, float)):
            n.set_editor_property("const_b", float(b))
        else:
            self.c(b, b_out, n, "B")
        return n

    def scalar(self, name, val):
        return self.e(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=float(val))

    def vector(self, name, col):
        return self.e(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=col)

    def tex(self, name, sampler, uv, default):
        t = self.e(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, sampler_type=sampler)
        if default is not None:
            t.set_editor_property("texture", default)
        self.c(uv, "", t, "UVs")
        return t

    def sat(self, x):
        s = self.e(unreal.MaterialExpressionSaturate)
        self.c(x, "", s, "")
        return s

    def out(self, node, prop, pin=""):
        mel.connect_material_property(node, pin, prop)


def world_uv(g, tile_param):
    """Box projection from world position: floors XY, walls XZ / YZ by the vertex normal."""
    wp = g.e(unreal.MaterialExpressionWorldPosition)
    n = g.e(unreal.MaterialExpressionVertexNormalWS)
    absn = g.e(unreal.MaterialExpressionAbs)
    g.c(n, "", absn, "")
    xy = g.mask(wp, True, True, False)
    xz = g.mask(wp, True, False, True)
    yz = g.mask(wp, False, True, True)

    def sharp(src):
        return g.sat(g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionSubtract, src, 0.5), 50.0))

    ax = sharp(g.mask(absn, True, False, False))
    az = sharp(g.mask(absn, False, False, True))
    side = g.e(unreal.MaterialExpressionLinearInterpolate)
    g.c(xz, "", side, "A")
    g.c(yz, "", side, "B")
    g.c(ax, "", side, "Alpha")
    plane = g.e(unreal.MaterialExpressionLinearInterpolate)
    g.c(side, "", plane, "A")
    g.c(xy, "", plane, "B")
    g.c(az, "", plane, "Alpha")
    return g.op(unreal.MaterialExpressionDivide, plane, tile_param)


def finish(mat):
    for flag in ("used_with_skeletal_mesh", "used_with_nanite", "used_with_instanced_static_meshes"):
        try:
            mat.set_editor_property(flag, True)
        except Exception:  # noqa
            pass
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


_NANITE_DONE = set()


def ensure_nanite(mesh):
    """A22.1: turn Nanite on heavy Poly Haven trees once (avoids 7M-tri draw cost)."""
    if not mesh:
        return
    key = str(mesh.get_path_name())
    if key in _NANITE_DONE:
        return
    _NANITE_DONE.add(key)
    try:
        ns = mesh.get_editor_property("nanite_settings")
        if ns.get_editor_property("enabled"):
            return
        ns.set_editor_property("enabled", True)
        mesh.set_editor_property("nanite_settings", ns)
        eal.save_loaded_asset(mesh)
        log("nanite enabled %s" % mesh.get_name())
    except Exception as ex:  # noqa
        log("nanite fail %s: %s" % (mesh.get_name(), ex))


def build_surface_master(defaults):
    mat, new = get_or_create("M_CB_WorldSurface", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    g = Graph(mat)
    S = unreal.MaterialSamplerType
    uv = world_uv(g, g.scalar("TileSize", 400.0))
    base = g.tex("BaseColor", S.SAMPLERTYPE_COLOR, uv, defaults.get("color"))
    norm = g.tex("Normal", S.SAMPLERTYPE_NORMAL, uv, defaults.get("normal"))
    arm = g.tex("ARM", S.SAMPLERTYPE_MASKS, uv, defaults.get("arm"))
    tint = g.mask(g.vector("Tint", unreal.LinearColor(1, 1, 1, 1)), True, True, True)
    g.out(g.op(unreal.MaterialExpressionMultiply, base, tint, a_out="RGB"), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(norm, unreal.MaterialProperty.MP_NORMAL, "RGB")
    g.out(arm, unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, "R")
    g.out(g.op(unreal.MaterialExpressionMultiply, arm, g.scalar("RoughnessScale", 1.0), a_out="G"), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.op(unreal.MaterialExpressionMultiply, arm, g.scalar("MetalScale", 1.0), a_out="B"), unreal.MaterialProperty.MP_METALLIC)
    return finish(mat)


def build_ground_master(defaults):
    """Two PBR sets blended by large world-space noise + grime, like the web ground shader."""
    mat, new = get_or_create("M_CB_Ground", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    g = Graph(mat)
    S = unreal.MaterialSamplerType
    xy = g.mask(g.e(unreal.MaterialExpressionWorldPosition), True, True, False)
    uv1 = g.op(unreal.MaterialExpressionDivide, xy, g.scalar("TileSize", 500.0))
    uv2 = g.op(unreal.MaterialExpressionDivide, xy, g.scalar("TileSize2", 500.0))
    c1 = g.tex("BaseColor", S.SAMPLERTYPE_COLOR, uv1, defaults.get("color"))
    n1 = g.tex("Normal", S.SAMPLERTYPE_NORMAL, uv1, defaults.get("normal"))
    a1 = g.tex("ARM", S.SAMPLERTYPE_MASKS, uv1, defaults.get("arm"))
    c2 = g.tex("BaseColor2", S.SAMPLERTYPE_COLOR, uv2, defaults.get("color"))
    n2 = g.tex("Normal2", S.SAMPLERTYPE_NORMAL, uv2, defaults.get("normal"))
    a2 = g.tex("ARM2", S.SAMPLERTYPE_MASKS, uv2, defaults.get("arm"))

    noise = g.e(unreal.MaterialExpressionNoise, scale=0.00045, levels=4, output_min=0.0, output_max=1.0)
    alpha = g.op(unreal.MaterialExpressionMultiply,
                 g.sat(g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionSubtract, noise, 0.46), 7.0)),
                 g.scalar("Amount", 0.8))

    def lerp(a, b):
        l = g.e(unreal.MaterialExpressionLinearInterpolate)
        g.c(a, "RGB", l, "A")
        g.c(b, "RGB", l, "B")
        g.c(alpha, "", l, "Alpha")
        return l

    grime = g.op(unreal.MaterialExpressionAdd,
                 g.op(unreal.MaterialExpressionMultiply, g.e(unreal.MaterialExpressionNoise, scale=0.00013, levels=3, output_min=0.0, output_max=1.0), 0.38), 0.78)
    tint = g.mask(g.vector("Tint", unreal.LinearColor(1, 1, 1, 1)), True, True, True)
    color = g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionMultiply, lerp(c1, c2), tint), grime)
    arm = lerp(a1, a2)
    g.out(color, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(lerp(n1, n2), unreal.MaterialProperty.MP_NORMAL)
    g.out(g.mask(arm, True, False, False), unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    g.out(g.mask(arm, False, True, False), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.mask(arm, False, False, True), unreal.MaterialProperty.MP_METALLIC)
    return finish(mat)


def build_color_master():
    """Plain lit colour (+emissive) for set pieces, glass, lane dashes."""
    mat, new = get_or_create("M_CB_Color", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    g = Graph(mat)
    g.out(g.mask(g.vector("Color", unreal.LinearColor(0.5, 0.5, 0.5, 1)), True, True, True), unreal.MaterialProperty.MP_BASE_COLOR)
    em = g.op(unreal.MaterialExpressionMultiply, g.mask(g.vector("Emissive", unreal.LinearColor(0, 0, 0, 1)), True, True, True), g.scalar("EmissiveStrength", 0.0))
    g.out(em, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.scalar("Metallic", 0.0), unreal.MaterialProperty.MP_METALLIC)
    g.out(g.scalar("Roughness", 0.7), unreal.MaterialProperty.MP_ROUGHNESS)
    return finish(mat)


def build_glass_master():
    """Cheap opaque 'window glass': dark reflective plate + optional warm interior glow (no translucency overdraw)."""
    mat, new = get_or_create("M_CB_Glass", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    g = Graph(mat)
    base = g.mask(g.vector("Color", unreal.LinearColor(0.04, 0.06, 0.08, 1)), True, True, True)
    g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
    em = g.op(unreal.MaterialExpressionMultiply,
              g.mask(g.vector("Emissive", unreal.LinearColor(1.0, 0.72, 0.35, 1)), True, True, True),
              g.scalar("EmissiveStrength", 0.0))
    g.out(em, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.scalar("Metallic", 0.85), unreal.MaterialProperty.MP_METALLIC)
    g.out(g.scalar("Roughness", 0.08), unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(g.scalar("Specular", 1.0), unreal.MaterialProperty.MP_SPECULAR)
    return finish(mat)


def build_fx_material():
    """Additive glow used by the C++ ability VFX (ACBFx): params Color, Opacity."""
    mat, new = get_or_create("M_CB_FX", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    g = Graph(mat)
    col = g.mask(g.vector("Color", unreal.LinearColor(1, 0.6, 0.2, 1)), True, True, True)
    g.out(g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionMultiply, col, g.scalar("Opacity", 1.0)), 6.0),
          unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(mat)


def build_chainlink_material():
    mat, new = get_or_create("M_CB_Chainlink", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    g = Graph(mat)
    wp = g.e(unreal.MaterialExpressionWorldPosition)
    u = g.op(unreal.MaterialExpressionDivide, g.op(unreal.MaterialExpressionAdd, g.mask(wp, True, False, False), g.mask(wp, False, True, False)), 6.0)
    v = g.op(unreal.MaterialExpressionDivide, g.mask(wp, False, False, True), 6.0)

    def wire(x):
        f = g.e(unreal.MaterialExpressionFrac)
        g.c(x, "", f, "")
        ab = g.e(unreal.MaterialExpressionAbs)
        g.c(g.op(unreal.MaterialExpressionSubtract, f, 0.5), "", ab, "")
        return ab

    mx = g.e(unreal.MaterialExpressionMax)
    g.c(wire(g.op(unreal.MaterialExpressionAdd, u, v)), "", mx, "A")
    g.c(wire(g.op(unreal.MaterialExpressionSubtract, u, v)), "", mx, "B")
    g.out(g.sat(g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionSubtract, mx, 0.42), 20.0)), unreal.MaterialProperty.MP_OPACITY_MASK)
    g.out(g.e(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.45, 0.47, 0.49, 1)), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.e(unreal.MaterialExpressionConstant, r=0.85), unreal.MaterialProperty.MP_METALLIC)
    g.out(g.e(unreal.MaterialExpressionConstant, r=0.45), unreal.MaterialProperty.MP_ROUGHNESS)
    return finish(mat)


def build_lava_material():
    mat, new = get_or_create("M_CB_Lava", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not new:
        return mat
    g = Graph(mat)
    noise = g.e(unreal.MaterialExpressionNoise, scale=0.004, levels=5, output_min=0.0, output_max=1.0)
    hot = g.sat(g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionSubtract, noise, 0.35), 3.0))
    col = g.e(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1.0, 0.25, 0.03, 1))
    g.out(g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionMultiply, col, hot), 25.0), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.e(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.05, 0.02, 0.015, 1)), unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.e(unreal.MaterialExpressionConstant, r=0.9), unreal.MaterialProperty.MP_ROUGHNESS)
    return finish(mat)


_mi_cache = {}


def mi(parent, name, scalars=None, vectors=None, textures=None):
    if name in _mi_cache:
        return _mi_cache[name]
    m, new = get_or_create(name, ROOT + "/Materials/Instances", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if new:
        mel.set_material_instance_parent(m, parent)
        for k, v in (textures or {}).items():
            if v is not None:
                mel.set_material_instance_texture_parameter_value(m, k, v)
        for k, v in (scalars or {}).items():
            mel.set_material_instance_scalar_parameter_value(m, k, float(v))
        for k, v in (vectors or {}).items():
            mel.set_material_instance_vector_parameter_value(m, k, v)
        eal.save_loaded_asset(m)
    _mi_cache[name] = m
    return m


class Mats(object):
    def __init__(self, textures):
        self.textures = textures
        d = textures.get("road_damaged", {})
        self.surface = build_surface_master(d)
        self.ground_m = build_ground_master(d)
        self.color_m = build_color_master()
        self.glass_m = build_glass_master()
        self.fx = build_fx_material()
        self.chainlink = build_chainlink_material()
        self.lava = build_lava_material()

    def surf(self, tex, tile_m, tint=0xffffff, rough=1.0, metal=1.0):
        t = self.textures.get(tex) or self.textures.get("cracked_concrete", {})
        name = "MI_S_%s_%d_%06x_%d_%d" % (safe_name(tex), int(tile_m * 100), int(tint) & 0xffffff, int(rough * 10), int(metal * 10))
        return mi(self.surface, name, {"TileSize": tile_m * CM, "RoughnessScale": rough, "MetalScale": metal},
                  {"Tint": srgb_to_linear(hex_color(tint))},
                  {"BaseColor": t.get("color"), "Normal": t.get("normal"), "ARM": t.get("arm")})

    def ground(self, base, tile, second, tile2, amount, tint):
        a = self.textures.get(base, {})
        b = self.textures.get(second or base, {})
        name = "MI_G_%s_%s_%d_%d_%06x" % (safe_name(base), safe_name(second or base), int(tile * 100), int(amount * 100), int(tint) & 0xffffff)
        return mi(self.ground_m, name, {"TileSize": tile * CM, "TileSize2": tile2 * CM, "Amount": amount if second else 0.0},
                  {"Tint": srgb_to_linear(hex_color(tint))},
                  {"BaseColor": a.get("color"), "Normal": a.get("normal"), "ARM": a.get("arm"),
                   "BaseColor2": b.get("color"), "Normal2": b.get("normal"), "ARM2": b.get("arm")})

    def color(self, col, emissive=0, ei=0.0, metal=0.0, rough=0.7):
        name = "MI_C_%06x_%06x_%d_%d_%d" % (int(col) & 0xffffff, int(emissive) & 0xffffff, int(ei * 10), int(metal * 10), int(rough * 10))
        return mi(self.color_m, name, {"EmissiveStrength": ei * 4.0, "Metallic": metal, "Roughness": rough},
                  {"Color": srgb_to_linear(hex_color(col)), "Emissive": srgb_to_linear(hex_color(emissive))})

    def glass(self, lit=False):
        if lit:
            name = "MI_Glass_Lit"
            return mi(self.glass_m, name, {"EmissiveStrength": 2.2, "Metallic": 0.55, "Roughness": 0.12},
                      {"Color": srgb_to_linear(hex_color(0x1a140c)), "Emissive": srgb_to_linear(hex_color(0xffb45e))})
        name = "MI_Glass_Dark"
        return mi(self.glass_m, name, {"EmissiveStrength": 0.0, "Metallic": 0.9, "Roughness": 0.06},
                  {"Color": srgb_to_linear(hex_color(0x0a1016)), "Emissive": unreal.LinearColor(0, 0, 0, 1)})


# ============================================================================ 3. models

def import_models():
    models = {}
    model_root = os.path.join(PH, "models")
    names = sorted(os.listdir(model_root))
    with unreal.ScopedSlowTask(len(names), "COOMBIE: Poly Haven models") as task:
        task.make_dialog(True)
        for name in names:
            task.enter_progress_frame(1, name)
            weapon = name in ("bolt_action_rifle_7_62", "service_pistol")
            dest = (ROOT + "/Weapons/" if weapon else ROOT + "/Env/Props/") + safe_name(name)
            if not assets_in(dest, unreal.StaticMesh):
                gltf = os.path.join(model_root, name, name + ".gltf")
                if os.path.exists(gltf):
                    import_files([gltf], dest)
            meshes = assets_in(dest, unreal.StaticMesh)
            if not weapon:
                for m in meshes:
                    ensure_collision(m, "NDOP26")
            models[name] = meshes
    log("models imported: %d" % len(models))
    return models


def gltf_extent(name):
    """Horizontal (x, z) extent of a glTF in metres from its accessor bounds."""
    p = os.path.join(PH, "models", name, name + ".gltf")
    try:
        d = json.load(open(p, encoding="utf-8"))
        mn = [1e9, 1e9, 1e9]
        mx = [-1e9, -1e9, -1e9]
        for mesh in d.get("meshes", []):
            for prim in mesh.get("primitives", []):
                acc = d["accessors"][prim["attributes"]["POSITION"]]
                for i in range(3):
                    mn[i] = min(mn[i], acc["min"][i])
                    mx[i] = max(mx[i], acc["max"][i])
        return mx[0] - mn[0], mx[2] - mn[2]
    except Exception:  # noqa
        return None


def import_combined(path, dest):
    """Interchange import with all static meshes of the file combined into one (multi-part Sketchfab props)."""
    try:
        pipe = unreal.InterchangeGenericAssetsPipeline()
        mp = pipe.get_editor_property("mesh_pipeline")
        # UE 5.8: CombineStaticMeshesBehavior (enum) replaced bCombineStaticMeshes; pick its "combine all" value
        try:
            cur = mp.get_editor_property("combine_static_meshes_behavior")
            enum_t = type(cur)
            best = None
            for nm in dir(enum_t):
                up = nm.upper()
                if up.startswith("_"):
                    continue
                if "COMBINE" in up and "NOT" not in up and "NONE" not in up and "MATERIAL" not in up:
                    best = getattr(enum_t, nm)
                    if "ALL" in up:
                        break
            if best is not None:
                mp.set_editor_property("combine_static_meshes_behavior", best)
                log("combine behaviour: %s" % best)
        except Exception as ex:  # noqa
            log("combine behaviour not set: %s" % ex)
        # rigged / animated Sketchfab files (gas mask, drone) come in as static props
        try:
            mp.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
        except Exception as ex:  # noqa
            log("force static not set: %s" % ex)
        params = unreal.ImportAssetParameters()
        params.is_automated = True
        params.replace_existing = True
        params.override_pipelines.append(unreal.SoftObjectPath(pipe.get_path_name()))
        mgr = unreal.InterchangeManager.get_interchange_manager_scripted()
        src = unreal.InterchangeManager.create_source_data(path)
        mgr.import_asset(dest, src, params)
    except Exception as ex:  # noqa
        log("combined import failed (%s), plain import: %s" % (ex, path))
        import_files([path], dest)


def import_sketchfab():
    """SourceArt/Sketchfab/*.glb (CC BY / CC0, see CREDITS.md) -> /Game/CB/Env/Props/sf_<name>, one combined mesh each."""
    folder = os.path.join(PROJECT, "SourceArt", "Sketchfab")
    if not os.path.isdir(folder):
        return
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(".glb"):
            continue
        dest = ROOT + "/Env/Props/sf_" + safe_name(os.path.splitext(f)[0])
        statics = assets_in(dest, unreal.StaticMesh)
        if REIMPORT_SKETCHFAB or assets_in(dest, unreal.SkeletalMesh):
            # files are pre-baked static glTFs (transforms applied, skins dropped): clear older imports
            if eal.does_directory_exist(dest):
                eal.delete_directory(dest)
            statics = []
        if not statics:
            # parts share one origin; the game draws every static mesh of the folder together (CBProps)
            import_files([os.path.join(folder, f)], dest)
        for m in assets_in(dest, unreal.StaticMesh):
            eal.save_loaded_asset(m)
    log("sketchfab props ready")


def import_hdris():
    dest = ROOT + "/Env/Sky"
    folder = os.path.join(PH, "hdri")
    have = {c.get_name().lower() for c in assets_in(dest, unreal.TextureCube)}
    todo = [os.path.join(folder, f) for f in os.listdir(folder) if f.lower().endswith(".hdr") and os.path.splitext(f)[0].lower() not in have]
    if todo:
        import_files(todo, dest)
    cubes = {c.get_name().lower(): c for c in assets_in(dest, unreal.TextureCube)}
    log("hdri: %s" % list(cubes))
    return cubes


# ============================================================================ 4. Mixamo zombies

ANIM_SLOTS = [
    ("AnimDeath", ("death", "dying")),
    ("AnimHit", ("reaction", "hit")),
    ("AnimScream", ("scream",)),
    ("AnimAttack", ("attack", "punch", "swipe")),
    ("AnimRun", ("run",)),
    ("AnimWalk", ("walk",)),
    ("AnimIdle", ("idle",)),
]


def set_cvar(cmd):
    try:
        unreal.SystemLibrary.execute_console_command(None, cmd)
    except Exception:  # noqa
        pass


def fbx_options(skeleton=None, animation=False):
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", not animation)
    o.set_editor_property("import_as_skeletal", True)
    o.set_editor_property("import_animations", animation)
    o.set_editor_property("import_materials", not animation)
    o.set_editor_property("import_textures", not animation)
    o.set_editor_property("create_physics_asset", not animation)
    o.set_editor_property("mesh_type_to_import",
                          unreal.FBXImportType.FBXIT_ANIMATION if animation else unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    if skeleton is not None:
        o.set_editor_property("skeleton", skeleton)
    return o


def import_mixamo():
    result = {"meshes": [], "boss": None, "anims": {}}
    chars_dir = os.path.join(MIXAMO, "Characters")
    anims_dir = os.path.join(MIXAMO, "Animations")
    if not os.path.isdir(chars_dir):
        return result
    set_cvar("Interchange.FeatureFlags.Import.FBX False")
    try:
        base_skeleton = None
        for f in sorted(os.listdir(chars_dir)):
            if not f.lower().endswith(".fbx"):
                continue
            char = safe_name(os.path.splitext(f)[0])
            dest = ROOT + "/Zombies/" + char
            meshes = assets_in(dest, unreal.SkeletalMesh)
            if not meshes:
                import_files([os.path.join(chars_dir, f)], dest, fbx_options(base_skeleton))
                meshes = assets_in(dest, unreal.SkeletalMesh)
                if not meshes and base_skeleton is not None:
                    import_files([os.path.join(chars_dir, f)], dest, fbx_options(None))
                    meshes = assets_in(dest, unreal.SkeletalMesh)
            if not meshes:
                log("FAILED zombie " + f)
                continue
            mesh = meshes[0]
            skel = mesh.get_editor_property("skeleton")
            if base_skeleton is None:
                base_skeleton = skel
            elif skel != base_skeleton:
                try:
                    for a, b in ((base_skeleton, skel), (skel, base_skeleton)):
                        comp = list(a.get_editor_property("compatible_skeletons"))
                        if b not in comp:
                            comp.append(b)
                            a.set_editor_property("compatible_skeletons", comp)
                            eal.save_loaded_asset(a)
                except Exception as ex:  # noqa
                    log("compatible skeleton setup failed: %s" % ex)
            if "parasite" in char.lower() or "mutant" in char.lower():
                result["boss"] = mesh
            else:
                result["meshes"].append(mesh)

        if base_skeleton is not None and os.path.isdir(anims_dir):
            for f in sorted(os.listdir(anims_dir)):
                if not f.lower().endswith(".fbx"):
                    continue
                lower = f.lower()
                slot = next((k for k, words in ANIM_SLOTS if any(w in lower for w in words)), None)
                if slot is None or slot in result["anims"]:
                    continue
                dest = ROOT + "/Zombies/Animations/" + slot
                anims = assets_in(dest, unreal.AnimSequence)
                if not anims:
                    import_files([os.path.join(anims_dir, f)], dest, fbx_options(base_skeleton, animation=True))
                    anims = assets_in(dest, unreal.AnimSequence)
                if anims:
                    result["anims"][slot] = anims[0]
    finally:
        set_cvar("Interchange.FeatureFlags.Import.FBX True")
    if result["boss"] is None and result["meshes"]:
        result["boss"] = result["meshes"][-1]
    return result


def import_tex_folder(src, dest, normal_names=(), linear_names=()):
    out = {}
    if not os.path.isdir(src):
        return out
    todo = [os.path.join(src, f) for f in sorted(os.listdir(src)) if f.lower().endswith(".png")
            and not eal.does_asset_exist(dest + "/" + os.path.splitext(f)[0])]
    import_files(todo, dest)
    for t in assets_in(dest, unreal.Texture2D):
        n = t.get_name()
        try:
            if any(k in n for k in normal_names):
                t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                t.set_editor_property("srgb", False)
            elif any(k in n for k in linear_names):
                t.set_editor_property("srgb", False)
            eal.save_loaded_asset(t)
        except Exception:  # noqa
            pass
        out[n] = t
    return out


def build_vfx_materials():
    """Sprite materials for the C++ particle system (ACBVfx): per-instance colour (custom data 0-2) and alpha (3)."""
    tex = import_tex_folder(VFX, ROOT + "/VFX")
    if not tex:
        return

    def particle(name, blend, shading, tname, mode):
        mat, new = get_or_create(name, ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
        if not new:
            return mat
        mat.set_editor_property("blend_mode", blend)
        mat.set_editor_property("shading_model", shading)
        mat.set_editor_property("two_sided", True)
        try:
            mat.set_editor_property("used_with_instanced_static_meshes", True)
        except Exception:  # noqa
            pass
        g = Graph(mat)
        col = g.e(unreal.MaterialExpressionPerInstanceCustomData3Vector, data_index=0)
        alpha = g.e(unreal.MaterialExpressionPerInstanceCustomData, data_index=3)
        if mode == "debris":
            g.out(col, unreal.MaterialProperty.MP_BASE_COLOR)
            g.out(g.e(unreal.MaterialExpressionConstant, r=0.85), unreal.MaterialProperty.MP_ROUGHNESS)
            return finish(mat)
        t = g.e(unreal.MaterialExpressionTextureSample, texture=tex.get(tname))
        if mode == "smoke":
            base = g.op(unreal.MaterialExpressionMultiply, t, col, "RGB")
            g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
            g.out(g.op(unreal.MaterialExpressionMultiply, base, 0.15), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            op = g.op(unreal.MaterialExpressionMultiply, t, alpha, "A")
            fade = g.e(unreal.MaterialExpressionDepthFade, fade_distance_default=60.0)
            g.c(op, "", fade, "Opacity")
            g.out(fade, unreal.MaterialProperty.MP_OPACITY)
            g.out(g.e(unreal.MaterialExpressionConstant, r=1.0), unreal.MaterialProperty.MP_ROUGHNESS)
        else:
            e = g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionMultiply, t, col, "R"), alpha)
            fade = g.e(unreal.MaterialExpressionDepthFade, fade_distance_default=30.0)
            g.c(g.op(unreal.MaterialExpressionMultiply, t, alpha, "R"), "", fade, "Opacity")
            g.out(g.op(unreal.MaterialExpressionMultiply, e, fade), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        return finish(mat)

    particle("M_CB_PSmoke", unreal.BlendMode.BLEND_TRANSLUCENT, unreal.MaterialShadingModel.MSM_DEFAULT_LIT, "T_CB_Smoke", "smoke")
    particle("M_CB_PFire", unreal.BlendMode.BLEND_ADDITIVE, unreal.MaterialShadingModel.MSM_UNLIT, "T_CB_Fire", "fire")
    particle("M_CB_PGlow", unreal.BlendMode.BLEND_ADDITIVE, unreal.MaterialShadingModel.MSM_UNLIT, "T_CB_Glow", "fire")
    particle("M_CB_PDebris", unreal.BlendMode.BLEND_OPAQUE, unreal.MaterialShadingModel.MSM_DEFAULT_LIT, None, "debris")

    mat, new = get_or_create("M_CB_Scorch", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if new:
        mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        g = Graph(mat)
        t = g.e(unreal.MaterialExpressionTextureSample, texture=tex.get("T_CB_Scorch"))
        g.out(g.e(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.015, 0.012, 0.01, 1)), unreal.MaterialProperty.MP_BASE_COLOR)
        g.out(g.op(unreal.MaterialExpressionMultiply, t, g.scalar("Opacity", 1.0), "A"), unreal.MaterialProperty.MP_OPACITY)
        g.out(g.e(unreal.MaterialExpressionConstant, r=0.95), unreal.MaterialProperty.MP_ROUGHNESS)
        finish(mat)


def import_weapons():
    """web public/weapons/*.glb (CC0 Flat Guns / melee, one merged mesh each) -> /Game/CB/Weapons/<file>,
    materials by slot name (metal / polymer / wood / brass) from the web weaponMaterial() look."""
    if not os.path.isdir(WEAPONS):
        return
    tex = import_tex_folder(os.path.join(WEAPONS, "tex"), ROOT + "/Weapons/Tex", ("normal",), ("rough",))
    mat, new = get_or_create("M_CB_Gun", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if new:
        g = Graph(mat)
        uv = g.op(unreal.MaterialExpressionMultiply, g.e(unreal.MaterialExpressionTextureCoordinate), g.scalar("TexScale", 1.0))
        bt = g.tex("BaseTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, uv, tex.get("metal_color"))
        rt = g.tex("RoughTex", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, uv, tex.get("metal_rough"))
        nt = g.tex("NormalTex", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, uv, tex.get("metal_normal"))
        lerp = g.e(unreal.MaterialExpressionLinearInterpolate)
        g.c(g.e(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(1, 1, 1, 1)), "", lerp, "A")
        g.c(bt, "RGB", lerp, "B")
        g.c(g.scalar("TexAmount", 1.0), "", lerp, "Alpha")
        vc = g.e(unreal.MaterialExpressionVertexColor)
        base = g.op(unreal.MaterialExpressionMultiply, g.op(unreal.MaterialExpressionMultiply, lerp, vc, "", "RGB"), g.vector("Tint", unreal.LinearColor(1, 1, 1, 1)))
        g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
        g.out(g.op(unreal.MaterialExpressionMultiply, rt, g.scalar("Roughness", 0.9), "R"), unreal.MaterialProperty.MP_ROUGHNESS)
        g.out(g.scalar("Metallic", 0.7), unreal.MaterialProperty.MP_METALLIC)
        g.out(nt, unreal.MaterialProperty.MP_NORMAL, "RGB")
        g.out(g.op(unreal.MaterialExpressionMultiply, g.vector("GlowColor", unreal.LinearColor(0, 0, 0, 1)), 4.0), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        finish(mat)
    classes = {
        "metal": mi(mat, "MI_Gun_Metal", {"Metallic": 0.7, "Roughness": 0.9, "TexAmount": 1.0}, {},
                    {"BaseTex": tex.get("metal_color"), "RoughTex": tex.get("metal_rough"), "NormalTex": tex.get("metal_normal")}),
        "polymer": mi(mat, "MI_Gun_Polymer", {"Metallic": 0.05, "Roughness": 0.75, "TexAmount": 0.0}, {},
                      {"RoughTex": tex.get("metal_rough"), "NormalTex": tex.get("metal_normal")}),
        "wood": mi(mat, "MI_Gun_Wood", {"Metallic": 0.0, "Roughness": 0.8, "TexAmount": 1.0}, {},
                   {"BaseTex": tex.get("wood_color"), "RoughTex": tex.get("wood_rough"), "NormalTex": tex.get("wood_normal")}),
        "brass": mi(mat, "MI_Gun_Brass", {"Metallic": 1.0, "Roughness": 0.32, "TexAmount": 0.0}, {"Tint": unreal.LinearColor(0.65, 0.38, 0.05, 1)},
                    {"RoughTex": tex.get("metal_rough")}),
    }
    # Parts/: <gun>_body + <gun>_mag split by cb_split_weapon_mags.py (real magazine out / in on reload)
    parts_dir = os.path.join(WEAPONS, "Parts")
    jobs = [(WEAPONS, f, ROOT + "/Weapons/") for f in sorted(os.listdir(WEAPONS))]
    if os.path.isdir(parts_dir):
        jobs += [(parts_dir, f, ROOT + "/Weapons/Parts/") for f in sorted(os.listdir(parts_dir))]
    for folder, f, root in jobs:
        if not f.lower().endswith(".glb"):
            continue
        name = os.path.splitext(f)[0]
        dest = root + name
        meshes = assets_in(dest, unreal.StaticMesh)
        if not meshes:
            import_files([os.path.join(folder, f)], dest)
            meshes = assets_in(dest, unreal.StaticMesh)
        if name.startswith("sfw_"):
            continue  # textured Sketchfab guns keep their own PBR materials
        for sm in meshes:
            try:
                slots = sm.get_editor_property("static_materials")
                for s_ in slots:
                    nm = str(s_.get_editor_property("material_slot_name")).lower()
                    for k, m in classes.items():
                        if k in nm:
                            s_.set_editor_property("material_interface", m)
                sm.set_editor_property("static_materials", slots)
                eal.save_loaded_asset(sm)
            except Exception as ex:  # noqa
                log("gun material %s: %s" % (name, ex))
    log("weapons ready")


def import_operators():
    """SourceArt/Operators/op_<id>.glb (web Rocketbox operators with the web animation library baked in)
    -> /Game/CB/Operators/op_<id>: skeletal mesh + skeleton + 34 animation sequences."""
    if not os.path.isdir(OPERATORS):
        return
    for f in sorted(os.listdir(OPERATORS)):
        if not f.lower().endswith(".glb"):
            continue
        name = os.path.splitext(f)[0]
        dest = ROOT + "/Operators/" + name
        if assets_in(dest, unreal.SkeletalMesh):
            continue
        import_files([os.path.join(OPERATORS, f)], dest)
        meshes = assets_in(dest, unreal.SkeletalMesh)
        anims = assets_in(dest, unreal.AnimSequence)
        log("operator %s: %d mesh, %d anims" % (name, len(meshes), len(anims)))
        for a in anims:
            try:
                a.set_editor_property("enable_root_motion", False)
                eal.save_loaded_asset(a)
            except Exception:  # noqa
                pass


def fix_operator_materials():
    """Rocketbox atlases carry hair cards, lashes, eye-occlusion and brows in the texture ALPHA (glTF alphaMode MASK).
    Imported opaque, those cards cover the faces (hair across the face, ringed 'goggle' eyes). Rebuild every operator
    on a masked, two-sided skin master: BaseColor = RGB, OpacityMask = A, plus the atlas normal map."""
    if not os.path.isdir(OPERATORS):
        return
    mat, new = get_or_create("M_CB_Operator", ROOT + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if new:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        mat.set_editor_property("opacity_mask_clip_value", 0.5)
        g = Graph(mat)
        S = unreal.MaterialSamplerType
        uv = g.e(unreal.MaterialExpressionTextureCoordinate)
        base = g.tex("BaseColor", S.SAMPLERTYPE_COLOR, uv, unreal.load_asset("/Engine/EngineResources/DefaultTexture"))
        norm = g.tex("Normal", S.SAMPLERTYPE_NORMAL, uv, unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"))
        # not "Tint": the C++ costume code writes Tint on every body MID and would dye skin and hair
        tint = g.mask(g.vector("SkinTint", unreal.LinearColor(1, 1, 1, 1)), True, True, True)
        g.out(g.op(unreal.MaterialExpressionMultiply, base, tint, a_out="RGB"), unreal.MaterialProperty.MP_BASE_COLOR)
        g.out(base, unreal.MaterialProperty.MP_OPACITY_MASK, "A")
        g.out(norm, unreal.MaterialProperty.MP_NORMAL, "RGB")
        g.out(g.scalar("Roughness", 0.72), unreal.MaterialProperty.MP_ROUGHNESS)
        g.out(g.scalar("Specular", 0.35), unreal.MaterialProperty.MP_SPECULAR)
        finish(mat)
    for f in sorted(os.listdir(OPERATORS)):
        if not f.lower().endswith(".glb"):
            continue
        name = os.path.splitext(f)[0]
        dest = ROOT + "/Operators/" + name
        meshes = assets_in(dest, unreal.SkeletalMesh)
        texs = assets_in(dest, unreal.Texture2D)
        if not meshes:
            continue
        color = next((t for t in texs if "color" in t.get_name().lower() or "albedo" in t.get_name().lower() or "diffuse" in t.get_name().lower()), None)
        normal = next((t for t in texs if "normal" in t.get_name().lower()), None)
        if color is None and texs:
            color = texs[0]
        if color is None:
            log("operator %s: no atlas texture found, material left as imported" % name)
            continue
        try:
            color.set_editor_property("srgb", True)
            if normal is not None:
                normal.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                normal.set_editor_property("srgb", False)
                eal.save_loaded_asset(normal)
            eal.save_loaded_asset(color)
        except Exception as ex:  # noqa
            log("operator %s texture settings: %s" % (name, ex))
        inst, _ = get_or_create("MI_" + name, ROOT + "/Materials/Operators", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(inst, mat)
        mel.set_material_instance_texture_parameter_value(inst, "BaseColor", color)
        if normal is not None:
            mel.set_material_instance_texture_parameter_value(inst, "Normal", normal)
        eal.save_loaded_asset(inst)
        for sm in meshes:
            slots = sm.get_editor_property("materials")
            for sl in slots:
                sl.set_editor_property("material_interface", inst)
            sm.set_editor_property("materials", slots)
            eal.save_loaded_asset(sm)
        log("operator %s: masked skin material (%s%s)" % (name, color.get_name(), ", " + normal.get_name() if normal else ""))


def import_ui():
    """map thumbnails for the lobby (web public/ui/maps)"""
    if not os.path.isdir(UI_MAPS):
        return
    todo = [os.path.join(UI_MAPS, f) for f in sorted(os.listdir(UI_MAPS))
            if f.lower().endswith((".jpg", ".png")) and not eal.does_asset_exist(ROOT + "/UI/Maps/" + os.path.splitext(f)[0])]
    import_files(todo, ROOT + "/UI/Maps")
    for t in assets_in(ROOT + "/UI/Maps", unreal.Texture2D):
        try:
            t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            t.set_editor_property("srgb", True)
            eal.save_loaded_asset(t)
        except Exception:  # noqa
            pass


def import_sfx():
    """SourceArt/Sfx/<folder>/<name>.wav -> /Game/CB/Audio/<folder>/<name> (UCBAudio plays them by that name)."""
    if not os.path.isdir(SFX):
        log("no SourceArt/Sfx - game will be silent")
        return 0
    n = 0
    for folder in sorted(os.listdir(SFX)):
        src = os.path.join(SFX, folder)
        if not os.path.isdir(src):
            continue
        dest = ROOT + "/Audio/" + folder
        todo = []
        for f in sorted(os.listdir(src)):
            if not f.lower().endswith(".wav"):
                continue
            name = os.path.splitext(f)[0]
            if not eal.does_asset_exist(dest + "/" + name):
                todo.append(os.path.join(src, f))
            n += 1
        import_files(todo, dest)
    log("sounds ready: %d" % n)
    return n


BODY_SLOTS = [
    ("AnimDeath", ["death", "dying"]),
    ("AnimReload", ["reload"]),
    ("AnimThrow", ["throw", "toss", "grenade"]),
    ("AnimShout", ["shout", "yell", "scream", "rally"]),
    ("AnimCast", ["cast", "spell", "magic", "gesture"]),
    ("AnimMelee", ["melee", "stab", "punch", "butt", "hit"]),
    ("AnimDash", ["dash", "roll", "slide", "dive"]),
    ("AnimJump", ["jump"]),
    ("AnimFire", ["fir", "shoot"]),
    ("AnimCrouchWalk", ["crouch walk", "crouch_walk", "crouched walk", "crouch forward"]),
    ("AnimCrouchIdle", ["crouch"]),
    ("AnimStrafeLeft", ["strafe left", "left strafe", "walk left"]),
    ("AnimStrafeRight", ["strafe right", "right strafe", "walk right"]),
    ("AnimWalkBack", ["backward", "walk back", "back walk"]),
    ("AnimRun", ["run", "sprint", "jog"]),
    ("AnimWalk", ["walk"]),
    ("AnimIdle", ["idle", "aim"]),
]


def import_body():
    """Optional first-person body: SourceArt/Mixamo/Body/<character>.fbx (with skin) + animations (without skin)."""
    body_dir = os.path.join(MIXAMO, "Body")
    result = {"mesh": None, "anims": {}}
    if not os.path.isdir(body_dir):
        return result
    files = sorted(f for f in os.listdir(body_dir) if f.lower().endswith(".fbx"))
    if not files:
        return result
    set_cvar("Interchange.FeatureFlags.Import.FBX False")
    try:
        # the character is the biggest file (it carries the mesh + textures)
        char = max(files, key=lambda f: os.path.getsize(os.path.join(body_dir, f)))
        dest = ROOT + "/Body/Mesh"
        meshes = assets_in(dest, unreal.SkeletalMesh)
        if not meshes:
            import_files([os.path.join(body_dir, char)], dest, fbx_options(None))
            meshes = assets_in(dest, unreal.SkeletalMesh)
        if not meshes:
            log("FAILED body " + char)
            return result
        result["mesh"] = meshes[0]
        skel = meshes[0].get_editor_property("skeleton")
        for f in files:
            if f == char:
                continue
            lower = os.path.splitext(f)[0].lower()
            slot = next((k for k, words in BODY_SLOTS if any(w in lower for w in words)), None)
            if slot is None or slot in result["anims"]:
                continue
            adest = ROOT + "/Body/Animations/" + slot
            anims = assets_in(adest, unreal.AnimSequence)
            if not anims:
                import_files([os.path.join(body_dir, f)], adest, fbx_options(skel, animation=True))
                anims = assets_in(adest, unreal.AnimSequence)
            if anims:
                result["anims"][slot] = anims[0]
        log("body: %s, %d animations (%s)" % (result["mesh"].get_name(), len(result["anims"]), ", ".join(sorted(result["anims"]))))
    finally:
        set_cvar("Interchange.FeatureFlags.Import.FBX True")
    return result


def write_game_config(models, zombies, body=None):
    ini = os.path.join(PROJECT, "Config", "DefaultGame.ini")
    text = open(ini, encoding="utf-8").read() if os.path.exists(ini) else ""
    # per-kind zombie bodies (A23.4) are written by hand / cb_import_zombie_kinds.py: keep them
    kind_rows = re.findall(r"^\+KindMeshes=.*$", text, flags=re.M)
    for section in ("[/Script/coombiebodycam.CBCharacter]", "[/Script/coombiebodycam.CBZombie]", "[/Script/coombiebodycam.CBExplosive]"):
        text = re.sub(re.escape(section) + r".*?(?=\n\[|\Z)", "", text, flags=re.S)
    text = text.rstrip() + "\n"
    rifle = models.get("bolt_action_rifle_7_62") or []
    pistol = models.get("service_pistol") or []
    big = None
    lines = ["", "[/Script/coombiebodycam.CBCharacter]"]
    if rifle:
        big = max(rifle, key=lambda m: (m.get_bounding_box().max - m.get_bounding_box().min).length())
        lines.append("LongGunMesh=" + big.get_path_name())
    if pistol:
        lines.append("PistolMesh=" + pistol[0].get_path_name())
    if body and body.get("mesh") is not None:
        lines.append("BodyMesh=" + body["mesh"].get_path_name())
        for slot, anim in body["anims"].items():
            lines.append("%s=%s" % (slot, anim.get_path_name()))
    barrel = (models.get("barrel_03") or models.get("Barrel_01") or [None])[0]
    BARREL_MESH[0] = barrel
    if barrel is not None:
        lines += ["", "[/Script/coombiebodycam.CBExplosive]", "BarrelMesh=" + barrel.get_path_name()]
    lines += ["", "[/Script/coombiebodycam.CBZombie]"]
    for m in zombies["meshes"]:
        lines.append("+ZombieMeshes=" + m.get_path_name())
    if zombies["boss"] is not None:
        lines.append("BossMesh=" + zombies["boss"].get_path_name())
    for slot, anim in zombies["anims"].items():
        lines.append("%s=%s" % (slot, anim.get_path_name()))
    lines += kind_rows
    open(ini, "w", encoding="utf-8").write(text + "\n".join(lines) + "\n")
    try:
        cdo = unreal.get_default_object(unreal.load_class(None, "/Script/coombiebodycam.CBCharacter"))
        if big:
            cdo.set_editor_property("LongGunMesh", big)
        if pistol:
            cdo.set_editor_property("PistolMesh", pistol[0])
        if body and body.get("mesh") is not None:
            cdo.set_editor_property("BodyMesh", body["mesh"])
            for slot, anim in body["anims"].items():
                cdo.set_editor_property(slot, anim)
        if barrel is not None:
            ecdo = unreal.get_default_object(unreal.load_class(None, "/Script/coombiebodycam.CBExplosive"))
            ecdo.set_editor_property("BarrelMesh", barrel)
        zcdo = unreal.get_default_object(unreal.load_class(None, "/Script/coombiebodycam.CBZombie"))
        zcdo.set_editor_property("ZombieMeshes", zombies["meshes"])
        if zombies["boss"] is not None:
            zcdo.set_editor_property("BossMesh", zombies["boss"])
        for slot, anim in zombies["anims"].items():
            zcdo.set_editor_property(slot, anim)
    except Exception as ex:  # noqa
        log("live defaults not updated (%s) - restart editor" % ex)


# ============================================================================ 5. map building

PROPS = {
    "barrier": ("concrete_road_barrier_02", 1.3, True),
    "car": ("covered_car", 1.0, True),
    "lamp": ("street_lamp_01", 1.17, True),
    # A15.7: small clutter (trash/cans/boxes) = no collision; walkable cover keeps collide
    "trashcan": ("metal_trash_can", 1.0, False),
    "trashbag": ("trashbag", 1.0, False),
    "tyre": ("old_tyre", 1.0, False),
    "utilitybox": ("utility_box_02", 1.0, True),
    "aircon": ("exterior_aircon_unit", 1.0, True),
    "seclight": ("security_light", 1.0, False),
    "hydrant": ("fire_hydrant", 1.0, False),
    "barrel": ("barrel_03", 1.0, True),
    "barrel_rust": ("Barrel_01", 1.0, True),
    "barrel_blue": ("Barrel_02", 1.0, True),
    "jerrycan": ("metal_jerrycan", 1.0, False),
    "propane": ("propane_tank", 1.0, True),
    "generator": ("portable_generator", 1.3, True),
    "crate": ("wooden_crate_01", 1.5, True),
    "crate_long": ("wooden_crate_02", 1.5, True),
    "milcrate_old": ("old_military_crate", 1.4, True),
    "milcrate": ("wooden_military_crate", 1.4, True),
    "cardboard": ("cardboard_box_01", 1.3, False),
    "plastic_box": ("industrial_pastic_container", 1.0, False),
    "toolchest": ("metal_tool_chest", 1.0, True),
    "shelves": ("steel_frame_shelves_02", 1.0, True),
    "cementbag": ("cement_bag", 1.0, False),
    "plastic_crate": ("plastic_crate_01", 1.0, False),
    "lpg": ("small_lpg_tank", 1.0, False),
    "rack": ("worn_metal_rack", 1.0, True),
    "toolcart": ("tool_cart", 1.0, True),
    "pipes": ("modular_industrial_pipes_01", 2.2, True),
    "log": ("dead_tree_trunk", 1.6, True),
    "log2": ("dead_tree_trunk_02", 1.4, True),
    "stump": ("tree_stump_01", 1.0, True),
    "rock": ("rock_07", 9.0, True),
    "rock_small": ("rock_09", 8.0, False),
    "shrub": ("shrub_02", 1.0, False),
    "shrub_low": ("shrub_04", 2.0, False),
    "fern": ("fern_02", 1.3, False),
    "deadtree": ("dead_quiver_trunk", 2.4, True),
    "branches": ("dry_branches_medium_01", 2.5, False),
    "wheelchair": ("wheelchair_01", 1.0, False),
    "medbox": ("medical_box", 1.2, False),
    "desk": ("metal_office_desk", 1.0, True),
    "bed": ("old_bed_frame", 1.0, True),
    "chemistry": ("chemistry_set", 2.0, False),
    "cabinet": ("drawer_cabinet", 1.0, True),
    "wetsign": ("WetFloorSign_01", 1.0, False),
    "searchlight": ("portable_searchlight", 3.0, False),
    "ammo": ("ammo_box", 1.5, False),
    "buoy": ("ocean_buoy", 1.0, True),
    "lifebuoy": ("lifebuoy", 1.0, False),
    "picnic": ("wooden_picnic_table", 1.0, True),
    "bench": ("painted_wooden_bench", 1.0, True),
    "firepit": ("stone_fire_pit", 1.0, True),
    "powerbox": ("power_box_01", 1.0, False),
    # realism pass (polyhaven_manifest3.json)
    "pine": ("pine_tree_01", 1.0, True),
    "fir": ("fir_tree_01", 1.0, True),
    "payphone": ("korean_public_payphone_01", 1.0, True),
    "handtruck": ("hand_truck", 1.0, False),
    "storagecart": ("industrial_storage_cart", 1.0, True),
    "foodcans": ("russian_food_cans_01", 1.0, False),
    "rustcan": ("can_rusted", 1.0, False),
    "compost": ("compost_bags", 1.0, False),
    "streetseat": ("modular_street_seating", 1.0, True),
    "plastic_crate2": ("plastic_crate_02", 1.0, False),
    "jerrycan_green": ("metal_jerrycan_green", 1.0, False),
    "ac_unit": ("exterior_aircon_unit", 1.0, False),
    "shutter": ("rollershutter_window_01", 1.0, False),
    "wall_lamp": ("industrial_wall_lamp", 1.0, False),
    "sec_cam": ("security_camera_01", 1.0, False),
}
WORLD = 1.15  # web world scale applied to props

SHAPES = {
    "box": unreal.load_asset("/Engine/BasicShapes/Cube"),
    "cylinder": unreal.load_asset("/Engine/BasicShapes/Cylinder"),
    "cone": unreal.load_asset("/Engine/BasicShapes/Cone"),
    "sphere": unreal.load_asset("/Engine/BasicShapes/Sphere"),
}

# web (three.js: x, y up, z) -> Unreal. Picked to match the glTF importer's axis convention,
# so imported props keep their orientation relative to the procedural geometry.
AXIS_MODE = "A"  # A: UE X = three z, UE Y = -three x   |   C: UE X = three x, UE Y = three z
MODELS = {}


# A24.3: Frostscape (Fab, /Game/Frostscape) - real snowy hemlocks, rocks, cliffs and ground cover for the snow map.
# Registered into MODELS/PROPS when the pack is in the project; without it the snow map keeps the Poly Haven firs.
FROST = {"trees": [], "rocks": [], "cliffs": [], "cover": []}


def load_frostscape():
    base = "/Game/Frostscape/Meshes/"
    if not eal.does_directory_exist(base):
        return
    def reg(pid, name, target_cm):
        m = unreal.load_asset(base + name)
        if m is None:
            return None
        bb = m.get_bounding_box()
        ext = max(bb.max.x - bb.min.x, bb.max.y - bb.min.y, bb.max.z - bb.min.z)
        MODELS[pid] = [m]
        # trees are scaled by op_tree from their real height (factor 1); the rest to a fixed size
        PROPS[pid] = (pid, 1.0 if target_cm <= 0 else target_cm / max(1.0, ext * WORLD), target_cm != 0 and target_cm > 120)
        return pid
    for k in "ABCDEF":
        p = reg("fs_hemlock_" + k.lower(), "SM_Hemlock_" + k, 0)
        if p:
            FROST["trees"].append(p)
    for k in "ABCDEF":
        p = reg("fs_rock_" + k.lower(), "SM_Rock_" + k, 260)
        if p:
            FROST["rocks"].append(p)
    for i in range(1, 5):
        p = reg("fs_cliff_%02d" % i, "SM_Cliff_%02d" % i, 1400)
        if p:
            FROST["cliffs"].append(p)
    for n, size in (("SM_Bush_A", 150), ("SM_Bush_B", 150), ("SM_Bush_C", 130), ("SM_Bush_D", 130),
                    ("SM_Fern_A", 90), ("SM_Fern_B", 90), ("SM_DeadTree", 700)):
        p = reg("fs_" + n[3:].lower(), n, size)
        if p:
            FROST["cover"].append(p)
    log("Frostscape: %d trees, %d rocks, %d cliffs, %d cover" % tuple(len(FROST[k]) for k in ("trees", "rocks", "cliffs", "cover")))


def to_ue(x, y, z):
    x, z = x * LAYOUT, z * LAYOUT
    if AXIS_MODE == "A":
        return unreal.Vector(z * CM, -x * CM, y * CM)
    return unreal.Vector(x * CM, z * CM, y * CM)


def sc(v):
    """big horizontal extents (roads, walls, buildings) grow with the layout, small things keep real size"""
    return v * LAYOUT if v > 3.0 else v


def to_ue_dir(x, y, z):
    if AXIS_MODE == "A":
        return unreal.Vector(z, -x, y)
    return unreal.Vector(x, z, y)


def calibrate_axes():
    global AXIS_MODE
    car = PROPS["car"][0]
    ext = gltf_extent(car)
    meshes = MODELS.get(car) or []
    if not ext or not meshes:
        return
    b = meshes[0].get_bounding_box()
    ux, uy = b.max.x - b.min.x, b.max.y - b.min.y
    gx, gz = ext[0] * CM, ext[1] * CM
    AXIS_MODE = "A" if abs(ux - gz) + abs(uy - gx) < abs(ux - gx) + abs(uy - gz) else "C"
    log("glTF axis mode %s (UE %.0f x %.0f, glTF %.0f x %.0f)" % (AXIS_MODE, ux, uy, gx, gz))


def _rx(a):
    c, s = math.cos(a), math.sin(a)
    return [[1, 0, 0], [0, c, -s], [0, s, c]]


def _ry(a):
    c, s = math.cos(a), math.sin(a)
    return [[c, 0, s], [0, 1, 0], [-s, 0, c]]


def _rz(a):
    c, s = math.cos(a), math.sin(a)
    return [[c, -s, 0], [s, c, 0], [0, 0, 1]]


def _mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def euler(x, y, z, order="XYZ"):
    m = {"X": _rx(x), "Y": _ry(y), "Z": _rz(z)}
    r = m[order[0]]
    for ax in order[1:]:
        r = _mul(r, m[ax])
    return r


def quat_matrix(qx, qy, qz, qw):
    return [
        [1 - 2 * (qy * qy + qz * qz), 2 * (qx * qy - qz * qw), 2 * (qx * qz + qy * qw)],
        [2 * (qx * qy + qz * qw), 1 - 2 * (qx * qx + qz * qz), 2 * (qy * qz - qx * qw)],
        [2 * (qx * qz - qy * qw), 2 * (qy * qz + qx * qw), 1 - 2 * (qx * qx + qy * qy)],
    ]


def col(m, i):
    return (m[0][i], m[1][i], m[2][i])


def ue_rotation(r, forward_axis):
    """Rotator whose local X = rotated three axis `forward_axis` (0=x, 2=z) and local Z = rotated three y."""
    return unreal.MathLibrary.make_rot_from_xz(to_ue_dir(*col(r, forward_axis)), to_ue_dir(*col(r, 1)))


import random
BARREL_MESH = [None]


class Level(object):
    def __init__(self, mats, data):
        self.mats = mats
        self.data = data
        self.bucket = {}
        self.patch_n = 0
        self.rng = random.Random(int(data.get("seed", 7)) or 7)
        self.ground_props = []

    def track(self, group, actor):
        if actor is not None:
            self.bucket.setdefault(group, []).append(actor)

    def shape(self, shape, center, size, r, mat, collide=True, folder="Geo"):
        """size = extent along three-local (x, y=height, z) in metres."""
        a = eas.spawn_actor_from_object(SHAPES[shape], to_ue(*center), ue_rotation(r, 0))
        if a is None:
            return None
        a.set_actor_scale3d(unreal.Vector(max(size[0], 0.005), max(size[2], 0.005), max(size[1], 0.005)))
        c = a.static_mesh_component
        c.set_material(0, mat)
        if not collide:
            c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.set_folder_path(folder)
        return a

    def box(self, x, y, z, w, h, d, rot, mat, collide=True, folder="Geo", rx=0.0, rz=0.0):
        return self.shape("box", (x, y, z), (w, h, d), euler(rx, rot, rz, "XYZ"), mat, collide, folder)

    def prop(self, pid, x, y, z, rot, scale, tilt=0.0, collide=True, folder="Props", only=None):
        if self.data.get("id") == "snow" and pid in ("rock", "rock_small") and FROST["rocks"]:
            pid = FROST["rocks"][int(abs(x * 31 + z * 17)) % len(FROST["rocks"])]
            scale *= 0.6 if pid == "rock_small" else 1.0
        info = PROPS.get(pid)
        if not info:
            return
        meshes = MODELS.get(info[0]) or []
        if only is not None and meshes:
            # kits that ship variants side by side (shutter open / closed ...): take one piece
            meshes = [sorted(meshes, key=lambda m: m.get_name())[min(only, len(meshes) - 1)]]
        if not meshes:
            self.box(x, y + 0.5, z, 0.8, 1.0, 0.8, rot, self.mats.color(0x555555), collide, folder)
            return
        s = WORLD * info[1] * scale
        r = euler(tilt, rot, 0.0, "YXZ")
        fwd = 2 if AXIS_MODE == "A" else 0
        min_z = min(m.get_bounding_box().min.z for m in meshes)
        group = []
        for m in meshes:
            if pid in ("pine", "fir", "deadtree", "log", "log2", "stump", "shrub", "shrub_low"):
                ensure_nanite(m)
            loc = to_ue(x, y, z)
            loc.z = loc.z - min_z * s
            a = eas.spawn_actor_from_object(m, loc, ue_rotation(r, fwd))
            if a is None:
                continue
            a.set_actor_scale3d(unreal.Vector(s, s, s))
            group.append(a)
            if not (collide and info[2]):
                a.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            a.set_folder_path(folder)
        if group and y < 0.3:
            self.ground_props.append(group)

    def densify_street_props(self):
        """LAYOUT spreads geo but not prop counts — sprinkle extra clutter so streets don't feel empty."""
        half = float(self.data.get("half", 40.0))
        rng = random.Random(int(half * 91) ^ 0xC00B1E)
        clutter = [
            "payphone", "handtruck", "foodcans", "rustcan", "compost", "plastic_crate2", "jerrycan_green",
            "trashbag", "crate", "tyre", "propane", "utilitybox",
            "shrub", "shrub_low", "barrel", "crate_long", "cardboard",
            "jerrycan", "lpg", "hydrant", "trashcan",
        ]
        n = int(max(24, half * LAYOUT * 0.55))
        placed = 0
        for i in range(n):
            ang = rng.random() * math.tau
            rad = rng.uniform(half * 0.15, half * 0.95)
            x, z = math.cos(ang) * rad, math.sin(ang) * rad
            pid = clutter[i % len(clutter)]
            try:
                self.prop(pid, x, 0.0, z, rng.uniform(0, math.tau), rng.uniform(0.85, 1.2), 0.0, True)
                placed += 1
            except Exception:
                pass
        log("densify: +%d street props" % placed)

    def free_spot(self, x, z, clearance=0.25):
        """True when nothing stands on the ground at this layout point (traces down from 40 m)."""
        try:
            world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
            p = to_ue(x, 0.0, z)
            hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(p.x, p.y, 4000.0), unreal.Vector(p.x, p.y, -200.0),
                                                          unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
            if isinstance(hit, tuple):
                hit = hit[-1]
            if hit is None:
                return True
            t = hit.to_tuple()
            return (not t[0]) or t[5].z < clearance * CM
        except Exception:
            return True

    def street_furniture(self):
        """Power poles with sagging cables, wrecked / covered cars, rubble heaps, barricades: the web map is sparse at UE scale."""
        half = float(self.data.get("half", 40.0))
        rng = random.Random(int(half * 53) ^ 0x5EED)
        wood = self.mats.color(0x3b2c1e, rough=0.9)
        cable = self.mats.color(0x111111, rough=0.6)
        concrete = self.mats.color(0x77746c, rough=0.95)
        rebar = self.mats.surf("rust_coarse_01", 2)
        # poles on a loose ring, cables between neighbours
        poles = []
        n = int(max(10, half * 0.5))
        for i in range(n):
            ang = i / n * math.tau + rng.uniform(-0.05, 0.05)
            rad = half * rng.uniform(0.55, 0.85)
            px, pz = math.cos(ang) * rad, math.sin(ang) * rad
            if not self.free_spot(px, pz):
                continue
            self.track("poles", self.shape("cylinder", (px, 4.2, pz), (0.26, 8.4, 0.26), euler(rng.uniform(-0.03, 0.03), 0, rng.uniform(-0.03, 0.03)), wood, True, "Street"))
            self.track("poles", self.box(px, 7.9, pz, 2.2, 0.14, 0.14, ang, wood, False, "Street"))
            poles.append((px, pz, ang))
        for i in range(len(poles)):
            x1, z1, _ = poles[i]
            x2, z2, _ = poles[(i + 1) % len(poles)]
            dx, dz = (x2 - x1) * LAYOUT, (z2 - z1) * LAYOUT
            L = math.hypot(dx, dz)
            if L < 4 or L > 60:
                continue
            yaw = math.atan2(-dz, dx)
            for k, off in enumerate((-0.9, 0.0, 0.9)):
                # three cables, each two straight segments with a sag
                for seg in (0, 1):
                    mx = x1 + (x2 - x1) * (0.25 + 0.5 * seg)
                    mz = z1 + (z2 - z1) * (0.25 + 0.5 * seg)
                    nx, nz = -dz / L, dx / L
                    mx += nx * off / LAYOUT
                    mz += nz * off / LAYOUT
                    sag = 0.6 + L * 0.01
                    tilt = math.atan2(sag, L / 2) * (1 if seg == 0 else -1)
                    self.track("poles", self.box(mx, 7.95 - sag / 2, mz, L / 2 + 0.05, 0.03, 0.03, yaw, cable, False, "Street", 0.0, tilt))
        # covered / wrecked cars
        cars = 0
        for i in range(int(max(6, half * 0.22))):
            ang = rng.random() * math.tau
            rad = rng.uniform(half * 0.2, half * 0.9)
            cx, cz = math.cos(ang) * rad, math.sin(ang) * rad
            if not self.free_spot(cx, cz):
                continue
            self.prop("car", cx, 0.0, cz, rng.uniform(0, math.tau), rng.uniform(0.95, 1.05), rng.uniform(-0.04, 0.04), True)
            cars += 1
        # rubble heaps (broken slabs + rebar) and concrete barricades
        heaps = 0
        for i in range(int(max(8, half * 0.3))):
            ang = rng.random() * math.tau
            rad = rng.uniform(half * 0.1, half * 0.95)
            hx, hz = math.cos(ang) * rad, math.sin(ang) * rad
            if not self.free_spot(hx, hz):
                continue
            for k in range(rng.randint(4, 9)):
                ox, oz = rng.uniform(-1.4, 1.4) / LAYOUT, rng.uniform(-1.4, 1.4) / LAYOUT
                sz = rng.uniform(0.4, 1.3)
                self.track("rubble", self.box(hx + ox, sz * 0.18, hz + oz, sz, sz * 0.35, sz * rng.uniform(0.6, 1.2), rng.uniform(0, math.tau), concrete, k < 3, "Street",
                                              rng.uniform(-0.4, 0.4), rng.uniform(-0.4, 0.4)))
            for k in range(rng.randint(1, 3)):
                self.track("rubble", self.box(hx + rng.uniform(-1, 1) / LAYOUT, 0.4, hz + rng.uniform(-1, 1) / LAYOUT, 0.03, 0.03, rng.uniform(1.2, 2.4), rng.uniform(0, math.tau),
                                              rebar, False, "Street", rng.uniform(-0.6, 0.6), 0.0))
            if rng.random() < 0.4:
                self.prop("barrier", hx + 1.8 / LAYOUT, 0.0, hz, rng.uniform(0, math.tau), 1.0, 0.0, True)
            heaps += 1
        log("street furniture: %d poles, %d cars, %d rubble heaps" % (len(poles), cars, heaps))

    def snap_props(self):
        """ground-standing props whose pivot/bounds put them above the ground (floating trees / shrubs) drop down.
        A15.1: also sweep Props/Street/Ground/Trees folders for leftovers not tracked in ground_props."""
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        moved = 0

        def _ground_z(actor_or_group, bottom, cx, cy):
            ignore = actor_or_group if isinstance(actor_or_group, list) else [actor_or_group]
            hit = unreal.SystemLibrary.line_trace_single(
                world, unreal.Vector(cx, cy, bottom + 5.0), unreal.Vector(cx, cy, bottom - 3000.0),
                unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
            if isinstance(hit, tuple):
                hit = hit[-1]
            if hit is None:
                return None
            t = hit.to_tuple()
            if not t[0]:
                return None
            for item in t:
                if isinstance(item, unreal.Vector):
                    return item.z
            return t[5].z if len(t) > 5 else None

        for group in self.ground_props:
            try:
                bottom = min(a.get_actor_bounds(False)[0].z - a.get_actor_bounds(False)[1].z for a in group)
                c = group[0].get_actor_location()
                gz = _ground_z(group, bottom, c.x, c.y)
                if gz is None:
                    continue
                gap = bottom - gz
                if 8.0 < gap < 2500.0:
                    for a in group:
                        a.add_actor_world_offset(unreal.Vector(0, 0, -gap), False, False)
                    moved += 1
            except Exception as ex:  # noqa
                log("snap failed: %s" % ex)
                break

        # leftover folder sweep (rebuild maps without relying only on ground_props list)
        # only vegetation: Street/Props hold power-line crossbars, cables, wall lamps and signs that are
        # MEANT to hang in the air (a folder-wide sweep dropped them to the pavement)
        fix_folders = ("trees", "foliage")
        tracked = {id(a) for g in self.ground_props for a in g}
        extras = 0
        try:
            for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor) or []:
                if id(a) in tracked:
                    continue
                folder = str(a.get_folder_path() or "").lower()
                if not any(f in folder for f in fix_folders):
                    continue
                try:
                    origin, extent = a.get_actor_bounds(False)
                    if extent.z < 40.0 and max(extent.x, extent.y) > 1200.0 and origin.z < 120.0:
                        continue
                    bottom = origin.z - extent.z
                    c = a.get_actor_location()
                    gz = _ground_z(a, bottom, c.x, c.y)
                    if gz is None:
                        continue
                    gap = bottom - gz
                    if 8.0 < gap < 300.0:
                        a.add_actor_world_offset(unreal.Vector(0, 0, -gap), False, False)
                        extras += 1
                except Exception:
                    continue
        except Exception as ex:  # noqa
            log("snap folder sweep failed: %s" % ex)
        log("snapped %d floating props (+%d folder extras) to the ground" % (moved, extras))

    def light(self, x, y, z, color, intensity_cd, radius_m, shadows=False, folder="Lights"):
        a = eas.spawn_actor_from_class(unreal.PointLight, to_ue(x, y, z), unreal.Rotator(0, 0, 0))
        lc = a.get_component_by_class(unreal.PointLightComponent)
        lc.set_intensity_units(unreal.LightUnits.CANDELAS)
        lc.set_intensity(intensity_cd)
        lc.set_light_color(hex_color(color))
        lc.set_attenuation_radius(radius_m * CM)
        lc.set_cast_shadows(shadows)
        a.set_folder_path(folder)
        return a

    def blocker(self, x, z, w, d, rot, h=3.0):
        a = self.box(x, h / 2, z, sc(w), h, sc(d), rot, self.mats.color(0x000000), True, "Blockers")
        if a:
            a.set_actor_hidden_in_game(True)

    def build(self):
        ops = self.data["ops"]
        with unreal.ScopedSlowTask(len(ops), "COOMBIE: building %s" % self.data["name"]) as task:
            task.make_dialog(True)
            for i, o in enumerate(ops):
                task.enter_progress_frame(1)
                if i % 50 == 0 and task.should_cancel():
                    break
                try:
                    getattr(self, "op_" + o["t"])(o)
                except Exception as ex:  # noqa
                    log("op %s failed: %s" % (o["t"], ex))

    # ---- ops ----
    def op_ground(self, o):
        mat = self.mats.ground(o["base"], o["tile"], o.get("second"), o.get("tile2", o["tile"]), o.get("amount", 0.8), o.get("tint", 0xffffff))
        size = o["size"] * LAYOUT + OUTSKIRTS * 2 + 200
        self.box(0, -0.5, 0, size, 1.0, size, 0, mat, True, "Ground")

    def op_patch(self, o):
        self.patch_n += 1
        # Keep patches clearly above ground (Z=0) — old 0.6cm offsets caused heavy Z-fighting.
        # small cycling stagger only: the old ever-growing offset lifted late patches 40-50 cm off the
        # walkable ground (characters looked knee-deep in the street)
        y = 0.012 + (self.patch_n % 12) * 0.002
        self.track("patches", self.box(o["x"], y, o["z"], sc(o["w"]), 0.04, sc(o["d"]), o["rot"],
                                       self.mats.surf(o["tex"], o["tile"], o.get("tint", 0xffffff)), False, "Ground"))

    def op_dash(self, o):
        self.track("dashes", self.box(o["x"], 0.04, o["z"], 0.22, 0.02, 2.8, o["rot"],
                                      self.mats.color(0xd8d2b8, rough=0.9), False, "Ground"))

    def op_box(self, o):
        kind = o.get("kind", "")
        mat = self.mats.surf(o["tex"], o.get("tile", 3), o.get("tint", 0xffffff))
        a = self.box(o["x"], o["y"], o["z"], sc(o["w"]), o["h"], sc(o["d"]), o["rot"], mat, True, "Geo/" + kind, o.get("rx", 0.0), o.get("rz", 0.0))
        if kind in ("curb", "rail"):
            self.track(kind, a)

    def op_building(self, o):
        """Realistic shell: hollow walls + per-floor slab bands, framed glass windows with sills, balconies, AC units,
        a framed entrance (or a shuttered shop front), corner pilasters, drainpipes, roof parapet and roof clutter."""
        x, z, w, d, h, rot = o["x"], o["z"], o["w"], o["d"], o["h"], o["rot"]
        # facade palette: weathered Turkish/Balkan city plaster tones over concrete, natural brick stays brick
        _prng = random.Random(int((o["x"] * 977 + o["z"] * 613) * 10) & 0xffffff)
        wall_tint = o.get("tint", 0xffffff)
        if "brick" not in o["wall"]:
            wall_tint = _prng.choice([0xd9cfb8, 0xcdb79a, 0xc9a98d, 0xb9b3a6, 0xd6c2a8, 0xa9a196, 0xc4b08f, 0xbfc3c0])
        wall = self.mats.surf(o["wall"], o.get("wallTile", 3), wall_tint)
        base_tex = "concrete_wall_008" if "brick" in o["wall"] else "brick_wall_10"
        base = self.mats.surf(base_tex, 2.5, _prng.choice([0x7d7468, 0x8c8478, 0x6e6a64, 0x9a8f80]))
        grime = self.mats.color(0x1c1a17, rough=0.95)
        roof = self.mats.surf(o["roof"], o.get("roofTile", 4), o.get("roofTint", 0xffffff))
        trim = self.mats.color(0x8a8578, metal=0.0, rough=0.85)
        frame = self.mats.color(0x2b2d2f, metal=0.4, rough=0.5)
        metal = self.mats.color(0x5d6164, metal=0.75, rough=0.45)
        rust = self.mats.surf("rust_coarse_01", 2)
        dark = self.mats.color(0x0a0c10, metal=0.05, rough=0.92)
        ledge = self.mats.color(0x2a2e32, metal=0.35, rough=0.55)
        glass = self.mats.glass(False)
        lit = self.mats.glass(True)
        rng = random.Random(int((x * 131 + z * 71 + w * 7 + h * 3) * 100) & 0xffffff)
        W, D = sc(w), sc(d)
        t = min(0.4, max(0.22, min(W, D) * 0.06))
        c, s_ = math.cos(rot), math.sin(rot)

        def P(lx, lz):
            """building-local metres -> layout coords"""
            return x + (lx * c + lz * s_) / LAYOUT, z + (-lx * s_ + lz * c) / LAYOUT

        def B(lx, ly, lz, bw, bh, bd, mat, collide=False, group="windows"):
            px, pz = P(lx, lz)
            self.track(group, self.box(px, ly, pz, max(0.01, bw), max(0.01, bh), max(0.01, bd), rot, mat, collide, "Buildings"))

        floor_h = 3.1
        floors = max(1, int(h / floor_h + 0.2))
        # each face: (centre lx, lz, along-x?, outward sign, length)
        faces = [(0.0, D / 2, True, 1.0, W), (0.0, -D / 2, True, -1.0, W), (W / 2, 0.0, False, 1.0, D), (-W / 2, 0.0, False, -1.0, D)]
        shop = h < 9.5 and rng.random() < 0.45
        door_face = rng.randrange(4)
        door_w, door_h = 1.35, 2.35
        door_u = 0.0
        # door bay centre along the chosen face (same as facade loop: middle bay)
        _flen = faces[door_face][4]
        _bays = max(1, int((_flen - 1.0) / 3.0))
        _bay_w = (_flen - 1.0) / _bays
        door_u = -_flen / 2 + 0.5 + _bay_w * (_bays // 2 + 0.5)
        # A25.3: a back exit on the opposite wall (buildings are no longer one-door death traps)
        back_face = door_face ^ 1 if (min(W, D) > 5.5 and rng.random() < 0.75) else -1
        gaps = {door_face: door_u}
        if back_face >= 0:
            _blen = faces[back_face][4]
            _bb = max(1, int((_blen - 1.0) / 3.0))
            gaps[back_face] = -_blen / 2 + 0.5 + ((_blen - 1.0) / _bb) * (_bb // 2 + 0.5)

        # ---- shell (A15.2: cut a real door gap on door_face so the interior is enterable)
        for fi, (cx, cz, along_x, sign, length) in enumerate(faces):
            if along_x:
                wall_lz = cz - sign * (t / 2)
                if fi not in gaps:
                    B(0, h / 2, wall_lz, W, h, t, wall, True, "buildings")
                else:
                    gu = gaps[fi]
                    left = gu - door_w / 2
                    right = gu + door_w / 2
                    # left / right jambs
                    if left + length / 2 > 0.2:
                        lw = left - (-length / 2)
                        B((-length / 2 + left) / 2, h / 2, wall_lz, max(0.15, lw), h, t, wall, True, "buildings")
                    if length / 2 - right > 0.2:
                        rw = length / 2 - right
                        B((right + length / 2) / 2, h / 2, wall_lz, max(0.15, rw), h, t, wall, True, "buildings")
                    # lintel above the opening
                    lh = max(0.3, h - door_h)
                    B(gu, door_h + lh / 2, wall_lz, door_w + 0.08, lh, t, wall, True, "buildings")
            else:
                wall_lx = cx - sign * (t / 2)
                if fi not in gaps:
                    B(wall_lx, h / 2, 0, t, h, D - 2 * t, wall, True, "buildings")
                else:
                    gu = gaps[fi]
                    left = gu - door_w / 2
                    right = gu + door_w / 2
                    if left + length / 2 > 0.2:
                        lw = left - (-length / 2)
                        B(wall_lx, h / 2, (-length / 2 + left) / 2, t, h, max(0.15, lw), wall, True, "buildings")
                    if length / 2 - right > 0.2:
                        rw = length / 2 - right
                        B(wall_lx, h / 2, (right + length / 2) / 2, t, h, max(0.15, rw), wall, True, "buildings")
                    lh = max(0.3, h - door_h)
                    B(wall_lx, door_h + lh / 2, gu, t, lh, door_w + 0.08, wall, True, "buildings")

        B(0, 0.12, 0, max(0.2, W - 2.4 * t), 0.2, max(0.2, D - 2.4 * t), wall, True, "buildings")
        # plinth as a perimeter band (a solid 70 cm block over the whole footprint sealed the new doorway)
        _pd = 0.175 + t
        for fi, (cx, cz, along_x, sign, length) in enumerate(faces):
            run = (W if along_x else D) + 0.35
            segs = [(-run / 2, run / 2)]
            if fi in gaps:
                segs = [(-run / 2, gaps[fi] - door_w / 2), (gaps[fi] + door_w / 2, run / 2)]
            for a0, a1 in segs:
                if a1 - a0 < 0.1:
                    continue
                mid, ln = (a0 + a1) / 2, a1 - a0
                if along_x:
                    B(mid, 0.35, cz + sign * (0.175 - t) / 2, ln, 0.7, _pd, ledge, True, "buildings")
                else:
                    B(cx + sign * (0.175 - t) / 2, 0.35, mid, _pd, 0.7, ln, ledge, True, "buildings")
        for fi, (cx, cz, along_x, sign, length) in enumerate(faces):
            def F(u, out):
                """u along the face, out = metres outward from the wall surface"""
                if along_x:
                    return cx + u, cz + sign * out
                return cx + sign * out, cz + u

            def FP(u, y, out, pid, scale=1.0):
                """real facade prop on this face, facing outward; False if the model is not imported"""
                if not MODELS.get(PROPS[pid][0]):
                    return False
                lx, lz = F(u, out)
                wx, wz = P(lx, lz)
                nx, nz = (0.0, sign) if along_x else (sign, 0.0)
                self.prop(pid, wx, y, wz, rot + math.atan2(nx, nz), scale, 0.0, False, "Buildings", only=0)
                return True

            def FB(u, y, out, bw, bh, bd, mat, collide=False, group="windows"):
                lx, lz = F(u, out)
                if along_x:
                    B(lx, y, lz, bw, bh, bd, mat, collide, group)
                else:
                    B(lx, y, lz, bd, bh, bw, mat, collide, group)

            # slab bands at every floor line + cornice
            for fl in range(1, floors):
                FB(0, fl * floor_h, 0.06, length + 0.12, 0.22, 0.14, trim)
            FB(0, h - 0.15, 0.09, length + 0.2, 0.3, 0.2, trim)
            # corner pilasters
            for e in (-1, 1):
                FB(e * (length / 2 - 0.2), h / 2, 0.05, 0.42, h, 0.12, trim)
            # drainpipe on one corner
            if fi % 2 == 0:
                FB(length / 2 - 0.55, h / 2, 0.14, 0.1, h, 0.1, metal)

            # ground-floor cladding (stone/brick plinth storey) + soot band at the foot of the wall
            if not (shop and along_x):
                if fi in gaps:
                    _l, _r = gaps[fi] - door_w / 2 - 0.15, gaps[fi] + door_w / 2 + 0.15
                    for a0, a1 in ((-length / 2, _l), (_r, length / 2)):
                        if a1 - a0 > 0.2:
                            FB((a0 + a1) / 2, min(floor_h, h) * 0.5, 0.025, a1 - a0, min(floor_h, h) - 0.1, 0.04, base)
                else:
                    FB(0, min(floor_h, h) * 0.5, 0.025, length, min(floor_h, h) - 0.1, 0.04, base)
            # soot band - split round the doorways (A25.4: it ran straight across them at knee height)
            if fi in gaps:
                for a0, a1 in ((-length / 2, gaps[fi] - door_w / 2 - 0.1), (gaps[fi] + door_w / 2 + 0.1, length / 2)):
                    if a1 - a0 > 0.1:
                        FB((a0 + a1) / 2, 0.85, 0.05, a1 - a0, 0.3, 0.02, grime)
            else:
                FB(0, 0.85, 0.05, length + 0.02, 0.3, 0.02, grime)

            bays = max(1, int((length - 1.0) / 3.0))
            bay_w = (length - 1.0) / bays
            for fl in range(floors):
                y0 = fl * floor_h
                for bi in range(bays):
                    u = -length / 2 + 0.5 + bay_w * (bi + 0.5)
                    if fl == 0:
                        if fi == back_face and bi == bays // 2:
                            # back exit: plain frame round the cut, no leaf (always open)
                            FB(u - door_w / 2 - 0.06, door_h / 2, 0.05, 0.12, door_h + 0.1, 0.1, frame)
                            FB(u + door_w / 2 + 0.06, door_h / 2, 0.05, 0.12, door_h + 0.1, 0.1, frame)
                            FB(u, door_h + 0.07, 0.05, door_w + 0.3, 0.14, 0.1, frame)
                            continue
                        if fi == door_face and bi == bays // 2:
                            # A15.2/15.3: real hole already cut in shell — frame, canopy, step + hinged ACBDoor
                            FB(u - door_w / 2 - 0.06, door_h / 2, 0.05, 0.12, door_h + 0.1, 0.1, frame)
                            FB(u + door_w / 2 + 0.06, door_h / 2, 0.05, 0.12, door_h + 0.1, 0.1, frame)
                            FB(u, door_h + 0.07, 0.05, door_w + 0.3, 0.14, 0.1, frame)
                            FB(u, door_h + 0.4, 0.55, 2.0, 0.1, 1.1, metal)
                            FB(u, 0.08, 0.45, 1.8, 0.16, 0.9, ledge, False, "buildings")
                            FP(u, door_h + 0.6, 0.05, "wall_lamp")
                            if rng.random() < 0.5:
                                FP(u + 1.3, door_h + 0.75, 0.05, "sec_cam")
                            # hinge on the left jamb (looking outward); leaf swings on +right
                            hx, hz = F(u - door_w / 2, 0.02)
                            wx, wz = P(hx, hz)
                            nx, nz = (0.0, sign) if along_x else (sign, 0.0)
                            # outward in layout space, then UE axes
                            ox = nx * c + nz * s_
                            oz = -nx * s_ + nz * c
                            door_rot = unreal.MathLibrary.make_rot_from_xz(to_ue_dir(ox, 0.0, oz), to_ue_dir(0.0, 1.0, 0.0))
                            door_cls = unreal.load_class(None, "/Script/coombiebodycam.CBDoor")
                            if door_cls:
                                door = eas.spawn_actor_from_class(door_cls, to_ue(wx, 0.0, wz), door_rot)
                                if door:
                                    door.set_folder_path("Buildings/Doors")
                                    try:
                                        door.configure(door_w * CM, door_h * CM, rng.random() < 0.1)
                                    except Exception as ex:  # noqa
                                        log("door configure failed: %s" % ex)
                            continue
                        if shop and along_x:
                            # roll-down shutter shopfront with a sign band (real shutter model when imported)
                            if not FP(u, 0.0, 0.02, "shutter", max(0.8, (bay_w - 0.35) / 2.1)):
                                FB(u, 1.45, 0.04, bay_w - 0.35, 2.6, 0.05, rust if rng.random() < 0.4 else metal)
                                for k in range(6):
                                    FB(u, 0.35 + k * 0.42, 0.075, bay_w - 0.35, 0.04, 0.03, frame)
                            FB(u, 3.0, 0.1, bay_w - 0.1, 0.55, 0.12, self.mats.color(rng.choice([0x8a1c14, 0x1d3f6e, 0x2c5a2a, 0x9a7a10]), rough=0.6))
                            continue
                    if rng.random() < 0.08:
                        continue  # blank bay
                    wy = y0 + 1.55
                    ww, wh = min(1.5, bay_w - 0.6), 1.45
                    broken = rng.random() < 0.18
                    pane = dark if broken else (lit if rng.random() < 0.12 else glass)
                    # frame plate behind a slightly proud pane (reads as frame + reveal), mullion, protruding sill
                    FB(u, wy, 0.03, ww + 0.18, wh + 0.18, 0.06, frame)
                    FB(u, wy, 0.07, ww, wh, 0.02, pane)
                    FB(u, wy, 0.085, 0.05, wh, 0.03, frame)
                    FB(u, wy - wh / 2 - 0.06, 0.1, ww + 0.3, 0.08, 0.2, trim)
                    if fl > 0 and rng.random() < 0.22:
                        # balcony slab + railing
                        FB(u, y0 + 0.1, 0.55, ww + 0.9, 0.16, 1.1, trim, True, "buildings")
                        FB(u, y0 + 1.1, 1.08, ww + 0.9, 0.05, 0.05, metal)
                        for k in range(7):
                            FB(u - (ww + 0.9) / 2 + k * (ww + 0.9) / 6, y0 + 0.65, 1.08, 0.03, 0.9, 0.03, metal)
                        for e in (-1, 1):
                            FB(u + e * (ww + 0.9) / 2, y0 + 1.1, 0.55, 0.05, 0.05, 1.1, metal)
                    elif fl > 0 and rng.random() < 0.3:
                        # split AC unit under the sill (real outdoor unit when imported)
                        if not FP(u + 0.35, wy - wh / 2 - 0.95, 0.02, "ac_unit"):
                            FB(u + 0.35, wy - wh / 2 - 0.5, 0.2, 0.8, 0.55, 0.3, self.mats.color(0xd8d6cf, rough=0.6))
                            FB(u + 0.35, wy - wh / 2 - 0.5, 0.36, 0.5, 0.4, 0.02, frame)
                    elif rng.random() < 0.15:
                        # security bars
                        for k in range(5):
                            FB(u - ww / 2 + (k + 0.5) * ww / 5, wy, 0.09, 0.03, wh, 0.03, metal)

        self.building_interior(o, W, D, h, t, floors, floor_h, faces, gaps, door_w, P, B, rng, wall)

        # ---- roof: slab, parapet, stair hut, tanks, antennas, AC
        B(0, h + 0.06, 0, W + 0.05, 0.12, D + 0.05, roof)
        if floors >= 4 and W > 9 and D > 9 and rng.random() < 0.55:
            # set-back top storey (breaks the shoebox silhouette)
            sw, sd = W * rng.uniform(0.45, 0.65), D * rng.uniform(0.45, 0.65)
            sx, sz = rng.uniform(-(W - sw) / 2 + 1, (W - sw) / 2 - 1), rng.uniform(-(D - sd) / 2 + 1, (D - sd) / 2 - 1)
            B(sx, h + floor_h / 2, sz, sw, floor_h, sd, wall, True, "buildings")
            B(sx, h + floor_h + 0.08, sz, sw + 0.3, 0.16, sd + 0.3, trim)
            for e in (-1, 1):
                for k in range(max(1, int(sw / 3.2))):
                    ux = sx - sw / 2 + (k + 0.5) * sw / max(1, int(sw / 3.2))
                    B(ux, h + 1.55, sz + e * (sd / 2 + 0.03), 1.3, 1.4, 0.05, glass if rng.random() > 0.15 else lit)
        pt = 0.2
        for lx, lz, pw, pd in ((0, D / 2 - pt / 2, W, pt), (0, -D / 2 + pt / 2, W, pt), (W / 2 - pt / 2, 0, pt, D), (-W / 2 + pt / 2, 0, pt, D)):
            B(lx, h + 0.5, lz, pw, 0.9, pd, wall, True, "buildings")
            B(lx, h + 0.97, lz, pw + 0.06, 0.06, pd + 0.06, trim)
        if W > 6 and D > 6:
            hx, hz = rng.uniform(-W / 4, W / 4), rng.uniform(-D / 4, D / 4)
            B(hx, h + 1.25, hz, 2.6, 2.5, 2.4, wall, True, "buildings")
            B(hx, h + 2.55, hz, 2.8, 0.12, 2.6, roof)
            for k in range(rng.randint(1, 3)):
                tx, tz = rng.uniform(-W / 2 + 1.5, W / 2 - 1.5), rng.uniform(-D / 2 + 1.5, D / 2 - 1.5)
                if abs(tx - hx) < 2.2 and abs(tz - hz) < 2.2:
                    continue
                px, pz = P(tx, tz)
                # cylindrical water tank on a stand (cylinder is 1m tall, 1m wide at scale 1)
                self.track("windows", self.shape("cylinder", (px, h + 1.05, pz), (1.1, 1.3, 1.1), euler(0, 0, 0), self.mats.color(rng.choice([0x2a4a7a, 0xb8b4aa, 0x2a2a2a]), rough=0.5), False, "Buildings"))
                B(tx, h + 0.25, tz, 1.2, 0.3, 1.2, metal)
            for k in range(rng.randint(0, 2)):
                ax, az = rng.uniform(-W / 2 + 1, W / 2 - 1), rng.uniform(-D / 2 + 1, D / 2 - 1)
                B(ax, h + 0.45, az, 1.0, 0.7, 0.8, self.mats.color(0xc8c6be, rough=0.6))
            ax, az = rng.uniform(-W / 2 + 0.8, W / 2 - 0.8), rng.uniform(-D / 2 + 0.8, D / 2 - 0.8)
            B(ax, h + 2.2, az, 0.06, 4.2, 0.06, metal)
            B(ax, h + 3.6, az, 1.2, 0.04, 0.04, metal)
            if rng.random() < 0.5:
                px, pz = P(-ax * 0.5, -az * 0.5)
                self.track("windows", self.shape("sphere", (px, h + 0.75, pz), (0.9, 0.9, 0.25), euler(0.5, rot, 0), self.mats.color(0xdedede, rough=0.4), False, "Buildings"))

    def op_window(self, o):
        # The web layout's window list was placed for UN-scaled footprints; buildings are scaled by LAYOUT here, so
        # these recesses hung in mid-air beside the walls. op_building already frames real windows on every face.
        return
        # Soft dark recess instead of floating glass panes (merge-safe facade detail).
        x, z = o.get("x", 0.0), o.get("z", 0.0)
        y = o.get("y", 1.5)
        w = max(0.6, o.get("w", 1.2))
        h = max(0.7, o.get("h", 1.4))
        rot = o.get("rot", 0.0)
        dark = self.mats.color(0x07090c, metal=0.02, rough=0.95)
        self.track("buildings", self.box(x, y, z, w, h, 0.18, rot, dark, False, "Buildings"))

    def op_container(self, o):
        mat = self.mats.surf("container_side", 2.6, o["tint"], 0.8, 0.4)
        self.box(o["x"], o["y"], o["z"], 2.8, 2.95, 7.0, o["rot"], mat, True, "Containers")
        if o.get("open"):
            self.box(o["x"], o["y"], o["z"], 2.6, 2.75, 7.02, o["rot"], self.mats.surf("rust_coarse_01", 2), False, "Containers")

    def op_bag(self, o):
        s, sy = o.get("s", 1.0), o.get("sy", 1.0)
        if MODELS.get("cement_bag"):
            # real filled sack instead of a hessian-textured box
            self.prop("cementbag", o["x"], o["y"] - 0.12 * sy, o["z"], o["rot"] + math.pi / 2, 1.25 * s, o.get("rx", 0.0), False, "Sandbags")
            return
        a = self.shape("box", (o["x"], o["y"], o["z"]), (0.52 * s, 0.24 * sy, 0.82 * s), euler(o.get("rx", 0.0), o["rot"], o.get("rz", 0.0)),
                       self.mats.surf("hessian_230", 0.5, 0xa99c7c), False, "Sandbags")
        self.track("sandbags", a)

    def op_fence(self, o):
        x1, z1, x2, z2, h = o["x1"], o["z1"], o["x2"], o["z2"], o.get("h", 2.6)
        ln = math.hypot(x2 - x1, z2 - z1) * LAYOUT
        rot = math.atan2(x2 - x1, z2 - z1)
        self.track("fence", self.box((x1 + x2) / 2, h / 2, (z1 + z2) / 2, 0.03, h, ln, rot, self.mats.chainlink, True, "Fences"))
        n = int(math.ceil(ln / 3.0))
        post = self.mats.color(0x6b7075, metal=0.8, rough=0.45)
        for i in range(n + 1):
            k = i / float(max(n, 1))
            self.track("fence", self.shape("cylinder", (x1 + (x2 - x1) * k, (h + 0.1) / 2, z1 + (z2 - z1) * k), (0.1, h + 0.1, 0.1), euler(0, 0, 0), post, False, "Fences"))

    def real_height(self, pid):
        info = PROPS.get(pid)
        meshes = MODELS.get(info[0]) if info else None
        if not meshes:
            return 0.0
        return max(m.get_bounding_box().max.z for m in meshes) - min(m.get_bounding_box().min.z for m in meshes)

    def building_interior(self, o, W, D, h, t, floors, floor_h, faces, gaps, door_w, P, B, rng, wall):
        """A25.3: a real inside - storey slabs with a stairwell, a straight stair to every floor, one partition per
        floor with a doorway, furniture against the walls, a warm ceiling light on the ground floor.
        All in building-local metres (x along W, z along D, y up)."""
        ix0, ix1 = -W / 2 + t, W / 2 - t
        iz0, iz1 = -D / 2 + t, D / 2 - t
        if ix1 - ix0 < 2.5 or iz1 - iz0 < 2.5:
            return
        plaster = self.mats.color(rng.choice([0xbdb6a8, 0xa9a399, 0xc7bfae, 0x9fa3a0]), rough=0.92)
        floor_tex = "concrete_floor_worn_001" if "concrete_floor_worn_001" in self.mats.textures else o["wall"]
        floor_mat = self.mats.surf(floor_tex, 2.0, 0x8f877c)
        step_mat = self.mats.surf(floor_tex, 1.2, 0x6f675d)  # flat colour read as white plastic in the flashlight
        # door spots (local) - keep furniture and partitions out of them
        doors = []
        for fi, u in gaps.items():
            cx, cz, along_x, sign, length = faces[fi]
            doors.append((u, cz) if along_x else (cx, u))

        def near_door(lx, lz, r=2.0):
            return any((lx - dx) ** 2 + (lz - dz) ** 2 < r * r for dx, dz in doors)

        # ---- stairs: along the longer axis, hugging the side wall farthest from the front door
        along_x = (ix1 - ix0) >= (iz1 - iz0)
        long0, long1 = (ix0, ix1) if along_x else (iz0, iz1)
        cross0, cross1 = (iz0, iz1) if along_x else (ix0, ix1)
        # A26.5: 1.2 m landing at the foot. It was 0.4 m next to a full-length rail: nobody fitted in to start the 2nd flight
        foot = 1.3
        L = min(long1 - long0 - 1.2 - foot, 4.6)
        sw = 1.15
        stairs = floors > 1 and L >= 3.0 and (cross1 - cross0) >= 3.2
        fdx, fdz = doors[0]
        front_cross = fdz if along_x else fdx
        side = 1.0 if front_cross < (cross0 + cross1) / 2 else -1.0
        sc_ = (cross1 - sw / 2 - 0.02) if side > 0 else (cross0 + sw / 2 + 0.02)
        a0 = long0 + foot

        def LB(lng, y, crs, bl, bh, bc, mat, collide=True, group="buildings"):
            """box in (long, cross) coords"""
            if along_x:
                B(lng, y, crs, bl, bh, bc, mat, collide, group)
            else:
                B(crs, y, lng, bc, bh, bl, mat, collide, group)

        hole = (a0 - 0.1, a0 + L + 0.15, sc_ - sw / 2 - 0.05, sc_ + sw / 2 + 0.05) if stairs else None
        # partition: across the long axis, past the stair landing, doorway in the middle of the cross span
        part_at = a0 + L + 1.4 if stairs else (long0 + long1) / 2
        has_part = (long1 - part_at) > 2.6 and (part_at - long0) > 2.6 and (cross1 - cross0) > 3.0
        n_up = floors if stairs else 1
        for fl in range(n_up):
            y0 = fl * floor_h
            if fl > 0:
                # slab under this storey with the stairwell cut out (up to four rectangles round the hole)
                ys = y0 - 0.12
                if hole:
                    h0, h1, c0, c1 = hole
                    rects = [(long0, h0, cross0, cross1), (h1, long1, cross0, cross1), (h0, h1, cross0, c0), (h0, h1, c1, cross1)]
                else:
                    rects = [(long0, long1, cross0, cross1)]
                for r0, r1, q0, q1 in rects:
                    if r1 - r0 > 0.05 and q1 - q0 > 0.05:
                        LB((r0 + r1) / 2, ys, (q0 + q1) / 2, r1 - r0, 0.24, q1 - q0, floor_mat)
                # stairwell guard rail on the open long side
                if hole:
                    LB((hole[0] + hole[1]) / 2, y0 + 0.5, hole[2] if side > 0 else hole[3], hole[1] - hole[0], 1.0, 0.06, self.mats.color(0x3a3d40, metal=0.6, rough=0.5))
            if stairs and fl < floors - 1:
                n = 14
                rise = floor_h / n
                run = L / n
                for i in range(n):
                    top = y0 + (i + 1) * rise
                    # A26.5: upper flights are open (thin treads). Solid ones started right above the flight below
                    # and left 0-1 m of head room on it, so nobody got past the first storey of a 3+ floor building
                    bh = (i + 1) * rise if fl == 0 else min((i + 1) * rise, rise + 0.1)
                    LB(a0 + (i + 0.5) * run, y0 + (i + 1) * rise - bh / 2, sc_, run + 0.01, bh, sw, step_mat)
            # partition with a doorway (ground floor only if the front door is not right there)
            if has_part:
                gap_c = (cross0 + cross1) / 2
                for q0, q1 in ((cross0, gap_c - 0.6), (gap_c + 0.6, cross1)):
                    if q1 - q0 > 0.2:
                        LB(part_at, y0 + floor_h / 2, (q0 + q1) / 2, 0.14, floor_h - 0.2, q1 - q0, plaster)
                LB(part_at, y0 + floor_h - 0.35, gap_c, 0.14, 0.5, 1.2, plaster)
            # furniture against the walls, clear of doors, stairs and the partition doorway
            pool = ["shelves", "cabinet", "desk", "bed", "cardboard", "crate", "toolchest", "rack", "plastic_box",
                    "storagecart", "trashbag", "foodcans", "milcrate", "wheelchair", "medbox"]
            placed = 0
            for _try in range(18):
                if placed >= rng.randint(3, 6):
                    break
                wall_side = rng.randrange(4)
                if wall_side < 2:
                    lx = rng.uniform(ix0 + 0.7, ix1 - 0.7)
                    lz = (iz0 + 0.55) if wall_side == 0 else (iz1 - 0.55)
                    yaw = 0.0 if wall_side == 0 else math.pi
                else:
                    lz = rng.uniform(iz0 + 0.7, iz1 - 0.7)
                    lx = (ix0 + 0.55) if wall_side == 2 else (ix1 - 0.55)
                    yaw = math.pi / 2 if wall_side == 2 else -math.pi / 2
                lng, crs = (lx, lz) if along_x else (lz, lx)
                if near_door(lx, lz):
                    continue
                # the way from the room to the stair foot stays clear too (1 of 17 landings was blocked by a cabinet)
                if hole and hole[0] - 1.4 < lng < hole[0] + 0.4 and hole[2] - 1.6 < crs < hole[3] + 1.6:
                    continue
                if hole and hole[0] - 1.3 < lng < hole[1] + 0.6 and hole[2] - 0.6 < crs < hole[3] + 0.6:
                    continue
                if has_part and abs(lng - part_at) < 0.9:
                    continue
                pid = rng.choice(pool)
                if not PROPS.get(pid) or not MODELS.get(PROPS[pid][0]):
                    continue
                wx, wz = P(lx, lz)
                self.prop(pid, wx, y0 + 0.22, wz, o["rot"] + yaw, 1.0, 0.0, True, "Interiors")
                placed += 1
        if not stairs and floors > 1:
            # no room for a stair: the upper storeys are closed off by a ceiling instead of a 10 m empty hall
            LB((long0 + long1) / 2, floor_h - 0.12, (cross0 + cross1) / 2, long1 - long0, 0.24, cross1 - cross0, floor_mat)
        # warm ceiling lights (no shadows: hundreds of these across a city); the windows are facade plates only
        for fl in range(n_up):
            if rng.random() > (0.8 if fl == 0 else 0.55):
                continue
            try:
                lx, lz = (ix0 + ix1) / 2, (iz0 + iz1) / 2
                wx, wz = P(lx, lz)
                la = eas.spawn_actor_from_class(unreal.PointLight, to_ue(wx, fl * floor_h + min(h, floor_h) - 0.4, wz))
                if la:
                    lc = la.get_component_by_class(unreal.PointLightComponent)
                    lc.set_editor_property("intensity", rng.uniform(900.0, 2200.0))
                    lc.set_editor_property("attenuation_radius", 650.0)
                    lc.set_editor_property("light_color", unreal.Color(255, 196, 140, 255))
                    lc.set_editor_property("cast_shadows", False)
                    la.set_folder_path("Interiors/Lights")
            except Exception as ex:  # noqa
                log("interior light failed: %s" % ex)

    def op_tree(self, o):
        """Real Poly Haven pine / fir scaled to the web tree height; the primitive cone tree is the fallback."""
        x, z, h, rot = o["x"], o["z"], o["h"], o["rot"]
        pid = "fir" if (o.get("snow") or int(abs(x * 13 + z * 7)) % 3 == 0) else "pine"
        if (o.get("snow") or self.data.get("id") == "snow") and FROST["trees"]:
            pid = FROST["trees"][int(abs(x * 13 + z * 7)) % len(FROST["trees"])]
        mh = self.real_height(pid)
        if mh > 1.0:
            self.prop(pid, x, 0.0, z, rot, (h * CM) / (mh * WORLD), 0.0, True, "Trees")
            return
        self.op_tree_primitive(o)

    def op_tree_primitive(self, o):
        """Pine: slim trunk, 6 overlapping dark tiers that start low, slight random lean so rows don't repeat."""
        x, z, h, rot = o["x"], o["z"], o["h"], o["rot"]
        rng = random.Random(int((x * 73.1 + z * 19.7) * 10))
        bark = self.mats.surf("dark_wooden_planks", 1.0, 0x4a3b30)
        leaves = self.mats.surf("forest_leaves_02", 0.8, 0xb8c4c0 if o.get("snow") else 0x24361f)
        tr = 0.13 * (1 + h * 0.03)
        lean = rng.uniform(-0.05, 0.05)
        self.track("trees", self.shape("cylinder", (x, h * 0.5, z), (tr * 2, h, tr * 2), euler(lean, rot, 0), bark, True, "Trees"))
        tiers = 6
        for k in range(tiers):
            f = k / float(tiers - 1)
            r0 = h * (0.26 - 0.2 * f) * rng.uniform(0.9, 1.1)
            ch = h * (0.3 - 0.12 * f)
            y0 = h * (0.18 + 0.66 * f)
            self.track("trees", self.shape("cone", (x, y0 + ch / 2, z), (r0 * 2, ch, r0 * 2), euler(lean, rot + k * 1.1, 0), leaves, False, "Trees"))

    def op_prop(self, o):
        if o["id"].startswith("barrel") and o.get("y", 0.0) < 0.1 and abs(o.get("tilt", 0.0)) < 0.01 and self.rng.random() < EXTRA_BARREL_CHANCE:
            return self.explosive(o["x"], o["z"], o["rot"])
        self.prop(o["id"], o["x"], o.get("y", 0.0), o["z"], o["rot"], o.get("scale", 1.0), o.get("tilt", 0.0), bool(o.get("collide", 1)))

    def op_explosive(self, o):
        self.explosive(o["x"], o["z"], o.get("rot", 0.0))

    def explosive(self, x, z, rot):
        cls = unreal.load_class(None, "/Script/coombiebodycam.CBExplosive")
        if cls is None:
            return self.prop("barrel", x, 0.0, z, rot, 1.0, 0.0, True, "Props/Explosive")
        loc = to_ue(x, 0.0, z)
        mesh = BARREL_MESH[0]
        if mesh is not None:
            loc.z -= mesh.get_bounding_box().min.z
        else:
            loc.z += 44.0
        a = eas.spawn_actor_from_class(cls, loc, unreal.Rotator(0, 0, math.degrees(rot)))
        if a:
            a.set_folder_path("Props/Explosive")

    def op_lamp(self, o):
        # A12.5: real street lamp mesh + brighter pool so night is readable without the flashlight
        real = bool(o.get("real"))
        cd = 420.0 if real else 180.0
        radius = 20.0 if real else 14.0
        self.light(o["x"], 4.5, o["z"], o.get("color", 0xffc98a), cd, radius, shadows=real)
        if MODELS.get("lamp"):
            try:
                self.prop("lamp", o["x"], 0.0, o["z"], o.get("rot", 0.0), 1.0, 0.0, True, "Props/Lamp")
            except Exception as ex:  # noqa
                log("lamp prop failed: %s" % ex)

    def op_fire(self, o):
        # fire always glows at night (A12.5)
        self.light(o["x"], 1.8, o["z"], 0xff7a2a, 220.0 if o.get("light", True) else 120.0, 14.0)
        if MODELS.get("stone_fire_pit"):
            # a real fire pit (the burning itself is runtime VFX), not a glowing ball
            self.prop("firepit", o["x"], 0.0, o["z"], 0.0, 1.0, 0.0, True, "Props/Fire")
            return
        self.shape("sphere", (o["x"], 1.15, o["z"]), (0.5, 0.25, 0.5), euler(0, 0, 0), self.mats.color(0x220800, 0xff6a20, 3.0), False, "Props/Fire")

    def op_light(self, o):
        self.light(o["x"], o["y"], o["z"], o["color"], 45.0 * o.get("intensity", 8), o.get("range", 16) * 1.35)

    def op_water(self, o):
        self.box(o["x"], 0.05, o["z"], sc(o["w"]), 0.02, sc(o["d"]), o["rot"], self.mats.color(0x1d3a44, 0x06141a, 0.4, 0.55, 0.08), False, "Water")

    def op_lava(self, o):
        self.box(o["x"], 0.06, o["z"], sc(o["w"]), 0.02, sc(o["d"]), o["rot"], self.mats.lava, False, "Lava")

    def op_blocker(self, o):
        self.blocker(o["x"], o["z"], o["w"], o["d"], o["rot"], o.get("h", 3.0))

    def op_mesh(self, o):
        mat = self.mats.color(o.get("color", 0x888888), o.get("emissive", 0), o.get("ei", 0), o.get("metal", 0), o.get("rough", 0.7))
        # some web set-piece cylinders carry sy = null (24 in lunapark): use the radius so they still build
        sx_, sz_ = o.get("sx") or 1.0, o.get("sz") or o.get("sx") or 1.0
        sy_ = o.get("sy") if o.get("sy") is not None else max(sx_, sz_)
        a = self.shape(o["shape"], (o["px"], o["py"], o["pz"]), (sx_, sy_, sz_),
                       quat_matrix(o["qx"], o["qy"], o["qz"], o["qw"]), mat, False, "SetPieces")
        self.track("setpieces", a)

    # ---- lighting / atmosphere ----
    def atmosphere(self, hdris):
        L = self.data["lighting"]
        sun_col, sun_int = L["sun"]
        sd = L["sunDir"]
        dirv = to_ue_dir(-sd[0], -sd[1], -sd[2])
        sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 3000), unreal.MathLibrary.make_rot_from_x(dirv))
        sc = sun.get_component_by_class(unreal.DirectionalLightComponent)
        sc.set_intensity(0.9 * sun_int)
        sc.set_light_color(hex_color(sun_col))
        for k, v in (("forward_shading_priority", 1), ("atmosphere_sun_light", True)):
            try:
                sc.set_editor_property(k, v)
            except Exception:  # noqa
                pass
        sun.set_folder_path("Lights")

        # No second DirectionalLight — it always fights the sun for ForwardShadingPriority / atmosphere.
        # Fill comes from HDRI / SkyLight + SkyAtmosphere instead.
        _ = (L.get("rim"),)

        atmo = eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
        if atmo:
            atmo.set_folder_path("Lights")

        hemi = L["hemi"]
        sky_cube = hdris.get("rogland_moonlit_night_4k") or (list(hdris.values())[0] if hdris else None)
        backdrop = unreal.load_asset("/HDRIBackdrop/HDRIBackdrop")
        if sky_cube and backdrop:
            bd = eas.spawn_actor_from_object(backdrop, unreal.Vector(0, 0, -400), unreal.Rotator(0, 0, 0))
            for prop, val in (("Cubemap", sky_cube), ("Intensity", 0.35 * hemi[2]), ("Size", float((self.data["half"] * LAYOUT + OUTSKIRTS) * 2 + 600))):
                try:
                    bd.set_editor_property(prop, val)
                except Exception:  # noqa
                    pass
            bd.set_folder_path("Lights")
        sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 600), unreal.Rotator(0, 0, 0))
        slc = sky.get_component_by_class(unreal.SkyLightComponent)
        if sky_cube:
            try:
                slc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
                slc.set_editor_property("cubemap", sky_cube)
            except Exception:  # noqa
                pass
        slc.set_intensity(max(0.8, 0.55 * hemi[2]))
        try:
            slc.set_editor_property("real_time_capture", True)
            slc.set_mobility(unreal.ComponentMobility.MOVABLE)
        except Exception:  # noqa
            pass
        sky.set_folder_path("Lights")

        fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        # Keep atmosphere, but avoid the muddy volumetric wash that hides wall/window detail.
        fc.set_fog_density(min(0.022, L["fogDensity"] * 0.7))
        fc.set_fog_height_falloff(0.35)
        fc.set_volumetric_fog(False)
        fc.set_fog_inscattering_color(srgb_to_linear(hex_color(L["fog"])))
        try:
            fc.set_fog_max_opacity(0.8)
        except Exception:  # noqa
            pass
        fog.set_folder_path("Lights")

        ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        ppv.set_editor_property("unbound", True)
        st = ppv.get_editor_property("settings")
        for k, val in (("auto_exposure_min_brightness", -1.5), ("auto_exposure_max_brightness", 4.0),
                       ("auto_exposure_bias", math.log(max(0.35, min(1.1, L.get("exposure", 1.3))), 2))):
            st.set_editor_property("override_" + k, True)
            st.set_editor_property(k, val)
        ppv.set_editor_property("settings", st)
        ppv.set_folder_path("Lights")

    def outskirts(self):
        """Filler ring around the playable square so the map no longer ends in a void, closed by a wall."""
        half = self.data["half"]
        inner = half * LAYOUT
        outer = inner + OUTSKIRTS
        mid = self.data["id"]
        rng = random.Random(1000 + int(self.data.get("seed", 7)))
        snow = mid in ("snow",)
        dry = mid in ("desert", "canyon", "highway", "volcano")
        rock = self.mats.surf("rock_wall_08" if "rock_wall_08" in self.mats.textures else next(iter(self.mats.textures)), 4)
        ruin = self.mats.surf(next((b["wall"] for b in self.data["ops"] if b["t"] == "building"), next(iter(self.mats.textures))), 3)
        n = int(outer * 4 / 6.0)
        for i in range(n):
            # walk the ring; jitter inside the band
            side = i % 4
            t = rng.uniform(-outer, outer)
            band = rng.uniform(inner + 3.0, outer - 4.0)
            x, z = [(t, band), (t, -band), (band, t), (-band, t)][side]
            x, z = x / LAYOUT, z / LAYOUT  # to_ue scales again
            r = rng.random()
            try:
                if r < 0.45 and not dry:
                    self.op_tree({"x": x, "z": z, "h": rng.uniform(7, 14), "rot": rng.uniform(0, 6.28), "snow": snow})
                elif r < 0.7:
                    self.prop("rock" if rng.random() < 0.6 else "rock_small", x, 0.0, z, rng.uniform(0, 6.28), rng.uniform(0.7, 1.6), 0.0, True, "Outskirts")
                elif r < 0.82:
                    w, d, h = rng.uniform(6, 14), rng.uniform(6, 12), rng.uniform(3, 9)
                    self.box(x, h / 2, z, w, h, d, rng.uniform(0, 6.28), ruin, True, "Outskirts")
                elif r < 0.92:
                    self.prop(rng.choice(["car", "barrier", "deadtree", "log", "shrub"]), x, 0.0, z, rng.uniform(0, 6.28), 1.0, 0.0, True, "Outskirts")
                elif snow and FROST["cliffs"]:
                    self.prop(rng.choice(FROST["cliffs"]), x, 0.0, z, rng.uniform(0, 6.28), rng.uniform(0.7, 1.2), 0.0, True, "Outskirts")
                else:
                    h = rng.uniform(4, 12)
                    self.box(x, h / 2 - 0.5, z, rng.uniform(8, 18), h, rng.uniform(8, 18), rng.uniform(0, 6.28), rock, True, "Outskirts")
                if snow and FROST["cover"] and rng.random() < 0.5:
                    # snowy bushes / ferns between the outskirts pieces
                    self.prop(rng.choice(FROST["cover"]), x + rng.uniform(-3, 3), 0.0, z + rng.uniform(-3, 3), rng.uniform(0, 6.28), rng.uniform(0.8, 1.3), 0.0, False, "Outskirts")
            except Exception as ex:  # noqa
                log("outskirts item failed: %s" % ex)
        # invisible boundary (12 m tall) on the outer edge
        e = outer / LAYOUT
        L2 = outer * 2 / LAYOUT
        for (bx, bz, bw, bd) in ((0, e, L2, 1.0), (0, -e, L2, 1.0), (e, 0, 1.0, L2), (-e, 0, 1.0, L2)):
            a = self.shape("box", (bx, 6.0, bz), (bw * LAYOUT, 12.0, bd * LAYOUT), euler(0, 0, 0), self.mats.color(0x000000), True, "Blockers")
            if a:
                a.set_actor_hidden_in_game(True)

    def weather(self):
        kind = self.data.get("weather", "none") or "none"
        if kind == "none":
            return
        cls = unreal.load_class(None, "/Script/coombiebodycam.CBWeather")
        if cls is None:
            return
        a = eas.spawn_actor_from_class(cls, unreal.Vector(0, 0, 300), unreal.Rotator(0, 0, 0))
        if a:
            a.set_editor_property("Kind", kind)
            a.set_folder_path("Gameplay")

    def gameplay(self):
        an = self.data["anchors"]
        sx, sz = an["spawn"]
        ps = eas.spawn_actor_from_class(unreal.PlayerStart, to_ue(sx, 1.2, sz), unreal.Rotator(0, 0, 0))
        ps.set_folder_path("Gameplay")
        for name in ("core", "evac", "boss"):
            p = an[name]
            tp = eas.spawn_actor_from_class(unreal.TargetPoint, to_ue(p[0], 0.5, p[1]), unreal.Rotator(0, 0, 0))
            tp.set_actor_label("Anchor_" + name)
            tp.set_editor_property("tags", ["cb_" + name])
            tp.set_folder_path("Gameplay")
        for kind in ("pickups", "rescues"):
            for i, p in enumerate(an[kind]):
                tp = eas.spawn_actor_from_class(unreal.TargetPoint, to_ue(p[0], 0.5, p[1]), unreal.Rotator(0, 0, 0))
                tp.set_actor_label("Anchor_%s_%d" % (kind, i))
                tp.set_editor_property("tags", ["cb_" + kind[:-1]])
                tp.set_folder_path("Gameplay")
        # nav mesh bounds through the actor factory (gives it a real brush) -> zombies path around everything
        half = (self.data["half"] * LAYOUT + OUTSKIRTS) + 10
        try:
            nav = eas.spawn_actor_from_object(unreal.NavMeshBoundsVolume.static_class(), unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
            if nav:
                nav.set_actor_scale3d(unreal.Vector(half, half, 12.0))
                nav.set_folder_path("Gameplay")
        except Exception as ex:  # noqa
            log("nav bounds not placed (%s) - zombies use trail steering" % ex)

    def merge_groups(self):
        sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        # Every build merges into a FRESH folder. Merging into the previous build's package names left some
        # chunks pointing at stale meshes from an older layout (buildings hovering, walls missing).
        import time
        gen_root = "%s/Maps/Generated/%s" % (ROOT, self.data["id"])
        stamp = "b%d" % int(time.time())
        self.gen_dir = "%s/%s" % (gen_root, stamp)
        for group, actors in self.bucket.items():
            actors = [a for a in actors if a is not None]
            if len(actors) < 8:
                continue
            for ci in range(0, len(actors), 600):
                chunk = actors[ci:ci + 600]
                opts = unreal.MergeStaticMeshActorsOptions()
                opts.set_editor_property("base_package_name", "%s/SM_%s_%d" % (self.gen_dir, safe_name(group), ci // 600))
                opts.set_editor_property("destroy_source_actors", True)
                opts.set_editor_property("spawn_merged_actor", True)
                opts.set_editor_property("new_actor_label", "Merged_%s_%d" % (group, ci // 600))
                try:
                    # keep every source box's own simple collision inside the merged mesh (walls stay walls)
                    mms = opts.get_editor_property("mesh_merging_settings")
                    mms.set_editor_property("merge_physics_data", True)
                    opts.set_editor_property("mesh_merging_settings", mms)
                except Exception as ex:  # noqa
                    log("merge_physics_data unavailable: %s" % ex)
                try:
                    merged = sms.merge_static_mesh_actors(chunk, opts)
                    if isinstance(merged, tuple):
                        merged = merged[-1]
                    if merged and not isinstance(merged, bool):
                        merged.set_folder_path("Merged")
                        if group in ("windows", "dashes", "patches", "setpieces", "sandbags"):
                            # A25.4: component NoCollision alone did not stick - strip the mesh collision too
                            merged.static_mesh_component.set_collision_profile_name("NoCollision")
                            merged.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
                            dm = merged.static_mesh_component.static_mesh
                            if dm:
                                try:
                                    sms.remove_collisions(dm)
                                    dbs = dm.get_editor_property("body_setup")
                                    if dbs:
                                        dbs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
                                    eal.save_loaded_asset(dm)
                                except Exception as dex:  # noqa
                                    log("decor collision strip failed: %s" % dex)
                        else:
                            # A15.5: merged buildings/geo must block pawns. NEVER one hull for the whole chunk:
                            # a single NDOP26/BOX around a 600-actor city chunk sealed the map (spawn failed).
                            mesh = merged.static_mesh_component.static_mesh
                            if mesh:
                                use_exact_collision(mesh)
                            merged.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
                        # Nanite on merged shells/props cuts VSM non-Nanite overflow on dense cities
                        # A25.5: NOT on buildings / parapets - a Nanite mesh collides with its simplified fallback,
                        # which swallowed the low stair steps and closed the interior doorways
                        if group in ("windows", "trees", "fence", "curb", "rail"):
                            mesh = merged.static_mesh_component.static_mesh
                            if mesh:
                                try:
                                    ns = mesh.get_editor_property("nanite_settings")
                                    ns.set_editor_property("enabled", True)
                                    mesh.set_editor_property("nanite_settings", ns)
                                    eal.save_loaded_asset(mesh)
                                except Exception as nex:  # noqa
                                    log("nanite %s failed: %s" % (group, nex))
                except Exception as ex:  # noqa
                    log("merge %s failed: %s" % (group, ex))


def build_map(mats, data, hdris):
    name = data["id"].capitalize()
    path = "%s/Maps/L_%s" % (ROOT, name)
    if eal.does_asset_exist(path) and not REBUILD_MAPS:
        log("skip existing " + path)
        return
    # The editor usually has this very map open (it is the startup map). Deleting/recreating an OPEN level fails
    # quietly: the build then lands in an unsaved /Temp level while its merged meshes overwrite the ones the old
    # map still uses -> walls vanish, chunks hover. Step onto a throw-away level first and verify every step.
    import time as _t
    les.new_level("/Temp/CB_Scratch_%d" % int(_t.time()))
    if eal.does_asset_exist(path):
        if not eal.delete_asset(path):
            raise RuntimeError("could not delete %s (still open/referenced) - map NOT rebuilt" % path)
    if not les.new_level(path):
        raise RuntimeError("could not create %s - map NOT rebuilt" % path)
    lvl = Level(mats, data)
    lvl.build()
    lvl.densify_street_props()
    lvl.street_furniture()
    lvl.outskirts()
    lvl.snap_props()
    lvl.atmosphere(hdris)
    lvl.gameplay()
    lvl.weather()
    lvl.merge_groups()
    if not les.save_current_level():
        raise RuntimeError("saving %s failed" % path)
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    log("saved level %s" % (w.get_path_name() if w else "?"))
    # stale merged meshes from earlier builds stay on disk (force-deleting them while the editor still holds
    # the old level crashed UE); they are unreferenced and can be removed by hand from Generated/<map>/
    log("built %s (%s)" % (path, data["name"]))


def set_default_map(map_id):
    ini = os.path.join(PROJECT, "Config", "DefaultEngine.ini")
    text = open(ini, encoding="utf-8").read()
    n = map_id.capitalize()
    obj = "%s/Maps/L_%s.L_%s" % (ROOT, n, n)
    for key in ("EditorStartupMap", "GameDefaultMap"):
        if re.search(r"^%s=.*$" % key, text, flags=re.M):
            text = re.sub(r"^%s=.*$" % key, "%s=%s" % (key, obj), text, flags=re.M)
        else:
            text = text.replace("[/Script/EngineSettings.GameMapsSettings]", "[/Script/EngineSettings.GameMapsSettings]\n%s=%s" % (key, obj), 1)
    open(ini, "w", encoding="utf-8").write(text)


def main():
    global MODELS
    textures = import_textures()
    mats = Mats(textures)
    MODELS = import_models()
    load_frostscape()
    calibrate_axes()
    hdris = import_hdris()
    zombies = import_mixamo()
    body = import_body()
    import_sfx()
    import_operators()
    fix_operator_materials()
    import_ui()
    build_vfx_materials()
    import_weapons()
    import_sketchfab()
    write_game_config(MODELS, zombies, body)

    files = sorted(f for f in os.listdir(MAPS_JSON) if f.endswith(".json") and f != "index.json")
    for f in files:
        mid = f[:-5]
        if ONLY_MAPS and mid not in ONLY_MAPS:
            continue
        data = json.load(open(os.path.join(MAPS_JSON, f), encoding="utf-8"))
        build_map(mats, data, hdris)
    set_default_map(DEFAULT_MAP)
    les.load_level("%s/Maps/L_%s" % (ROOT, DEFAULT_MAP.capitalize()))
    log("DONE. 20 maps in /Game/CB/Maps. Press Play: the lobby opens on %s." % DEFAULT_MAP)


main()
