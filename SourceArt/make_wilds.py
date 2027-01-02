"""A43: new open-air maps in the place of the old generated ones: forest, canyon, volcano. Terrain tiles (glb) + what stands where (json).
python3 SourceArt/make_wilds.py [forest canyon volcano desert river] [--png folder]  -> Saved/Wilds/<kind>/tile_*.glb, scatter.json   then the editor job cb_build_wilds.py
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
KINDS = args or ["forest", "canyon", "volcano", "desert", "river"]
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
        self.stream, self.wide, self.level, self.bridges, self.mesas = None, 7.0, 0.0, [], []

    def way(self, x, y):
        """metres from the edge of the nearest path / clearing, negative inside"""
        x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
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
            h = h + self.wall(x, y) + 0.07 * noise(x, y, 1.9, self.seed + 7)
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
                if self.kind in ("forest", "river"):                          # trodden in the middle, green creeping in from the edge
                    wear *= np.clip(0.55 + 0.9 * noise(X, Y, 6.5, self.seed + 30) + 0.25 * noise(X, Y, 2.2, self.seed + 31), 0, 1)
                rock = np.clip(((0.80 if self.kind in ("forest", "river") else 0.84) - nn[..., 2]) / 0.14, 0, 1)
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

    VEH = {"sf_mrap": 6.4, "sf_technical": 5.2, "sf_ambulance": 5.4, "sf_huey": 12.8, "sf_firetruck": 8.0, "sf_minibus": 5.0, "sf_bucket_truck": 9.3, "covered_car": 4.4}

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
         "probe": [[round(float(x) * 100, 1), round(float(y) * 100, 1), round(float(L.height(x, y)[0]) * 100, 1)] for x, y in L.P[:: max(1, len(L.P) // 60)]], "nav": L.play + 8}
    if L.kind == "forest":
        d["water"] = [[p[0] * 100, p[1] * 100, (float(L.base(np.array([float(p[0])]), np.array([float(p[1])]))[0]) - 1.57) * 100, p[2] * 290, p[3] * 290, float(np.degrees(p[4]))] for p in L.pools]
    if L.stream is not None:
        d["water"] = [[0, 0, (L.level - 0.07) * 100, 2 * L.half * 100, 2 * L.half * 100, 0]]
    d.update(extra)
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
