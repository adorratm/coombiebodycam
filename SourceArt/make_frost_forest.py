"""A29: the 400 x 400 m frozen forest: terrain tiles (glb) + where everything stands (json). Run with any python that has numpy:
python3 SourceArt/make_frost_forest.py   -> Saved/Frost/tile_*.glb, Saved/Frost/scatter.json    then the editor job cb_build_frost.py
Units metres, x / y as in Unreal (glb is written y-up; the builder checks the result)."""
import json
import os
import struct
import sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Saved", "Frost")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(2612)
HALF, PLAY, STEP = 300.0, 200.0, 1.0       # terrain to 300 m, playable to about 195 m, then the mountains


def noise(x, y, cell, seed):
    """smooth value noise, -1..1"""
    r = np.random.default_rng(seed).uniform(-1, 1, (64, 64))
    u, v = x / cell + 32, y / cell + 32
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    f, g = u - i, v - j
    f, g = f * f * f * (f * (f * 6 - 15) + 10), g * g * g * (g * (g * 6 - 15) + 10)
    a, b, c, d = r[i % 64, j % 64], r[(i + 1) % 64, j % 64], r[i % 64, (j + 1) % 64], r[(i + 1) % 64, (j + 1) % 64]
    return (a * (1 - f) + b * f) * (1 - g) + (c * (1 - f) + d * f) * g


# clearings (x, y, radius), the lake, trails between them
CLEAR = [(0, 0, 17), (105, 70, 15), (-120, 95, 16), (70, -125, 15), (-95, -110, 17), (150, -45, 12), (-160, -10, 12), (15, 150, 13)]
LAKE = (-45, 45, 34, 22, 0.5)              # x, y, radii, turn
LINKS = [(0, 1), (0, 3), (0, 4), (1, 5), (5, 3), (3, 4), (4, 6), (6, 2), (2, 7), (7, 1), (0, 7)]
paths = []
for k, (a, b) in enumerate(LINKS):
    p, q = np.array(CLEAR[a][:2], float), np.array(CLEAR[b][:2], float)
    t = np.linspace(0, 1, 60)[:, None]
    d = q - p
    n = np.array([-d[1], d[0]]) / np.hypot(*d)
    bend = np.sin(t * np.pi) * rng.uniform(-0.22, 0.22) * np.hypot(*d) + np.sin(t * np.pi * 3) * rng.uniform(-6, 6) * np.sin(t * np.pi)
    paths.append(p + d * t + n * bend)
P = np.concatenate(paths)


def lake_d(x, y):
    c, s = np.cos(LAKE[4]), np.sin(LAKE[4])
    u, v = (x - LAKE[0]) * c + (y - LAKE[1]) * s, -(x - LAKE[0]) * s + (y - LAKE[1]) * c
    return np.hypot(u / LAKE[2], v / LAKE[3]) + 0.10 * noise(x, y, 11, 5)


def trail(x, y):
    """0 on a trail / in a clearing .. 1 away from it"""
    x, y = np.atleast_1d(x), np.atleast_1d(y)
    best = np.full(x.shape, 1e9)
    for i in range(0, len(P), 40):
        q = P[i:i + 40]
        best = np.minimum(best, np.min(np.hypot(x[..., None] - q[:, 0], y[..., None] - q[:, 1]), -1))
    t = np.clip((best - 1.6) / 2.6, 0, 1)
    for cx, cy, r in CLEAR:
        t = np.minimum(t, np.clip((np.hypot(x - cx, y - cy) + 1.5 * noise(x, y, 7, 6) - r) / 5.0, 0, 1))
    return t


def base(x, y):
    h = 5.5 * noise(x, y, 85, 1) + 2.4 * noise(x, y, 34, 2) + 0.8 * noise(x, y, 13, 3)
    r = np.maximum(np.abs(x), np.abs(y)) * 0.55 + np.hypot(x, y) * 0.45 + 9 * noise(x, y, 45, 4)
    e = np.clip((r - 176) / 75, 0, None)
    return h + 62 * np.minimum(e, 1.0) ** 1.35 * (1 + 0.22 * noise(x, y, 28, 8)) + 10 * np.clip(e - 1, 0, None)


def height(x, y):
    h = base(x, y)
    ld = lake_d(x, y)
    lake_h = float(base(np.array([LAKE[0]]), np.array([LAKE[1]]))[0]) - 2.2
    k = np.clip((ld - 1.0) / 0.55, 0, 1)
    k = k * k * (3 - 2 * k)
    h = lake_h * (1 - k) + h * k
    t = trail(x, y)
    return h - 0.22 * (1 - t) * (k > 0.9) + 0.10 * noise(x, y, 3.1, 7) * np.where(ld < 1.05, 0, 0.35 + 0.65 * t)


def glb(path, v, nrm, uv, col, idx):
    pos = np.stack([v[:, 0], v[:, 2], v[:, 1]], 1).astype("<f4")          # glTF: y up, x right, z towards you -> Unreal x, z, y
    nn = np.stack([nrm[:, 0], nrm[:, 2], nrm[:, 1]], 1).astype("<f4")
    bufs = [pos.tobytes(), nn.tobytes(), uv.astype("<f4").tobytes(), col.astype("<f4").tobytes(), idx.astype("<u4").tobytes()]
    views, off = [], 0
    for b, tgt in zip(bufs, (34962, 34962, 34962, 34962, 34963)):
        views.append({"buffer": 0, "byteOffset": off, "byteLength": len(b), "target": tgt})
        off += len(b)
    js = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "tile"}],
          "materials": [{"name": "Ground"}],
          "meshes": [{"name": os.path.basename(path)[:-4], "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2, "COLOR_0": 3}, "indices": 4, "material": 0}]}],
          "accessors": [{"bufferView": 0, "componentType": 5126, "count": len(pos), "type": "VEC3", "min": pos.min(0).tolist(), "max": pos.max(0).tolist()},
                        {"bufferView": 1, "componentType": 5126, "count": len(pos), "type": "VEC3"}, {"bufferView": 2, "componentType": 5126, "count": len(pos), "type": "VEC2"},
                        {"bufferView": 3, "componentType": 5126, "count": len(pos), "type": "VEC4"}, {"bufferView": 4, "componentType": 5125, "count": len(idx), "type": "SCALAR"}],
          "bufferViews": views, "buffers": [{"byteLength": off}]}
    j = json.dumps(js).encode()
    j += b" " * (-len(j) % 4)
    data = b"".join(bufs)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(j) + 8 + len(data)))
        f.write(struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(data), 0x004E4942) + data)


# ------------------------------------------------------------------ terrain, 6 x 6 tiles of 100 m
N = 6
size = 2 * HALF / N
m = int(size / STEP)
for a in range(N):
    for b in range(N):
        xs, ys = -HALF + a * size + np.arange(m + 1) * STEP, -HALF + b * size + np.arange(m + 1) * STEP
        X, Y = np.meshgrid(xs, ys, indexing="ij")
        H = height(X, Y)
        e = 0.6
        nx, ny = -(height(X + e, Y) - height(X - e, Y)) / (2 * e), -(height(X, Y + e) - height(X, Y - e)) / (2 * e)
        n = np.stack([nx, ny, np.ones_like(nx)], -1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        ld, t = lake_d(X, Y), trail(X, Y)
        wear = np.clip((1 - t) * (0.75 + 0.35 * noise(X, Y, 2.3, 9)), 0, 1) * (ld > 1.1)
        rock = np.clip((0.80 - n[..., 2]) / 0.12, 0, 1)
        ice = np.clip((1.02 - ld) / 0.05, 0, 1)
        col = np.stack([wear, rock, ice, np.ones_like(ice)], -1).reshape(-1, 4)
        i, j = np.meshgrid(np.arange(m), np.arange(m), indexing="ij")
        q = (i * (m + 1) + j).ravel()
        r, u, w = q + m + 1, q + 1, q + m + 2
        idx = np.stack([q, u, r, r, u, w], 1).ravel()
        cx, cy = xs[0] + size / 2, ys[0] + size / 2
        v = np.stack([X - cx, Y - cy, H], -1).reshape(-1, 3)
        glb(os.path.join(OUT, "tile_%d_%d.glb" % (a, b)), v, n.reshape(-1, 3), np.stack([X, Y], -1).reshape(-1, 2) / 3.0, col, idx)

# ------------------------------------------------------------------ scatter
S = {}


def drop(names, count, half, keep, scale, sink=0.0, tilt=0.0, gap=0.0, align=0.0):
    """count tries, keep(x, y, trail, lake, density) -> probability"""
    x, y = rng.uniform(-half, half, count), rng.uniform(-half, half, count)
    pr = keep(x, y, trail(x, y), lake_d(x, y))
    ok = rng.uniform(0, 1, count) < pr
    x, y = x[ok], y[ok]
    if gap:
        grid, sel = {}, []
        for i in range(len(x)):
            c = (int(x[i] // gap), int(y[i] // gap))
            if all((x[i] - x[k]) ** 2 + (y[i] - y[k]) ** 2 > gap * gap for dx in (-1, 0, 1) for dy in (-1, 0, 1) for k in grid.get((c[0] + dx, c[1] + dy), ())):
                grid.setdefault(c, []).append(i)
                sel.append(i)
        x, y = x[sel], y[sel]
    z = height(x, y)
    e = 0.7
    sx, sy = (height(x + e, y) - height(x - e, y)) / (2 * e), (height(x, y + e) - height(x, y - e)) / (2 * e)
    for i in range(len(x)):
        s = rng.uniform(*scale)
        nm = names[rng.integers(len(names))]
        pit = np.degrees(np.arctan(-sx[i])) * align + rng.uniform(-tilt, tilt)
        rol = np.degrees(np.arctan(sy[i])) * align + rng.uniform(-tilt, tilt)
        S.setdefault(nm, []).append([round(float(x[i]) * 100, 1), round(float(y[i]) * 100, 1), round(float(z[i] - sink * s) * 100, 1), round(float(pit), 1), round(float(rng.uniform(0, 360)), 1), round(float(rol), 1), round(float(s), 3)])


T = ["SM_Hemlock_%s" % c for c in "ABCDEF"]
wood = lambda x, y: np.clip(0.55 + 0.75 * noise(x, y, 26, 21), 0.12, 1)
far = lambda x, y: np.hypot(x, y) > 9
drop(T, 26000, 215, lambda x, y, t, l: (t > 0.9) * (l > 1.35) * wood(x, y) * far(x, y), (0.75, 1.35), 0.15, 2.0, gap=4.2)
drop(T, 30000, 290, lambda x, y, t, l: 1.0 * (np.maximum(np.abs(x), np.abs(y)) > 188), (0.9, 1.6), 0.35, 2.0, gap=4.6)
drop(["SM_DeadTree"], 900, 195, lambda x, y, t, l: (t > 0.8) * (l > 1.3) * 0.25, (0.8, 1.2), 0.1, 4, gap=9)
drop(["SM_Bush_%s" % c for c in "ABCD"], 9000, 200, lambda x, y, t, l: (t > 0.7) * (l > 1.25) * wood(x, y) * 0.6, (0.7, 1.3), 0.05, 4, gap=1.6)
drop(["SM_Fern_%s" % c for c in "ABCD"], 26000, 195, lambda x, y, t, l: (t > 0.45) * (l > 1.2) * np.clip(0.4 + noise(x, y, 14, 22), 0, 1), (0.7, 1.3), 0.03, 5, align=0.8)
drop(["SM_Grass_A", "SM_Grass_B"], 150000, 195, lambda x, y, t, l: (t > 0.25) * (l > 1.12) * np.clip(0.35 + noise(x, y, 9, 23), 0, 1), (0.7, 1.35), 0.03, 4, align=0.8)
drop(["SM_Rock_%s" % c for c in "ABCDEF"], 5200, 200, lambda x, y, t, l: (t > 0.6) * (l > 1.02) * np.clip(0.25 + noise(x, y, 19, 24), 0.06, 1), (0.6, 1.9), 0.22, 14, gap=1.3)
drop(["SM_Branch_%s" % c for c in "ABCDE"], 9000, 195, lambda x, y, t, l: (l > 1.15) * wood(x, y) * 0.6, (0.7, 1.3), -0.01, 4, align=1.0)
drop(["SM_Cliff_01", "SM_Cliff_02", "SM_Cliff_03", "SM_Cliff_04"], 420, 165, lambda x, y, t, l: (t > 0.99) * (l > 1.7) * (noise(x, y, 30, 25) > 0.25) * 0.5, (0.45, 0.85), 1.0, 6, gap=16)
drop(["SM_Cliff_01", "SM_Cliff_02", "SM_Cliff_03"], 2600, 245, lambda x, y, t, l: 1.0 * (np.abs(np.maximum(np.abs(x), np.abs(y)) * 0.55 + np.hypot(x, y) * 0.45 - 196) < 9), (0.9, 1.7), 2.2, 6, gap=9)
json.dump({"scatter": S, "start": [0, 0, float(height(np.array([0.0]), np.array([0.0]))[0]) * 100], "clear": [[c[0] * 100, c[1] * 100, float(height(np.array([float(c[0])]), np.array([float(c[1])]))[0]) * 100, c[2] * 100] for c in CLEAR],
           "tiles": [[a, b, (-HALF + (a + 0.5) * size) * 100, (-HALF + (b + 0.5) * size) * 100] for a in range(N) for b in range(N)]}, open(os.path.join(OUT, "scatter.json"), "w"))
print({k: len(v) for k, v in S.items()}, "total", sum(len(v) for v in S.values()))
if len(sys.argv) > 1:       # preview
    from PIL import Image
    g = np.linspace(-HALF, HALF, 600)
    X, Y = np.meshgrid(g, g, indexing="ij")
    H = height(X, Y)
    gx, gy = np.gradient(H)
    im = np.clip(150 + 60 * (gx - gy) / 1.0 + H * 0.6, 0, 255)
    im = np.stack([im * (0.6 + 0.4 * trail(X, Y)), im, im * np.where(lake_d(X, Y) < 1, 1.3, 1)], -1).clip(0, 255).astype("uint8")
    I = Image.fromarray(im)
    px = I.load()
    for k in S:
        if "Hemlock" in k or "Cliff" in k:
            for r in S[k]:
                i, j = int((r[1] / 100 + HALF)), int((r[0] / 100 + HALF))
                if 0 <= i < 600 and 0 <= j < 600:
                    px[i, j] = (20, 90, 30) if "Hem" in k else (200, 60, 40)
    I.save(sys.argv[1])
    sl = np.degrees(np.arctan(np.hypot(gx, gy)))
    print("slope play area p50 %.0f p95 %.0f; ring %.0f" % (np.percentile(sl[130:470, 130:470], 50), np.percentile(sl[130:470, 130:470], 95), np.percentile(sl[80:100, 200:400], 50)))
