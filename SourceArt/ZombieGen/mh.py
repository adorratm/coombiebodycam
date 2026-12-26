"""ZombieGen: bodies from the CC0 MakeHuman data (base mesh, shape targets, clothes, skins) on the Mixamo skeleton of the game.
MH_DATA = mpfb2/src/mpfb/data (github.com/makehumancommunity/mpfb2), MH_ASSETS = folder with the unpacked CC0 asset packs."""
import glob
import gzip
import json
import os
import numpy as np

DATA = os.environ.get("MH_DATA", "/home/claude/src/mpfb2/src/mpfb/data")
ASSETS = os.environ.get("MH_ASSETS", "/home/claude/src/mhassets")
NB = 19158


def read_obj(path):
    v, vt, faces, group, g = [], [], [], [], ""
    for l in open(path, encoding="utf-8", errors="replace"):
        p = l.split()
        if not p:
            continue
        if p[0] == "v":
            v.append([float(x) for x in p[1:4]])
        elif p[0] == "vt":
            vt.append([float(x) for x in p[1:3]])
        elif p[0] == "g":
            g = p[1] if len(p) > 1 else ""
        elif p[0] == "f":
            c = [x.split("/") for x in p[1:]]
            faces.append([(int(a[0]) - 1, int(a[1]) - 1 if len(a) > 1 and a[1] else 0) for a in c])
            group.append(g)
    return np.array(v), np.array(vt if vt else [[0, 0]]), faces, group


_T = {}


def target(name):
    if name not in _T:
        p = os.path.join(DATA, "targets", name + ".target.gz")
        rows = [l.split() for l in gzip.open(p, "rt") if l.strip() and l[0] not in "#"] if os.path.exists(p) else None
        if rows is None:
            _T[name] = None
        else:
            _T[name] = (np.array([int(r[0]) for r in rows], int), np.array([[float(x) for x in r[1:4]] for r in rows]).reshape(-1, 3))
    return _T[name]


class Body:
    def __init__(self, gender=1.0, age="young", old=0.0, muscle=0.5, weight=0.5, height=0.5, race="caucasian", extra=None):
        """gender 1 male 0 female, old 0..1 (young -> old), muscle / weight / height 0..1"""
        self.v0, self.vt, self.faces, self.group = read_obj(os.path.join(DATA, "3dobjs", "base.obj"))
        self.v = self.v0.copy()
        self.missing = []

        def two(x, lo, mid, hi):
            return [(lo, 1 - 2 * x), (mid, 2 * x)] if x < 0.5 else [(mid, 2 - 2 * x), (hi, 2 * x - 1)]
        G = [("male", gender), ("female", 1 - gender)]
        A = [("young", 1 - old), ("old", old)]
        M = two(muscle, "minmuscle", "averagemuscle", "maxmuscle")
        W = two(weight, "minweight", "averageweight", "maxweight")
        H = [("minheight", max(0, 1 - 2 * height)), ("maxheight", max(0, 2 * height - 1))]
        for g, gw in G:
            for a, aw in A:
                self.add("macrodetails/%s-%s-%s" % (race, g, a), gw * aw)
                for m, mw in M:
                    for q, qw in W:
                        k = gw * aw * mw * qw
                        self.add("macrodetails/universal-%s-%s-%s-%s" % (g, a, m, q), k)
                        for h, hw in H:
                            self.add("macrodetails/height/%s-%s-%s-%s-%s" % (g, a, m, q, h), k * hw)
        for k, x in (extra or {}).items():
            self.add(k, x)
        self.v *= 10.0      # dm -> cm, y up, facing +z: the axes of the Mixamo files
        ground = self.v[:13380, 1].min()
        self.v[:, 1] -= ground
        self.uvw = {}

    def add(self, name, w):
        if abs(w) < 1e-4:
            return
        t = target(name)
        if t is None:
            self.missing.append(name)
            return
        self.v[t[0]] += t[1] * w

    def joint(self, cube):
        g = json.load(open(os.path.join(DATA, "mesh_metadata", "basemesh_vertex_groups.json")))[cube]
        i = [k for a, b in g for k in range(a, b + 1)]
        return self.v[i].mean(0)


def weights():
    w = json.load(open(os.path.join(DATA, "rigs", "standard", "weights.mixamo.json")))["weights"]
    names = sorted(w)
    m = np.zeros((NB, len(names)), np.float32)
    for j, n in enumerate(names):
        for i, x in w[n]:
            m[i, j] = x
    s = m.sum(1, keepdims=True)
    return names, m / np.maximum(s, 1e-6)


def rig_heads(body):
    b = json.load(open(os.path.join(DATA, "rigs", "standard", "rig.mixamo.json")))["bones"]
    r = {}
    for n, d in b.items():
        o = []
        for e in ("head", "tail"):
            x = d[e]
            if x["strategy"] == "CUBE":
                o.append(body.joint(x["cube_name"]))
            elif x["strategy"] == "MEAN":
                o.append(body.v[x["vertex_indices"]].mean(0))
            elif x["strategy"] == "VERTEX":
                o.append(body.v[x["vertex_index"]])
            else:
                raise RuntimeError(x["strategy"])
        r[n] = o
    return r


_I = None


def find(name):
    global _I
    if _I is None:
        _I = {}
        for f in glob.glob(os.path.join(ASSETS, "**", "*.mhclo"), recursive=True):
            _I.setdefault(os.path.basename(f)[:-6], f)
    return _I[name]


class Cloth:
    """a .mhclo proxy fitted to a body; .w = weights taken over from the body"""

    def __init__(self, body, name, bw, push=0.0):
        self.name = name
        f = find(name)
        d = os.path.dirname(f)
        L = open(f, encoding="utf-8", errors="replace").read().split("\n")
        sc = [None, None, None]
        obj, self.mat, rows, dele, mode = None, None, [], [], None
        for l in L:
            p = l.split()
            if not p or p[0].startswith("#"):
                continue
            if p[0] == "obj_file":
                obj = l.split(None, 1)[1].strip()
            elif p[0] in ("x_scale", "y_scale", "z_scale"):
                sc["xyz".index(p[0][0])] = (int(p[1]), int(p[2]), float(p[3]))
            elif p[0] == "material":
                self.mat = os.path.join(d, l.split(None, 1)[1].strip())
            elif p[0] == "verts":
                mode = "v"
            elif p[0] == "delete_verts":
                mode = "d"
            elif mode == "v" and (p[0].lstrip("-").isdigit()):
                rows.append([float(x) for x in p])
            elif mode == "d" and p[0].isdigit():
                k = 0
                while k < len(p):
                    if k + 2 < len(p) and p[k + 1] == "-":
                        dele += range(int(p[k]), int(p[k + 2]) + 1)
                        k += 3
                    else:
                        dele.append(int(p[k]))
                        k += 1
            elif not p[0][0].isdigit():
                if mode == "v" and p[0] in ("weights", "material"):
                    mode = None
        self.vobj, self.vt, self.faces, _ = read_obj(os.path.join(d, obj))
        n = len(self.vobj)
        idx, w, off = np.zeros((n, 3), int), np.zeros((n, 3)), np.zeros((n, 3))
        for i, r in enumerate(rows[:n]):
            if len(r) == 1:
                idx[i], w[i] = int(r[0]), (1, 0, 0)
            else:
                idx[i], w[i], off[i] = [int(x) for x in r[:3]], r[3:6], (r[6:9] if len(r) >= 9 else (0, 0, 0))
        s = np.ones(3) * 10.0
        for k in range(3):
            if sc[k]:
                a, b, den = sc[k]
                s[k] = abs(body.v[a, k] - body.v[b, k]) / den
        self.v = (body.v[idx] * w[:, :, None]).sum(1) + off * s
        cw = np.clip(w, 0, None)
        cw /= np.maximum(cw.sum(1, keepdims=True), 1e-6)
        self.w = (bw[idx] * cw[:, :, None]).sum(1)
        self.hide = np.array(sorted(set(dele)), int)
        self.dir = d
        self.tex = {}
        if self.mat and os.path.exists(self.mat):
            for l in open(self.mat, encoding="utf-8", errors="replace"):
                p = l.split(None, 1)
                if len(p) == 2 and p[0] in ("diffuseTexture", "normalmapTexture", "aomapTexture", "bumpmapTexture"):
                    t = os.path.join(os.path.dirname(self.mat), p[1].strip())
                    if os.path.exists(t):
                        self.tex[p[0][:3]] = t


def tris(faces):
    """fan triangles: vertex ids and uv ids"""
    a, b = [], []
    for f in faces:
        for k in range(1, len(f) - 1):
            a.append((f[0][0], f[k][0], f[k + 1][0]))
            b.append((f[0][1], f[k][1], f[k + 1][1]))
    return np.array(a, int), np.array(b, int)


def normals(v, t):
    n = np.zeros_like(v)
    c = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    for k in range(3):
        np.add.at(n, t[:, k], c)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
