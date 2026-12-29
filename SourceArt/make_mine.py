"""A37: the rock of the Old Mine map: seven caverns joined by galleries, cut out of one block of rock, and where everything stands in it.
python3 SourceArt/make_mine.py [out folder]  (needs numpy, scipy, scikit-image)
-> tile_*.glb (Rock + Floor material), scatter.json, plan.png      then the editor job cb_build_mine.py
Units here are metres (Unreal axes: x forward, y right, z up); the glb writer swaps to glTF."""
import json
import math
import os
import random
import struct
import sys
import numpy as np
from scipy import ndimage
from skimage import measure

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "Saved", "Mine")
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".glb"):
        os.remove(os.path.join(OUT, f))
rng = np.random.default_rng(11)
random.seed(11)
STEP = 0.2
X0, X1, Y0, Y1, Z0, Z1 = -64.0, 64.0, -58.0, 60.0, -1.6, 11.0

# name: centre, half axes, height
ROOMS = {"R0": (0, 0, 15, 12.5, 8.5), "R1": (42, -27, 13, 11, 7.5), "R2": (43, 25, 12, 13, 7.0), "R3": (-42, -22, 13, 11.5, 7.5),
         "R4": (-39, 27, 14, 10.5, 6.5), "R5": (2, -43, 11, 9, 6.0), "R6": (4, 45, 12, 9, 6.0)}
# from, to, kind: arch = log arches with rails, box = square log lining, rock = bare rock with timber sets
WAYS = [("R0", "R1", "arch"), ("R0", "R2", "arch"), ("R0", "R3", "arch"), ("R0", "R4", "arch"), ("R0", "R5", "box"), ("R0", "R6", "box"),
        ("R1", "R2", "rock"), ("R3", "R4", "rock"), ("R5", "R1", "rock"), ("R5", "R3", "box"), ("R6", "R2", "box"), ("R6", "R4", "rock")]
SIZE = {"arch": (3.55, 4.25), "box": (2.95, 3.75), "rock": (2.55, 3.7)}   # half width, height of the hole in the rock
PILLARS = [(-6.5, 4.0, 1.5), (7.0, -4.5, 1.7), (38.5, -29.5, 1.5), (46, 28, 1.6), (40, 19.5, 1.2), (-45, -25, 1.6), (-35, 29, 1.5), (-44, 25.5, 1.2), (4, -45, 1.2), (1, 47.5, 1.3)]


def lattice(period, seed, shape):
    r = np.random.default_rng(seed)
    n = [int(math.ceil(s * STEP / p)) + 4 for s, p in zip(shape, period)]
    g = r.uniform(-1, 1, n).astype(np.float32)
    co = [np.arange(s, dtype=np.float32) * STEP / p + 1.0 for s, p in zip(shape, period)]
    for ax in range(3):   # separable cubic interpolation, one axis at a time
        i = np.floor(co[ax]).astype(int)
        f = co[ax] - i
        w = [(-f + 2 * f * f - f ** 3) / 2, (2 - 5 * f * f + 3 * f ** 3) / 2, (f + 4 * f * f - 3 * f ** 3) / 2, (-f * f + f ** 3) / 2]
        sh = [1, 1, 1]
        sh[ax] = -1
        g = sum(np.take(g, np.clip(i + k - 1, 0, g.shape[ax] - 1), axis=ax) * w[k].reshape(sh).astype(np.float32) for k in range(4))
    return g


xs, ys, zs = np.arange(X0, X1, STEP, dtype=np.float32), np.arange(Y0, Y1, STEP, dtype=np.float32), np.arange(Z0, Z1, STEP, dtype=np.float32)
shape = (len(xs), len(ys), len(zs))
X, Y, Z = xs[:, None, None], ys[None, :, None], zs[None, None, :]
print("grid", shape)


def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def room2d(x, y, name):
    cx, cy, a, b, h = ROOMS[name]
    return (np.sqrt(((x - cx) / a) ** 2 + ((y - cy) / b) ** 2) - 1) * min(a, b)


def way(x, y, a, b):
    ax, ay, bx, by = *ROOMS[a][:2], *ROOMS[b][:2]
    L = math.hypot(bx - ax, by - ay)
    ux, uy = (bx - ax) / L, (by - ay) / L
    al, side = (x - ax) * ux + (y - ay) * uy, -(x - ax) * uy + (y - ay) * ux
    t = np.clip(al, 0, L)
    return np.hypot(al - t, side - bend(a, b, t, L)[0]), t, L, ux, uy


BEND = {("R1", "R2"): 4.5, ("R3", "R4"): -4.0, ("R5", "R1"): -3.5, ("R6", "R4"): 3.5}     # bare galleries wind


def bend(a, b, t, L):
    """sideways shift of the way at t metres, and its slope"""
    k = BEND.get((a, b), 0.0)
    q = 2 * math.pi * t / L
    return k * (1 - np.cos(q)) / 2 + 0.25 * k * np.sin(2 * q), k * (np.sin(q) / 2 + 0.5 * np.cos(2 * q)) * 2 * math.pi / L * (0.0 if k == 0 else 1.0)


LOBES = [(-12, -9, 5.5, 4), (12, 9.5, 5, 4.5), (52, -36, 5.5, 4), (54, -20, 4.5, 4.5), (53, 33, 5, 4), (34, 34, 5, 4.5), (-54, -14, 5, 4), (-46, -34, 6, 4.5),
         (-52, 33, 5, 4), (-36, 38, 5.5, 4), (-7, -50, 5, 4), (11, -50, 4.5, 4), (13, 52, 5, 4), (-6, 53, 4.5, 4)]      # side pockets of the caverns: x, y, radius, height


D = np.full(shape, 9.0, np.float32)
amp = np.zeros(shape[:2] + (1,), np.float32)
for n, (cx, cy, a, b, h) in ROOMS.items():
    r2 = ((X - cx) / a) ** 2 + ((Y - cy) / b) ** 2
    q = (r2 ** 1.5 + np.maximum(Z, 0) ** 2.4 / h ** 2.4) ** (1 / 2.6)
    D = smin(D, ((q - 1) * min(a, b) * 0.62).astype(np.float32), 0.9)
    amp = np.maximum(amp, np.clip(1.6 - r2, 0, 1))
for cx, cy, a, h in LOBES:
    r2 = ((X - cx) / a) ** 2 + ((Y - cy) / a) ** 2
    q = (r2 ** 1.5 + np.maximum(Z, 0) ** 2.4 / h ** 2.4) ** (1 / 2.6)
    D = smin(D, ((q - 1) * a * 0.7).astype(np.float32), 0.9)
    amp = np.maximum(amp, np.clip(1.6 - r2, 0, 1))
for a, b, kind in WAYS:
    hw, h = SIZE[kind]
    d, *_ = way(X, Y, a, b)
    e = 2.0 if kind == "arch" else 3.2                        # round arch / squarer hole
    q = ((d / hw) ** e + (np.maximum(Z, 0) / h) ** e) ** (1 / e)
    D = smin(D, ((q - 1) * hw).astype(np.float32), 0.7)
# rock surface: big lumps, layers that dip to one side, broken edges
big, mid, fine = lattice((5.5, 5.5, 4.0), 1, shape), lattice((1.9, 1.9, 1.5), 2, shape), lattice((0.75, 0.75, 0.6), 3, shape)
lay = Z * 0.95 + 0.24 * X + 0.15 * Y + big * 1.7 + mid * 0.55
lay = (lay % 1.0) ** 1.8 * np.clip(0.5 + big, 0, 1)              # uneven ledges, in places none
rough = 0.30 + 0.70 * amp
D += rough * (big * (0.75 + 0.75 * amp) + np.abs(mid) * 0.55 - 0.2) + fine * 0.10 + (lay - 0.4) * (0.14 + 0.24 * amp)
del big
for px, py, r in PILLARS:                                        # rock left standing, wider at foot and roof
    d = np.hypot(X - px, Y - py) - r * (1 + 0.10 * (Z - 3.0) ** 2 / 4) - mid * 0.75 - fine * 0.12 - (lay - 0.4) * 0.22
    D = np.maximum(D, -d.astype(np.float32))
del mid, lay
fl = lattice((3.1, 3.1, 50), 4, (shape[0], shape[1], 1)) * 0.07 + lattice((1.1, 1.1, 50), 5, (shape[0], shape[1], 1)) * 0.03
hall = np.full(shape[:2], 9.0, np.float32)
for n in ROOMS:
    hall = np.minimum(hall, room2d(xs[:, None], ys[None, :], n))
fl += lattice((8.0, 8.0, 50), 6, (shape[0], shape[1], 1)) * 0.30 * np.clip(-hall / 4.0, 0, 1)[:, :, None]   # the caverns' floor rolls a little
D = np.maximum(D, (fl - Z).astype(np.float32))
D[0], D[-1], D[:, 0], D[:, -1], D[:, :, 0], D[:, :, -1] = 1, 1, 1, 1, 1, 1
lab, n = ndimage.label(D < 0)                                    # only the hole the player can walk in
main = lab[int((0 - X0) / STEP), int((0 - Y0) / STEP), int((1.5 - Z0) / STEP)]
print("holes", n, "main", main, "share %.4f" % ((lab == main).sum() / max(1, (lab > 0).sum())))
D[(lab != main) & (lab > 0)] = 0.05
del lab
v, f, nrm, _ = measure.marching_cubes(D, 0.0, allow_degenerate=False)
print("vertices", len(v), "triangles", len(f))
Ds = ndimage.gaussian_filter(D, 0.8)
g = np.stack([ndimage.map_coordinates(np.gradient(Ds, axis=k), v.T, order=1) for k in range(3)], 1)
nor = -g / np.maximum(1e-6, np.linalg.norm(g, axis=1, keepdims=True))   # into the open air
w = v * STEP + np.array([X0, Y0, Z0])
tri = w[f]
fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
mean = nor[f].mean(1)
flip = (fn * mean).sum(1) < 0
f[flip] = f[flip][:, [0, 2, 1]]                                  # counter-clockwise seen from the air, in x y z
c = tri.mean(1)
fh = fl[np.clip(((c[:, 0] - X0) / STEP).astype(int), 0, shape[0] - 1), np.clip(((c[:, 1] - Y0) / STEP).astype(int), 0, shape[1] - 1), 0]
floor = (np.abs(c[:, 2] - fh) < 0.09) & (mean[:, 2] > 0.75)
ax = np.argmax(np.abs(mean) * np.array([1.0, 1.0, 1.15]), 1)


def glb(path, prims):
    bufs, views, acc, pr, off = [], [], [], [], 0

    def add(a, tgt, typ, ct, mm=False):
        nonlocal off
        b = a.tobytes()
        views.append({"buffer": 0, "byteOffset": off, "byteLength": len(b), "target": tgt})
        k = {"bufferView": len(views) - 1, "componentType": ct, "count": len(a) if typ != "SCALAR" else a.size, "type": typ}
        if mm:
            k["min"], k["max"] = a.min(0).tolist(), a.max(0).tolist()
        acc.append(k)
        bufs.append(b)
        off += len(b)
        return len(acc) - 1
    for m, (p, n, uv, idx) in enumerate(prims):
        q = {"POSITION": add(p[:, [0, 2, 1]].astype("<f4"), 34962, "VEC3", 5126, True), "NORMAL": add(n[:, [0, 2, 1]].astype("<f4"), 34962, "VEC3", 5126), "TEXCOORD_0": add(uv.astype("<f4"), 34962, "VEC2", 5126)}
        # the axis swap mirrors: turn every triangle round again
        pr.append({"attributes": q, "indices": add(idx[:, [0, 2, 1]].astype("<u4").ravel(), 34963, "SCALAR", 5125), "material": m})
    js = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "tile"}], "materials": [{"name": "Rock"}, {"name": "Floor"}],
          "meshes": [{"name": os.path.basename(path)[:-4], "primitives": pr}], "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": off}]}
    j = json.dumps(js).encode()
    j += b" " * (-len(j) % 4)
    d = b"".join(bufs)
    with open(path, "wb") as h:
        h.write(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(d)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(d), 0x004E4942) + d)


T = 22.0
tx, ty = ((c[:, 0] - X0) // T).astype(int), ((c[:, 1] - Y0) // T).astype(int)
tiles = []
for a in range(tx.max() + 1):
    for b in range(ty.max() + 1):
        s = (tx == a) & (ty == b)
        if s.sum() < 50:
            continue
        ox, oy = X0 + (a + 0.5) * T, Y0 + (b + 0.5) * T
        prims = []
        for part in (s & ~floor, s & floor):
            if part.sum() == 0:
                prims.append((np.array([[0, 0, -1.0], [0.01, 0, -1], [0, 0.01, -1]]), np.array([[0, 0, 1.0]] * 3), np.zeros((3, 2)), np.array([[0, 1, 2]])))
                continue
            key = f[part].astype(np.int64) * 3 + ax[part][:, None]    # box projection: a point on an edge between two sides exists twice
            uq, inv = np.unique(key.ravel(), return_inverse=True)
            vi, k = uq // 3, uq % 3
            p = w[vi]
            uv = np.where((k == 0)[:, None], np.stack([p[:, 1], -p[:, 2]], 1), np.where((k == 1)[:, None], np.stack([p[:, 0], -p[:, 2]], 1), p[:, :2])) / 2.4
            prims.append((p - np.array([ox, oy, 0]), nor[vi], uv, inv.reshape(-1, 3)))
        nm = "tile_%d_%d" % (a, b)
        glb(os.path.join(OUT, nm + ".glb"), prims)
        tiles.append([nm, ox * 100, oy * 100, int(s.sum())])
print("tiles", len(tiles), "floor share %.2f" % floor.mean())

# ------------------------------------------------------------------ what stands in it (centimetres, pitch yaw roll, scale)
S, LIGHTS, WIRES = {}, [], []


ZOFF = 0.0


def put(mesh, x, y, z, yaw, pitch=0.0, roll=0.0, s=1.0):
    z += ZOFF
    s = (s, s, s) if not isinstance(s, tuple) else s
    S.setdefault(mesh, []).append([round(q, 2) for q in (x, y, z, pitch, yaw, roll) + s])


def free(x, y):
    """metres to the nearest rock in head height"""
    i, j = int((x - X0) / STEP), int((y - Y0) / STEP)
    if not (0 <= i < shape[0] and 0 <= j < shape[1]):
        return -1
    return -float(D[i, j, int((2.4 - Z0) / STEP)])


def ground(x, y):
    return float(fl[int((x - X0) / STEP), int((y - Y0) / STEP), 0]) * 100


def lamp(x, y, z, kind, ev, radius, shadow=True):
    LIGHTS.append([round(x * 100, 1), round(y * 100, 1), z, kind, ev, radius, shadow])


R = random.uniform
report = []
for a, b, kind in WAYS:
    ax_, ay_ = ROOMS[a][:2]
    _, _, L, ux, uy = way(0.0, 0.0, a, b)
    yaw = math.degrees(math.atan2(uy, ux))
    nx, ny = -uy, ux                                            # to the right of the way

    def at(t, side=0.0):
        q = side + float(bend(a, b, t, L)[0])
        return ax_ + ux * t + nx * q, ay_ + uy * t + ny * q
    ts = [t for t in np.arange(0, L, 0.1) if min(float(room2d(*at(t), n)) for n in ROOMS) > (0.9 if kind != "rock" else 0.3)]
    t0, t1 = ts[0], ts[-1]
    report.append("%s-%s %s %.0f m" % (a, b, kind, t1 - t0))
    way0 = yaw
    if kind == "arch":
        n = int((t1 - t0) // 3.88)
        s0 = t0 + ((t1 - t0) - n * 3.88) / 2
        for i in range(n):
            x, y = at(s0 + i * 3.88, 0.2)
            put("Ind_Min_Tunnel_Wall_Log_Modular_02", x * 100, y * 100, -4, yaw)
            if i % 2 == 0:
                x, y = at(s0 + i * 3.88 + 2.81, 0.0)
                put("Ind_War_Light_Bulkhead_Metal_Caged_01", x * 100, y * 100, 309, yaw + 90, 0, 90)
                lamp(x, y, 288, "arch", 8.2, 900)
        k, t = 0, t0 - 4.5
        while t < t1 + 4.5:                                      # rails run on into the caverns
            x, y = at(t, -0.88)
            if free(x, y) > 0.5:
                put("Ind_Min_Rail_Metal_Pack_01_" + "CD"[k % 2], x * 100, y * 100, ground(x, y) - 1, yaw, s=0.511)
            t += 1.262
            k += 1
        t = t0 + R(3, 7)
        while t < t1:
            x, y = at(t, -0.88)
            m = random.choice(["Ind_Min_Cart_Metal_Old_01", "Ind_Min_Cart_Metal_Old_02", "Ind_Min_Cart_Log_Wood_Old_01"])
            put(m, x * 100, y * 100, 8, yaw + (0 if m.endswith("Metal_Old_02") else 90), s=1.25 if m.endswith("Metal_Old_01") else 1.0)
            t += R(11, 17)
        half = 2.35
    elif kind == "box":
        sc = 1.32
        n = int((t1 - t0) // (2.72 * sc))
        s0 = t0 + ((t1 - t0) - n * 2.72 * sc) / 2
        for i in range(n):
            m, turn = random.choice(["03", "04"]), random.random() < 0.5
            x, y = at(s0 + i * 2.72 * sc + (0.02 if turn else 2.76 * sc))
            put("Ind_Min_Tunnel_Wall_Log_Modular_" + m, x * 100, y * 100, -3, yaw + (180 if turn else 0), s=sc)
            if i % 2 == 0:
                x, y = at(s0 + (i + 0.5) * 2.72 * sc, 0.3)
                put("Ind_War_Light_Bulkhead_Metal_Caged_01", x * 100, y * 100, 268, yaw + 90, 0, 90)
                lamp(x, y, 246, "box", 7.4, 750)
        half = 1.75
    else:
        t, i = t0 + 0.4, 0
        while t < t1:
            hw = 1.95
            yaw = way0 + math.degrees(math.atan(float(bend(a, b, t, L)[1])))
            for sd in (-1, 1):
                x, y = at(t, sd * hw)
                put("His_Med_Beam_Wood_Worn_02", x * 100, y * 100, 126, yaw + R(-6, 6), R(-1.5, 1.5), R(-2, 2), (1.05, 1.05, 1.16))
            x, y = at(t, 0)
            put("His_Med_Beam_Wood_Worn_01", x * 100, y * 100, 264 + R(-2, 2), yaw + R(-1.5, 1.5), 0, 90 + R(-1.5, 1.5), (1.15, 1.15, 1.72))
            if i % 2 == 0:
                for q in (-0.9, 0.1, 1.0):                         # planks from set to set
                    x, y = at(t + 1.35, q + R(-0.15, 0.15))
                    put("Ind_Rub_Debris_Board_Wood_Old_02", x * 100, y * 100, 279, yaw + 90 + R(-3, 3), 0, 0, (4.0, 4.6, 4.2))
            if i % 3 == 1:
                x, y = at(t + 0.18, -hw + 0.32)
                put("Ind_War_Light_Bulkhead_Metal_Caged_01", x * 100, y * 100, 232, yaw - 90, 0, 0)
                lamp(x + ux * 0.25, y + uy * 0.25, 228, "rock", 7.0, 800)
            t += 2.7
            i += 1
        half = 1.7
    # broken rock along both walls, grit in the middle
    t = t0
    while t < t1:
        yaw = way0 + math.degrees(math.atan(float(bend(a, b, t, L)[1])))
        for sd in (-1, 1):
            if random.random() < 0.75:
                x, y = at(t + R(-0.5, 0.5), sd * (half + R(-0.1, 0.25)))
                put("Des_Wes_Rock_Sand_Weathered_25", x * 100, y * 100, R(-16, -9), yaw + random.choice([0, 180]) + R(-12, 12), R(-3, 3), R(-4, 4), (R(0.8, 1.2), R(0.7, 1.0), R(0.7, 1.1)))
        x, y = at(t, R(-1.2, 1.2))
        put("Des_Pak_Patch_Ground_Rocky_06", x * 100, y * 100, ground(x, y) + R(-2, 1), R(0, 360), R(-1, 1), R(-1, 1), (R(0.9, 1.3), R(0.9, 1.3), R(0.7, 1.0)))
        if random.random() < 0.25:
            x, y = at(t, R(-half, half))
            m = random.choice(["Ind_Min_Beam_Round_Wood_Worn_01", "Ind_Min_Beam_Square_Wood_Worn_04", "Ind_Min_Equipment_Hydraulic_Metal_Old_02"])
            put(m, x * 100, y * 100, ground(x, y) + (12 if "Hydraulic" in m else 5), yaw + R(-25, 25), -89 if "Hydraulic" in m else 0, 0)
        t += 2.1

for n, (cx, cy, a, b, h) in ROOMS.items():
    area = a * b
    for _ in range(int(area * 0.30)):                           # grit
        q, r = R(0, 2 * math.pi), math.sqrt(R(0, 0.85))
        x, y = cx + a * r * math.cos(q), cy + b * r * math.sin(q)
        if free(x, y) > 0.3:
            m = random.choice(["Des_Pak_Patch_Ground_Rocky_06", "Des_Pak_Patch_Ground_Rocky_06", "Coa_Har_Patch_Ground_Coarse_01"])
            put(m, x * 100, y * 100, ground(x, y) + R(-3, 1), R(0, 360), R(-1, 1), R(-1, 1), (R(1.0, 1.6), R(1.0, 1.6), R(0.7, 1.1)))
    done = 0
    for _ in range(900):                                         # fallen rock at the foot of the walls and pillars
        q, r = R(0, 2 * math.pi), R(0.2, 1.05)
        x, y = cx + a * r * math.cos(q), cy + b * r * math.sin(q)
        fr = free(x, y)
        if 0.15 < fr < 0.8 and min(way(x, y, p, w2)[0] for p, w2, _k in WAYS) > 3.2:
            put("Des_Wes_Rock_Sand_Weathered_25", x * 100, y * 100, R(-14, 2), R(0, 360), R(-8, 8), R(-8, 8), (R(0.9, 1.6), R(0.9, 1.6), R(1.0, 2.4)))
            for _k in range(2):
                put("For_Tro_Rock_S_03", x * 100 + R(-120, 120), y * 100 + R(-120, 120), 12, R(0, 360), R(0, 360), R(0, 360), R(2.5, 5.5))
            done += 1
            if done > area * 0.16:
                break
    ways = [(p, q2) for p, q2, _k in WAYS if n in (p, q2)]
    spots, tries = [], 0
    while len(spots) < 6 and tries < 4000:                        # covers and lamps: near the walls, not in a mouth, apart from each other
        tries += 1
        q, r = R(0, 2 * math.pi), R(0.35, 0.9)
        x, y = cx + a * r * math.cos(q), cy + b * r * math.sin(q)
        if free(x, y) > 1.3 and all(way(x, y, *wy)[0] > 3.0 for wy in ways) and all(math.hypot(x - u[0], y - u[1]) > 5.0 for u in spots):
            spots.append((x, y))
    for i, (x, y) in enumerate(spots):
        yaw = R(0, 360)
        ZOFF = ground(x, y)
        if i % 2 == 0:                                            # timber post under the roof with a lamp on it
            for q in (0, 1):
                put("His_Med_Beam_Wood_Worn_0" + "23"[q], x * 100, y * 100, 125 + q * 240, yaw, 0, 0, (1.3, 1.3, 1.1))
            dx, dy = cx - x, cy - y
            dl = max(0.1, math.hypot(dx, dy))
            ly = math.degrees(math.atan2(dy, dx))
            put("Ind_War_Light_Bulkhead_Metal_Caged_01", x * 100 + dx / dl * 22, y * 100 + dy / dl * 22, 268, ly - 90, 0, 0)
            lamp(x + dx / dl * 0.6, y + dy / dl * 0.6, 262, "room", 10.6, 2300)
        elif i == 1:
            put("Ind_Min_Cart_Metal_Old_02", x * 100, y * 100, 8, yaw)
            put("Ind_Min_Cart_Wheel_Metal_Old_01", x * 100 + 150, y * 100 + 40, 10, yaw + 40)
        elif i == 3:
            for q in range(5):                                    # stacked pit props
                put("His_Med_Beam_Wood_Worn_0%d" % random.choice([1, 2, 3]), x * 100, y * 100 + (q % 3 - 1) * 28 + (14 if q > 2 else 0), 14 + (q // 3) * 25, 90, 0, 90, (1.0, 1.0, 1.0))
            put("His_Med_Tools_Pickaxe_Metal_Old_03", x * 100 + 70, y * 100, 45, R(0, 360), -12, 160)
        else:
            put("Ind_Min_Cart_Metal_Old_01", x * 100, y * 100, 5, yaw, s=1.35)
            put("Ind_Con_Gear_HardHat_Plastic_Yellow_01", x * 100 + 95, y * 100, 6, R(0, 360))
            put("Ind_Min_Tool_Shovel_Old_01", x * 100 - 95, y * 100, 10, R(0, 360))
ZOFF = 0.0


def roof(x, y):
    i, j = int((x - X0) / STEP), int((y - Y0) / STEP)
    k = np.nonzero(D[i, j] < 0)[0]
    return (Z0 + k.max() * STEP) * 100 if len(k) else 0


SHAFTS = [[x * 100, y * 100, roof(x, y) - 25] for x, y in ((-1.5, -2.5), (41, 24), (-41, -20), (-38, 24))]
for n, (cx, cy, a, b, h) in ROOMS.items():                       # weak light without a source of its own, so that the walls can be made out
    for sg in (-1, 1):
        x, y = cx + sg * a * 0.42, cy - sg * b * 0.2
        LIGHTS.append([x * 100, y * 100, roof(x, y) * 0.62, "fill", 9.2, 2000, False])
json.dump({"tiles": tiles, "scatter": S, "lights": LIGHTS, "shafts": SHAFTS, "start": [0, -600, 110], "rooms": {k: [q * 100 for q in r] for k, r in ROOMS.items()},
           "floor": [[x * 100, y * 100, ground(x, y)] for x, y in [(ROOMS[n][0] + dx, ROOMS[n][1] + dy) for n in ROOMS for dx, dy in ((2, 1), (-2, 2), (1, -3))] if free(x, y) > 0.5]}, open(os.path.join(OUT, "scatter.json"), "w"))
print("\n".join(report))
print({k: len(q) for k, q in S.items()}, "lights", len(LIGHTS))
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
fig, axs = plt.subplots(1, 2, figsize=(20, 9))
axs[0].imshow(D[:, :, int((1.2 - Z0) / STEP)].T < 0, origin="upper", extent=(X0, X1, Y1, Y0), cmap="gray")
for m, col in (("Ind_Min_Tunnel_Wall_Log_Modular_02", "orange"), ("Ind_Min_Tunnel_Wall_Log_Modular_03", "brown"), ("Ind_Min_Tunnel_Wall_Log_Modular_04", "brown"), ("Ind_Min_Cart_Metal_Old_02", "red"), ("Ind_Min_Cart_Metal_Old_01", "red"), ("His_Med_Beam_Wood_Worn_02", "lime")):
    q = np.array(S.get(m, [[0] * 9])) / 100
    axs[0].plot(q[:, 0], q[:, 1], ".", c=col, ms=4)
axs[0].plot([l[0] / 100 for l in LIGHTS], [l[1] / 100 for l in LIGHTS], "*", c="gold", ms=9)
axs[1].imshow(D[:, int((0 - Y0) / STEP), :].T < 0, origin="lower", extent=(X0, X1, Z0, Z1), cmap="gray", aspect="auto")
plt.tight_layout()
plt.savefig(os.path.join(OUT, "plan.png"), dpi=60)
