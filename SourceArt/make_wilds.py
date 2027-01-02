"""A43: new open-air maps in the place of the old generated ones: forest, canyon, volcano. Terrain tiles (glb) + what stands where (json).
python3 SourceArt/make_wilds.py [forest canyon volcano desert river highway maze military airport harbor] [--png folder]  -> Saved/Wilds/<kind>/tile_*.glb, scatter.json   then the editor job cb_build_wilds.py
Units metres, x / y as in Unreal. Pieces are written with a wanted SIZE (metres): the builder reads the model's own bounds and scales it."""
import json
import os
import struct
import sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
args = [a for a in sys.argv[1:] if not a.startswith("--")]
PNG = sys.argv[sys.argv.index("--png") + 1] if "--png" in sys.argv else None
if PNG in args:
    args.remove(PNG)
KINDS = args or ["forest", "canyon", "volcano", "desert", "river", "highway", "maze", "military", "airport", "harbor"]
YARD = ("military", "airport", "harbor")
M, PN = "/Game/Megascans/3D_Assets/", "/Game/ThirdParty/PN_interactiveSpruceForest/Meshes/"
PL, MINE, PROP = "/Game/Megascans/3D_Plants/", "/Game/Scene_OldMine/Assets/Megascans/3D_Assets/", "/Game/CB/Env/Props/"


def noise(x, y, cell, seed):
    r = np.random.default_rng(seed).uniform(-1, 1, (64, 64))
    u, v = x / cell + 32, y / cell + 32
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    f, g = u - i, v - j
    f, g = f * f * f * (f * (f * 6 - 15) + 10), g * g * g * (g * (g * 6 - 15) + 10)
    a, b, c, d = r[i % 64, j % 64], r[(i + 1) % 64, j % 64], r[i % 64, (j + 1) % 64], r[(i + 1) % 64, (j + 1) % 64]
    return (a * (1 - f) + b * f) * (1 - g) + (c * (1 - f) + d * f) * g


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def glb(path, v, nrm, uv, col, idx):
    pos = np.stack([v[:, 0], v[:, 2], v[:, 1]], 1).astype("<f4")
    nn = np.stack([nrm[:, 0], nrm[:, 2], nrm[:, 1]], 1).astype("<f4")
    bufs = [pos.tobytes(), nn.tobytes(), uv.astype("<f4").tobytes(), col.astype("<f4").tobytes(), idx.astype("<u4").tobytes()]
    views, off = [], 0
    for b, tgt in zip(bufs, (34962, 34962, 34962, 34962, 34963)):
        views.append({"buffer": 0, "byteOffset": off, "byteLength": len(b), "target": tgt})
        off += len(b)
    acc = lambda i, t, n, c=5126, **k: dict({"bufferView": i, "componentType": c, "count": n, "type": t}, **k)
    js = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "tile"}], "materials": [{"name": "Ground"}],
          "meshes": [{"name": os.path.basename(path)[:-4], "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2, "COLOR_0": 3}, "indices": 4, "material": 0}]}],
          "accessors": [acc(0, "VEC3", len(pos), min=pos.min(0).tolist(), max=pos.max(0).tolist()), acc(1, "VEC3", len(pos)), acc(2, "VEC2", len(pos)), acc(3, "VEC4", len(pos)), acc(4, "SCALAR", len(idx), 5125)],
          "bufferViews": views, "buffers": [{"byteLength": off}]}
    j = json.dumps(js).encode()
    j += b" " * (-len(j) % 4)
    data = b"".join(bufs)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(j) + 8 + len(data)))
        f.write(struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(data), 0x004E4942) + data)


class Land:
    """clearings (x, y, r), links between them, pools (x, y, rx, ry, turn)"""
    def __init__(self, kind, seed, clear, links, pools, half, play, mesh, width, bend):
        self.kind, self.seed, self.clear, self.pools = kind, seed, clear, pools
        self.half, self.play, self.mesh, self.width = half, play, mesh, width
        self.rng = np.random.default_rng(seed)
        ps, ws = [], []
        for a, b in links:
            p, q = np.array(clear[a][:2], float), np.array(clear[b][:2], float)
            d = q - p
            L = np.hypot(*d)
            t = np.linspace(0, 1, max(20, int(L / 2)))[:, None]
            n = np.array([-d[1], d[0]]) / L
            ps.append(p + d * t + n * (np.sin(t * np.pi) * self.rng.uniform(-bend, bend) * L + np.sin(t * np.pi * 3) * np.sin(t * np.pi) * self.rng.uniform(-0.05, 0.05) * L))
            ws.append(np.full(len(t), self.rng.uniform(*width)))
        self.P, self.W = np.concatenate(ps), np.concatenate(ws)
        self.S, self.things, self.cache = {}, [], {}
        self.stream, self.wide, self.level, self.bridges, self.mesas, self.walls, self.lights, self.road, self.paved, self.sea = None, 7.0, 0.0, [], [], None, [], None, None, None

    def way(self, x, y):
        """metres from the edge of the nearest path / clearing, negative inside"""
        x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
        if self.walls is not None:                                           # negative = on the gravel between the walls, positive = the garden outside
            best = np.full(x.shape, 1e9)
            for i in range(0, len(self.walls), 32):
                q = self.walls[i:i + 32]
                best = np.minimum(best, np.min(np.hypot(np.maximum(np.maximum(q[:, 0] - x[..., None], x[..., None] - q[:, 2]), 0), np.maximum(np.maximum(q[:, 1] - y[..., None], y[..., None] - q[:, 3]), 0)), -1))
            out = np.maximum(np.abs(x), np.abs(y)) - self.maze
            return np.where(out > 0, out - 5.5, 0.55 - best)
        if self.paved is not None:                                           # slabs of concrete: x0, y0, x1, y1
            best = np.full(x.shape, 1e9)
            for a, b, c, d in self.paved:
                u, v = np.maximum(a - x, x - c), np.maximum(b - y, y - d)
                best = np.minimum(best, np.hypot(np.maximum(u, 0), np.maximum(v, 0)) + np.minimum(np.maximum(u, v), 0))
            for cx, cy, r in self.clear:
                best = np.minimum(best, np.hypot(x - cx, y - cy) - r)
            return best
        best = np.full(x.shape, 1e9)
        for i in range(0, len(self.P), 32):
            q, w = self.P[i:i + 32], self.W[i:i + 32]
            best = np.minimum(best, np.min(np.hypot(x[..., None] - q[:, 0], y[..., None] - q[:, 1]) - w, -1))
        for cx, cy, r in self.clear:
            best = np.minimum(best, np.hypot(x - cx, y - cy) - r)
        return best

    def pool(self, x, y):
        """< 1 inside a pool"""
        x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
        best = np.full(x.shape, 9.0)
        if self.stream is not None:
            best = self.bank(x, y) / self.wide + 0.10 * noise(x, y, 9, self.seed + 5) + 0.05 * noise(x, y, 3, self.seed + 6)
        for px, py, rx, ry, a in self.pools:
            c, s = np.cos(a), np.sin(a)
            u, v = (x - px) * c + (y - py) * s, -(x - px) * s + (y - py) * c
            best = np.minimum(best, np.hypot(u / rx, v / ry) + 0.10 * noise(x, y, 9, self.seed + 5) + 0.04 * noise(x, y, 3, self.seed + 6))
        return best

    def bank(self, x, y):
        """metres from the middle of the river"""
        x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
        best = np.full(x.shape, 1e9)
        for i in range(0, len(self.stream), 32):
            q = self.stream[i:i + 32]
            best = np.minimum(best, np.min(np.hypot(x[..., None] - q[:, 0], y[..., None] - q[:, 1]), -1))
        return best

    def lane(self, x, y):
        """metres from the middle of the motorway"""
        keep, self.stream = self.stream, self.road
        d = self.bank(x, y)
        self.stream = keep
        return d

    def mesa(self, x, y):
        """desert: metres inside the foot of the nearest table mountain"""
        x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
        best = np.full(x.shape, -1e9)
        for mx, my, rx, ry, a in self.mesas:
            c, s = np.cos(a), np.sin(a)
            u, v = (x - mx) * c + (y - my) * s, -(x - mx) * s + (y - my) * c
            best = np.maximum(best, (1 - np.hypot(u / rx, v / ry)) * min(rx, ry))
        best = np.minimum(best, self.way(x, y) - 7)                          # the road goes round them
        return best + 2.6 * noise(x, y, 13, self.seed + 11) + 1.2 * noise(x, y, 4.6, self.seed + 12) + 0.45 * noise(x, y, 2.1, self.seed + 13)

    def rim(self, x, y):
        return np.maximum(np.abs(x), np.abs(y)) * 0.55 + np.hypot(x, y) * 0.45

    def base(self, x, y):
        n, s = noise, self.seed
        if self.kind in YARD:
            r = self.rim(x, y) + 9 * n(x, y, 45, s + 4)
            d = self.way(x, y)
            amp = {"military": 1.0, "airport": 0.45, "harbor": 0.6}[self.kind]
            h = 0.05 * n(x, y, 30, s + 9) * (d < 0) + step(1, 45, d) * amp * (2.0 + 5.0 * n(x, y, 70, s + 1) + 1.8 * n(x, y, 27, s + 2)) + step(0.3, 6, d) * 0.3 * n(x, y, 10, s + 3) - 0.12 * step(0.2, 1.2, d)
            h = h + 46 * np.clip((r - self.play - 4) / 75, 0, 1) ** 1.3 * (1 + 0.25 * n(x, y, 28, s + 8))
            if self.sea is not None:                                         # quay wall, two slipways
                out = x - self.sea
                ramp = np.max([step(6.0, 4.4, np.abs(y - q)) for q in (-118.0, 96.0)], 0)
                low = self.level - 0.85 + 0.15 * n(x, y, 14, s + 12)
                k = step(0.0, 0.5, out) * (1 - ramp) + np.clip((out + 10) / 16, 0, 1) * ramp
                h = h * (1 - k) + low * k
            return h
        if self.kind == "maze":
            r = self.rim(x, y) + 7 * n(x, y, 45, s + 4)
            out = np.maximum(np.abs(x), np.abs(y)) - self.maze
            h = 0.10 * n(x, y, 17, s + 1) + step(4, 40, out) * (1.5 + 3.5 * n(x, y, 60, s + 2) + 1.4 * n(x, y, 24, s + 3))
            return h + 44 * np.clip((r - self.play - 2) / 70, 0, 1) ** 1.3 * (1 + 0.25 * n(x, y, 28, s + 8))
        if self.kind == "highway":                                           # the road on its bank, woods falling and rising beside it
            d = self.lane(x, y)
            low = 2.2 * n(x, y, 130, s + 1)
            h = low + step(8.5, 15, d) * (-1.1) + step(16, 60, d) * (1.6 + 5.0 * n(x, y, 70, s + 2) + 1.8 * n(x, y, 28, s + 3)) + 0.25 * step(10, 14, d) * n(x, y, 9, s + 9)
            r = self.rim(x, y) + 9 * n(x, y, 45, s + 4)
            return h + 46 * np.clip((r - self.play - 4) / 75, 0, 1) ** 1.3 * (1 + 0.25 * n(x, y, 28, s + 8)) * np.maximum(step(14, 45, d), step(40, 80, r - self.play))
        if self.kind == "forest":
            h = 6.5 * n(x, y, 80, s + 1) + 2.6 * n(x, y, 31, s + 2) + 0.8 * n(x, y, 12, s + 3)
            r = self.rim(x, y) + 9 * n(x, y, 45, s + 4)
            e = np.clip((r - self.play - 4) / 75, 0, None)
            return h + 48 * np.minimum(e, 1.0) ** 1.3 * (1 + 0.25 * n(x, y, 28, s + 8))
        if self.kind == "river":
            dr = self.bank(x, y)
            r = self.rim(x, y) + 9 * n(x, y, 45, s + 4)
            e = np.clip((r - self.play - 4) / 75, 0, 1)
            h = self.level + 1.7 + step(9, 60, dr) * (2.2 + 5.0 * n(x, y, 75, s + 1) + 1.8 * n(x, y, 30, s + 2)) + 0.45 * n(x, y, 12, s + 3)
            return np.maximum(h, self.level + 0.7) + 50 * e ** 1.3 * (1 + 0.25 * n(x, y, 28, s + 8)) * np.maximum(step(12, 45, dr), step(25, 60, r - self.play))
        if self.kind == "desert":                                            # dunes: round windward side, steeper lee side, flat along the road
            d = self.way(x, y)
            u, v = x * 0.86 + y * 0.5, -x * 0.5 + y * 0.86
            ph = u / 34 + 1.5 * n(x, y, 95, s + 1) + 0.45 * n(x, y, 33, s + 2)
            f = ph - np.floor(ph)
            crest = np.where(f < 0.70, step(0, 0.70, f), 1 - step(0.70, 1.0, f))
            h = (4.6 + 2.6 * n(x, y, 70, s + 4)) * crest * (0.62 + 0.5 * n(u, v * 0.5, 40, s + 5))
            far = np.clip((self.rim(x, y) + 10 * n(x, y, 45, s + 6) - self.play) / 85, 0, 1)
            return h * step(0, 16, d) * (1 + 1.4 * far) + 1.6 * n(x, y, 90, s + 7) + 44 * far ** 1.25
        if self.kind == "canyon":
            return 3.2 * n(x, y, 90, s + 1) + 0.9 * n(x, y, 24, s + 2) + 0.22 * n(x, y, 7, s + 3)
        return 2.6 * n(x, y, 85, s + 1) + 1.1 * n(x, y, 22, s + 2) + 0.35 * n(x, y, 6, s + 3)

    def wall(self, x, y):
        """canyon / volcano: rock that rises away from the ways, in steps"""
        n, s = noise, self.seed
        d = self.way(x, y)
        d = d + 2.3 * n(x, y, 12, s + 11) + 1.1 * n(x, y, 4.6, s + 12) + 0.45 * n(x, y, 2.1, s + 13)
        if self.kind == "canyon":
            tall = 1 + 0.30 * n(x, y, 60, s + 14)
            h = 2.2 * step(0.0, 3.2, d) + 12.5 * step(2.6, 5.4, d) + 2.0 * step(5.2, 9.5, d) + 9.5 * step(9.0, 11.6, d) + 3.5 * step(12, 24, d)
            far = np.clip((self.rim(x, y) - self.play) / 60, 0, 1)
            h = h * tall + step(0, 1, far) * (16 + 10 * n(x, y, 35, s + 15)) * (d > 0)
            return h + np.where(d > 8, 1.5 * n(x, y, 11, s + 16), 0)
        h = 1.6 * step(0.0, 2.6, d) + 4.6 * step(2.2, 4.8, d) + 5.5 * step(6.5, 10.5, d) * (0.6 + 0.8 * step(-0.2, 0.6, n(x, y, 30, s + 14)))
        e = np.clip((self.rim(x, y) - self.play) / 110, 0, None)
        h = h * (1 + 0.35 * n(x, y, 14, s + 15)) + 70 * np.minimum(e, 1) ** 1.2 * (1 + 0.3 * n(x, y, 30, s + 16))
        cone = np.hypot(x - 330, y + 180)                                   # the mountain itself, far off
        return h + 190 * np.clip(1 - cone / 260, 0, 1) ** 1.5 - 130 * np.clip(1 - cone / 46, 0, 1)

    def height(self, x, y):
        x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
        h = self.base(x, y)
        d = self.way(x, y)
        if self.kind in ("forest", "river"):
            h = h - 0.20 * (1 - step(0.0, 2.4, d + 0.5 * noise(x, y, 3, self.seed + 20))) + 0.10 * noise(x, y, 3.1, self.seed + 7)
        elif self.kind == "desert":
            m = self.mesa(x, y)
            h = h + 3.0 * step(-4.0, 1.0, m) + 11 * step(0.6, 3.6, m) + 1.5 * step(3.6, 6, m) + 9 * step(6.0, 8.6, m) + 2 * step(9, 20, m) + 0.04 * noise(x, y, 1.9, self.seed + 7)
        else:
            h = h + (self.wall(x, y) if self.kind in ("canyon", "volcano") else 0) + 0.02 * noise(x, y, 1.9, self.seed + 7) if self.kind in ("maze", "highway") + YARD else h + self.wall(x, y) + 0.07 * noise(x, y, 1.9, self.seed + 7)
        p = self.pool(x, y)
        if self.pools:
            lev = np.zeros(x.shape)
            dd = np.stack([np.hypot(x - q[0], y - q[1]) for q in self.pools], 0)
            lows = np.array([float(self.base(np.array([float(q[0])]), np.array([float(q[1])]))[0]) for q in self.pools])
            lev = lows[np.argmin(dd, 0)] - (1.5 if self.kind == "forest" else 1.3)
            k = step(1.0, 1.55, p) if self.kind == "forest" else step(1.0, 1.16, p)
            h = lev * (1 - k) + h * k
        if self.stream is not None:
            k = step(1.0, 1.75, p)
            h = self.level * (1 - k) + h * k
        if self.kind in ("forest", "river"):                                 # the bed under the water: to the knee
            h = h - 0.62 * (1 - step(0.5, 1.02, p))
        for bx, by, dx, dy, half, z in self.bridges:                         # the road comes up to both ends of the deck
            for sgn in (1, -1):
                k = 1 - step(3.2, 15, np.hypot(x - bx - dx * half * sgn, y - by - dy * half * sgn) + 2.5 * np.clip(half - np.abs((x - bx) * dx + (y - by) * dy), 0, 9))
                h = h * (1 - k) + (z - 0.03) * k
        return h

    def slope(self, x, y, e=0.7):
        return (self.height(x + e, y) - self.height(x - e, y)) / (2 * e), (self.height(x, y + e) - self.height(x, y - e)) / (2 * e)

    def tiles(self, out):
        n = 6
        size = 2 * self.half / n
        m = int(round(size / self.mesh))
        rows = []
        for a in range(n):
            for b in range(n):
                xs, ys = -self.half + a * size + np.arange(m + 1) * size / m, -self.half + b * size + np.arange(m + 1) * size / m
                X, Y = np.meshgrid(xs, ys, indexing="ij")
                H = self.height(X, Y)
                gx, gy = self.slope(X, Y, 0.5)
                nn = np.stack([-gx, -gy, np.ones_like(gx)], -1)
                nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
                d, p = self.way(X, Y), self.pool(X, Y)
                wear = np.clip(1 - step(-1.5, 2.2, d + 1.2 * noise(X, Y, 2.6, self.seed + 9)), 0, 1)
                if self.kind in YARD:
                    wear = 1 - step(-0.35, 0.35, d + 0.5 * noise(X, Y, 2.2, self.seed + 9) * (self.kind != "harbor"))
                    if self.kind == "military":                              # slabs broken up, earth between
                        wear *= np.clip(0.95 + 1.5 * noise(X, Y, 13, self.seed + 30) + 0.6 * noise(X, Y, 3.5, self.seed + 31), 0, 1)
                if self.kind == "highway":
                    wear = 1 - step(7.9, 8.5, self.lane(X, Y) + 0.35 * noise(X, Y, 2.6, self.seed + 9))
                if self.kind in ("forest", "river"):                          # trodden in the middle, green creeping in from the edge
                    wear *= np.clip(0.55 + 0.9 * noise(X, Y, 6.5, self.seed + 30) + 0.25 * noise(X, Y, 2.2, self.seed + 31), 0, 1)
                rock = np.clip(((0.80 if self.kind in ("forest", "river", "highway", "maze") + YARD else 0.84) - nn[..., 2]) / 0.14, 0, 1)
                if self.kind == "desert":
                    rock *= np.clip((self.mesa(X, Y) + 2.5) / 2, 0, 1)
                    wear *= np.clip(0.75 + 1.1 * noise(X, Y, 7, self.seed + 30) + 0.4 * noise(X, Y, 2.4, self.seed + 31), 0, 1)   # sand blown over the road
                special = np.clip((1.03 - p) / 0.06, 0, 1) * (1 if self.kind in ("forest", "river") else np.clip((nn[..., 2] - 0.90) / 0.06, 0, 1))
                big = np.clip(0.5 + 0.9 * noise(X, Y, 23, self.seed + 10), 0, 1)
                col = np.stack([wear, rock, special, big], -1).reshape(-1, 4)
                i, j = np.meshgrid(np.arange(m), np.arange(m), indexing="ij")
                q = (i * (m + 1) + j).ravel()
                r, u, w = q + m + 1, q + 1, q + m + 2
                cx, cy = xs[0] + size / 2, ys[0] + size / 2
                v = np.stack([X - cx, Y - cy, H], -1).reshape(-1, 3)
                glb(os.path.join(out, "tile_%d_%d.glb" % (a, b)), v, nn.reshape(-1, 3), np.stack([X, Y], -1).reshape(-1, 2) / 3.0, col, np.stack([q, u, r, r, u, w], 1).ravel())
                rows.append([a, b, cx * 100, cy * 100])
        return rows

    def drop(self, fam, models, count, half, keep, size, by="max", sink=0.0, tilt=0.0, gap=0.0, align=0.0, block=False, cull=0, shadow=True, trunk=0.0, mat=None):
        """count tries; keep(x, y, way, pool, steepness) -> probability. by: which extent `size` means, 'z' height or 'max' the longest side"""
        x, y = self.rng.uniform(-half, half, count), self.rng.uniform(-half, half, count)
        sx, sy = self.slope(x, y)
        ok = self.rng.uniform(0, 1, count) < keep(x, y, self.way(x, y), self.pool(x, y), np.degrees(np.arctan(np.hypot(sx, sy))))
        x, y = x[ok], y[ok]
        if gap and len(x):
            grid, sel = {}, []
            for i in range(len(x)):
                c = (int(x[i] // gap), int(y[i] // gap))
                if all((x[i] - x[k]) ** 2 + (y[i] - y[k]) ** 2 > gap * gap for dx in (-1, 0, 1) for dy in (-1, 0, 1) for k in grid.get((c[0] + dx, c[1] + dy), ())):
                    grid.setdefault(c, []).append(i)
                    sel.append(i)
            x, y = x[sel], y[sel]
        z = self.height(x, y)
        sx, sy = self.slope(x, y)
        rows = []
        for i in range(len(x)):
            rows.append([int(self.rng.integers(1000)), round(float(x[i]) * 100, 1), round(float(y[i]) * 100, 1), round(float(z[i]) * 100, 1),
                         round(float(np.degrees(np.arctan(-sx[i])) * align + self.rng.uniform(-tilt, tilt)), 1), round(float(self.rng.uniform(0, 360)), 1),
                         round(float(np.degrees(np.arctan(sy[i])) * align + self.rng.uniform(-tilt, tilt)), 1), round(float(self.rng.uniform(*size)) * 100, 1)])
        self.S[fam] = {"models": models, "by": by, "sink": sink, "block": block, "cull": cull, "shadow": shadow, "trunk": trunk, "mat": mat, "rows": rows}

    VEH = {"sf_mrap": 6.4, "sf_technical": 5.2, "sf_ambulance": 5.4, "sf_huey": 12.8, "sf_firetruck": 8.0, "sf_minibus": 5.0, "sf_bucket_truck": 9.3, "covered_car": 4.4, "sf_f16": 15.0, "sf_apache": 15.0}

    def thing(self, name, x, y, yaw=0.0, size=None, dz=0.0, pitch=0.0, roll=0.0, block=True, part=None, flat=True):
        """one of our own props or a pack model, set on the ground; size in metres of the longest side (None = as it is)"""
        size = size or self.VEH.get(name)
        if name == "old_military_crate":
            part = part or "old_military_crate_a"
        z = float(self.height(x, y)[0])
        if flat:                                                             # wide things stand on the lowest corner, not in the air
            z = float(min(self.height(x + a, y + b)[0] for a in (-0.8, 0, 0.8) for b in (-0.8, 0, 0.8))) * 0.6 + z * 0.4
        self.things.append([name, round(x * 100, 1), round(y * 100, 1), round((z + dz) * 100, 1), pitch, round(yaw, 1), roll, size, block, part])

    def reach(self, cell=0.5, limit=44.0):
        """share of the clearings that can be walked to from the first one"""
        g = np.arange(-self.play - 15, self.play + 15, cell)
        X, Y = np.meshgrid(g, g, indexing="ij")
        gx, gy = np.gradient(self.height(X, Y), cell)
        ok = (np.degrees(np.arctan(np.hypot(gx, gy))) < limit) & ((self.pool(X, Y) > 1.0) | (self.kind in ("forest", "river")))
        if self.walls is not None:
            ok &= ~((self.way(X, Y) > 0.1) & (np.maximum(np.abs(X), np.abs(Y)) < self.maze + 0.5))
        at = lambda c: (int((c[0] - g[0]) / cell), int((c[1] - g[0]) / cell))
        seen, todo = np.zeros(ok.shape, bool), [at(self.clear[0])]
        seen[todo[0]] = True
        while todo:
            i, j = todo.pop()
            for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
                if 0 <= a < len(g) and 0 <= b < len(g) and ok[a, b] and not seen[a, b]:
                    seen[a, b] = True
                    todo.append((a, b))
        return [bool(seen[at(c)]) for c in self.clear], float(seen.sum() * cell * cell), seen


def save(L, out, extra):
    rows = L.tiles(out)
    c0 = L.clear[0]
    d = {"kind": L.kind, "tiles": rows, "scatter": L.S, "things": L.things, "start": [c0[0] * 100, c0[1] * 100, float(L.height(c0[0], c0[1])[0]) * 100],
         "pools": [[p[0] * 100, p[1] * 100, float(L.height(p[0], p[1])[0]) * 100, p[2] * 100, p[3] * 100, float(np.degrees(p[4]))] for p in L.pools],
         "probe": [[round(float(x) * 100, 1), round(float(y) * 100, 1), round(float(L.height(x, y)[0]) * 100, 1)] for x, y in L.P[:: max(1, len(L.P) // 60)]], "nav": L.play + 8, "lights": L.lights}
    if L.kind == "forest":
        d["water"] = [[p[0] * 100, p[1] * 100, (float(L.base(np.array([float(p[0])]), np.array([float(p[1])]))[0]) - 1.57) * 100, p[2] * 290, p[3] * 290, float(np.degrees(p[4]))] for p in L.pools]
    if L.sea is not None:
        d["water"] = [[(L.sea + 1500) * 100, 0, L.level * 100, 300000, 400000, 0]]
    if L.stream is not None:
        d["water"] = [[0, 0, (L.level - 0.07) * 100, 2 * L.half * 100, 2 * L.half * 100, 0]]
    d.update(extra)
    if "begin" in extra:                                                     # where the player appears, when the first clearing has something standing in it
        bx, by = extra["begin"]
        d["start"] = [bx * 100, by * 100, float(L.height(bx, by)[0]) * 100]
    json.dump(d, open(os.path.join(out, "scatter.json"), "w"))
    ok, area, seen = L.reach()
    print(L.kind, "clearings reached", ok, "walkable %.0f m2" % area, {k: len(v["rows"]) for k, v in L.S.items()}, "things", len(L.things))
    if PNG:
        from PIL import Image
        g = np.arange(-L.half, L.half, 1.0)
        X, Y = np.meshgrid(g, g, indexing="ij")
        H = L.height(X, Y)
        gx, gy = np.gradient(H)
        sh = np.clip(0.55 + 0.35 * (gx - gy) / np.sqrt(1 + gx * gx + gy * gy) + H * 0.004, 0.05, 1)
        im = np.stack([sh * 200, sh * 190, sh * 170], -1)
        im[L.way(X, Y) < 0] *= (1.15, 1.05, 0.8)
        im[L.pool(X, Y) < 1] = (230, 90, 20) if L.kind == "volcano" else (40, 70, 90)
        I = Image.fromarray(np.clip(im, 0, 255).astype("uint8"))
        px = I.load()
        for k, col in (("spruce", (30, 90, 30)), ("rocks", (90, 40, 30)), ("cliff", (160, 30, 30))):
            for r in L.S.get(k, {"rows": []})["rows"]:
                i, j = int(r[1] / 100 + L.half), int(r[2] / 100 + L.half)
                if 0 <= i < len(g) and 0 <= j < len(g):
                    px[j, i] = col
        for t in L.things:
            i, j = int(t[1] / 100 + L.half), int(t[2] / 100 + L.half)
            for a in (-1, 0, 1):
                for b in (-1, 0, 1):
                    px[j + a, i + b] = (255, 255, 0)
        I.save(os.path.join(PNG, L.kind + ".png"))


def ring(L, c, n, r, f, turn=0.0):
    """f(x, y, angle towards the middle) n times round clearing c"""
    for k in range(n):
        a = 2 * np.pi * k / n + turn
        x, y = c[0] + np.cos(a) * r, c[1] + np.sin(a) * r
        f(x, y, np.degrees(a) + 180)


def camp(L, c, rng, tents=True):
    """table, fire, crates, lamp"""
    L.thing("stone_fire_pit", c[0], c[1], 0, block=True)
    L.thing("wooden_picnic_table", c[0] + 4, c[1] + 2.5, rng.uniform(0, 180))
    for a in (0.4, 2.6, 4.4):
        L.thing(M + "MossyLog/SM_MossyLog" if L.kind == "forest" else "dead_tree_trunk_02", c[0] + np.cos(a) * 2.7, c[1] + np.sin(a) * 2.7, np.degrees(a) + 90, 2.4)
    for k in range(4):
        L.thing(["wooden_crate_02", "wooden_military_crate", "metal_jerrycan_green", "plastic_crate_02", "cement_bag"][k], c[0] - 5 + rng.uniform(-1.4, 1.4), c[1] - 3 + rng.uniform(-1.4, 1.4), rng.uniform(0, 360))


# ======================================================================================== forest
def forest(out):
    clear = [(0, 0, 15), (92, 62, 13), (-104, 84, 15), (62, -112, 14), (-86, -98, 15), (132, -36, 11), (-142, -8, 11), (8, 134, 12), (128, 132, 11), (-20, -148, 10)]
    links = [(0, 1), (0, 3), (0, 4), (1, 5), (5, 3), (3, 9), (9, 4), (4, 6), (6, 2), (2, 7), (7, 1), (0, 7), (1, 8), (8, 7), (0, 6)]
    L = Land("forest", 4301, clear, links, [(-46, 40, 25, 16, 0.5), (74, -30, 12, 8, -0.7), (-60, -44, 9, 6, 1.1)], 300.0, 172.0, 1.0, (1.1, 1.9), 0.20)
    R, n, s = L.rng, noise, L.seed
    wood = lambda x, y: np.clip(0.55 + 0.75 * n(x, y, 26, s + 21), 0.10, 1)
    off = lambda x, y: np.maximum(np.abs(x), np.abs(y)) > 182
    tall = [PN + "full/high/spruce_full_0%d" % k for k in (1, 2, 3)]
    half = [PN + "half/high/spruce_half_0%d" % k for k in (1, 2, 3, 4)]
    L.drop("spruce", tall + half[:2], 21000, 192, lambda x, y, d, p, q: (d > 2.2) * (p > 1.5) * (q < 38) * wood(x, y), (15, 27), "z", 0.012, 1.5, gap=4.4, trunk=0.22)
    L.drop("spruce_far", tall, 20000, 292, lambda x, y, d, p, q: 1.0 * off(x, y), (17, 29), "z", 0.015, 1.5, gap=5.4)
    L.drop("spruce_young", [PN + "small/spruce_small_06", PN + "small/spruce_small_07"] + half[2:], 9000, 185, lambda x, y, d, p, q: (d > 1.2) * (p > 1.4) * wood(x, y) * 0.55, (1.2, 5.5), "z", 0.01, 3, gap=2.1, cull=16000)
    L.drop("fallen", [M + k for k in ("FallenPineTree/SM_FallenPineTree", "FallenFirTree/SM_FallenFirTree", "FallenTreeAssembly/SM_FallenTreeAssembly", "MossyLog/SM_MossyLog", "TreeLog/SM_TreeLog")], 900, 180,
           lambda x, y, d, p, q: (d > 3.5) * (p > 1.5) * (q < 22) * 0.35, (3.5, 9), "max", 0.03, 2, gap=13, align=0.9, block=True)
    L.drop("stumps", [M + k for k in ("FirTreeStump/SM_FirTreeStump", "BrokenPineStump/SM_BrokenPineStump", "LichenStump/SM_LichenStump", "TreeStumpB/SM_TreeStumpB", "OldStump/SM_OldStump", "ForestRootsA/SM_ForestRootsA")], 1500, 180,
           lambda x, y, d, p, q: (d > 1.5) * (p > 1.4) * (q < 30) * 0.4, (0.8, 2.0), "max", 0.06, 3, gap=7, align=0.6, block=True)
    L.drop("rocks", [M + k for k in ("MossyRock/SM_MossyRock", "MossyRocksA/SM_MossyRocksA", "MossyRocksB/SM_MossyRocksB", "IcelandicMossyRock/SM_IcelandicMossyRock", "MossyEmbankmentB/SM_MossyEmbankmentB", "MossyEmbankmentD/SM_MossyEmbankmentD")], 2600, 185,
           lambda x, y, d, p, q: (d > 1.6) * (p > 1.03) * np.clip(0.3 + n(x, y, 19, s + 24), 0.05, 1), (0.9, 4.2), "max", 0.16, 6, gap=5, align=0.7, block=True)
    L.drop("pebbles", [M + "MossyStonesPack/SM_MossyStonesPack_0%d" % k for k in range(4)], 5000, 175, lambda x, y, d, p, q: (p > 1.0) * (0.12 + 0.5 * (p < 1.5)), (0.25, 0.8), "max", 0.12, 8, gap=1.0, align=1, cull=7000, shadow=False)
    open_ = lambda d, k: np.where(d > 0.8, 1.0, np.where(d > -11, k, k * 0.4))                                # thinner where people walk, never bare
    L.drop("ferns", [PL + "FernB/SM_FernB_0%d" % k for k in range(5)], 52000, 178, lambda x, y, d, p, q: open_(d, 0.10) * (p > 1.15) * np.clip(0.40 + 1.1 * n(x, y, 12, s + 22), 0, 1), (0.6, 1.3), "max", 0.02, 6, align=0.9, cull=8500)
    L.drop("herbs", [PL + k for k in ("GroundCoverA/SM_GroundCover_02", "GroundCoverA/SM_GroundCover_04", "GroundCoverA/SM_GroundCover_06", "KidneyWeed/SM_KidneyWeed_V4", "KidneyWeed/SM_KidneyWeed_V5", "LeafyDandelions/SM_LeafyDandelions_01", "MattedPratia/SM_MattedPratia_03", "MattedPratia/SM_MattedPratia_06")], 105000, 176,
           lambda x, y, d, p, q: open_(d, 0.45) * (p > 1.08) * np.clip(0.38 + n(x, y, 8, s + 23), 0.05, 1), (0.3, 0.75), "max", 0.02, 5, align=1, cull=4200, shadow=False)
    L.drop("grass", [PL + "ThatchingGrass/SM_ThatchingGrass00_V%d" % k for k in (2, 6, 10, 13, 18)], 90000, 176,
           lambda x, y, d, p, q: open_(d, 0.5) * (p > 1.05) * np.clip(0.18 + 0.7 * (1 - wood(x, y)) + 0.7 * n(x, y, 7, s + 25), 0, 1), (0.35, 0.85), "max", 0.02, 5, align=0.9, cull=4500, shadow=False)
    L.drop("twigs", [PL + "DeadBranches/SM_DeadBranches_0%d" % k for k in range(6)] + [M + "WoodBranchA/SM_WoodBranchA", M + "WoodBranchB/SM_WoodBranchB"], 12000, 178, lambda x, y, d, p, q: (p > 1.1) * wood(x, y) * 0.45, (0.5, 1.7), "max", 0.0, 4, align=1, cull=6000)
    c = clear
    camp(L, c[1], R)
    L.thing("covered_car", c[1][0] - 6, c[1][1] + 5, 35)
    L.thing("sf_huey", c[2][0], c[2][1], 205, dz=-0.35, pitch=7, roll=11)                                   # the helicopter that never arrived
    for k in range(5):
        L.thing(["old_military_crate", "wooden_military_crate", "medical_box", "ammo_box", "metal_jerrycan_green"][k], c[2][0] + 5 + R.uniform(-2, 2), c[2][1] - 6 + R.uniform(-2, 2), R.uniform(0, 360), block=k < 2)
    L.thing("sf_technical", c[3][0] + 2, c[3][1] - 1, 300)                                                   # roadblock
    for k in range(4):
        L.thing("concrete_road_barrier", c[3][0] - 6 + k * 1.9, c[3][1] + 6 + 0.5 * k, 8 * k)
    L.thing("portable_generator", c[3][0] - 4, c[3][1] - 4, 40)
    L.thing("flood_lights", c[3][0] - 6, c[3][1] - 3, 120, part="flood_lights_standing_single_stand")
    for x, y, yaw, k in ((0, 0, 0, "GraveA/SM_GraveA_00"), (2.4, 0.3, 8, "GraveA/SM_GraveA_01"), (4.9, -0.2, -6, "GraveB/SM_GraveB"), (0.2, 3.4, 4, "GraveB/SM_GraveB"), (2.8, 3.5, -9, "GraveA/SM_GraveA_00"), (5.2, 3.2, 3, "GraveA/SM_GraveA_01"), (-2.6, 1.6, 20, "GraveB/SM_GraveB")):
        L.thing(M + k, c[4][0] - 2 + x, c[4][1] - 1 + y, 90 + yaw)                                           # the old graveyard
    for k in range(9):
        a = 2 * np.pi * k / 11 + 0.3
        L.thing(M + "MossyStoneWallA/SM_MossyStoneWallA" if k % 2 else M + "MossyStoneWallB/SM_MossyStoneWallB", c[4][0] + np.cos(a) * 11, c[4][1] + np.sin(a) * 11, np.degrees(a) + 90, None)
    camp(L, c[5], R)
    for k in range(6):                                                                                       # log yard
        L.thing("dead_tree_trunk_02", c[6][0] - 2 + (k % 3) * 1.15, c[6][1] + 1, 90 + R.uniform(-3, 3), dz=0.9 if k > 2 else 0.1)
    L.thing("sf_bucket_truck", c[6][0] + 5.5, c[6][1] - 4, 70)
    L.thing("wooden_axe", c[6][0] - 3.6, c[6][1] - 1.5, 20, dz=0.5, pitch=150, block=False)
    L.thing("sf_ambulance", c[7][0], c[7][1], 150)
    for k in range(3):
        L.thing(["old_bed_frame", "wheelchair_01", "medical_box"][k], c[7][0] + 3.5 + R.uniform(-1, 1), c[7][1] - 3 + 2 * k, R.uniform(0, 360), block=k < 2)
    camp(L, c[8], R)
    L.thing("covered_car", c[9][0], c[9][1], 80)
    ring(L, c[0], 5, 9.5, lambda x, y, a: L.thing(M + "MossyRock/SM_MossyRock", x, y, a, 1.9), 0.5)
    L.thing("old_military_crate", 4, -5, 30), L.thing("barrel_03", 5.4, -4.2, 0), L.thing("barrel_03", 5.0, -5.4, 0), L.thing("wooden_crate_02", -6, 4, 65)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildForest", "ground": "forest", "fog": {"density": 0.030, "falloff": 0.10, "color": [0.50, 0.58, 0.60]}})


# ======================================================================================== canyon and volcano
def canyon(out):
    clear = [(0, 0, 24), (96, 48, 19), (-98, 72, 22), (66, -100, 21), (-88, -92, 20), (148, -28, 15), (-154, -14, 16), (4, 138, 18), (130, 136, 15), (-34, -158, 14)]
    links = [(0, 1), (0, 3), (0, 4), (1, 5), (5, 3), (3, 9), (9, 4), (4, 6), (6, 2), (2, 7), (7, 1), (0, 7), (1, 8), (8, 7), (0, 2)]
    L = Land("canyon", 5202, clear, links, [], 270.0, 178.0, 0.75, (6.0, 9.5), 0.16)
    rocky(L, False)
    c, R = clear, L.rng
    CART = "Ind_Min_Cart_Metal_Old_01/SM_Ind_Min_Cart_Metal_Old_01"
    for k in range(3):                                                                                       # the mine entrance: carts, beams, rails
        L.thing(MINE + CART, c[2][0] - 4 + 2.6 * k, c[2][1] + 3, 90 + R.uniform(-8, 8))
    for k in range(5):
        L.thing(MINE + "His_Med_Beam_Wood_Worn_0%d/SM_His_Med_Beam_Wood_Worn_0%d" % (k + 1, k + 1), c[2][0] + 5 + R.uniform(-1.5, 1.5), c[2][1] - 5 + 0.5 * k, 10 * k)
    L.thing("sf_technical", c[1][0], c[1][1], 215)
    camp(L, (c[1][0] + 7, c[1][1] - 6), R)
    L.thing("sf_huey", c[3][0], c[3][1], 20, dz=-0.3, pitch=-6, roll=-13)
    for k in range(4):
        L.thing(["old_military_crate", "wooden_military_crate", "ammo_box", "metal_jerrycan_green"][k], c[3][0] - 6 + R.uniform(-2, 2), c[3][1] + 5 + R.uniform(-2, 2), R.uniform(0, 360), block=k < 2)
    L.thing("covered_car", c[4][0], c[4][1], 130), L.thing("covered_car", c[4][0] + 6.5, c[4][1] + 2, 95), L.thing("sf_minibus", c[4][0] - 6, c[4][1] - 3, 20)
    camp(L, c[5], R), camp(L, c[8], R)
    L.thing("sf_mrap", c[6][0], c[6][1], 60)
    for k in range(4):
        L.thing("concrete_road_barrier", c[6][0] + 6, c[6][1] - 4 + k * 1.9, 95)
    for k in range(7):
        L.thing("barrel_03", c[7][0] + R.uniform(-3, 3), c[7][1] + R.uniform(-3, 3), R.uniform(0, 360))
    L.thing("old_military_compressor", c[7][0] + 5, c[7][1], 40), L.thing("portable_generator", c[7][0] + 5, c[7][1] + 3, 10)
    L.thing("sf_firetruck", c[9][0], c[9][1], 340)
    L.thing("wooden_crate_02", -7, 6, 20), L.thing("old_military_crate", 7, -7, 50), L.thing("barrel_03", 8.2, -6, 0), L.thing("barrel_03", 8.0, -7.2, 0)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildCanyon", "ground": "canyon", "fog": {"density": 0.010, "falloff": 0.06, "color": [0.80, 0.56, 0.36]}})


def volcano(out):
    clear = [(0, 0, 21), (88, 56, 18), (-92, 78, 20), (74, -96, 19), (-80, -104, 19), (146, -22, 14), (-150, -20, 15), (10, 136, 17), (128, 134, 14), (-10, -158, 13)]
    links = [(0, 1), (0, 3), (0, 4), (1, 5), (5, 3), (3, 9), (9, 4), (4, 6), (6, 2), (2, 7), (7, 1), (0, 7), (1, 8), (8, 7), (0, 2)]
    L = Land("volcano", 6103, clear, links, [], 290.0, 176.0, 0.8, (5.0, 8.5), 0.17)
    # lava lies beside the ways, its edge just off the walked ground, and lights them
    for k, i in enumerate(np.linspace(8, len(L.P) - 9, 40).astype(int)):
        t = L.P[min(i + 3, len(L.P) - 1)] - L.P[max(i - 3, 0)]
        if not 1 < np.hypot(*t) < 30 or len(L.pools) > 11:
            continue
        t = t / np.hypot(*t)
        rx, ry = L.rng.uniform(9, 16), L.rng.uniform(4.5, 7)
        for side in ((1, -1) if k % 2 else (-1, 1)):
            q = L.P[i] + np.array([-t[1], t[0]]) * side * (L.W[i] + ry * 0.93)
            if float(L.way(q[0], q[1])[0]) > ry * 0.72 and all(np.hypot(q[0] - c[0], q[1] - c[1]) > c[2] + 6 for c in clear) and all(np.hypot(q[0] - o[0], q[1] - o[1]) > 34 for o in L.pools):
                L.pools.append((float(q[0]), float(q[1]), float(rx), float(ry), float(np.arctan2(t[1], t[0]))))
                break
    rocky(L, True)
    c, R = clear, L.rng
    camp(L, c[1], R)
    L.thing("sf_mrap", c[3][0], c[3][1], 110), L.thing("sf_huey", c[2][0], c[2][1], 60, dz=-0.3, pitch=5, roll=10)
    for k in range(6):
        L.thing("barrel_03", c[4][0] + R.uniform(-3, 3), c[4][1] + R.uniform(-3, 3), R.uniform(0, 360))
    L.thing("sf_firetruck", c[4][0] + 6, c[4][1] - 5, 30), L.thing("covered_car", c[5][0], c[5][1], 70), L.thing("sf_technical", c[6][0], c[6][1], 200)
    camp(L, c[7], R)
    L.thing("covered_car", c[8][0], c[8][1], 10), L.thing("old_military_compressor", c[9][0], c[9][1], 40)
    L.thing("portable_generator", 7, 5, 60), L.thing("old_military_crate", -7, -6, 15), L.thing("wooden_crate_02", -8, -4.6, 75)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildVolcano", "ground": "volcano", "fog": {"density": 0.011, "falloff": 0.07, "color": [0.42, 0.25, 0.18]}})


BOARD = M + "OldWoodenBoards/Variations/SM_WoodenBoard_05_INSIDE_Plank"


def put(L, fam, models, rows, by="max", block=True):
    """exact places: pick, x, y, z, pitch, yaw, roll, size (metres); z = where the lowest point of the model goes"""
    f = L.S.setdefault(fam, {"models": models, "by": by, "sink": 0.0, "block": block, "cull": 0, "shadow": True, "trunk": 0.0, "mat": None, "rows": []})
    for k, x, y, z, pi, ya, ro, size in rows:
        f["rows"].append([k, round(x * 100, 1), round(y * 100, 1), round(z * 100, 1), pi, round(ya, 2), ro, round(size * 100, 1)])


def box(L, mat, rows, block=True):
    """cubes: x, y, z of the middle, sx, sy, sz, yaw, pitch, roll (metres, degrees)"""
    f = L.S.setdefault("box_" + mat + ("" if block else "_thin"), {"box": mat, "block": block, "models": [], "cull": 0, "shadow": block, "trunk": 0, "mat": None, "rows": []})
    f["rows"] += [[round(float(v), 3) for v in q] for q in rows]


def bridge(L, b):
    """wooden road bridge: poles along, planks across, posts and rails"""
    bx, by, dx, dy, half, z = b
    R, yaw = L.rng, np.degrees(np.arctan2(dy, dx))
    at = lambda t, side: (bx + dx * t - dy * side, by + dy * t + dx * side)
    planks = []
    n = int(half * 2 / 0.56)
    for k in range(n + 1):
        t = -half + 2 * half * k / n
        planks.append((k % 2, *at(t, R.uniform(-0.08, 0.08)), z - 0.15 + R.uniform(-0.012, 0.012), 0, yaw + R.uniform(-1.2, 1.2), 0, 4.5))      # the model lies along its y axis
    put(L, "deck", [BOARD, BOARD + "2"], planks)
    poles, posts = [], []
    m = int(np.ceil(half * 2 / 4.4))
    for side in (-1.75, 0, 1.75):
        for k in range(m):
            poles.append((0, *at(-half + 2 * half * (k + 0.5) / m, side), z - 0.42, 0, yaw + 90, 0, 5.6))
    for side in (-2.12, 2.12):
        for k in range(m):
            poles.append((0, *at(-half + 2 * half * (k + 0.5) / m, side), z + 0.92, 0, yaw + 90 + R.uniform(-0.8, 0.8), 0, 4.9))
        for k in range(m + 1):
            posts.append((k % 2, *at(-half + 2 * half * k / m, side), z - 1.35, R.uniform(-2, 2), R.uniform(0, 360), R.uniform(-2, 2), 2.5))
            posts.append((k % 2, *at(-half + 2 * half * k / m, side), z - 3.6, 0, R.uniform(0, 360), 0, 2.6))
    put(L, "poles", [M + "OldWoodenPole/SM_OldWoodenPole"], poles)
    put(L, "posts", [MINE + "His_Med_Beam_Wood_Worn_0%d/SM_His_Med_Beam_Wood_Worn_0%d" % (k, k) for k in (2, 3)], posts)


def ruin(L, x, y, w, h, yaw, holes=0.3):
    """what is left of a stone house"""
    R, a = L.rng, np.radians(yaw)
    for side, length, off, turn in ((0, w, -h / 2, 0), (1, w, h / 2, 0), (2, h, -w / 2, 90), (3, h, w / 2, 90)):
        n = max(1, int(round(length / 4.1)))
        for k in range(n):
            if R.uniform() < holes and not (k == 0 and side == 0):
                continue
            t = -length / 2 + length * (k + 0.5) / n
            u, v = (t, off) if turn == 0 else (off, t)
            for lay in range(2 if R.uniform() < 0.55 else 1):
                L.thing(M + "StoneWall/SM_StoneWall", x + u * np.cos(a) - v * np.sin(a), y + u * np.sin(a) + v * np.cos(a), yaw + turn + R.uniform(-1.5, 1.5) + 180 * lay, 4.4, dz=-0.15 + 1.22 * lay)
    for k in range(3):
        L.thing(MINE + "His_Med_Beam_Wood_Worn_03/SM_His_Med_Beam_Wood_Worn_03", x + R.uniform(-w / 3, w / 3), y + R.uniform(-h / 3, h / 3), R.uniform(0, 360), 3.4, dz=0.05, pitch=90 + R.uniform(-8, 8))


def desert(out):
    clear = [(0, 0, 20), (98, 40, 17), (-96, 66, 19), (70, -104, 18), (-90, -88, 19), (150, -30, 14), (-152, -16, 14), (6, 140, 17), (128, 134, 14), (-24, -154, 13)]
    links = [(6, 0), (0, 1), (1, 5), (0, 3), (3, 9), (9, 4), (2, 7), (7, 8)]                                 # the road; over the dunes one walks anywhere
    L = Land("desert", 7104, clear, links, [], 290.0, 176.0, 0.9, (3.6, 4.2), 0.10)
    L.mesas = [(-40, 104, 24, 15, 0.5), (62, 92, 20, 15, -0.4), (36, -56, 15, 11, 0.9), (-46, -42, 17, 12, -0.7), (128, -92, 26, 17, 0.3), (-140, 42, 17, 24, 0.2), (-146, -74, 20, 16, 0.5), (20, -196, 40, 22, 0.1), (196, 60, 24, 40, 0.1), (-70, 190, 46, 22, -0.1), (-206, 130, 30, 40, 0.3)]
    R, n, s, c = L.rng, noise, L.seed, clear
    big = [M + k for k in ("GraniteRockAssembly/SM_GraniteRockAssembly", "IcelandicBoulder/SM_IcelandicBoulder", "HovsBeachRock/SM_HovsBeachRock", "IcelandicMossyRocks/SM_IcelandicMossyRocks")]
    L.drop("cliff", big, 30000, 240, lambda x, y, d, p, q: (q > 45) * (L.mesa(x, y) > 0.3) * (L.mesa(x, y) < 10) * 0.8, (3.4, 8.0), "max", 0.34, 24, gap=4.3, align=0.55, block=True, mat="rock")
    L.drop("rocks", big + [MINE + "For_Tro_Rock_S_03/SM_For_Tro_Rock_S_03"], 9000, 220, lambda x, y, d, p, q: (q < 40) * (d > 1) * np.clip(0.03 + 0.8 * step(-12, -2, L.mesa(x, y)) * (L.mesa(x, y) < 1), 0, 1) * 0.6, (0.6, 2.9), "max", 0.24, 16, gap=3.0, align=0.5, block=True, mat="rock")
    L.drop("pebbles", [MINE + "For_Tro_Rock_S_03/SM_For_Tro_Rock_S_03", MINE + "Des_Wes_Rock_Sand_Weathered_25/SM_Des_Wes_Rock_Sand_Weathered_25"], 16000, 182,
           lambda x, y, d, p, q: (q < 24) * np.clip(0.05 + 0.5 * step(-16, -2, L.mesa(x, y)) + 0.35 * n(x, y, 12, s + 26), 0, 1) * 0.5, (0.10, 0.45), "max", 0.2, 25, align=1, cull=6000, shadow=False, mat="rock")
    L.drop("bushes", [PL + "DeadBroomBush/SM_DeadBroomBush_V%d" % k for k in range(1, 10)], 8000, 190, lambda x, y, d, p, q: (q < 24) * (d > -2) * np.clip(-0.05 + 0.7 * n(x, y, 22, s + 27) + 0.3 * step(-18, -3, L.mesa(x, y)), 0.01, 1) * 0.5, (0.5, 1.4), "max", 0.03, 6, gap=1.6, align=0.8, cull=11000)
    L.drop("grass", [PL + "ThatchingGrass/SM_ThatchingGrass00_V%d" % k for k in (2, 6, 10, 13, 18)], 42000, 184,
           lambda x, y, d, p, q: (q < 26) * (d > -1) * np.clip(-0.18 + 0.9 * n(x, y, 15, s + 28), 0, 1) * 0.6, (0.3, 0.75), "max", 0.03, 7, align=0.9, cull=5000, shadow=False)
    L.drop("stems", ["PROP:dead_quiver_trunk", "PROP:dead_tree_trunk_02"], 700, 184, lambda x, y, d, p, q: (q < 20) * (d > 1) * 0.35, (1.6, 3.8), "max", 0.05, 5, gap=19, align=0.7, block=True)
    # the convoy that stopped on the road
    for k, (name, t) in enumerate((("sf_mrap", 0.18), ("sf_technical", 0.27), ("covered_car", 0.40), ("sf_minibus", 0.52), ("sf_firetruck", 0.62), ("covered_car", 0.74), ("covered_car", 0.80))):
        a, b = np.array(c[6][:2]), np.array(c[0][:2])
        i = int(np.argmin(np.hypot(*(L.P - (a + (b - a) * t)).T)))
        d = L.P[min(i + 4, len(L.P) - 1)] - L.P[max(i - 4, 0)]
        L.thing(name, L.P[i][0] + (1.2 if k % 2 else -1.4) * -d[1] / np.hypot(*d), L.P[i][1] + (1.2 if k % 2 else -1.4) * d[0] / np.hypot(*d), np.degrees(np.arctan2(d[1], d[0])) + R.uniform(-28, 28), dz=-0.08)
    for k in range(5):                                                                                       # checkpoint
        L.thing("concrete_road_barrier", 9 + (k % 2) * 1.5, -7 + k * 3.1, 88 + 6 * k)
    L.thing("flood_lights", 12, 8, 220, part="flood_lights_standing_single_stand"), L.thing("portable_generator", 13, 6, 40)
    L.thing("old_military_crate", -7, 7, 30), L.thing("barrel_03", -8.4, 6, 0), L.thing("barrel_03", -8.2, 7.4, 0), L.thing("wooden_crate_02", -6, 8.6, 65)
    for x, y, w, h, yaw in ((-6, 4, 8.4, 8.4, 12), (7, 2, 12.4, 8.4, -8), (1, -9, 8.4, 4.2, 70)):              # the old hamlet
        ruin(L, c[2][0] + x, c[2][1] + y, w, h, yaw)
    for k in range(6):
        L.thing("barrel_03", c[2][0] + R.uniform(-12, 12), c[2][1] + R.uniform(-3, 3), R.uniform(0, 360))
    ruin(L, c[4][0] + 5, c[4][1] + 3, 12.4, 8.4, 25), ruin(L, c[4][0] - 8, c[4][1] - 4, 8.4, 8.4, -10)
    camp(L, c[1], R), L.thing("sf_technical", c[1][0] - 7, c[1][1] + 5, 205)
    L.thing("sf_apache", c[3][0], c[3][1], 65, 15.0, dz=-0.6, pitch=-7, roll=14)
    for k in range(4):
        L.thing(["old_military_crate", "wooden_military_crate", "ammo_box", "metal_jerrycan_green"][k], c[3][0] - 7 + R.uniform(-2, 2), c[3][1] + 6 + R.uniform(-2, 2), R.uniform(0, 360), block=k < 2)
    L.thing("sf_bucket_truck", c[5][0], c[5][1], 100), L.thing("covered_car", c[6][0], c[6][1] + 5, 15)
    for k in range(8):
        L.thing("barrel_03", c[7][0] + R.uniform(-4, 4), c[7][1] + R.uniform(-4, 4), R.uniform(0, 360))
    L.thing("old_military_compressor", c[7][0] + 7, c[7][1], 40), L.thing("sf_mrap", c[7][0] - 7, c[7][1] - 3, 320)
    camp(L, c[8], R), L.thing("sf_ambulance", c[9][0], c[9][1], 340)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildDesert", "ground": "desert", "fog": {"density": 0.012, "falloff": 0.05, "color": [0.86, 0.66, 0.44]}})


def river(out):
    clear = [(44, 4, 15), (112, 62, 14), (-98, 82, 15), (84, -104, 15), (-92, -92, 15), (152, -24, 12), (-148, -8, 12), (-34, 140, 13), (118, 136, 12), (34, -152, 11), (-54, 2, 14)]
    links = [(10, 0), (0, 1), (0, 3), (1, 5), (5, 3), (3, 9), (9, 4), (10, 4), (4, 6), (6, 2), (2, 7), (7, 8), (8, 1), (10, 2), (0, 8)]
    L = Land("river", 8105, clear, links, [], 300.0, 172.0, 1.0, (1.6, 2.4), 0.06)
    yy = np.linspace(-330, 330, 500)
    L.stream, L.wide = np.stack([-4 + 20 * np.sin(yy / 52 + 0.4) + 11 * np.sin(yy / 23 + 1.0), yy], 1), 7.0
    R, n, s, c = L.rng, noise, L.seed, clear
    for a, b in ((10, 0), (9, 4), (7, 8)):                                                                   # where the three roads cross
        k0 = sum(max(20, int(np.hypot(*(np.array(c[q][:2], float) - np.array(c[p][:2], float))) / 2)) for p, q in links[:links.index((a, b))])
        k1 = k0 + max(20, int(np.hypot(*(np.array(c[b][:2], float) - np.array(c[a][:2], float))) / 2))
        P = L.P[k0:k1]
        i = int(np.argmin(L.bank(P[:, 0], P[:, 1])))
        d = P[min(i + 5, len(P) - 1)] - P[max(i - 5, 0)]
        d = d / np.hypot(*d)
        j = int(np.argmin(np.hypot(*(L.stream - P[i]).T)))
        t = L.stream[j + 2] - L.stream[j - 2]
        L.bridges.append((float(P[i][0]), float(P[i][1]), float(d[0]), float(d[1]), float(np.clip(11.5 / max(0.5, abs(d[0] * t[1] - d[1] * t[0]) / np.hypot(*t)), 11.5, 18)), L.level + 1.75))
    wood = lambda x, y: np.clip(0.10 + 1.15 * n(x, y, 30, s + 21) + 0.5 * step(90, 160, L.rim(x, y)), 0.0, 1)
    off = lambda x, y: np.maximum(np.abs(x), np.abs(y)) > 182
    free = lambda x, y: np.all([np.hypot(x - b[0], y - b[1]) > b[4] + 7 for b in L.bridges], 0)
    tall = [PN + "full/high/spruce_full_0%d" % k for k in (1, 2, 3)]
    half = [PN + "half/high/spruce_half_0%d" % k for k in (1, 2, 3, 4)]
    L.drop("spruce", tall + half[:2], 21000, 192, lambda x, y, d, p, q: (d > 3) * (p > 2.0) * (q < 38) * wood(x, y) * free(x, y), (13, 26), "z", 0.012, 1.5, gap=4.8, trunk=0.22)
    L.drop("spruce_far", tall, 20000, 292, lambda x, y, d, p, q: 1.0 * off(x, y) * (p > 1.7), (17, 29), "z", 0.015, 1.5, gap=5.4)
    L.drop("spruce_young", [PN + "small/spruce_small_06", PN + "small/spruce_small_07"] + half[2:], 7000, 185, lambda x, y, d, p, q: (d > 1.5) * (p > 1.8) * (wood(x, y) * 0.5 + 0.04) * free(x, y), (1.2, 5.5), "z", 0.01, 3, gap=2.4, cull=16000)
    L.drop("fallen", [M + k for k in ("FallenPineTree/SM_FallenPineTree", "FallenFirTree/SM_FallenFirTree", "MossyLog/SM_MossyLog", "TreeLog/SM_TreeLog")], 900, 180, lambda x, y, d, p, q: (d > 3.5) * (q < 24) * np.where(p < 1.6, 0.5, 0.25 * wood(x, y)) * free(x, y), (3.5, 8), "max", 0.05, 3, gap=13, align=0.9, block=True)
    stones = [M + k for k in ("MossyRock/SM_MossyRock", "MossyRocksA/SM_MossyRocksA", "MossyRocksB/SM_MossyRocksB", "IcelandicMossyRock/SM_IcelandicMossyRock", "IcelandicBoulder/SM_IcelandicBoulder")]
    L.drop("rocks", stones, 9000, 185, lambda x, y, d, p, q: free(x, y) * (d > 1.0) * np.where(p < 1.45, 0.55 * np.clip(0.4 + n(x, y, 14, s + 24), 0, 1), 0.05), (0.6, 3.0), "max", 0.22, 10, gap=2.6, align=0.6, block=True)
    L.drop("pebbles", [M + "MossyStonesPack/SM_MossyStonesPack_0%d" % k for k in range(4)], 52000, 178, lambda x, y, d, p, q: np.where(p < 1.4, 0.75, 0.03), (0.2, 0.8), "max", 0.15, 10, gap=0.55, align=1, cull=7000, shadow=False)
    open_ = lambda d, k: np.where(d > 0.8, 1.0, np.where(d > -11, k, k * 0.4))
    L.drop("ferns", [PL + "FernB/SM_FernB_0%d" % k for k in range(5)], 30000, 178, lambda x, y, d, p, q: open_(d, 0.05) * (p > 1.5) * np.clip(0.9 * wood(x, y) + 0.5 * n(x, y, 12, s + 22), 0, 1), (0.6, 1.3), "max", 0.02, 6, align=0.9, cull=8500)
    L.drop("herbs", [PL + k for k in ("GroundCoverA/SM_GroundCover_02", "GroundCoverA/SM_GroundCover_04", "GroundCoverA/SM_GroundCover_06", "KidneyWeed/SM_KidneyWeed_V4", "LeafyDandelions/SM_LeafyDandelions_01", "MattedPratia/SM_MattedPratia_03", "MattedPratia/SM_MattedPratia_06")], 95000, 176,
           lambda x, y, d, p, q: open_(d, 0.3) * (p > 1.35) * np.clip(0.35 + n(x, y, 8, s + 23), 0.05, 1), (0.3, 0.75), "max", 0.02, 5, align=1, cull=4200, shadow=False)
    L.drop("grass", [PL + "WheatGrassA/SM_WheatGrass00_V%d" % k for k in (2, 4, 5)] + [PL + "ThatchingGrass/SM_ThatchingGrass00_V%d" % k for k in (2, 6, 10)], 150000, 176,
           lambda x, y, d, p, q: open_(d, 0.35) * (p > 1.3) * np.clip(0.55 * (1 - wood(x, y)) + 0.8 * n(x, y, 9, s + 25), 0, 1), (0.4, 0.95), "max", 0.02, 5, align=0.9, cull=5000, shadow=False)
    for b in L.bridges:
        bridge(L, b)
    camp(L, c[0], R), L.thing("covered_car", c[0][0] + 7, c[0][1] + 6, 200), L.thing("wooden_crate_02", c[0][0] - 6, c[0][1] + 5, 30)
    L.thing("sf_firetruck", c[1][0], c[1][1], 130)
    for k in range(7):                                                                                       # field wall
        L.thing(M + "MossyStoneWallB/SM_MossyStoneWallB", c[1][0] - 14 + 4.1 * k, c[1][1] - 12 + 0.6 * (k % 2), 4 * (k % 3) - 4, None)
    ruin(L, c[2][0] - 3, c[2][1] + 2, 12.4, 8.4, 20), L.thing(M + "WoodenWheelbarrow/SM_WoodenWheelbarrow", c[2][0] + 6, c[2][1] - 5, 40)
    L.thing("sf_technical", c[3][0], c[3][1], 300), L.thing("portable_generator", c[3][0] + 5, c[3][1] + 3, 30)
    for k in range(4):
        L.thing("concrete_road_barrier", c[3][0] - 7 + k * 1.9, c[3][1] + 7 + 0.5 * k, 8 * k)
    ruin(L, c[4][0] + 2, c[4][1] - 2, 8.4, 8.4, -15), L.thing("sf_minibus", c[4][0] - 7, c[4][1] + 5, 60)
    camp(L, c[5], R), camp(L, c[8], R)
    for k in range(6):
        L.thing("dead_tree_trunk_02", c[6][0] - 2 + (k % 3) * 1.15, c[6][1] + 1, 90 + R.uniform(-3, 3), dz=0.9 if k > 2 else 0.1)
    L.thing("sf_ambulance", c[7][0], c[7][1], 150), L.thing("covered_car", c[9][0], c[9][1], 80)
    L.thing("sf_mrap", c[10][0], c[10][1], 20), L.thing("old_military_crate", c[10][0] + 6, c[10][1] + 4, 60), L.thing("barrel_03", c[10][0] + 7, c[10][1] + 3, 0)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildRiver", "ground": "river", "fog": {"density": 0.014, "falloff": 0.08, "color": [0.55, 0.62, 0.66]}})


def spruces(L, free, lo=3.0, thick=0.55):
    """the woods round the later maps"""
    n, s = noise, L.seed
    wood = lambda x, y: np.clip(thick + 0.75 * n(x, y, 26, s + 21), 0.05, 1)
    off = lambda x, y: np.maximum(np.abs(x), np.abs(y)) > 182
    tall = [PN + "full/high/spruce_full_0%d" % k for k in (1, 2, 3)]
    half = [PN + "half/high/spruce_half_0%d" % k for k in (1, 2, 3, 4)]
    L.drop("spruce", tall + half[:2], 19000, 192, lambda x, y, d, p, q: free(x, y, lo) * (q < 38) * wood(x, y), (14, 26), "z", 0.012, 1.5, gap=4.7, trunk=0.22)
    L.drop("spruce_far", tall, 20000, 292, lambda x, y, d, p, q: 1.0 * off(x, y) * free(x, y, lo), (17, 29), "z", 0.015, 1.5, gap=5.4)
    L.drop("spruce_young", [PN + "small/spruce_small_06", PN + "small/spruce_small_07"] + half[2:], 8000, 185, lambda x, y, d, p, q: free(x, y, 1.0) * wood(x, y) * 0.5, (1.2, 5.5), "z", 0.01, 3, gap=2.2, cull=16000)
    L.drop("ferns", [PL + "FernB/SM_FernB_0%d" % k for k in range(5)], 36000, 178, lambda x, y, d, p, q: free(x, y, 0.5) * np.clip(0.30 + 1.1 * n(x, y, 12, s + 22), 0, 1), (0.6, 1.3), "max", 0.02, 6, align=0.9, cull=8500)
    L.drop("rocks", [M + k for k in ("MossyRock/SM_MossyRock", "MossyRocksA/SM_MossyRocksA", "MossyRocksB/SM_MossyRocksB", "IcelandicMossyRock/SM_IcelandicMossyRock")], 2000, 185, lambda x, y, d, p, q: free(x, y, 1.5) * np.clip(0.2 + n(x, y, 19, s + 24), 0.03, 1), (0.8, 3.2), "max", 0.16, 6, gap=5, align=0.7, block=True)
    L.drop("fallen", [M + k for k in ("FallenPineTree/SM_FallenPineTree", "FallenFirTree/SM_FallenFirTree", "MossyLog/SM_MossyLog", "TreeLog/SM_TreeLog")], 700, 180, lambda x, y, d, p, q: free(x, y, 3.0) * (q < 22) * 0.35, (3.5, 8), "max", 0.03, 2, gap=13, align=0.9, block=True)


GRASS = [PL + "ThatchingGrass/SM_ThatchingGrass00_V%d" % k for k in (2, 6, 10, 13, 18)]
HERBS = [PL + k for k in ("GroundCoverA/SM_GroundCover_02", "GroundCoverA/SM_GroundCover_04", "GroundCoverA/SM_GroundCover_06", "KidneyWeed/SM_KidneyWeed_V4", "LeafyDandelions/SM_LeafyDandelions_01", "MattedPratia/SM_MattedPratia_03")]


def highway(out):
    yy = np.linspace(-330, 330, 420)
    road = np.stack([24 * np.sin(yy / 105 + 0.3) - 6, yy], 1)
    at = lambda y: (float(np.interp(y, road[:, 1], road[:, 0])), float(y))
    clear = [(*at(0), 9), (*at(70), 8), (*at(140), 8), (*at(-70), 8), (*at(-145), 8), (78, 42, 15), (-84, 66, 15), (-88, -62, 15), (82, -78, 15), (128, -10, 12), (-136, 6, 12)]
    links = [(0, 1), (1, 2), (0, 3), (3, 4), (1, 5), (5, 9), (9, 8), (8, 3), (0, 6), (6, 10), (10, 7), (7, 3), (2, 6), (4, 8)]
    L = Land("highway", 9106, clear, links, [], 300.0, 172.0, 1.0, (1.2, 2.0), 0.10)
    L.road = road
    R, n, s, c = L.rng, noise, L.seed, clear
    free = lambda x, y, m: (L.lane(x, y) > 11 + m) * (L.way(x, y) > m)
    spruces(L, free)
    L.drop("grass", GRASS, 110000, 178, lambda x, y, d, p, q: (L.lane(x, y) > 9.2) * np.clip(0.28 + 0.6 * (L.lane(x, y) < 18) + 0.7 * n(x, y, 8, s + 25), 0, 1) * np.where(d < 0, 0.3, 1), (0.35, 0.9), "max", 0.02, 5, align=0.9, cull=5000, shadow=False)
    L.drop("cracks", GRASS + HERBS, 30000, 176, lambda x, y, d, p, q: (L.lane(x, y) < 8.6) * np.clip(-0.25 + 0.9 * n(x, y, 5, s + 26) + 0.25 * step(6.6, 8.2, L.lane(x, y)), 0, 1), (0.18, 0.5), "max", 0.02, 5, align=1, cull=4200, shadow=False)
    L.drop("herbs", HERBS, 60000, 176, lambda x, y, d, p, q: (L.lane(x, y) > 9) * np.clip(0.3 + n(x, y, 8, s + 23), 0.05, 1), (0.3, 0.75), "max", 0.02, 5, align=1, cull=4200, shadow=False)
    L.drop("twigs", [PL + "DeadBranches/SM_DeadBranches_0%d" % k for k in range(6)], 9000, 178, lambda x, y, d, p, q: 0.25 + 0 * x, (0.5, 1.5), "max", 0.0, 4, align=1, cull=6000)

    def along(y, side):                                                      # a spot on the road: metres right of the middle line, heading
        a, b = np.array(at(y - 1)), np.array(at(y + 1))
        t = (b - a) / np.hypot(*(b - a))
        m = np.array(at(y))
        return float(m[0] + t[1] * side), float(m[1] - t[0] * side), float(np.degrees(np.arctan2(t[1], t[0])))
    paint, rail, rpost = [], [], []
    gone = lambda y: 24 < y < 47                                             # under the overpass
    for y in np.arange(-238, 238, 12.0):                                     # lane dashes, worn
        for side in (-4.1, 4.1):
            for k in range(3):
                if R.uniform() < 0.72:
                    x, v, a = along(y + k * 1.4, side)
                    paint.append((x, v, float(L.height(x, v)[0]) + 0.012, 1.25, 0.14, 0.02, a, 0, 0))
    for y in np.arange(-238, 238, 3.0):
        for side in (-7.55, 7.55, -0.75, 0.75):
            if R.uniform() < 0.80:
                x, v, a = along(y, side)
                gx, gy = L.slope(x, v)
                paint.append((x, v, float(L.height(x, v)[0]) + 0.012, 2.9, 0.13, 0.02, a, float(np.degrees(np.arctan(gx[0] * np.cos(np.radians(a)) + gy[0] * np.sin(np.radians(a))))), 0))
    box(L, "paint", paint, False)
    for y in np.arange(-236, 236, 4.0):                                      # steel guard rail, torn open here and there
        for side in (-9.3, 9.3):
            x, v, a = along(y, side)
            if min(np.hypot(L.P[:, 0] - x, L.P[:, 1] - v)) < 5 or R.uniform() < 0.10:
                continue
            z = float(L.height(x, v)[0])
            lean = R.uniform(-2, 2) if R.uniform() < 0.85 else R.uniform(-14, 14)
            rail.append((x, v, z + 0.62, 4.02, 0.05, 0.30, a, 0, lean)), rpost.append((x, v, z + 0.30, 0.09, 0.14, 1.0, a, 0, lean))
    box(L, "steel", rail + rpost)
    for y in np.arange(-234, 234, 1.62):                                     # the median
        if gone(y) or R.uniform() < 0.06 or min(abs(y - q) for q in (-104, -36, 2, 88, 160)) < 4:
            continue
        x, v, a = along(y, 0)
        L.thing("concrete_road_barrier" if R.uniform() < 0.8 else "concrete_road_barrier_02", x, v, a + R.uniform(-1.5, 1.5) + (R.uniform(-30, 30) if R.uniform() < 0.05 else 0), flat=False)
    jam = [(-196, 2.4, 0), (-187, 5.9, 4), (-180, 2.2, -3), (-171, 5.7, 12), (-160, 2.6, 2), (-150, -2.5, 180), (-128, 5.9, -24), (-120, 2.3, 3), (-92, -5.7, 176), (-84, 2.2, 0), (-77, 5.8, 8), (-61, 2.5, -2), (-54, -2.4, 205), (-45, 5.9, 0), (-28, 2.3, 30), (-14, -5.8, 182), (18, 5.7, 3), (56, 2.3, -14), (64, 5.9, 0), (73, 2.2, 5), (84, -2.4, 178), (97, 5.8, -6), (106, 2.4, 2), (116, 5.8, 0), (131, 2.3, 55), (148, -5.7, 183), (160, 5.8, 0), (172, 2.3, -4), (186, 5.9, 2)]
    big = {5: "sf_minibus", 6: "sf_firetruck", 12: "sf_ambulance", 14: "sf_minibus", 17: "sf_mrap", 20: "sf_bucket_truck", 24: "sf_technical", 25: "sf_minibus"}
    for k, (y, side, turn) in enumerate(jam):
        x, v, a = along(y, side)
        L.thing(big.get(k, "covered_car"), x, v, a + turn + R.uniform(-3, 3))
    # the overpass: two spans, the one over our lanes has come down
    x0, y0, a0 = along(36, 0)
    u = np.array([np.sin(np.radians(a0)), -np.cos(np.radians(a0))])          # across the road
    t = np.array([np.cos(np.radians(a0)), np.sin(np.radians(a0))])
    zr = float(L.height(x0, y0)[0])
    ya = a0 - 90
    con = []
    P = lambda side, along_, z: (x0 + u[0] * side + t[0] * along_, y0 + u[1] * side + t[1] * along_, z)
    for side in (-14.5, 0, 14.5):
        for al in (-3.4, 0, 3.4):
            con.append((*P(side, al, zr + 2.2), 0.95, 0.95, 8.4, ya, 0, 0))
        con.append((*P(side, 0, zr + 6.35), 1.3, 9.6, 1.1, ya, 0, 0))
    con += [(*P(7.25, 0, zr + 7.35), 14.4, 9.4, 0.9, ya, 0, 0), (*P(7.25, 4.55, zr + 8.25), 14.4, 0.25, 0.9, ya, 0, 0), (*P(7.25, -4.55, zr + 8.25), 14.4, 0.25, 0.9, ya, 0, 0)]
    drop = float(np.degrees(np.arcsin(6.9 / 14.3)))                           # one end still on the middle pier, the other on the road
    con += [(*P(-7.0, 0, zr + 3.7), 14.0, 9.2, 0.8, ya, drop, 0), (*P(-12.4, 3.6, zr + 0.5), 2.6, 1.9, 0.8, ya + 24, 9, 14), (*P(-15.5, -2.8, zr + 0.1), 1.9, 1.4, 0.6, ya - 30, -12, 6), (*P(-10.5, -5.8, zr + 0.3), 1.5, 1.2, 0.7, ya + 60, 18, 0)]
    for sg in (1, -1):                                                        # earth ramps are left out: the ends stop at the abutments
        con.append((*P(sg * 17.2, 0, zr + 3.2), 4.4, 9.6, 8.6, ya, 0, 0))
    box(L, "concrete", con)
    camp(L, c[5], R), L.thing("covered_car", c[5][0] - 6, c[5][1] + 5, 35)
    L.thing("sf_huey", c[7][0], c[7][1], 205, dz=-0.35, pitch=7, roll=11)
    for k in range(5):
        L.thing(["old_military_crate", "wooden_military_crate", "medical_box", "ammo_box", "metal_jerrycan_green"][k], c[7][0] + 5 + R.uniform(-2, 2), c[7][1] - 6 + R.uniform(-2, 2), R.uniform(0, 360), block=k < 2)
    camp(L, c[6], R), L.thing("sf_technical", c[8][0], c[8][1], 130), L.thing("portable_generator", c[8][0] - 5, c[8][1] + 3, 20)
    L.thing("covered_car", c[9][0], c[9][1], 80), L.thing("sf_ambulance", c[10][0], c[10][1], 20)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildHighway", "begin": (5.5, -7.0), "ground": "highway", "fog": {"density": 0.016, "falloff": 0.08, "color": [0.55, 0.60, 0.64]}})


def maze(out):
    N, C, W = 21, 5.6, 0.5                                                   # cells, metres, wall
    H = N * C / 2
    rooms = [(8, 8, 5, 5), (1, 1, 3, 3), (17, 1, 3, 3), (1, 17, 3, 3), (17, 17, 3, 3), (9, 1, 3, 2), (9, 18, 3, 2), (1, 9, 2, 3), (18, 9, 2, 3)]
    at = lambda i, j: (-H + (i + 0.5) * C, -H + (j + 0.5) * C)
    clear = [(*at(a + (w - 1) / 2, b + (h - 1) / 2), min(w, h) * C / 2 - 1) for a, b, w, h in rooms] + [(0, H + 24, 11), (H + 24, 0, 11), (0, -H - 24, 11), (-H - 24, 0, 11)]
    L = Land("maze", 1207, clear, [(0, 1)], [], 260.0, 118.0, 1.0, (1.5, 2.0), 0.0)
    L.maze = H
    R, n, s = L.rng, noise, L.seed
    right, up = np.ones((N + 1, N), bool), np.ones((N, N + 1), bool)          # wall left of cell i / below cell j
    seen, todo = np.zeros((N, N), bool), [(10, 10)]
    seen[10, 10] = True
    while todo:
        i, j = todo[-1]
        nb = [(a, b) for a, b in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)) if 0 <= a < N and 0 <= b < N and not seen[a, b]]
        if not nb:
            todo.pop()
            continue
        a, b = nb[R.integers(len(nb))]
        if a != i:
            right[max(a, i), j] = False
        else:
            up[i, max(b, j)] = False
        seen[a, b] = True
        todo.append((a, b))
    right[1:N][R.uniform(size=(N - 1, N)) < 0.20] = False                     # more than one way, so nobody is trapped
    up[:, 1:N][R.uniform(size=(N, N - 1)) < 0.20] = False
    for a, b, w, h in rooms:
        right[a + 1:a + w, b:b + h] = False
        up[a:a + w, b + 1:b + h] = False
    for j in (10,):
        right[0, j] = right[N, j] = False
        up[j, 0] = up[j, N] = False
    runs = []                                                                # x0, y0, x1, y1 of every straight wall
    for i in range(N + 1):
        j = 0
        while j < N:
            k = j
            while k < N and right[i, k]:
                k += 1
            if k > j:
                runs.append((-H + i * C - W / 2, -H + j * C - W / 2, -H + i * C + W / 2, -H + k * C + W / 2))
            j = max(k, j + 1)
    for j in range(N + 1):
        i = 0
        while i < N:
            k = i
            while k < N and up[k, j]:
                k += 1
            if k > i:
                runs.append((-H + i * C - W / 2, -H + j * C - W / 2, -H + k * C + W / 2, -H + j * C + W / 2))
            i = max(k, i + 1)
    L.walls = np.array(runs)
    tall, body, cap, ivy, hang = 3.1, [], [], [], []
    for q, (a, b, c, d) in enumerate(runs):
        x, y, sx, sy = (a + c) / 2, (b + d) / 2, c - a, d - b
        dz = 0.004 * (q % 5)
        body.append((x, y, tall / 2 - 0.2, sx - 0.003 * (q % 3), sy - 0.003 * (q % 3), tall + 0.4 + dz, 0, 0, 0))
        cap.append((x, y, tall + 0.06 + dz, sx + 0.16, sy + 0.16, 0.14, 0, 0, 0))
        lng = max(sx, sy)
        for sg in (1, -1):
            for u in np.arange(0.5, lng - 0.3, 0.72):
                dens = 0.80 + 0.9 * float(n(np.array([x + (u if sx > sy else 0)]), np.array([y + (0 if sx > sy else u)]), 11, s + 40)[0])
                for z in (0.05, 0.95, 1.85):
                    if R.uniform() < dens + 0.12 * (z > 1.5):
                        uu, off = -lng / 2 + u + R.uniform(-0.25, 0.25), sg * (W / 2 + 0.03)
                        px, py, yaw = (x + uu, y + off, 0 if sg > 0 else 180) if sx > sy else (x + off, y + uu, -90 if sg > 0 else 90)
                        ivy.append((int(R.integers(5)), px, py, z + R.uniform(-0.15, 0.25), 0, yaw + R.uniform(-5, 5), 0, R.uniform(1.25, 2.1)))
    box(L, "brick", body), box(L, "stone", cap)
    put(L, "ivy", [PL + "EnglishIvy/SM_EnglishIvy_%s" % k for k in ("01", "02", "04", "06", "08")], ivy, block=False)
    L.S["ivy"]["cull"] = 9000
    free = lambda x, y, m: (np.maximum(np.abs(x), np.abs(y)) > H + 9 + m) * np.all([np.hypot(x - q[0], y - q[1]) > q[2] + m for q in clear[9:]], 0)
    spruces(L, free, 2.0, 0.7)
    L.drop("grass", GRASS, 120000, 150, lambda x, y, d, p, q: np.where(np.maximum(np.abs(x), np.abs(y)) > H + 1, 0.5, np.clip(step(-0.9, 0.3, d) + 0.35 * n(x, y, 6, s + 25), 0, 1)) * (d < 0.3 + 99 * (np.maximum(np.abs(x), np.abs(y)) > H + 1)) * 0.8, (0.25, 0.7), "max", 0.02, 5, align=0.9, cull=4500, shadow=False)
    L.drop("herbs", HERBS, 90000, 150, lambda x, y, d, p, q: np.where(np.maximum(np.abs(x), np.abs(y)) > H + 1, 0.4, np.clip(step(-1.1, 0.2, d) * 0.8 + 0.3 * n(x, y, 5, s + 23), 0, 1)) * (d < 0.3 + 99 * (np.maximum(np.abs(x), np.abs(y)) > H + 1)), (0.25, 0.6), "max", 0.02, 5, align=1, cull=4200, shadow=False)

    def lamp(x, y, yaw, warm=True):
        L.thing("street_lamp_01", x, y, yaw)
        L.lights.append([x * 100, y * 100, 330, 14.0 if warm else 9.0, 1500, [1.0, 0.70, 0.40]])
    c = clear
    for a, b in ((9, 9), (-9, 9), (9, -9), (-9, -9)):
        lamp(a, b, 0)
    for a in range(4):
        L.thing("painted_wooden_bench", 7 * np.cos(a * np.pi / 2), 7 * np.sin(a * np.pi / 2), a * 90 + 90)
    L.thing("stone_fire_pit", 0, 0, 0)
    for k, q in enumerate(c[1:9]):
        lamp(q[0] + 2.2, q[1] + 2.2, 0)
        if k < 4:
            for g in range(4):
                L.thing(M + ("GraveA/SM_GraveA_0%d" % (g % 2) if g % 3 else "GraveB/SM_GraveB"), q[0] - 4 + 2.4 * g, q[1] + (-3.6 if k % 2 else 3.6), 90 + R.uniform(-9, 9)) if k % 2 == 0 else None
            if k % 2:
                camp(L, (q[0] - 1, q[1] - 1), R)
        else:
            L.thing(["old_military_crate", "wooden_crate_02", "painted_wooden_bench", "barrel_03"][k - 4], q[0] - 2, q[1] - 1.5, R.uniform(0, 360))
    for k, q in enumerate(c[9:]):
        L.thing(["covered_car", "sf_ambulance", "sf_technical", "covered_car"][k], q[0] + 2, q[1] + 2, R.uniform(0, 360))
        lamp(q[0] - 4, q[1] - 4, 0)
    L.P, L.W = np.array([at(i, j) for i in range(N) for j in range(0, N, 3)]), np.zeros(N * 7)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildMaze", "begin": (0.0, 4.0), "ground": "maze", "fog": {"density": 0.035, "falloff": 0.12, "color": [0.45, 0.52, 0.55]}})


def local(x, y, yaw):
    c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
    return lambda u, v: (x + u * c - v * s, y + u * s + v * c)


def arch(L, x, y, w, d, yaw, mat="iron"):
    """round hangar, w across, d deep, open to the front (-v side) with half doors"""
    f, r, n = local(x, y, yaw), w / 2, 12
    rows = []
    for k in range(n):
        a0, a1 = np.pi * k / n, np.pi * (k + 1) / n
        u0, z0, u1, z1 = -np.cos(a0) * r, np.sin(a0) * r * 0.82, -np.cos(a1) * r, np.sin(a1) * r * 0.82
        rows.append((*f((u0 + u1) / 2, 0), (z0 + z1) / 2, np.hypot(u1 - u0, z1 - z0) + 0.06, d, 0.10, yaw, np.degrees(np.arctan2(z1 - z0, u1 - u0)), 0))
    skin, ribs = rows, []
    for v in np.linspace(-d / 2 + 0.15, d / 2 - 0.15, max(3, int(d / 5) + 1)):
        for k in range(n):
            a0, a1 = np.pi * k / n, np.pi * (k + 1) / n
            q = r - 0.16
            u0, z0, u1, z1 = -np.cos(a0) * q, np.sin(a0) * q * 0.82, -np.cos(a1) * q, np.sin(a1) * q * 0.82
            ribs.append((*f((u0 + u1) / 2, v), (z0 + z1) / 2, np.hypot(u1 - u0, z1 - z0) + 0.05, 0.16, 0.20, yaw, np.degrees(np.arctan2(z1 - z0, u1 - u0)), 0))
    for u in np.arange(-r + 0.5, r - 0.49, 1.0):
        z = np.sqrt(max(0.0, r * r - (abs(u) + 0.5) ** 2)) * 0.82 + 0.25
        if not 1.0 < u < 2.1 or z < 3:
            skin.append((*f(u, d / 2 - 0.1), z / 2, 1.02, 0.1, z, yaw, 0, 0))
        else:
            skin.append((*f(u, d / 2 - 0.1), (z + 2.4) / 2, 1.02, 0.1, z - 2.4, yaw, 0, 0))             # a way out at the back
        if abs(u) > r * 0.55:
            skin.append((*f(u, -d / 2 + 0.1), z / 2, 1.02, 0.1, z, yaw, 0, 0))
        elif z > r * 0.62:
            skin.append((*f(u, -d / 2 + 0.1), (z + r * 0.62) / 2, 1.02, 0.1, z - r * 0.62, yaw, 0, 0))
    box(L, mat, skin), box(L, "steel", ribs)
    for v in (-d / 4, d / 4):
        px, py = f(0, v)
        L.lights.append([px * 100, py * 100, (r * 0.82 - 0.9) * 100, 26.0, 1900, [1.0, 0.86, 0.66]])
        box(L, "steel", [(px, py, r * 0.82 - 0.55, 0.5, 0.5, 0.22, yaw, 0, 0)])


def hut(L, x, y, w, d, yaw, mat="iron", h=2.7, beds=True):
    """barrack / shed with a gable roof; doors in both short ends, windows along the sides"""
    f, R = local(x, y, yaw), L.rng
    rows, t = [], 0.14
    for sg in (1, -1):
        v = sg * d / 2
        n = int(w / 3)
        for k in range(n):                                                   # post, sill, lintel
            u = -w / 2 + (k + 0.5) * w / n
            g = w / n
            rows += [(*f(u - g / 2 + 0.55, v), h / 2, 1.1, t, h, yaw, 0, 0), (*f(u + 0.55, v), 0.5, g - 1.1, t, 1.0, yaw, 0, 0), (*f(u + 0.55, v), (h + 2.05) / 2, g - 1.1, t, h - 2.05, yaw, 0, 0)]
        u = sg * w / 2
        side = (d - 1.3) / 2
        rows += [(*f(u, 0.65 + side / 2), h / 2, t, side, h, yaw, 0, 0), (*f(u, -0.65 - side / 2), h / 2, t, side, h, yaw, 0, 0), (*f(u, 0), (h + 2.2) / 2, t, 1.3, h - 2.2, yaw, 0, 0)]
        for q in range(4):                                                   # the gable in steps under the roof
            rows.append((*f(u, 0), h + (q + 0.5) * 0.3, t, d * (1 - (q + 0.8) / 4.6), 0.3, yaw, 0, 0))
    box(L, mat, rows)
    lean = np.degrees(np.arctan2(1.45, d / 2))
    sl = np.hypot(1.45, d / 2) + 0.5
    box(L, "roof", [(*f(0, -sg * (d / 4 + 0.16)), h + 0.66, w + 0.7, sl, 0.10, yaw, 0, -sg * lean) for sg in (1, -1)])
    box(L, "stone", [(x, y, 0.03, w, d, 0.10, yaw, 0, 0)])
    if beds:
        for k in range(int(w / 2.6)):
            for sg in (1, -1):
                if R.uniform() < 0.7:
                    L.thing("old_bed_frame", *f(-w / 2 + 1.5 + k * 2.5, sg * (d / 2 - 1.2)), yaw + 90 + R.uniform(-9, 9), dz=0.08)
    px, py = f(0, 0)
    L.lights.append([px * 100, py * 100, 255, 7.0, 950, [1.0, 0.80, 0.55]])


def container(L, x, y, yaw, z=0.0, col=None):
    col = col or ["red", "blue", "green", "sand"][int(L.rng.integers(4))]
    box(L, "box" + col, [(x, y, z + 1.30, 6.06, 2.44, 2.50, yaw, 0, 0)])
    f = local(x, y, yaw)
    box(L, "steel", [(*f(a * 2.99, b * 1.18), z + 1.30, 0.14, 0.14, 2.6, yaw, 0, 0) for a in (1, -1) for b in (1, -1)] + [(*f(0, b * 1.2), z + q, 6.1, 0.09, 0.14, yaw, 0, 0) for b in (1, -1) for q in (0.08, 2.53)])


def tower(L, x, y, yaw=0):
    """guard post on legs"""
    f = local(x, y, yaw)
    box(L, "steel", [(*f(a * 1.3, b * 1.3), 3.9, 0.16, 0.16, 7.8, yaw, 0, 0) for a in (1, -1) for b in (1, -1)] + [(*f(0, b * 1.3), z, 3.2, 0.08, 0.1, yaw, q, 0) for b in (1, -1) for z, q in ((2.4, 48), (2.4, -48))])
    box(L, "iron", [(*f(0, 0), 5.0, 3.2, 3.2, 0.14, yaw, 0, 0)] + [(*f(a * 1.55, 0), 5.6, 0.08, 3.2, 1.1, yaw, 0, 0) for a in (1, -1)] + [(*f(0, b * 1.55), 5.6, 3.2, 0.08, 1.1, yaw, 0, 0) for b in (1, -1)] + [(*f(0, 0), 7.85, 3.9, 3.9, 0.12, yaw, 4, 0)])
    L.lights.append([x * 100, y * 100, 735, 20.0, 2200, [1.0, 0.92, 0.78]])


def fence(L, x0, y0, x1, y1, gaps=()):
    """chain link along a straight line; gaps = (from, to) in metres along it"""
    D = np.hypot(x1 - x0, y1 - y0)
    n, yaw = int(D / 1.92), np.degrees(np.arctan2(y1 - y0, x1 - x0))
    rows, posts, bars = [], [], []
    for k in range(n + 1):
        t = k * D / n
        px, py = x0 + (x1 - x0) * t / D, y0 + (y1 - y0) * t / D
        if not any(a < t < b for a, b in gaps):
            posts.append((0, px, py, float(L.height(px, py)[0]) - 0.03, 0, yaw, 0, 2.52))
        m = t + D / n / 2
        if k < n and not any(a < m < b for a, b in gaps) and L.rng.uniform() > 0.03:
            px, py = x0 + (x1 - x0) * m / D, y0 + (y1 - y0) * m / D
            z = float(L.height(px, py)[0])
            rows.append((px, py, z + 1.22, D / n, 0.012, 2.34, yaw, 0, L.rng.uniform(-1.2, 1.2)))
            bars += [(px, py, z + q, D / n, 0.045, 0.045, yaw, 0, 0) for q in (0.06, 2.40)]
    box(L, "wire", rows), box(L, "steel", bars)
    put(L, "fencepost", ["PROP:modular_chainlink_fence:modular_chainlink_fence_post"], posts)


def hesco(L, x, y, n, yaw, high=1):
    f = local(x, y, yaw)
    R = L.rng
    box(L, "sack", [(*f((k - (n - 1) / 2) * 1.16, 0), 0.66 + 1.32 * q, 1.13, 1.1, 1.36, yaw + R.uniform(-2, 2), R.uniform(-1, 1), R.uniform(-1, 1)) for k in range(n) for q in range(high if 0 < k < n - 1 else 1)])


def dashes(L, x0, y0, x1, y1, wide=0.15, long=3.0, gap=3.0, keep=0.8):
    D, yaw = np.hypot(x1 - x0, y1 - y0), np.degrees(np.arctan2(y1 - y0, x1 - x0))
    rows = []
    for t in np.arange(long / 2, D, long + gap):
        if L.rng.uniform() < keep:
            px, py = x0 + (x1 - x0) * t / D, y0 + (y1 - y0) * t / D
            rows.append((px, py, float(L.height(px, py)[0]) + 0.012, long, wide, 0.02, yaw, 0, 0))
    box(L, "paint", rows, False)


def weeds(L, free, dry=False):
    n, s = noise, L.seed
    L.drop("cracks", GRASS + ([] if dry else HERBS), 60000, 170, lambda x, y, d, p, q: (d < 0.3) * free(x, y, 0) * np.clip(-0.30 + 0.9 * n(x, y, 6, s + 26) + 0.45 * step(-3, 0, d), 0, 1), (0.18, 0.5), "max", 0.02, 5, align=1, cull=4200, shadow=False)
    L.drop("grass", GRASS, 110000, 178, lambda x, y, d, p, q: (d > 0.2) * free(x, y, 0) * np.clip(0.25 + 0.7 * n(x, y, 8, s + 25), 0, 1) * (0.5 if dry else 1), (0.3, 0.85), "max", 0.02, 5, align=0.9, cull=5000, shadow=False)


def spots(L):
    """where tests and the builder probe the ground"""
    L.P = np.array([(a + (c - a) * u, b + (d - b) * v) for a, b, c, d in L.paved for u in (0.12, 0.37, 0.63, 0.88) for v in (0.12, 0.37, 0.63, 0.88)])
    L.P = L.P[(np.abs(L.P).max(1) < 165)]
    L.W = np.zeros(len(L.P))


def crates(L, x, y, n=5, spread=2.0):
    R = L.rng
    for k in range(n):
        L.thing(["old_military_crate", "wooden_military_crate", "ammo_box", "metal_jerrycan_green", "wooden_crate_02", "barrel_03", "plastic_crate_02"][int(R.integers(7))], x + R.uniform(-spread, spread), y + R.uniform(-spread, spread), R.uniform(0, 360))


def military(out):
    clear = [(0, 0, 12), (-46, 40, 9), (48, 42, 9), (-46, -42, 9), (46, -40, 9), (0, -92, 12), (110, 20, 12), (-112, 30, 12), (10, 112, 12)]
    L = Land("military", 2310, clear, [(0, 1)], [], 290.0, 168.0, 1.0, (1.5, 2.0), 0.1)
    L.paved = [(-74, -60, 74, 62), (-5, -165, 5, -58)]
    R, n, s = L.rng, noise, L.seed
    free = lambda x, y, m: (L.way(x, y) > m + 1)
    L.drop("bushes", [PL + "DeadBroomBush/SM_DeadBroomBush_V%d" % k for k in range(1, 10)], 12000, 182, lambda x, y, d, p, q: (q < 34) * (d > 1) * np.clip(0.1 + 0.8 * n(x, y, 15, s + 27), 0.02, 1) * 0.5, (0.5, 1.5), "max", 0.02, 6, gap=1.5, align=0.8, cull=11000)
    weeds(L, lambda x, y, m: 1.0, True)
    big = [M + k for k in ("GraniteRockAssembly/SM_GraniteRockAssembly", "IcelandicBoulder/SM_IcelandicBoulder", "HovsBeachRock/SM_HovsBeachRock")]
    L.drop("rocks", big, 3600, 250, lambda x, y, d, p, q: (d > 7) * np.clip(0.1 + 0.7 * n(x, y, 24, s + 24) + 0.4 * (q > 25), 0, 1), (0.8, 5.5), "max", 0.25, 14, gap=6, align=0.5, block=True, mat="rock")
    L.drop("spruce", [PN + "half/high/spruce_half_0%d" % k for k in (1, 2, 3, 4)], 5000, 240, lambda x, y, d, p, q: (d > 9) * (q < 36) * np.clip(-0.25 + 0.9 * n(x, y, 30, s + 21) + 0.35 * step(120, 190, L.rim(x, y)), 0, 1), (7, 17), "z", 0.012, 2, gap=7, trunk=0.18)
    X0, Y0, X1, Y1 = -76, -62, 76, 64
    fence(L, X0, Y0, X1, Y0, [(69, 83)]), fence(L, X1, Y0, X1, Y1, [(78, 84)]), fence(L, X1, Y1, X0, Y1, [(62, 68)]), fence(L, X0, Y1, X0, Y0, [(30, 36)])
    for x, y in ((-71, -57), (71, -57), (71, 59), (-71, 59)):
        tower(L, x, y)
    arch(L, -50, 8, 19, 26, 90), arch(L, 52, 6, 19, 26, -90)
    for k, x in enumerate((-44, -24, 4, 24)):
        hut(L, x, 48, 15, 7.2, 0, "iron" if k % 2 else "boxsand")
    hut(L, -38, -44, 15, 7.2, 0, "boxgreen", beds=False), hut(L, 38, -46, 18, 7.6, 0, "iron")
    hut(L, 62, -38, 12, 7, 90, "boxsand", beds=False)
    for x, y, k, yaw, hi in ((-12, -64, 9, 0, 2), (13, -64, 9, 0, 2), (-9, -52, 5, 90, 1), (9, -46, 5, 90, 1), (-4, -36, 6, 0, 1), (22, 24, 8, 90, 2), (-24, 20, 8, 90, 2), (0, 30, 9, 0, 1), (-20, -18, 7, 0, 1), (20, -18, 7, 0, 1)):
        hesco(L, x, y, k, yaw, hi)
    for x, y, yaw, z, col in ((-66, -28, 0, 0, "green"), (-66, -31, 0, 0, "sand"), (-66, -28.2, 0, 2.6, "sand"), (-58, -50, 90, 0, "green"), (28, 2, 90, 0, "sand"), (31, 2, 90, 0, "green"), (31, 2.3, 90, 2.6, "green"), (-28, -2, 90, 0, "sand"), (64, 40, 0, 0, "green"), (64, 43, 0, 0, "sand"), (57, 41.5, 0, 0, "green")):
        container(L, x, y, yaw, z, col)
    L.thing("sf_huey", -2, 4, 35)                                            # landing pad in the middle
    for a in range(4):
        u, v = 9 * np.cos(a * np.pi / 2), 9 * np.sin(a * np.pi / 2)
        dashes(L, u - 9 * np.sin(a * np.pi / 2), v + 9 * np.cos(a * np.pi / 2), u + 9 * np.sin(a * np.pi / 2), v - 9 * np.cos(a * np.pi / 2), 0.3, 1.5, 0.3, 0.85)
    L.thing("sf_apache", -50, 8, 180, 15.0), L.thing("sf_mrap", 52, 2, 0), L.thing("sf_technical", 50, 10, 10)
    for k, (v, x, y, yaw) in enumerate((("sf_mrap", -14, -28, 95), ("sf_mrap", -8, -27, 86), ("sf_technical", 12, -30, 88), ("sf_ambulance", 30, -32, 15), ("sf_firetruck", 44, -18, 92), ("sf_minibus", -40, -22, 5), ("sf_mrap", 3, -72, 70), ("covered_car", -4, -96, 100), ("covered_car", 3, -112, 80), ("sf_technical", 1, -134, 95))):
        L.thing(v, x, y, yaw + R.uniform(-4, 4))
    for x, y in ((-55, -20), (45, 20), (-14, 38), (14, 40), (-36, -36), (60, -24), (25, -8), (-30, 8)):
        crates(L, x, y)
    for x, yaw, m in ((-34, 0, "boxgreen"), (-8, 0, "iron"), (34, 0, "boxsand")):
        hut(L, x, 34, 12, 6.6, yaw, m)
    for x, y, yaw, z in ((-30, -18, 0, 0), (-30, -21, 0, 0), (-29.6, -18.2, 0, 2.6), (16, -14, 90, 0), (34, 20, 0, 0), (34, 23, 0, 0), (-10, 18, 90, 0), (-66, 50, 90, 0), (-63, 50, 90, 0), (12, -56, 0, 0), (-46, -30, 0, 0)):
        container(L, x, y, yaw, z, ["green", "sand"][int(R.integers(2))])
    for v, x, y, yaw in (("sf_mrap", 18, -29, 92), ("sf_technical", 24, -28, 86), ("sf_mrap", -20, -28, 90), ("sf_bucket_truck", -52, -12, 20), ("sf_huey", 30, -6, 200), ("covered_car", 14, 58, 8), ("covered_car", -14, 58, 176), ("sf_minibus", 66, 20, 88)):
        L.thing(v, x, y, yaw + R.uniform(-4, 4))
    for x, y, k, yaw in ((-34, 26, 7, 0), (26, 26, 6, 0), (-12, -16, 6, 90), (22, 10, 6, 0), (40, -28, 6, 90), (-62, 12, 5, 90), (-20, 10, 5, 0), (0, 20, 6, 0)):
        hesco(L, x, y, k, yaw, 1)
    for k in range(14):
        L.thing("barrel_03", *[(-24, -33), (36, -36), (-56, 24), (20, 46), (60, -46)][k % 5] + R.uniform(-1.6, 1.6, 2), R.uniform(0, 360))
    for x, y, yaw in ((-16, -12, 40), (18, 14, 220), (-60, 30, 0), (58, -14, 140)):
        L.thing("flood_lights", x, y, yaw, part="flood_lights_standing_single_stand"), L.thing("portable_generator", x + 1.8, y + 1, yaw)
        L.lights.append([x * 100, y * 100, 260, 20.0, 1800, [1.0, 0.95, 0.85]])
    for k in range(4):
        L.thing("concrete_road_barrier", -4.5 + k * 3.1, -79 + (k % 2) * 3.4, 4 * k - 6)
    camp(L, clear[6], R), L.thing("sf_huey", *clear[7][:2], 120, dz=-0.35, pitch=7, roll=11), crates(L, clear[7][0] + 6, clear[7][1] - 6), camp(L, clear[8], R)
    spots(L)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildMilitary", "begin": (9.0, -12.0), "ground": "military", "fog": {"density": 0.012, "falloff": 0.06, "color": [0.70, 0.64, 0.52]}})


def airport(out):
    clear = [(0, 0, 10), (-60, 30, 8), (60, 30, 8), (-60, -30, 8), (60, -30, 8), (0, 62, 8), (-110, 96, 12), (116, 100, 12), (0, -118, 12)]
    L = Land("airport", 3411, clear, [(0, 1)], [], 300.0, 172.0, 1.0, (1.5, 2.0), 0.1)
    L.paved = [(-172, -62, 172, -34), (-92, -2, 92, 74), (-76, -35, -62, 0), (62, -35, 76, 0), (-7, -35, 7, 0), (-5, 72, 5, 166)]
    R, n, s = L.rng, noise, L.seed
    strip = lambda x, y: (np.abs(y + 48) < 46) * (np.abs(x) < 180)
    free = lambda x, y, m: (L.way(x, y) > 9 + m) * (1 - strip(x, y))
    spruces(L, free, 3.0, 0.35)
    weeds(L, lambda x, y, m: 1.0)
    dashes(L, -146, -48, 146, -48, 0.9, 18, 14, 0.95)
    for y in (-61, -35):
        dashes(L, -170, y, 170, y, 0.45, 7.9, 0.1, 0.9)
    for sx in (-1, 1):                                                       # threshold bars, aiming points
        for k in range(8):
            y = -48 + (k - 3.5) * 2.9 + (0.9 if k > 3 else -0.9)
            dashes(L, sx * 158 - 11, y, sx * 158 + 11, y, 1.5, 21, 9, 1.0)
        for q in (-5.5, 5.5):
            dashes(L, sx * 95 - 11, -48 + q, sx * 95 + 11, -48 + q, 3.2, 21, 9, 1.0)
    dashes(L, -84, 12, 84, 12, 0.18, 5.9, 0.1, 0.85), dashes(L, 69, -34, 69, 12, 0.18, 5.9, 0.1, 0.85), dashes(L, -69, -34, -69, 12, 0.18, 5.9, 0.1, 0.85), dashes(L, 0, -34, 0, 12, 0.18, 5.9, 0.1, 0.85)
    arch(L, -62, 54, 27, 32, 0), arch(L, -30, 54, 27, 32, 0, "boxsand"), arch(L, 62, 54, 27, 32, 0)
    # control tower
    cx, cy = 22, 62
    box(L, "concrete", [(cx, cy, 9, 4.6, 4.6, 18, 0, 0, 0), (cx, cy, 18.2, 7.6, 7.6, 0.5, 0, 0, 0), (cx, cy, 21.9, 7.8, 7.8, 0.4, 0, 0, 0), (cx - 6.2, cy, 2.0, 8, 9, 4.0, 0, 0, 0), (cx - 6.2, cy, 4.15, 8.5, 9.5, 0.3, 0, 0, 0)])
    box(L, "glass", [(cx, cy, 20.4, 6.6, 6.6, 2.6, 0, 0, 0)])
    box(L, "steel", [(cx + a * 3.35, cy + b * 3.35, 20.1, 0.16, 0.16, 3.4, 0, 0, 0) for a in (1, -1) for b in (1, -1)] + [(cx, cy, 25, 0.12, 0.12, 6, 0, 0, 0)])
    L.lights.append([cx * 100, cy * 100, 2400, 30.0, 2600, [1.0, 0.18, 0.10]])
    hut(L, 3, 62, 15, 7.2, 90, "iron"), hut(L, 40, 66, 12, 7, 0, "boxsand", beds=False)
    for v, x, y, yaw in (("sf_f16", -62, 54, 270), ("sf_f16", -34, 24, 255), ("sf_f16", -14, 22, 275), ("sf_f16", 8, 24, 262), ("sf_huey", 62, 52, 250), ("sf_huey", 50, 18, 40), ("sf_apache", 76, 20, 290), ("sf_firetruck", 30, 12, 200), ("sf_firetruck", -8, -40, 20), ("sf_ambulance", 4, -52, 130), ("sf_minibus", 28, 44, 90), ("sf_bucket_truck", -46, 30, 5), ("sf_mrap", -82, 12, 80), ("sf_technical", 84, 42, 95), ("covered_car", 36, 52, 92), ("covered_car", 40, 52.4, 88), ("covered_car", 2, 96, 84), ("covered_car", -2, 118, 95)):
        L.thing(v, x, y, yaw + R.uniform(-3, 3))
    L.thing("sf_f16", 52, -50, 205, dz=-1.1, pitch=-7, roll=17)               # the one that did not make it
    for x, y, yaw, z in ((-86, 62, 90, 0), (-83, 62, 90, 0), (-86, 62.3, 90, 2.6), (86, 62, 90, 0), (83, 64, 90, 0), (-12, 44, 0, 0), (-12, 47, 0, 0), (-12, 44.2, 0, 2.6)):
        container(L, x, y, yaw, z)
    for x, y, k, yaw in ((-70, -6, 8, 0), (70, -6, 8, 0), (0, 2, 8, 0), (20, 30, 6, 90)):
        hesco(L, x, y, k, yaw)
    for x, y in ((-62, 64), (-30, 62), (-26, 50), (66, 62), (14, 50), (-50, 20), (44, 34), (-20, -46)):
        crates(L, x, y)
    for x, y, yaw in ((-46, 36, 200), (46, 36, 220), (-4, 34, 0), (78, 8, 100)):
        L.thing("flood_lights", x, y, yaw, part="flood_lights_standing_single_stand"), L.thing("portable_generator", x + 1.8, y + 1, yaw)
        L.lights.append([x * 100, y * 100, 260, 20.0, 1800, [1.0, 0.95, 0.85]])
    fence(L, -94, 76, 94, 76, [(88, 100)]), fence(L, -94, -4, -94, 76, [(30, 36)]), fence(L, 94, 76, 94, -4, [(40, 46)])
    camp(L, clear[6], R), L.thing("sf_huey", *clear[7][:2], 30, dz=-0.35, pitch=6, roll=-12), crates(L, clear[7][0] - 6, clear[7][1] + 5), camp(L, clear[8], R)
    spots(L)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildAirport", "begin": (-6.0, 12.0), "ground": "airport", "fog": {"density": 0.012, "falloff": 0.06, "color": [0.60, 0.65, 0.70]}})


def harbor(out):
    clear = [(0, 0, 10), (-50, 50, 8), (20, 60, 8), (-50, -50, 8), (20, -60, 8), (-104, 84, 12), (-108, -80, 12), (-120, 0, 12)]
    L = Land("harbor", 4512, clear, [(0, 1)], [], 300.0, 172.0, 1.0, (1.5, 2.0), 0.1)
    L.paved, L.sea, L.level = [(-82, -130, 46, 118), (-166, -5, -80, 5)], 46.0, -1.45
    R, n, s = L.rng, noise, L.seed
    free = lambda x, y, m: (L.way(x, y) > 6 + m) * (x < 20)
    spruces(L, free, 3.0, 0.35)
    weeds(L, lambda x, y, m: (x < 44))
    L.drop("shore", [M + k for k in ("IcelandicBoulder/SM_IcelandicBoulder", "GraniteRockAssembly/SM_GraniteRockAssembly", "HovsBeachRock/SM_HovsBeachRock")], 9000, 290, lambda x, y, d, p, q: (np.abs(x - 46) < 7) * ((y > 124) | (y < -136)) * 1.0, (1.2, 4.5), "max", 0.25, 18, gap=1.9, block=True, mat="rock")
    # stacks in lanes, sometimes three high; the lanes between stay open
    for bx in (-60, -32, 4):
        for by in range(-118, 110, 16):
            if abs(by) < 12 or (bx == -60 and 20 < by < 62) or (bx == 4 and by > 84):
                continue
            for k in range(3):
                for q in range(3):
                    hi = int(R.choice([0, 1, 2, 3], p=[0.16, 0.42, 0.28, 0.14]))
                    for z in range(hi):
                        container(L, bx + k * 6.5 + R.uniform(-0.12, 0.12), by + q * 2.56, R.uniform(-0.8, 0.8), z * 2.6)
    for y in np.arange(-129, 117, 4.0):                                       # quay edge
        if min(abs(y - q) for q in (-118, 96)) < 8:
            continue
        box(L, "concrete", [(45.55, y + 2, 0.12, 0.9, 3.98, 0.34, 0, 0, 0)])
        box(L, "steel", [(45.3, y + 2, 0.98, 0.05, 4.0, 0.07, 0, 0, 0), (45.3, y + 2, 0.62, 0.04, 4.0, 0.05, 0, 0, 0), (45.3, y, 0.66, 0.07, 0.07, 0.8, 0, 0, 0)])
        if int(y) % 12 == 3:
            box(L, "steel", [(46.1, y + 2, -0.7, 0.5, 1.1, 1.3, 0, 0, 0)])
    def crane(y):
        st = []
        for a in (28, 42):
            for b in (-7, 7):
                st += [(a, y + b, 11, 0.9, 0.9, 22, 0, 0, 0), (a, y + b, 0.5, 1.6, 2.6, 1.0, 0, 0, 0)]
            st.append((a, y, 12, 0.7, 14.4, 0.8, 0, 0, 0))
        for b in (-7, 7):
            st += [(35, y + b, 12, 14, 0.6, 0.8, 0, 0, 0), (35, y + b, 6.2, 17.6, 0.35, 0.35, 0, 38, 0)]
        for b in (-2.2, 2.2):
            st += [(48, y + b, 22.4, 62, 0.8, 1.3, 0, 0, 0), (58, y + b, 28, 30.5, 0.2, 0.2, 0, -21, 0), (30, y + b, 28.2, 22, 0.2, 0.2, 0, 31, 0)]
        st += [(a, y, 22.4, 0.5, 4.6, 0.5, 0, 0, 0) for a in range(20, 79, 6)] + [(40, y + b, 28, 0.6, 0.6, 11, 0, 0, 0) for b in (-2.2, 2.2)]
        box(L, "crane", st)
        box(L, "iron", [(24, y, 25, 7, 5, 3.6, 0, 0, 0), (58, y, 20.4, 2.6, 2.4, 2.4, 0, 0, 0)])
        box(L, "steel", [(62, y + b, 17, 0.06, 0.06, 10, 0, 0, 0) for b in (-0.9, 0.9)])
        container(L, 62, y, 90, 9.4)
        L.lights.append([35 * 100, y * 100, 1100, 40.0, 2800, [1.0, 0.88, 0.66]])
    crane(-40), crane(48)
    # the freighter alongside
    sx, y0, y1 = 58.0, -74.0, 60.0
    hull = [(sx - 9, (y0 + y1) / 2, 1.9, 0.5, y1 - y0, 7.6, 0, 0, 0), (sx + 9, (y0 + y1) / 2, 1.9, 0.5, y1 - y0, 7.6, 0, 0, 0), (sx, y0, 1.9, 18.5, 0.5, 7.6, 0, 0, 0)]
    bow = np.hypot(9, 17)
    hull += [(sx - 4.5, y1 + 8.5, 2.3, bow + 0.3, 0.5, 8.4, np.degrees(np.arctan2(17, 9)), 0, 0), (sx + 4.5, y1 + 8.5, 2.3, bow + 0.3, 0.5, 8.4, np.degrees(np.arctan2(17, -9)), 0, 0)]
    box(L, "hull", hull), box(L, "boxred", [(a, b, -1.35, c + 0.06, d + 0.06, 0.9, e, 0, 0) for a, b, _, c, d, _, e, _, _ in hull])
    box(L, "iron", [(sx, (y0 + y1) / 2, 5.0, 17.6, y1 - y0, 0.3, 0, 0, 0)])
    box(L, "white", [(sx, y0 + 9, 10.5, 15, 11, 11, 0, 0, 0), (sx, y0 + 10, 17.4, 18.5, 8, 2.8, 0, 0, 0), (sx, y0 + 5, 18.5, 4, 4, 6, 0, 0, 0)])
    box(L, "glass", [(sx, y0 + 14.02, 17.6, 17.6, 0.12, 1.3, 0, 0, 0)] + [(sx + a, y0 + 14.55, z, 0.9, 0.1, 0.9, 0, 0, 0) for a in range(-6, 7, 3) for z in (7.6, 10.4, 13.2)])
    for y in range(int(y0) + 22, int(y1) - 4, 7):
        for q in range(6):
            for z in range(int(R.choice([0, 1, 2, 3], p=[0.1, 0.3, 0.35, 0.25]))):
                container(L, sx - 6.4 + q * 2.56, y, 90, 5.15 + z * 2.6)
    arch(L, -70, 40, 24, 30, 90), hut(L, -74, -14, 12, 7, 90, "boxsand", beds=False), hut(L, -74, 14, 12, 7, 90, "iron")
    for v, x, y, yaw in (("sf_bucket_truck", -16, 0, 5), ("sf_firetruck", 30, 8, 92), ("sf_mrap", -46, 2, 178), ("sf_technical", -66, 42, 185), ("sf_minibus", -88, 1.5, 4), ("covered_car", -112, -2, 183), ("covered_car", -138, 2, 2), ("sf_ambulance", 26, -84, 80), ("covered_car", 32, 30, 100), ("sf_huey", 30, 74, 30), ("covered_car", -41, -66, 91), ("sf_technical", -9, 70, 85)):
        L.thing(v, x, y, yaw + R.uniform(-5, 5))
    for x, y in ((-74, 46), (-68, 34), (-18, -8), (32, -20), (30, 52), (-42, 60), (-42, -28), (22, -104), (-10, 40), (34, 100)):
        crates(L, x, y)
    for x, y in ((-40, -6), (22, 6), (24, -70), (-40, 84), (24, 88), (-40, -96), (-78, 0)):
        L.thing("street_lamp_02", x, y, 0)
        L.lights.append([x * 100, y * 100, 420, 30.0, 2200, [1.0, 0.74, 0.42]])
    fence(L, -84, -132, -84, 120, [(125, 139), (40, 46), (205, 211)]), fence(L, -84, 120, 44, 120, [(60, 66)]), fence(L, 44, -132, -84, -132, [(60, 66)])
    camp(L, clear[5], R), camp(L, clear[6], R)
    spots(L)
    save(L, out, {"dst": "/Game/CB/Maps/L_WildHarbor", "ground": "harbor", "fog": {"density": 0.016, "falloff": 0.05, "color": [0.55, 0.62, 0.68]}})


def rocky(L, dark):
    n, s = noise, L.seed
    near = lambda x, y: np.maximum(np.abs(x), np.abs(y)) < 186
    big = [M + k for k in ("GraniteRockAssembly/SM_GraniteRockAssembly", "IcelandicBoulder/SM_IcelandicBoulder", "HovsBeachRock/SM_HovsBeachRock", "IcelandicMossyRocks/SM_IcelandicMossyRocks")]
    # slabs leaning on the walls break up the smooth ground mesh
    L.drop("cliff", big, 26000, 186, lambda x, y, d, p, q: (q > 47) * (p > 1.3) * (d > 1.0) * (d < 14) * 0.8, (3.6, 8.5), "max", 0.34, 24, gap=4.3, align=0.55, block=True, mat="rock")
    L.drop("rocks", big + [MINE + "For_Tro_Rock_S_03/SM_For_Tro_Rock_S_03"], 9000, 184, lambda x, y, d, p, q: (q < 40) * (p > 1.15) * (d > -1.6) * (d < 2.5) * np.clip(0.6 + n(x, y, 17, s + 24), 0.15, 1), (0.7, 2.9), "max", 0.20, 16, gap=2.6, align=0.5, block=True, mat="rock")
    L.drop("top", big, 2600, 250, lambda x, y, d, p, q: (d > 13) * (q < 40) * 0.4, (2.5, 9), "max", 0.3, 18, gap=10, mat="rock")
    L.drop("pebbles", [MINE + "For_Tro_Rock_S_03/SM_For_Tro_Rock_S_03", MINE + "Des_Wes_Rock_Sand_Weathered_25/SM_Des_Wes_Rock_Sand_Weathered_25"], 26000, 182,
           lambda x, y, d, p, q: (q < 40) * (d < 4) * (p > 1.1) * np.clip(0.18 + 0.5 * step(-4, 0, d) + 0.5 * n(x, y, 9, s + 26), 0, 1) * 0.5, (0.10, 0.45), "max", 0.15, 25, align=1, cull=6000, shadow=False, mat="rock")
    if not dark:
        L.drop("bushes", [PL + "DeadBroomBush/SM_DeadBroomBush_V%d" % k for k in range(1, 10)], 7000, 182, lambda x, y, d, p, q: (q < 34) * (d > -3.5) * (d < 30) * np.clip(0.2 + 0.8 * n(x, y, 15, s + 27), 0.02, 1) * 0.6, (0.5, 1.5), "max", 0.02, 6, gap=1.5, align=0.8, cull=11000)
        L.drop("grass", [PL + "ThatchingGrass/SM_ThatchingGrass00_V%d" % k for k in (2, 6, 10, 13, 18)] + [PL + "DeadBroomBush/SM_DeadBroomBush_V%d" % k for k in (3, 6, 8)], 60000, 182,
               lambda x, y, d, p, q: (q < 36) * (d < 26) * np.clip(-0.05 + 0.25 * step(-5, 0, d) + 0.7 * n(x, y, 8, s + 28), 0, 1) * 0.55, (0.3, 0.8), "max", 0.02, 7, align=0.9, cull=5000, shadow=False)
        L.drop("stems", ["PROP:dead_quiver_trunk", "PROP:dead_tree_trunk_02"], 500, 180, lambda x, y, d, p, q: (q < 22) * (d > -2) * (d < 1.5) * 0.6, (1.6, 3.4), "max", 0.03, 5, gap=17, align=0.7, block=True)
    else:
        L.drop("stems", ["PROP:dead_quiver_trunk", "PROP:dead_tree_trunk_02"], 900, 180, lambda x, y, d, p, q: (q < 24) * (d > -3) * (d < 2) * (p > 1.3) * 0.6, (1.6, 4.2), "max", 0.03, 7, gap=12, align=0.7, block=True, mat="rock")


for k in KINDS:
    o = os.path.join(ROOT, "Saved", "Wilds", k)
    os.makedirs(o, exist_ok=True)
    globals()[k](o)
