"""ZombieGen: one zombie = spec (specs.py) -> mesh parts, 4K atlas (colour+alpha, normal, AO/rough/cloth/glow). See README.md"""
import ctypes
import os
import sys
import zlib
import cv2
import numpy as np
import mh
from specs import SPECS
from operators import OPS
SPECS = {**SPECS, **OPS}

LIB = ctypes.CDLL(os.environ.get("ZN_SO", "/home/claude/zw/zn.so"))
F, I, U = ctypes.c_float, ctypes.c_int, ctypes.c_uint32
fp = lambda a: a.ctypes.data_as(ctypes.c_void_p)
N4 = int(os.environ.get("ZSIZE", "4096"))
K = N4 / 4096.0
# tiles of the atlas in 4096 pixels: x, y, w, h
TILE = {"body": (0, 0, 2048, 2048), "face": (2048, 0, 1024, 1365), "hair": (3072, 0, 1024, 1024), "teeth": (3072, 1024, 512, 512), "eyes": (3584, 1024, 512, 512),
        "shoes": (2048, 1365, 1024, 683), "extra": (3072, 1536, 1024, 512), "top": (0, 2048, 2048, 2048), "low": (2048, 2048, 2048, 2048)}
FACE_UV = (0.785, 0.360, 0.215, 0.2866)      # part of the skin texture that gets its own tile (v from the top)


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * (t[..., None] if np.ndim(t) == np.ndim(a) - 1 else t)


class Noise:
    def __init__(self, p, seed):
        self.p, self.seed = np.ascontiguousarray(p, np.float32), seed

    def fbm(self, f, octv=4, k=0, mode=0, fy=None):
        o = np.empty(len(self.p), np.float32)
        LIB.fbm(fp(self.p), I(len(self.p)), F(f), F(fy or f), F(f), I(octv), U(self.seed + 977 * k), I(mode), fp(o))
        return o

    def cell(self, f, k=0):
        a, b, c = (np.empty(len(self.p), np.float32) for _ in range(3))
        LIB.worley(fp(self.p), I(len(self.p)), F(f), U(self.seed + 977 * k), fp(a), fp(b), fp(c))
        return a, b, c


def srgb(c):
    return np.array(c, np.float32)


class Part:
    def __init__(self, name, kind, tile, v, vt, tv, tt, w, tex=None):
        self.name, self.kind, self.tile, self.v, self.vt, self.tv, self.tt, self.w, self.tex = name, kind, tile, v, vt, tv, tt, w, tex or {}


def auv(tile, uv):
    """0..1 uv (v up) -> atlas pixels (y down)"""
    x, y, w, h = TILE[tile]
    return np.stack([x + uv[:, 0] * w, y + (1 - uv[:, 1]) * h], 1) * K


def bulge(b, spec, rng):
    """wound dents, boils, bloating: moves the body vertices (and everything fitted to them)"""


def build(key):
    sp = dict(SPECS[key])
    if "src" in sp:
        import ext
        return ext.build(key)
    seed = zlib.crc32(key.encode()) & 0x7fffffff
    rng = np.random.default_rng(seed)
    b = mh.Body(sp.get("gender", 1), old=sp.get("old", 0), muscle=sp.get("muscle", .45), weight=sp.get("weight", .4), height=sp.get("height", .5), race=sp.get("race", "caucasian"), extra=face_targets(sp, rng))
    if b.missing:
        print("  missing targets", b.missing[:4])
    names, bw = mh.weights()
    heads = mh.rig_heads(b)
    J = lambda n: heads["mixamorig:" + n][0]
    lm = landmarks(b, J)
    wounds = [(lm[n] + np.array(o, float), r, d) for n, o, r, d in sp.get("wounds", [])]
    nrm = mh.normals(b.v, mh.tris(b.faces)[0])
    body_f = [f for f, g in zip(b.faces, b.group) if g == "body"]
    # dents where flesh is missing
    P0 = b.v.copy()
    ns = Noise(b.v, seed)
    jag = ns.fbm(.35, 3, 5)
    for c, r, d in wounds:
        q = np.linalg.norm(P0 - c, axis=1) / r + jag * .5
        b.v[:13380] -= (nrm * (d * (1 - ss(.35, 1.0, q)))[:, None])[:13380]
    for amount, f, sz in sp.get("boils", []):
        f1, _, cid = ns.cell(f, 9)
        m = (cid > 1 - amount) & (np.arange(len(b.v)) < 13380)
        b.v += nrm * (sz * np.sqrt(np.clip(1 - (f1 / .5) ** 2, 0, 1)) * m)[:, None]
    clothes = []
    for slot in ("top", "low", "shoes", "hair", "extra"):
        for c in ([sp[slot]] if isinstance(sp.get(slot), str) else sp.get(slot, [])):
            clothes.append((slot, mh.Cloth(b, c, bw)))
    # --- parts
    parts = []
    hidden = np.zeros(mh.NB, bool)
    keep = np.zeros(mh.NB, bool)
    tn = Noise(b.v, seed)
    tear_v = tear_mask(tn, b.v, sp, wounds, lm)
    for slot, c in clothes:
        if slot in ("top", "low", "shoes"):
            hidden[c.hide] = True
    if clothes:
        grow = np.zeros(mh.NB, bool)
        near = tear_v > -.03
        near |= sum((np.linalg.norm(P0 - c, axis=1) < r * 1.6 for c, r, _ in wounds), np.zeros(mh.NB, bool)).astype(bool)
        for _ in range(3):
            for f in body_f:
                i = [q for q, _t in f]
                if near[i].any():
                    grow[i] = True
            near, grow = near | grow, grow
        keep = near & hidden
        shoe = np.zeros(mh.NB, bool)
        for slot, c in clothes:
            if slot == "shoes":
                shoe[c.hide] = True
        keep &= ~shoe
        b.v[keep] -= nrm[keep] * .55      # bare skin under a hole stays below the cloth
    cut = np.zeros(mh.NB, bool)
    if sp.get("legless"):
        cut = b.v[:, 1] < lm["knee_l"][1] + sp["legless"]
        keep |= hidden & (b.v[:, 1] < lm["knee_l"][1] + sp["legless"] + 9)
    show = [f for f in body_f if not all(hidden[i] and not keep[i] for i, _ in f) and not any(cut[i] for i, _ in f)]
    fx, fy, fw, fh = FACE_UV
    vt = b.vt
    b.capw = []

    def in_face(f):
        u = vt[[t for _, t in f]]
        return u[:, 0].min() > fx and (1 - u[:, 1]).min() > fy and (1 - u[:, 1]).max() < fy + fh and u[:, 0].max() < fx + fw
    if sp.get("legless"):
        show += caps(b, show, lm["knee_l"][1] + sp["legless"] + 6)
        vt = b.vt
    ff = [in_face(f) for f in show]
    for i, k in b.capw:
        bw[i] = bw[k]
    skin = os.path.join(mh.ASSETS, "sys", "skins", sp["skin"])
    tv, tt = mh.tris([f for f, q in zip(show, ff) if not q])
    parts.append(Part("skin", "skin", "body", b.v, vt, tv, tt, bw, {"dif": skin}))
    tv, tt = mh.tris([f for f, q in zip(show, ff) if q])
    fuv = np.stack([(vt[:, 0] - fx) / fw, 1 - ((1 - vt[:, 1]) - fy) / fh], 1)
    parts.append(Part("face", "skin", "face", b.v, fuv, tv, tt, bw, {"dif": skin, "crop": FACE_UV}))
    for nm, tl in ((sp.get("teeth", "teeth_base"), "teeth"), ("low-poly", "eyes")):
        c = mh.Cloth(b, nm, bw)
        if tl == "eyes":
            c.v[:, 2] -= sp.get("sunk_eyes", 0 if sp.get("alive") else .25)
        c.w[:] = 0
        c.w[:, names.index("mixamorig:Head")] = 1
        tv, tt = mh.tris(c.faces)
        parts.append(Part(tl, tl, tl, c.v, c.vt, tv, tt, c.w, c.tex))
    for slot, c in clothes:
        t = [f for f in c.faces if not (sp.get("legless") and any(c.v[i, 1] < lm["knee_l"][1] + sp["legless"] for i, _ in f))]
        if not t:
            continue
        tv, tt = mh.tris(t)
        parts.append(Part(slot, "hair" if slot == "hair" else "cloth", slot, c.v, c.vt, tv, tt, c.w, c.tex))
    atlas = paint(parts, sp, seed, wounds, lm)
    return dict(parts=parts, atlas=atlas, names=names, heads=heads, spec=sp, body=b)


def caps(b, faces, ymax):
    """closes the open ends of the cut legs with a slightly bulging lid"""
    cnt, uvof = {}, {}
    for f in faces:
        n = len(f)
        for k in range(n):
            a, c = f[k], f[(k + 1) % n]
            e = (min(a[0], c[0]), max(a[0], c[0]))
            cnt.setdefault(e, []).append((a, c))
    nxt = {v[0][1][0]: (v[0][1], v[0][0]) for e, v in cnt.items() if len(v) == 1 and max(b.v[e[0], 1], b.v[e[1], 1]) < ymax}
    out, seen = [], set()
    for st in list(nxt):
        loop, k = [], st
        while k in nxt and k not in seen:
            seen.add(k)
            loop.append(nxt[k])
            k = nxt[k][1][0]
        if len(loop) < 6:
            continue
        ids = [q[0][0] for q in loop]
        c = b.v[ids].mean(0) - [0, 1.2, 0]
        i = 13380 + (0 if not out else 1)      # helper vertices nobody uses any more
        b.v[i] = c
        W = mh.weights()
        cu = b.vt[[q[0][1] for q in loop]].mean(0)
        b.vt = np.vstack([b.vt, cu])
        b.capw = getattr(b, "capw", []) + [(i, ids[0])]
        out += [[p, q, (i, len(b.vt) - 1)] for p, q in loop]
    return out


def face_targets(sp, rng):
    if sp.get("alive"):
        return dict(sp.get("targets", {}))
    e = {}
    s = sp.get("gaunt", .6)
    for q in "lr":
        e["cheek/%s-cheek-volume-decr" % q] = s
        e["cheek/%s-cheek-inner-decr" % q] = s * .8
        e["cheek/%s-cheek-bones-incr" % q] = s * .6
        e["eyes/%s-eye-bag-incr" % q] = s * .5
        e["eyes/%s-eye-push1-in" % q] = s * .5
    e["head/head-fat-decr"] = max(0, s * .7)
    e["forehead/forehead-temple-decr"] = s * .6
    m = sp.get("mouth", .6)
    e["expression/units/caucasian/mouth-open"] = m
    e["expression/units/caucasian/mouth-upward-retraction"] = sp.get("snarl", .5)
    e["expression/units/caucasian/mouth-retraction"] = sp.get("snarl", .5) * .5
    e["expression/units/caucasian/eyebrows-left-down"] = rng.uniform(0, .8)
    e["expression/units/caucasian/eyebrows-right-down"] = rng.uniform(0, .8)
    e["expression/units/caucasian/eye-left-slit"] = rng.uniform(0, .5)
    e["expression/units/caucasian/eye-right-slit"] = rng.uniform(0, .3)
    for k in ("nose/nose-hump-incr", "nose/nose-scale-vert-incr", "nose/nose-scale-horiz-incr", "nose/nose-scale-horiz-decr", "chin/chin-width-incr", "chin/chin-width-decr", "chin/chin-height-incr", "head/head-square",
              "head/head-oval", "head/head-triangular", "head/head-diamond", "mouth/mouth-scale-horiz-incr", "nose/nose-point-down", "forehead/forehead-scale-vert-incr"):
        e[k] = float(rng.uniform(0, .7) * (rng.random() < .5))
    e.update(sp.get("targets", {}))
    return e


def landmarks(b, J):
    v = b.v[:13380]

    def front(y, x=0.0, back=False):
        for t in (.7, 1.5, 3.0):
            q = v[(np.abs(v[:, 1] - y) < t) & (np.abs(v[:, 0] - x) < t)]
            if len(q) > 3:
                break
        return q[(q[:, 2].argmin() if back else q[:, 2].argmax())] if len(q) else np.array([x, y, 0.0])
    h, n, sp2, hip = J("Head"), J("Neck"), J("Spine2"), J("Hips")
    up = b.joint("joint-mouth") if False else None
    teeth = b.v[14992:15128].mean(0)
    r = {"mouth": teeth + [0, 0, 1.5], "head": h, "eye_l": b.joint("joint-l-eye"), "eye_r": b.joint("joint-r-eye")}
    r["cheek_l"] = front(teeth[1] + 1.5, 4.5)
    r["cheek_r"] = front(teeth[1] + 1.5, -4.5)
    r["jaw_l"], r["jaw_r"] = front(teeth[1] - 2, 4.5), front(teeth[1] - 2, -4.5)
    r["brow"] = front(r["eye_l"][1] + 5, 1.5)
    r["scalp"] = v[v[:, 1].argmax()]
    r["neck_l"], r["neck_r"] = front(n[1] + 2, 4.5), front(n[1] + 2, -4.5)
    r["throat"] = front(n[1] + 2)
    r["chest"] = front(sp2[1] + 6)
    r["chest_l"], r["chest_r"] = front(sp2[1] + 4, 9), front(sp2[1] + 4, -9)
    r["belly"] = front(hip[1] + 10)
    r["side_l"], r["side_r"] = front(hip[1] + 16, 11), front(hip[1] + 16, -11)
    r["back"] = front(sp2[1], 4, True)
    for s, q in (("Left", "l"), ("Right", "r")):
        for a, c in (("arm", "Arm"), ("fore", "ForeArm"), ("hand", "Hand"), ("thigh", "UpLeg"), ("knee", "Leg"), ("foot", "Foot")):
            r[a + "_" + q] = J(s + c)
    for q in "lr":
        for a, c, d in (("midarm", "arm", "fore"), ("midfore", "fore", "hand"), ("midthigh", "thigh", "knee"), ("shin", "knee", "foot")):
            r[a + "_" + q] = (r[c + "_" + q] + r[d + "_" + q]) / 2 + [0, 0, 4]
    r["shoulder_l"], r["shoulder_r"] = r["arm_l"] + [0, 4, 2], r["arm_r"] + [0, 4, 2]
    return r


def tear_mask(n, p, sp, wounds, lm):
    """> 0 = the cloth is gone; a little below 0 = frayed edge. Function of the place in space, so skin and cloth agree"""
    t = sp.get("tears", 0 if sp.get("alive") else .35)
    a = n.fbm(.045, 3, 21) + .35 * n.fbm(.3, 3, 22)
    m = a - (.62 - .42 * t if t > 0 else 9.0)
    fr = .10 * n.fbm(.55, 3, 23)
    for c, r, d in wounds:
        q = np.linalg.norm(p - c, axis=1) / r
        m = np.maximum(m, (1.15 - q) * .5 + fr * 2)
    for y0, h in sp.get("hems", []):      # everything hanging below that height gets eaten
        y = lm[y0][1] if isinstance(y0, str) else y0
        m = np.maximum(m, (y + 14 * n.fbm(.09, 3, 24) + h - p[:, 1]) * .03)
    return m


def paint(parts, sp, seed, wounds, lm):
    W = N4
    col = np.zeros((W, W, 4), np.float32)
    hgt = np.zeros((W, W), np.float32)
    orm = np.zeros((W, W, 4), np.float32)
    orm[..., 0], orm[..., 1] = 1, .8
    texel = np.ones((W, W), np.float32)
    nmap = np.zeros((W, W, 3), np.float32)
    nmap[..., 2] = 1
    covm = np.zeros((W, W), np.uint8)
    for p in parts:
        x, y, w, h = [int(round(q * K)) for q in TILE[p.tile]]
        uv = auv(p.tile, p.vt) - [x, y]
        vn = mh.normals(p.v, p.tv)
        at = np.concatenate([p.v[p.tv], vn[p.tv]], 2).astype(np.float32)
        img = np.zeros((h, w, 6), np.float32)
        cov = np.zeros((h, w), np.int32)
        LIB.raster(fp(uv[p.tt].astype(np.float32).copy()), fp(at.copy()), I(len(p.tv)), I(6), I(w), I(h), fp(img), fp(cov))
        m = cov > 0
        if not m.any():
            print("  empty part", p.name)
            continue
        P, Nn = img[m][:, :3], img[m][:, 3:]
        Nn = Nn / np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-6)
        base = cv2.imread(p.tex["dif"], cv2.IMREAD_UNCHANGED) if "dif" in p.tex else np.full((8, 8, 3), 160, np.uint8)
        if base.ndim == 2:
            base = np.repeat(base[..., None], 3, 2)
        if "crop" in p.tex:
            a, c, d, e = p.tex["crop"]
            H, Wd = base.shape[:2]
            M = np.array([[d * Wd / w, 0, a * Wd], [0, e * H / h, c * H]], np.float32)
            base = cv2.warpAffine(base, M, (w, h), flags=cv2.INTER_CUBIC | cv2.WARP_INVERSE_MAP)
        else:
            base = cv2.resize(base, (w, h), interpolation=cv2.INTER_AREA if base.shape[1] >= w else cv2.INTER_CUBIC)
        al = base[..., 3][m].astype(np.float32) / 255 if base.shape[2] == 4 else np.ones(m.sum(), np.float32)
        rgb = base[..., 2::-1][m].astype(np.float32) / 255
        ao = np.ones(m.sum(), np.float32)
        if "aom" in p.tex:
            t = cv2.resize(cv2.imread(p.tex["aom"], 0), (w, h), interpolation=cv2.INTER_AREA)
            ao = t[m].astype(np.float32) / 255
        # texel size in cm (for normals out of the height field)
        A3 = np.linalg.norm(np.cross(p.v[p.tv[:, 1]] - p.v[p.tv[:, 0]], p.v[p.tv[:, 2]] - p.v[p.tv[:, 0]]), axis=1)
        e1, e2 = uv[p.tt[:, 1]] - uv[p.tt[:, 0]], uv[p.tt[:, 2]] - uv[p.tt[:, 0]]
        A2 = np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0])
        cm = np.sqrt(np.median(A3 / np.maximum(A2, 1e-6)))
        ns = Noise(P, seed)
        s = Shade(ns, P, Nn, rgb, al, ao, sp, wounds, lm, p, seed)
        getattr(s, p.kind)()
        c4 = np.zeros((h, w, 4), np.float32)
        c4[m] = np.concatenate([np.clip(s.rgb, 0, 1), np.clip(s.al, 0, 1)[:, None]], 1)
        o4 = np.zeros((h, w, 4), np.float32)
        o4[m] = np.stack([np.clip(s.ao, 0, 1), np.clip(s.rough, .04, 1), np.clip(s.dye, 0, 1), np.clip(s.glow, 0, 1)], 1)
        h1 = np.zeros((h, w, 1), np.float32)
        h1[m] = s.h[:, None]
        nr = max(2, int(24 * K))
        for q, ch in ((c4, 4), (o4, 4), (h1, 1)):
            mm = m.astype(np.uint8).copy()
            LIB.dilate(fp(q), fp(mm), I(w), I(h), I(ch), I(nr))
        gx = cv2.Sobel(h1[..., 0], cv2.CV_32F, 1, 0, ksize=3) / 8 / cm
        gy = cv2.Sobel(h1[..., 0], cv2.CV_32F, 0, 1, ksize=3) / 8 / cm
        n3 = np.dstack([-gx, -gy, np.ones_like(gx)])      # green down (DirectX): +y of the image
        if "nor" in p.tex:
            t = cv2.resize(cv2.imread(p.tex["nor"])[..., ::-1], (w, h), interpolation=cv2.INTER_AREA).astype(np.float32) / 127.5 - 1
            n3[..., 0] += t[..., 0]
            n3[..., 1] -= t[..., 1]      # the packs are OpenGL
        n3 /= np.linalg.norm(n3, axis=2, keepdims=True)
        mm = cv2.dilate(m.astype(np.uint8), np.ones((3, 3), np.uint8), iterations=nr) > 0
        Y, X = slice(y, y + h), slice(x, x + w)
        for dst, src in ((col, c4), (orm, o4), (nmap, n3)):
            dst[Y, X][mm] = src[mm]
    return col, nmap, orm


class Shade:
    """colour, height (cm), roughness, ... of the texels of one part"""

    def __init__(self, ns, P, Nn, rgb, al, ao, sp, wounds, lm, part, seed):
        self.n, self.P, self.N, self.rgb, self.al, self.ao, self.sp, self.wounds, self.lm, self.part = ns, P, Nn, rgb, al, ao, sp, wounds, lm, part
        k = len(P)
        self.h, self.rough, self.dye, self.glow = np.zeros(k, np.float32), np.full(k, .7, np.float32), np.zeros(k, np.float32), np.zeros(k, np.float32)

    # ---- shared layers
    def blood(self, scale=1.0):
        """how much blood is here: mouth down the front, out of every wound, smears on hands"""
        n, P, lm, sp = self.n, self.P, self.lm, self.sp
        fine = n.fbm(.9, 4, 31)
        streak = n.fbm(.75, 4, 32, 0, fy=.05)
        clot = n.fbm(.12, 4, 33)
        b = np.zeros(len(P), np.float32)

        def flow(c, amount, width, length):
            d = c[1] - P[:, 1]
            lat = np.hypot(P[:, 0] - c[0], (P[:, 2] - c[2]) * .35)
            front = ss(-.35, .35, self.N[:, 2] * np.sign(c[2] + .01 if abs(c[2]) > 3 else 1))
            w = width * (1 + d.clip(0, None) * .012)
            core = 1 - ss(.35, 1.25, lat / w + .55 * clot)
            run = (1 - ss(.25, 1.0, d / length + .75 * streak)) * ss(-width * .6, 1.0, d)
            return amount * core * run * front
        m = sp.get("mouth_blood", .8)
        b = np.maximum(b, flow(lm["mouth"] + [0, 1.5, 0], m * 1.0, 3.4 + 4.0 * m, 16 + 46 * m))
        for c, r, d in self.wounds:
            q = np.linalg.norm(P - c, axis=1) / r
            b = np.maximum(b, .95 * (1 - ss(.9, 1.8, q + .8 * clot + .3 * fine)))
            b = np.maximum(b, flow(c, .95, r * 1.1, r * 7))
        for q in "lr":
            hd = np.linalg.norm(P - lm["hand_" + q], axis=1)
            b = np.maximum(b, sp.get("hand_blood", .6) * (1 - ss(8, 26, hd + 14 * clot)))
        b = np.maximum(b, sp.get("spatter", .35) * ss(.34, .55, n.fbm(.5, 3, 34) + .25 * clot))
        return np.clip(b * (1 + .45 * fine) * scale, 0, 1.2)

    def put_blood(self, soak):
        b = self.blood()
        grain = self.n.fbm(2.1, 4, 36)
        t = ss(.30, .62, b + .22 * grain)
        thin = ss(.10, .42, b + .3 * self.n.fbm(.6, 4, 37)) * (1 - t)
        self.rgb = lerp(self.rgb, self.rgb * srgb([.72, .36, .32]), thin * .8)
        dry = ss(-.22, .30, self.n.fbm(.30, 5, 35))
        c = lerp(srgb([.25, .020, .015])[None], srgb([.105, .034, .025])[None], dry) * (1 + .35 * grain)[:, None]
        if soak:
            c = c * (.62 + .8 * self.rgb.mean(1, keepdims=True))
        if not soak:
            q = self.wound_q()
            t = t * lerp(1.0, .30, 1 - ss(.7, 1.05, q))
        self.rgb = lerp(self.rgb, np.broadcast_to(c, self.rgb.shape), t * .90)
        wet = t * (1 - dry)
        self.rough = lerp(self.rough, .62 if soak else .46, t * .9) - (0 if soak else .20) * wet * ss(0, .4, grain)
        self.dye *= 1 - t
        self.h += (0 if soak else .02) * t

    def dirt(self, a):
        low = 1 - ss(5, 60, self.P[:, 1] + 25 * self.n.fbm(.05, 3, 41))
        d = np.clip(a * (.25 + .9 * low) * (.55 + 1.3 * self.n.fbm(.16, 5, 42)), 0, .85)
        self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.13, .105, .075]), self.rgb.shape), d)
        self.rough = lerp(self.rough, .93, d)

    def wound_q(self):
        n = self.n
        j = .55 * n.fbm(.33, 4, 51) + .18 * n.fbm(1.3, 3, 52)
        q = np.full(len(self.P), 9.0, np.float32)
        for c, r, d in self.wounds:
            q = np.minimum(q, np.linalg.norm(self.P - c, axis=1) / r + j)
        return q

    # ---- parts
    def live(self):
        """a living face: the photo skin, pores, stubble / beard, brows, scars, sweat"""
        n, sp, P, lm = self.n, self.sp, self.P, self.lm
        t = srgb(sp.get("tone", [1, 1, 1]))
        big, mid, fine = n.fbm(.08, 4, 1), n.fbm(.35, 5, 2), n.fbm(1.8, 4, 3)
        g = self.rgb @ srgb([.3, .59, .11])
        self.rgb = lerp(np.repeat(g[:, None], 3, 1), self.rgb, sp.get("sat", .92)) ** sp.get("gamma", 1.15) * t
        self.rgb *= (1 + .10 * mid + .05 * fine)[:, None]
        m, e = lm["mouth"], (lm["eye_l"] + lm["eye_r"]) / 2
        flush = np.exp(-(((np.abs(P[:, 0]) - 5.0) / 2.6) ** 2 + ((P[:, 1] - (m[1] + 3.6)) / 2.4) ** 2)) + .9 * np.exp(-((P[:, 0] / 1.5) ** 2 + ((P[:, 1] - (m[1] + 3.6)) / 1.7) ** 2))
        self.rgb = lerp(self.rgb, self.rgb * srgb([1.10, .80, .76]), np.clip(flush * sp.get("flush", .6) * (.7 + mid), 0, 1))
        eye = np.minimum(*[np.linalg.norm((P - lm["eye_" + q]) * [1, 1.2, .8], axis=1) for q in "lr"])
        self.rgb = lerp(self.rgb, self.rgb * srgb([.74, .62, .62]), (1 - ss(1.4, 2.9, eye)) * sp.get("tired", .5))
        f1, f2, cid = n.cell(8.0, 1)
        pore = 1 - ss(0, .42, f1)
        wr = 1 - np.abs(n.fbm(.8, 4, 9, 0, fy=2.0)) * 3.4
        self.h += -.010 * pore + .010 * fine + .016 * wr.clip(0, 1) * sp.get("wrinkle", .6)
        self.rgb *= (1 - .07 * pore)[:, None]
        mole = (cid > .988) * (1 - ss(.10, .22, f1))
        self.rgb = lerp(self.rgb, self.rgb * srgb([.45, .32, .28]), mole * .8)
        self.rough = .52 + .10 * mid + .06 * fine - .10 * sp.get("sweat", .3)
        # hair on the face: below the nose, in front of the ears, over the jaw, down to the throat
        x, y, z = np.abs(P[:, 0]), P[:, 1] - m[1], P[:, 2] - m[2]
        jag = .7 * mid + .35 * fine
        jaw = ss(4.2, 2.6, y - .30 * (x - 3.5).clip(0, None) - .55 * (x - 6.3).clip(0, None) * 2 + jag) * ss(-8.5, -5.2, y + jag) * ss(-11.5, -8.0, z)
        lip = np.exp(-((x / 2.9) ** 2 + ((y + .15) / 1.05) ** 2) ** 2)
        tash = np.exp(-(((x) / (3.6 + sp.get("tash_w", 0))) ** 4 + ((y - 1.75 + .16 * x) / .95) ** 4))
        be = jaw * (1 - lip) * (1 - .92 * np.exp(-((x / 3.7) ** 4 + ((y - 1.8) / 1.0) ** 4)))
        hair = np.clip(be * sp.get("beard", 0) + tash * sp.get("tash", sp.get("beard", 0)), 0, 1)
        stub = np.clip(np.maximum(be, tash) * sp.get("stubble", 0), 0, 1)
        hc = srgb(sp.get("hair_col", [.10, .08, .06]))
        c1, _, _ = n.cell(11.0, 4)
        dots = 1 - ss(.10, .34, c1)
        self.rgb = lerp(self.rgb, self.rgb * .72 + hc * .10, stub * .55)
        self.rgb = lerp(self.rgb, np.broadcast_to(hc, self.rgb.shape), stub * dots * .75)
        str_ = n.fbm(3.4, 3, 6, 0, fy=.7)
        k = np.clip(hair * 1.5 - .25 + .5 * str_, 0, 1)
        self.rgb = lerp(self.rgb, hc * (1 + 1.1 * str_ + .4 * n.fbm(.9, 3, 7))[:, None].clip(.25, 2.4), k * .95)
        self.rough = lerp(self.rough, .70, k)
        self.h += k * (.16 + .16 * str_)
        # shaved head
        if sp.get("shaved"):
            sc = ss(4.6, 7.0, P[:, 1] - e[1] + (.55 * (e[2] - P[:, 2])).clip(0, 7) + jag) * ss(-3.0, .5, P[:, 1] - e[1] + (.9 * (e[2] - 4 - P[:, 2])).clip(0, 3))
            self.rgb = lerp(self.rgb, self.rgb * .75 + hc * .12, sc * .5 * sp["shaved"])
            self.rgb = lerp(self.rgb, np.broadcast_to(hc, self.rgb.shape), sc * dots * .65 * sp["shaved"])
        for a, b, w in sp.get("scars", []):      # offsets from the middle of the eyes, cm
            a, b = e + np.array(a, float), e + np.array(b, float)
            u = np.clip(((P - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
            d = np.linalg.norm(P - (a + u[:, None] * (b - a)), axis=1) + .10 * mid
            q = 1 - ss(w * .5, w, d)
            self.rgb = lerp(self.rgb, self.rgb * srgb([1.12, .74, .72]) + .02, q * .8)
            self.h += -.05 * q + .03 * np.exp(-((d - w) / (.4 * w)) ** 2)
            self.rough = lerp(self.rough, .42, q)
        if sp.get("burn"):
            q = sp["burn"] * ss(.0, .5, n.fbm(.22, 5, 71) + (P[:, 0] - 3.5) * .16) * ss(-14, -8, P[:, 1] - m[1])
            self.rgb = lerp(self.rgb, self.rgb * srgb([1.05, .62, .58]), q * .75)
            self.h += q * .05 * n.fbm(.7, 4, 72)
        ga = n.fbm(.14, 4, 42)
        self.rgb = lerp(self.rgb, self.rgb * srgb([.62, .55, .48]), ss(.0, .5, ga) * sp.get("grime", .35))

    def livecloth(self):
        """clean-ish field clothes"""
        n, sp = self.n, self.sp
        d = sp.get("dye_" + self.part.tile)
        lum = self.rgb @ srgb([.3, .59, .11])
        if d is not None:
            self.rgb = np.clip(lum / max(.08, float(np.median(lum))), 0, 1.9)[:, None] ** .8 * srgb(d)
        mid, weave = n.fbm(.18, 5, 12), n.fbm(3.2, 2, 11)
        self.rgb *= (.90 + .18 * mid + .05 * weave)[:, None] * lerp(.62, 1.0, self.ao)[:, None]
        self.rough = .84 + .06 * mid
        self.h += .010 * weave
        self.dirt(sp.get("dirt", .22))
        if self.part.tile == "extra":
            self.al[:] = 1

    def livehair(self):
        c = srgb(self.sp.get("hair_col", [.16, .13, .10]))
        lum = self.rgb @ srgb([.3, .59, .11])
        ok = self.al > .4
        self.rgb = np.clip(lum / max(.05, float(np.median(lum[ok])) if ok.any() else .3), .25, 2.2)[:, None] ** .9 * c
        self.rough[:] = .55
        self.rgb *= (.9 + .35 * self.n.fbm(.6, 4, 15, 0, fy=.08))[:, None]

    def liveteeth(self):
        self.rgb = self.rgb * srgb([.86, .82, .74])
        self.rough[:] = .3

    def liveeyes(self):
        self.rgb = self.rgb * srgb([.90, .88, .86])
        self.rough[:] = .08

    def skin(self):
        if self.sp.get("alive"):
            return self.live()
        n, sp, P, lm = self.n, self.sp, self.P, self.lm
        pal = sp.get("palette", "grey")
        A, B, C = PAL[pal]
        lum = self.rgb @ srgb([.3, .59, .11])
        ref = .66 if lum.mean() > .5 else max(.25, float(np.median(lum)))
        L = np.clip(lum / ref, .05, 1.35)
        red = np.clip((self.rgb[:, 0] - self.rgb[:, 1]) * 2.2 - .28, 0, 1)
        big, mid, fine = n.fbm(.05, 4, 1), n.fbm(.22, 5, 2), n.fbm(1.6, 4, 3)
        t = ss(-.35, .4, big + .3 * mid)
        c = lerp(srgb(A)[None], srgb(B)[None], t)
        c = lerp(c, np.broadcast_to(srgb(C), c.shape), ss(.05, .5, n.fbm(.075, 5, 4) + .2 * mid) * .75)      # livid patches
        marb = ss(.02, .30, n.fbm(.42, 5, 5) + .25 * fine)
        c = c * (1 - .26 * marb)[:, None]
        rot = sp.get("rot", .9)
        dead = c * (L ** 1.7)[:, None]
        self.rgb = lerp(self.rgb * srgb([.78, .74, .72]), dead, rot)
        self.rgb = lerp(self.rgb, self.rgb * srgb([.92, .55, .52]), red * .5)
        eye = np.minimum(*[np.linalg.norm((P - lm["eye_" + q]) * [1, 1.15, .7], axis=1) for q in "lr"])
        if self.part.tile == "face":
            self.rgb *= lerp(np.ones(3, np.float32)[None], srgb([.36, .24, .25])[None], (1 - ss(1.2, 3.3, eye + .8 * mid)) * sp.get("eye_dark", 1.0))
            lip = np.linalg.norm((P - lm["mouth"]) * [.75, 1.1, .5], axis=1)
            self.rgb *= lerp(np.ones(3, np.float32)[None], srgb([.52, .38, .38])[None], (1 - ss(1.6, 3.4, lip + .8 * mid)) * .75)
        # veins
        vq = 1 - np.abs(n.fbm(.26, 3, 6)) * 9
        v2 = 1 - np.abs(n.fbm(.55, 3, 7)) * 9
        ve = np.clip(np.maximum(vq, v2 * .7), 0, 1) * ss(-.1, .3, n.fbm(.07, 3, 8) + .15) * sp.get("veins", .7)
        self.rgb = lerp(self.rgb, self.rgb * srgb(sp.get("vein_col", [.46, .42, .58])), ve)
        self.h += .035 * ve
        # pores, wrinkles, flaking
        f1, f2, cid = n.cell(6.5, 1)
        pore = 1 - ss(0, .42, f1)
        wr = 1 - np.abs(n.fbm(.9, 4, 9, 0, fy=1.7)) * 3.2
        self.h += -.012 * pore + .022 * fine + .020 * wr.clip(0, 1) + .05 * mid * sp.get("lumpy", .5)
        self.rgb *= (1 - .10 * pore + .10 * fine)[:, None]
        self.rough = .62 + .14 * mid - .06 * pore + .06 * fine - .12 * sp.get("wet", .2)
        peel = ss(.22, .30, n.fbm(.20, 5, 10) + .10 * fine) * sp.get("peel", .45)
        self.flesh(peel * .8, .035)
        q = self.wound_q()
        self.special()
        self.flesh(1 - ss(.86, 1.0, q), .55, deep=1 - ss(.2, .75, q))
        rim = np.exp(-((q - 1.03) / .10) ** 2)
        self.rgb = lerp(self.rgb, self.rgb * srgb([.42, .22, .22]), rim * .85)
        self.h += .10 * rim
        bruise = (1 - ss(1.0, 1.9, q)) * ss(.95, 1.05, q)
        self.rgb = lerp(self.rgb, self.rgb * srgb([.72, .48, .56]), bruise * .8)
        if sp.get("legless"):
            st = 1 - ss(0, 9, P[:, 1] - (lm["knee_l"][1] + sp["legless"]) + 5 * mid)
            self.flesh(st, .3, deep=st)
        self.put_blood(False)
        self.dirt(sp.get("dirt", .45))

    def flesh(self, t, depth, deep=None):
        """raw muscle: fibres, fat at the edge, dark holes, bone in the deepest places"""
        n = self.n
        fib = n.fbm(.55, 4, 61, 1, fy=.16)
        lum = .74 + .6 * n.fbm(.8, 4, 62)
        c = lerp(srgb([.36, .040, .032])[None], srgb([.64, .17, .13])[None], np.clip(.5 + fib * .8, 0, 1)) * lum[:, None]
        c = lerp(c, np.broadcast_to(srgb([.56, .42, .24]), c.shape), ss(.25, .55, n.fbm(.9, 3, 63)) * .45)
        if deep is not None:
            c *= lerp(1.0, .62, deep * .8)[:, None] if np.ndim(deep) else 1
            bone = deep * ss(.10, .30, n.fbm(.16, 3, 64, 1, fy=.35) - .15)
            c = lerp(c, np.broadcast_to(srgb([.58, .50, .37]), c.shape) * (.8 + .5 * n.fbm(1.2, 3, 65))[:, None], bone)
        self.rgb = lerp(self.rgb, c, t)
        self.rough = lerp(self.rough, .30 + .2 * n.fbm(.7, 3, 66), t)
        self.h += t * (-depth + .10 * fib * min(1.0, depth * 3))

    def special(self):
        sp, n, P = self.sp, self.n, self.P
        k = sp.get("fx")
        if k == "burnt":
            f1, f2, cid = n.cell(.42, 71)
            g1, g2, _ = n.cell(1.3, 72)
            crack = np.maximum(1 - ss(.0, .16, f2 - f1), .6 * (1 - ss(0, .14, g2 - g1)))
            a = np.clip(sp.get("fx_amount", .9) + .9 * n.fbm(.06, 4, 73), 0, 1)
            ch = srgb([.030, .026, .025]) * (1 + 1.6 * n.fbm(.7, 4, 74))[:, None]
            ash = ss(.15, .5, n.fbm(.35, 4, 75))
            ch = lerp(ch, np.broadcast_to(srgb([.20, .19, .185]), ch.shape), ash * .5)
            self.rgb = lerp(self.rgb, ch, a)
            self.flesh(crack * a * ss(-.05, .3, n.fbm(.1, 3, 76)), .10)
            self.h += a * (.12 * np.minimum(f1, .5) - .10 * crack)
            self.glow = np.maximum(self.glow, crack * a * ss(.16, .46, n.fbm(.045, 3, 77)) * ss(-.1, .4, n.fbm(.5, 3, 78)) * .55 * sp.get("glow", 1))
            self.rough = lerp(self.rough, .88 - .3 * crack, a)
        elif k == "frozen":
            f1, f2, cid = n.cell(.35, 71)
            ice = ss(-.05, .3, n.fbm(.07, 5, 73) + .35 * self.N[:, 1])
            self.rgb = lerp(self.rgb * srgb([.70, .86, 1.0]), np.broadcast_to(srgb([.70, .80, .88]), self.rgb.shape) * (.85 + .3 * n.fbm(.9, 4, 74))[:, None], ice * .72)
            cr = 1 - ss(0, .05, f2 - f1)
            self.rgb = lerp(self.rgb, self.rgb * srgb([.35, .45, .60]), cr * .7)
            self.h += .07 * ice * (.5 + n.fbm(1.5, 3, 75)) - .06 * cr
            self.rough = lerp(self.rough, .30, ice)
        elif k in ("pustule", "acid", "radio"):
            f1, f2, cid = n.cell(sp.get("fx_size", .22), 71)
            on = (cid > 1 - sp.get("fx_amount", .5)) * ss(-.2, .1, n.fbm(.05, 3, 72))
            d = 1 - ss(.12, .42, f1)
            cc = srgb(sp.get("fx_col", [.62, .60, .22]))
            self.rgb = lerp(self.rgb, self.rgb * srgb([.75, .38, .34]), on * (1 - ss(.35, .62, f1)) * .8)
            self.rgb = lerp(self.rgb, np.broadcast_to(cc, self.rgb.shape) * (.75 + .5 * n.fbm(1.3, 3, 74))[:, None], on * d * .9)
            self.h += on * (.30 * d)
            self.rough = lerp(self.rough, .22, on * d)
            if k != "pustule":
                self.glow = np.maximum(self.glow, on * d ** 2 * .35 * sp.get("glow", 1))
                self.glow = np.maximum(self.glow, np.clip(1 - np.abs(n.fbm(.16, 3, 76)) * 11, 0, 1) * ss(.05, .3, n.fbm(.05, 3, 77)) * .30 * sp.get("glow", 1))
        elif k == "volt":
            a = 1 - np.abs(n.fbm(.10, 6, 71)) * 16
            bb = 1 - np.abs(n.fbm(.27, 5, 72)) * 14
            li = np.clip(np.maximum(a, .6 * bb), 0, 1) * ss(-.15, .15, n.fbm(.04, 3, 73))
            self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.24, .05, .05]), self.rgb.shape), np.clip(li * 1.3, 0, 1) * .8)
            self.glow = np.maximum(self.glow, li ** 3 * sp.get("glow", 1))
            self.h -= .03 * li
        elif k == "flayed":
            a = np.clip(sp.get("fx_amount", .8) + 1.1 * n.fbm(.05, 4, 71), 0, 1)
            self.flesh(ss(.45, .55, a), .12)

    def cloth(self):
        if self.sp.get("alive"):
            return self.livecloth()
        n, sp, P = self.n, self.sp, self.P
        d = sp.get("dye_" + self.part.tile)
        lum = self.rgb @ srgb([.3, .59, .11])
        if d is not None:
            self.rgb = np.clip(lum / max(.08, float(np.median(lum))), 0, 2.2)[:, None] ** .9 * srgb(d)
        self.dye[:] = sp.get("recolour", 1.0)
        weave = n.fbm(3.2, 2, 11)
        mid = n.fbm(.18, 5, 12)
        fade = ss(-.2, .5, n.fbm(.06, 4, 13))
        g = self.rgb.mean(1, keepdims=True)
        self.rgb = lerp(self.rgb, g * srgb([1.02, 1, .94]), .30 + .25 * fade)      # worn, washed out by weather
        self.rgb *= (.74 + .30 * mid + .06 * weave)[:, None] * lerp(.55, 1.0, self.ao)[:, None]
        self.rough = .86 + .06 * mid
        self.h += .012 * weave
        stain = ss(.12, .45, n.fbm(.09, 5, 14))
        self.rgb = lerp(self.rgb, self.rgb * srgb([.62, .52, .40]), stain * .7)
        if sp.get("fx") == "burnt":
            a = np.clip(.75 + 1.2 * n.fbm(.06, 4, 73), 0, 1)
            self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.035, .031, .030]), self.rgb.shape) * (1 + n.fbm(.6, 4, 74))[:, None], a)
            self.dye *= 1 - a
        if sp.get("fx") == "frozen":
            a = ss(-.05, .3, n.fbm(.07, 5, 73) + .45 * self.N[:, 1])
            self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.66, .74, .81]), self.rgb.shape) * (.85 + .3 * n.fbm(.9, 4, 74))[:, None], a * .8)
            self.rough = lerp(self.rough, .5, a)
            self.dye *= 1 - a
        self.dirt(sp.get("dirt", .45) * 1.25)
        self.put_blood(True)
        if self.part.tile in ("top", "low", "extra"):
            t = tear_mask(n, P, sp, self.wounds, self.lm)
            t += .03 * n.fbm(2.4, 2, 25)
            ed = np.exp(-((t + .012) / .02) ** 2)
            self.rgb = lerp(self.rgb, self.rgb * .6 + .05, ed * .7)
            self.h += .05 * ed
            self.al = self.al * (t < 0)
        elif self.part.tile == "shoes":
            self.rgb *= .8

    def gear(self):
        """hard kit of the soldiers: keeps its own colours, gets scratches, dust and blood"""
        n, sp = self.n, self.sp
        d = sp.get("dye_gear")
        lum = self.rgb @ srgb([.3, .59, .11])
        if d is not None:
            self.rgb = lerp(self.rgb, np.clip(lum / max(.05, float(np.median(lum))), 0, 2.2)[:, None] ** .9 * srgb(d), .8)
        self.dye[:] = .8
        self.rgb = lerp(self.rgb, self.rgb.mean(1, keepdims=True), .3) * (.80 + .45 * n.fbm(.18, 5, 12))[:, None]
        self.rough = .74 + .12 * n.fbm(.3, 4, 13)
        scr = ss(.80, .97, 1 - np.abs(n.fbm(.7, 4, 14, 0, fy=.2)) * 6)
        self.rgb = lerp(self.rgb, self.rgb * 1.5 + .04, scr * .3)
        self.h += .008 * n.fbm(3.0, 2, 15)
        self.dirt(sp.get("dirt", .6) * 1.2)
        q = self.wound_q()
        self.flesh(1 - ss(.80, .92, q), .5, deep=1 - ss(.2, .7, q))
        rag = np.exp(-((q - .95) / .06) ** 2)
        self.rgb = lerp(self.rgb, self.rgb * .35, rag * .9)
        self.h += .08 * rag
        if sp.get("fx") == "bomb":
            f1, f2, cid = n.cell(.5, 71)
            a = ss(.0, .35, n.fbm(.05, 4, 73) + .15)
            self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.04, .035, .033]), self.rgb.shape), a * .8)
            self.glow = np.maximum(self.glow, (1 - ss(0, .10, f2 - f1)) * a * ss(.1, .4, n.fbm(.07, 3, 75)) * .5)
        self.put_blood(True)

    def hair(self):
        if self.sp.get("alive"):
            return self.livehair()
        c = srgb(self.sp.get("hair_col", [.16, .13, .10]))
        lum = self.rgb @ srgb([.3, .59, .11])
        self.rgb = np.clip(lum / max(.05, float(np.median(lum[self.al > .4])) if (self.al > .4).any() else .3), .2, 2)[:, None] * c
        self.rough[:] = .85
        clump = self.n.fbm(.5, 4, 15, 0, fy=.09)
        self.rgb *= (.8 + .6 * clump)[:, None]
        th = self.n.fbm(.22, 3, 16) + .55 * self.n.fbm(2.4, 3, 19, 0, fy=.35)
        self.al = np.clip(self.al * 1.05, 0, 1) * (th < .50 - .62 * self.sp.get("bald", .3))
        self.put_blood(True)

    def teeth(self):
        if self.sp.get("alive"):
            return self.liveteeth()
        n = self.n
        lum = self.rgb @ srgb([.3, .59, .11])
        gum = np.clip((self.rgb[:, 0] - self.rgb[:, 1]) * 3.2 - .25, 0, 1)
        t = lum[:, None] * srgb([.80, .68, .42])
        g = lum[:, None] * srgb([.60, .14, .12])
        self.rgb = lerp(t, g, gum)
        self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.16, .02, .015]), self.rgb.shape), ss(-.1, .35, n.fbm(.7, 4, 17)) * .75)
        self.rough[:] = .25

    def eyes(self):
        if self.sp.get("alive"):
            return self.liveeyes()
        k = self.sp.get("eye", "milky")
        uv = None
        lum = self.rgb @ srgb([.3, .59, .11])
        iris = 1 - ss(.30, .62, lum)
        self.rgb = lerp(self.rgb * srgb([.86, .78, .66]), np.broadcast_to(srgb(EYE[k][0]), self.rgb.shape), iris * EYE[k][1])
        v = np.clip(1 - np.abs(self.n.fbm(2.6, 3, 18)) * 7, 0, 1) * (1 - iris)
        self.rgb = lerp(self.rgb, np.broadcast_to(srgb([.42, .05, .04]), self.rgb.shape), v * .6 + .12 * (1 - iris))
        self.rough[:] = .12
        self.glow = iris * EYE[k][2]


EYE = {"milky": ([.62, .66, .64], .55, 0), "dark": ([.02, .02, .02], .95, 0), "red": ([.55, .06, .03], .9, .15), "gone": ([.05, .01, .01], 1.0, 0), "glow": ([.80, .74, .40], .9, .35)}
PAL = {"grey": ([.47, .45, .38], [.36, .37, .32], [.30, .24, .27]), "green": ([.42, .45, .28], [.30, .35, .22], [.24, .22, .18]), "yellow": ([.56, .50, .33], [.44, .40, .27], [.36, .25, .22]),
       "blue": ([.42, .47, .50], [.30, .36, .42], [.24, .22, .32]), "pale": ([.62, .60, .55], [.52, .50, .47], [.42, .33, .37]), "brown": ([.33, .26, .19], [.24, .20, .15], [.19, .13, .13]), "red": ([.52, .30, .24], [.40, .24, .19], [.28, .13, .13])}
