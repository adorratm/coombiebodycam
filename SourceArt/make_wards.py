"""A38: floor plans of the hospital and the laboratory out of the pieces of the Derelict Corridor sample (5.12 m grid).
python3 SourceArt/make_wards.py <cb_level_dump.json> <cb_prop_sizes.json> <out folder>  -> hospital.json, lab.json (+ png)   then the editor job cb_build_scatter.py
Level dump = cb_dump_level.py on /Game/DerelictCorridor/Maps/DerelictCorridor."""
import collections
import json
import math
import os
import random
import sys

D, SZ, OUT = json.load(open(sys.argv[1])), json.load(open(sys.argv[2])), sys.argv[3]
os.makedirs(OUT, exist_ok=True)
G = 512
KIT = "/Game/DerelictCorridor/Assets/Custom/Modules/"
BLACK = "/Game/DerelictCorridor/Materials/MaterialInstances/Cable/MI_Cable_06"
PAINTS = {k: "/Game/DerelictCorridor/Materials/MaterialInstances/Walls/MI_Walls_0%d" % n for k, n in (("green", 1), ("yellow", 2), ("blue", 3))}
for i in D["inst"]:                                             # the real paths
    for m in (i[2] or D["meshes"][i[0]]["mats"]):
        for k, n in (("green", "MI_Walls_01"), ("yellow", "MI_Walls_02"), ("blue", "MI_Walls_03")):
            if m and m.endswith("/" + n):
                PAINTS[k] = m
WALLPAINT = tuple(PAINTS.values())


def axes(t):
    p, y, r = [math.radians(q) for q in t[3:6]]
    cp, sp, cy, sy, cr, sr = math.cos(p), math.sin(p), math.cos(y), math.sin(y), math.cos(r), math.sin(r)
    return (cp * cy, cp * sy, sp), (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp), (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp)


def world(t, p):
    a = axes(t)
    q = [p[k] * t[6 + k] for k in range(3)]
    return [t[k] + sum(q[n] * a[n][k] for n in range(3)) for k in range(3)]


def box(mesh, t):
    if mesh in SZ:
        lo, hi = SZ[mesh][:2]
    else:
        lo, hi = D["meshes"][mesh]["min"], D["meshes"][mesh]["max"]
    cs = [world(t, (x, y, z)) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]
    return world(t, [(a + b) / 2 for a, b in zip(lo, hi)]), min(c[2] for c in cs), max(c[2] for c in cs)


SRC = []
for m, t, mats, sh, lab in D["inst"]:
    c, z0, z1 = box(m, t)
    SRC.append((m, m.split("/")[-1], t, mats or D["meshes"][m]["mats"], sh, c, z0, z1))
STRUCT = ("SM_Wall_Center", "SM_Wall_Quarter", "SM_Door", "SM_DoubleDoor", "SM_Window", "SM_Pillar", "Cube", "SM_Water", "SM_CineCam", "Cylinder", "Plane")
SOLID = ("SM_Wall", "SM_Floor", "SM_Door_Center", "SM_DoubleDoor", "SM_Door_Window", "SM_Window", "SM_Pillar", "SM_Ceiling_0", "Cube", "SM_Door_01",
         "Shelf", "Radiator", "Chair", "Table", "Cage", "Cabinet", "Locker", "ElectricalBox", "Pile_Rubble", "Rubble_Pile", "Bench", "Barrel", "Crate", "Box")
NEVER = ("SM_Cable", "WallVent", "WallFan", "CeilingVent", "Light", "Glass", "Pipe", "Pebble", "Decal", "Water", "Bracket", "Bits", "Cardboard")


def turned(t, src, dst, yaw):
    """t moved with everything round src to dst, turned by yaw about the vertical"""
    a = math.radians(yaw)
    x, y = t[0] - src[0], t[1] - src[1]
    return [round(dst[0] + x * math.cos(a) - y * math.sin(a), 1), round(dst[1] + x * math.sin(a) + y * math.cos(a), 1), t[2], t[3], round(t[4] + yaw, 2), t[5]] + t[6:]


class Map:
    def __init__(self, name, plan, paint, seed):
        self.name, self.P, self.paint = name, plan, paint
        self.nx, self.ny = max(len(r) for r in plan), len(plan)
        self.groups, self.decals, self.lights = {}, [], []
        self.rnd = random.Random(seed)

    def room(self, i, j):
        return self.P[j][i] if 0 <= j < self.ny and 0 <= i < len(self.P[j]) and self.P[j][i] != "." else None

    def give(self, mesh, mats, t, sh=True, solid=None):
        n = mesh.split("/")[-1]
        if t[6] * t[7] * t[8] < 0:
            return
        if solid is None:
            _, z0, z1 = box(mesh, t)
            solid = not any(k in n for k in NEVER) and any(k in n for k in SOLID)
            if solid and not n.startswith(("SM_Wall", "SM_Floor", "SM_Door_Center", "SM_DoubleDoor", "SM_Door_Window", "SM_Window", "Cube")):
                solid = not (z0 > 70 and z1 < 370) and z1 > 45
        self.groups.setdefault((mesh, tuple(mats) if mats else None, sh, solid), []).append(t)

    def prop(self, name, x, y, z=0.0, yaw=0.0, pitch=0.0, roll=0.0, s=1.0, solid=True, part=None, centre=False):
        """one of our own models; models of several parts share one origin"""
        hit = [k for k in SZ if k.startswith("/Game/CB/Env/Props/%s/" % name) and (part is None or k.split("/")[-1] == part)]
        assert hit, name
        for k in hit:
            t = [x, y, z, pitch, yaw, roll, s, s, s]
            if centre:
                lo, hi = SZ[k][:2]
                o = world([0, 0, 0, pitch, yaw, roll, s, s, s], [(a + b) / 2 for a, b in zip(lo, hi)])
                t[0], t[1], t[2] = x - o[0], y - o[1], z - o[2]
            self.give(k, None, [round(q, 2) for q in t], True, solid)

    def black(self, x0, y0, x1, y1, z, h):
        self.give("/Engine/BasicShapes/Cube", [BLACK], [(x0 + x1) / 2, (y0 + y1) / 2, z, 0, 0, 0, (x1 - x0) / 100, (y1 - y0) / 100, h], True, True)

    def module(self, src, dst, yaw, drop):
        R = self.rnd
        for m, n, t, mats, sh, c, z0, z1 in SRC:
            dx, dy = abs(c[0] - src[0]), abs(c[1] - src[1])
            if dx > 256 or dy > 256 or n.startswith(STRUCT) or "Shelf" in n:
                continue
            flat = z0 > 300 or z1 < 45
            if z0 > 45 and z1 < 300 or not flat and (dx > 175 or dy > 175):
                continue
            if not flat and any(k in n for k in ("Container_", "Toolbox", "Bracket", "Electric", "Vent", "Fan", "Pipe", "Heater")):
                continue
            if z0 > 45 and "Light_Ceiling" in n or "Lightbulbs" in n:
                continue                                         # lamps are placed by the plan
            if "Rock_Set" in n and R.random() < 0.6 or ("Pile_Concrete" in n or "Rubble_Pile" in n) and R.random() < 0.6:
                continue
            if any(k in n for k in ("Debris", "Plank", "Chair", "Rubble", "Tile_0", "Rock_Set", "Cardboard", "Beam", "Pallet")) and R.random() < drop:
                continue
            self.give(m, mats, turned(t, src, dst, yaw), sh)
        for mt, t, size, order in D["decals"]:
            if mt and abs(t[0] - src[0]) <= 256 and abs(t[1] - src[1]) <= 256 and abs(axes(t)[0][2]) > 0.7 and R.random() > 0.62:
                self.decals.append([mt, turned(t, src, dst, yaw), size, order])

    def dress(self, w, dst, yaw, paint, inside_only):
        """what hangs on the source wall w, on a wall at dst whose room lies on the -y side when yaw is 0"""
        (sx, sy, syaw, sg) = w
        a = math.radians(syaw)
        ax, ay, nx, ny = math.cos(a), math.sin(a), -math.sin(a) * sg, math.cos(a) * sg     # n points into the source room
        turn = yaw - math.degrees(math.atan2(ny, nx)) - 90
        back = 6 if inside_only else -80
        for m, n, t, mats, sh, c, z0, z1 in SRC:
            dx, dy = c[0] - sx, c[1] - sy
            al, de = dx * ax + dy * ay, dx * nx + dy * ny
            if abs(al) > 262 or not back <= de <= 102:
                continue
            if n.startswith(("SM_Floor", "SM_Tile", "SM_Ceiling", "SM_Collapsed", "SM_Wall_", "SM_Water", "SM_CineCam", "Cylinder", "Plane", "SM_DoubleDoor", "SM_Door", "SM_Pillar_W")) or n == "Cube" and max(t[6:]) > 12:
                continue
            if inside_only and (n.startswith("SM_Window") or n == "Cube" or "Glass" in n):
                continue
            if inside_only and any(k in n for k in ("Rubble_Pile", "Shelf", "Rock_Set", "Tarp", "Sheet_Metal")) and self.rnd.random() < 0.75:
                continue
            mats = [paint if q in WALLPAINT else q for q in mats]
            self.give(m, mats, turned(t, (sx, sy), dst, turn), sh)
        for mt, t, size, order in D["decals"]:
            dx, dy = t[0] - sx, t[1] - sy
            if mt and abs(dx * ax + dy * ay) <= 256 and -20 <= dx * nx + dy * ny <= 60 and abs(axes(t)[0][2]) < 0.5 and self.rnd.random() > 0.6:
                self.decals.append([mt, turned(t, (sx, sy), dst, turn), size, order])
        if not inside_only:
            for k, t, p, col, unit, lab in D["lights"]:
                dx, dy = t[0] - sx, t[1] - sy
                if abs(dx * ax + dy * ay) <= 256 and -60 <= dx * nx + dy * ny <= 30:
                    self.lights.append([k, turned(t, (sx, sy), dst, turn), dict(p), col])

    def ceiling_lamp(self, x, y, yaw, ev, col, on=True):
        for m, n, t, mats, sh, c, z0, z1 in SRC:                  # the fitting under the light in the blue hallway
            if ("Light_Ceiling" in n or "Lightbulbs" in n) and abs(c[0] - 7650) < 150 and abs(c[1] + 1027) < 120:
                self.give(m, mats, turned(t, (7650, -1027), (x, y), yaw), sh, False)
        if on:
            self.lights.append(["RectLightComponent", [x, y, 318, -88, yaw - 90, 0, 1, 1, 1], {"intensity": ev, "attenuation_radius": 1350.0, "source_width": 16.0, "source_height": 160.0, "barn_door_angle": 60.0, "barn_door_length": 12.0, "cast_shadows": True}, col])
            self.lights.append(["PointLightComponent", [x, y, 235, 0, 0, 0, 1, 1, 1], {"intensity": ev - 1.6, "attenuation_radius": 1100.0, "source_radius": 60.0, "specular_scale": 0.0, "cast_shadows": False, "volumetric_scattering_intensity": 0.3}, col])   # light thrown back by floor and walls

    def save(self, start, yaw, like="/Game/CB/Maps/L_Derelict"):
        meshes = [[k[0], list(k[1]) if k[1] else None, k[2], k[3], v] for k, v in self.groups.items()]
        w, h = self.nx * G, self.ny * G
        json.dump({"dst": "/Game/CB/Maps/L_Derelict%s" % self.name, "like": like, "inst": meshes, "decals": self.decals, "lights": self.lights, "start": start + [yaw],
                   "nav": [w / 2, h / 2, 200, w / 200 + 2, h / 200 + 2, 5]}, open(os.path.join(OUT, self.name.lower() + ".json"), "w"))
        n = sum(len(v) for v in self.groups.values())
        print(self.name, "%.0f x %.0f m" % (w / 100, h / 100), "groups", len(meshes), "pieces", n, "decals", len(self.decals), "lights", len(self.lights))
        c = collections.Counter()
        for k, v in self.groups.items():
            c[k[0].split("/")[-1]] += len(v)
        print("  ", c.most_common(14))


# walls of the sample with something on them: x, y, yaw of the wall, side of the room; and its windows
WALLS = {"blue": [(8192, -768, 0, -1), (9728, -768, 0, -1), (6144, -768, 0, -1), (8704, -768, 0, -1), (7680, -768, 0, -1), (5632, -1280, 180, -1), (5890, -1536, 90, -1), (7680, -1280, 180, -1), (7168, -1280, 180, -1), (5120, -768, 0, -1)],
         "green": [(8192, -3328, 0, -1), (7680, -3328, 0, -1), (8192, -3712, 180, -1), (7680, -3712, 180, -1), (9216, -3328, 0, -1), (9728, -3328, 0, -1), (8452, -1920, 90, -1), (8704, -1792, 0, -1), (9216, -1792, 0, -1), (9216, -2304, 180, -1)],
         "yellow": [(10496, -2048, -90, -1), (10496, -3072, -90, -1), (9984, -3072, 90, -1), (10240, -1280, 0, -1), (9728, -1792, 180, -1)]}
WINDOWS = {"wide": ((9216, -768, 0, -1), "Windows/Window_Wide_01/SM_Window_Wide_01"), "wide2": ((6656, -768, 0, -1), None), "small": ((5632, -768, 0, -1), None)}
ROWS = {"blue": ([(x, -1024) for x in (7680, 8192, 8704, 9216, 9728, 5120)], 0), "green": ([(x, -3584) for x in (7680, 8192, 8704, 9216, 9728)] + [(9216, -2048)], 0),
        "yellow": ([(10240, y) for y in (-1536, -2048, -2560, -3072)], 90)}


def find(n):
    return next(m for m in D["meshes"] if m.endswith("/" + n))


WALL, DBL, SGL, PIL = find("SM_Wall_Center_01"), find("SM_DoubleDoor_Center_02"), find("SM_Door_Center_02"), find("SM_Pillar_01")


def shell(M, doors, singles, windows, lampcol, lampev, bare=0.45):
    """floors, ceilings, walls, doors, windows. doors / singles: {(i, j, side)}, side E or S of the cell"""
    R = M.rnd
    M.black(-60, -60, M.nx * G + 60, M.ny * G + 60, -40, 0.8)
    M.black(-60, -60, M.nx * G + 60, M.ny * G + 60, 480, 0.6)
    n = 0
    M.free = []                                                  # wall places for furniture: x, y, yaw of the view into the room, room
    for j in range(M.ny):
        for i in range(M.nx):
            r = M.room(i, j)
            if not r:
                continue
            srcs, t90 = ROWS[M.paint[r][1]]
            turn = 90 * ((i * 7 + j * 3) % 4)
            M.module(srcs[(i * 5 + j * 11) % len(srcs)], ((i + 0.5) * G, (j + 0.5) * G), turn - t90, bare)
    for j in range(-1, M.ny):
        for i in range(-1, M.nx):
            for sd in "ES":
                a = M.room(i, j)
                b = M.room(i + 1, j) if sd == "E" else M.room(i, j + 1)
                if a == b or not (a or b):
                    continue
                x, y = ((i + 1) * G, (j + 0.5) * G) if sd == "E" else ((i + 0.5) * G, (j + 1) * G)
                yaw = -90 if sd == "E" else 0                    # room a lies on the -y side of the wall
                pa, pb = [PAINTS[M.paint[q][0]] if q else PAINTS["blue"] for q in (a, b)]
                key = (i, j, sd)
                n += 1
                if key in doors or key in singles:
                    M.give(DBL if key in doors else SGL, [pa, pb], [x, y, 0, 0, yaw, 0, 1, 1, 1])
                    continue
                out = not (a and b)
                if key in windows and out:
                    w, _ = WINDOWS[windows[key]]
                    M.dress(w, (x, y), yaw if a else yaw + 180, pa if a else pb, False)
                    M.free.append((x, y, yaw if a else yaw + 180, a or b, False))
                else:
                    M.give(WALL, [pa, pb], [x, y, 0, 0, yaw, 0, 1, 1, 1])
                    for q, p, v in ((a, pa, yaw), (b, pb, yaw + 180)):
                        if q:
                            ws = WALLS[M.paint[q][0]]
                            if R.random() < 0.8:
                                M.dress(ws[(n * 3 + len(q)) % len(ws)] if R.random() < 0.7 else R.choice(ws), (x, y), v, p, True)
                            else:
                                M.free.append((x, y, v, q, True))
                            M.free.append((x, y, v, q, False))
                if out:                                          # black shell behind the outer wall
                    s = 1 if a else -1
                    if sd == "E":
                        M.black(x + s * 90 - 6, y - 262, x + s * 90 + 6, y + 262, 200, 5.6)
                    else:
                        M.black(x - 262, y + s * 90 - 6, x + 262, y + s * 90 + 6, 200, 5.6)


def spot(w, depth, along=0.0):
    """a point in front of wall place w: depth cm into the room, along cm sideways"""
    a = math.radians(w[2])
    return w[0] + math.sin(a) * depth + math.cos(a) * along, w[1] - math.cos(a) * depth + math.sin(a) * along


def doors_of(plan, wanted):
    """'AB' pairs with the cell row / column of the door: finds the wall between two rooms nearest to a cell"""
    M = Map("x", plan, {}, 1)
    res = set()
    for a, b, ci, cj in wanted:
        best = None
        for j in range(M.ny):
            for i in range(M.nx):
                for sd, q in (("E", M.room(i + 1, j)), ("S", M.room(i, j + 1))):
                    if {M.room(i, j), q} == {a, b}:
                        d = abs(i - ci) + abs(j - cj)
                        if best is None or d < best[0]:
                            best = (d, (i, j, sd))
        assert best, (a, b)
        res.add(best[1])
    return res


def reach(M, doors, start):
    seen, todo = {start}, [start]
    while todo:
        i, j = todo.pop()
        for di, dj, k in ((1, 0, (i, j, "E")), (-1, 0, (i - 1, j, "E")), (0, 1, (i, j, "S")), (0, -1, (i, j - 1, "S"))):
            q = (i + di, j + dj)
            if q in seen or not M.room(*q):
                continue
            if M.room(*q) == M.room(i, j) or k in doors:
                seen.add(q)
                todo.append(q)
    miss = {M.room(i, j) for j in range(M.ny) for i in range(M.nx) if M.room(i, j) and (i, j) not in seen}
    print("  cells", len(seen), "not reached", miss)


# ================================================================== hospital
H = ["AAABBBBwEEEFFFF",
     "AAABBBBwEEEFFFF",
     "AAABBBBwEEEFFFF",
     "ccccccccccccccc",
     "ccccccccccccccc",
     "GGGLLLLLLLLvJJJ",
     "GGGLLLLLLLLvJJJ",
     "IIILLLLLLLLvJJJ",
     "ddddddddddddddd",
     "KKKKMMMNNNOOPPP",
     "KKKKMMMNNNOOPPP",
     "KKKKMMMNNNOOPPP"]
wards = {k: ("yellow", "yellow") for k in "ABEFKMNP"}
M = Map("Hospital", H, dict(wards, c=("green", "green"), d=("green", "green"), v=("green", "green"), w=("green", "green"), L=("green", "blue"), G=("blue", "blue"), I=("blue", "blue"), J=("blue", "blue"), O=("green", "green")), 21)
dd = doors_of(H, [("A", "c", 1, 2), ("B", "c", 4, 2), ("w", "c", 7, 2), ("E", "c", 9, 2), ("F", "c", 13, 2), ("B", "w", 6, 0), ("w", "E", 7, 1), ("G", "c", 1, 5), ("L", "c", 4, 5), ("L", "c", 9, 5), ("v", "c", 11, 5), ("J", "c", 13, 5),
                  ("I", "d", 1, 7), ("L", "d", 5, 7), ("L", "d", 9, 7), ("v", "d", 11, 7), ("J", "d", 13, 7), ("K", "d", 1, 9), ("M", "d", 5, 9), ("N", "d", 8, 9), ("O", "d", 10, 9), ("P", "d", 13, 9), ("G", "L", 2, 6), ("L", "v", 10, 6)])
ss = doors_of(H, [("A", "B", 2, 1), ("E", "F", 10, 1), ("G", "I", 1, 6), ("K", "M", 3, 10), ("M", "N", 6, 11), ("N", "O", 9, 10), ("O", "P", 11, 10), ("v", "J", 11, 6)])
win = {}
for i in (0, 2, 3, 5, 8, 10, 12, 14):
    win[(i, -1, "S")] = "wide"
for i in (0, 2, 4, 6, 8, 12, 14):
    win[(i, 11, "S")] = "wide"
for j in (1, 6, 10):
    win[(-1, j, "E")] = "small"
    win[(14, j, "E")] = "small"
shell(M, dd, ss, win, None, None)
reach(M, dd | ss, (6, 6))
R = M.rnd
COLD, WARM, RED = [222, 240, 255], [255, 236, 205], [255, 60, 50]
for r in "ABEFKMNP":                                              # wards: beds with their heads to the wall
    places = [w for w in M.free if w[3] == r and not w[4]]
    used = set()
    for w in places:
        if (w[0], w[1]) in used or R.random() < 0.18:
            continue
        used.add((w[0], w[1]))
        for al in (-120, 125):
            if R.random() < 0.25:
                continue
            x, y = spot(w, 215 + R.uniform(-20, 25), al + R.uniform(-15, 15))
            tip = R.random() < 0.12
            M.prop("old_bed_frame", x, y, 48 if tip else 2, w[2] + R.uniform(-9, 9) + (180 if R.random() < 0.5 else 0), 0, 90 if tip else 0)
        if R.random() < 0.5:
            x, y = spot(w, 150, 3)
            M.prop("utility_box_01", x, y, 1, w[2] + 180, s=0.72)
            if R.random() < 0.5:
                M.prop("medical_box", x, y, 82, w[2] + R.uniform(0, 60), solid=False)
cells = collections.defaultdict(list)
for j in range(M.ny):
    for i in range(M.nx):
        cells[M.room(i, j)].append(((i + 0.5) * G, (j + 0.5) * G))
for r in "ABEFKMNPL":
    x, y = R.choice(cells[r])
    M.prop("old_bed_frame", x + R.uniform(-90, 90), y + R.uniform(-90, 90), 2, R.uniform(0, 360))
    for _ in range(2):
        x, y = R.choice(cells[r])
        M.prop("wheelchair_01", x + R.uniform(-150, 150), y + R.uniform(-150, 150), 2 if R.random() < 0.7 else 40, R.uniform(0, 360), 0, 0 if R.random() < 0.7 else 90)
for x, y in cells["L"][:0]:
    pass
for k, (x, y) in enumerate(((4.6, 5.55), (5.15, 5.55), (5.7, 5.55))):   # reception desk
    M.prop("metal_office_desk", x * G - 100 * k + 60 * k, y * G + 60, 1, 180)
M.prop("vintage_radio_transceiver", 4.6 * G, 5.55 * G + 60, 80, 200, solid=False)
for a in range(3):                                               # rows of seats in the lobby
    for q in range(4):
        M.give(find("SM_Res_Furn_Chair_Metal_Armless_01"), None, [7.3 * G + a * 170, 6.7 * G + q * 58 - 60, 1, 0, 90 + R.uniform(-7, 7) + (0 if R.random() < 0.85 else 70), 0, 1, 1, 1])
for w in [q for q in M.free if q[3] in "GIO" and not q[4]]:       # stores and offices
    x, y = spot(w, 135, R.uniform(-110, 110))
    k = R.choice(["worn_metal_rack", "steel_frame_shelves_02", "drawer_cabinet", "metal_office_desk", "worn_metal_rack"])
    M.prop(k, x, y, 1, w[2] + 180)
    for _ in range(2):
        M.prop(R.choice(["cardboard_box_01", "trashbag", "plastic_crate_02", "medical_box"]), x + R.uniform(-120, 120), y + R.uniform(-120, 120), 1, R.uniform(0, 360), solid=False)
for w in [q for q in M.free if q[3] == "J" and not q[4]]:         # operating wing
    x, y = spot(w, 130, R.uniform(-120, 120))
    M.prop(R.choice(["utility_box_02", "steel_frame_shelves_02", "utility_box_01", "drawer_cabinet"]), x, y, 1, w[2] + 180)
x, y = 13.5 * G, 6.5 * G
M.prop("metal_office_desk", x, y, 1, 90)
M.prop("flood_lights", x - 190, y - 150, 1, 40, part="flood_lights_standing_single_stand")
for r, n in (("c", 5), ("d", 4), ("v", 2)):
    for _ in range(n):
        x, y = R.choice(cells[r])
        M.prop(R.choice(["old_bed_frame", "wheelchair_01", "metal_trash_can", "WetFloorSign_01", "trashbag"]) if R.random() < 0.8 else "utility_box_01", x + R.uniform(-60, 60), y + R.choice([-130, 130]), 2, R.choice([0, 90]) + R.uniform(-20, 20))
for i, j, on in [(1, 1, 1), (4, 1, 1), (6, 1, 0), (7, 1, 1), (9, 1, 1), (12, 1, 1), (14, 1, 0), (1, 3.5, 1), (4, 3.5, 1), (7, 3.5, 1), (10, 3.5, 1), (13, 3.5, 1), (1, 6, 1), (3.6, 5.4, 1), (3.6, 6.8, 1), (6, 6, 1), (8, 5.4, 1), (8, 6.8, 1), (9.6, 6, 1), (11, 6, 1), (13, 6, 1),
                 (1.5, 8, 1), (5, 8, 1), (8, 8, 0), (9.6, 8, 1), (13, 8, 1), (1, 10, 1), (3, 10, 0), (5, 10, 1), (8, 10, 1), (10.5, 10, 1), (13, 10, 1)]:
    r = M.room(int(i), int(j))
    M.ceiling_lamp((i + 0.5) * G, (j + 0.5) * G, 90 if r in "vw" else 0, 9.3 + R.uniform(-0.6, 0.3), COLD if r in "cdvwGIJO" else WARM, bool(on))
for i, j in ((7.5, 0.4), (14.6, 8.5), (0.3, 8.5)):
    M.lights.append(["PointLightComponent", [i * G, j * G, 300, 0, 0, 0, 1, 1, 1], {"intensity": 6.4, "attenuation_radius": 700.0, "cast_shadows": True}, RED])
for i, j in ((4.5, 6), (7.5, 6), (9.7, 6)):
    M.give(PIL, [PAINTS["green"]], [i * G, j * G + G, 0, 0, 0, 0, 1.6, 1.6, 1])
M.save([6.5 * G, 7.4 * G, 120], -90)

# ================================================================== laboratory
Lb = ["aaaaaaaaaaaaaaa",
      "aBBBBaCCCCaDDDa",
      "aBBBBaCCCCaDDDa",
      "aBBBBaCCCCaDDDa",
      "aFFFFaaaaaaDDDa",
      "aFFFaHHHHHHHaaa",
      "aFFFaHHHHHHHaGG",
      "aaaaaHHHHHHHaGG",
      "aIIIaHHHHHHHaGG",
      "aIIIaHHHHHHHaaa",
      "aIIIaaaaaaaaJJa",
      "aIIIaKKKKaEEJJa",
      "aaaaaKKKKaEEJJa",
      "....aaaaaaaaaaa"]
M = Map("Lab", Lb, {"a": ("blue", "blue"), "B": ("blue", "blue"), "C": ("blue", "green"), "D": ("blue", "blue"), "E": ("green", "blue"), "F": ("green", "green"), "G": ("green", "yellow"), "H": ("blue", "yellow"), "I": ("blue", "blue"), "J": ("green", "green"), "K": ("blue", "green")}, 33)
dd = doors_of(Lb, [("a", "B", 0, 2), ("a", "B", 5, 1), ("a", "C", 6, 0), ("a", "C", 8, 4), ("a", "D", 10, 2), ("a", "D", 14, 3), ("H", "a", 5, 5), ("H", "a", 10, 5), ("H", "a", 5, 7), ("H", "a", 11, 7), ("H", "a", 8, 9), ("a", "I", 0, 9), ("a", "I", 4, 10), ("a", "K", 5, 12), ("a", "K", 7, 10), ("a", "F", 0, 5), ("a", "F", 3, 6)])
ss = doors_of(Lb, [("B", "F", 2, 3), ("a", "G", 12, 7), ("a", "E", 10, 10), ("E", "J", 11, 12), ("a", "J", 14, 11), ("a", "J", 13, 13)])
win = {}
for i in (1, 6, 12):
    win[(i, -1, "S")] = "small"
for j in (2, 5, 11):
    win[(-1, j, "E")] = "wide2"
shell(M, dd, ss, win, None, None, 0.6)
reach(M, dd | ss, (8, 7))
R = M.rnd
cells = collections.defaultdict(list)
for j in range(M.ny):
    for i in range(M.nx):
        if M.room(i, j):
            cells[M.room(i, j)].append(((i + 0.5) * G, (j + 0.5) * G))


def bench(x, y, yaw):
    """a pair of lab tables back to back with glassware"""
    a = math.radians(yaw)
    for q in (-1, 1):
        px, py = x - math.sin(a) * 47 * q, y + math.cos(a) * 47 * q
        M.prop("metal_office_desk", px, py, 1, yaw + (0 if q > 0 else 180))
        if R.random() < 0.75:
            M.prop("chemistry_set", px + math.cos(a) * R.uniform(-35, 35), py + math.sin(a) * R.uniform(-35, 35), 80, yaw + R.choice([0, 180]) + R.uniform(-8, 8), solid=False)
        elif R.random() < 0.6:
            M.prop("industrial_pastic_container", px, py, 80, yaw + R.uniform(0, 90), solid=False)


for r in "BCDIK":
    cs = cells[r]
    xs, ys = sorted({c[0] for c in cs}), sorted({c[1] for c in cs})
    for x in xs:
        for y in ys[::2] if len(ys) > 2 else ys[:1]:
            if R.random() < 0.85 and (x, y) in cs:
                bench(x + R.uniform(-8, 8), y + R.uniform(-8, 8), 0 if len(xs) > 3 else 90)
for w in [q for q in M.free if q[3] in "BCDIKFEJ" and not q[4]]:
    if R.random() < 0.35:
        continue
    x, y = spot(w, 132, R.uniform(-120, 120))
    M.prop(R.choice(["steel_frame_shelves_02", "utility_box_02", "drawer_cabinet", "worn_metal_rack", "utility_box_01"]), x, y, 1, w[2] + 180)
    if R.random() < 0.6:
        x, y = spot(w, 190, R.uniform(-160, 160))
        M.prop(R.choice(["propane_tank", "plastic_jerrycan", "industrial_pastic_container", "small_lpg_tank", "metal_tool_chest"]), x, y, 1, R.uniform(0, 360), solid=False)
for i, j in ((6.3, 5.6), (10.4, 5.7), (6.3, 8.4), (10.6, 8.2), (8.5, 5.5)):   # the big hall: drums, machines, crates
    for _ in range(R.randint(3, 6)):
        M.prop("barrel_03", i * G + R.uniform(-110, 110), j * G + R.uniform(-110, 110), 1, R.uniform(0, 360))
for i, j, k in ((7.6, 8.7, "old_military_compressor"), (9.6, 7.9, "portable_generator"), (9.4, 6.2, "industrial_storage_cart"), (7.3, 6.2, "tool_cart"), (11.2, 7.0, "industrial_storage_cart")):
    M.prop(k, i * G, j * G, 60 if k.startswith("old_mil") else (30 if k == "portable_generator" else 70), R.choice([0, 90]) + R.uniform(-20, 20), part=k, centre=True)
for i, j in ((7, 6), (10, 6), (7, 9), (10, 9)):
    M.give(PIL, [PAINTS["blue"]], [i * G, j * G, 0, 0, 0, 0, 1.6, 1.6, 1])
for w in [q for q in M.free if q[3] == "G" and not q[4]]:
    x, y = spot(w, 120, 0)
    M.prop("utility_box_02", x, y, 1, w[2] + 180)
for _ in range(12):
    x, y = R.choice(cells["a"])
    M.prop(R.choice(["trashbag", "plastic_jerrycan", "metal_trash_can_x", "tool_cart", "industrial_pastic_container", "cardboard_box_01"]).replace("_x", ""), x + R.choice([-140, 140]), y + R.choice([-140, 140]), 1, R.uniform(0, 360), solid=False)


def duct(i0, j0, i1, j1):
    """air duct under the ceiling between two cells of a corridor"""
    x0, y0, x1, y1 = (i0 + 0.5) * G, (j0 + 0.5) * G, (i1 + 0.5) * G, (j1 + 0.5) * G
    L, yaw = math.hypot(x1 - x0, y1 - y0), math.degrees(math.atan2(y1 - y0, x1 - x0))
    n = int(L // 180)
    for k in range(n):
        f = (k + 0.5) / n
        ox, oy = -math.sin(math.radians(yaw)) * 110, math.cos(math.radians(yaw)) * 110
        M.prop("modular_airduct_rectangular_01", x0 + (x1 - x0) * f + ox, y0 + (y1 - y0) * f + oy, 326, yaw - 90, s=L / n / 180, solid=False, part="modular_airduct_rectangular_01_tripple_01", centre=True)
        if k:
            f = k / n
            M.prop("modular_airduct_rectangular_01", x0 + (x1 - x0) * f + ox, y0 + (y1 - y0) * f + oy, 326, yaw - 90, s=1.02, solid=False, part="modular_airduct_rectangular_01_connector_01", centre=True)


duct(0, 0, 14, 0), duct(0, 0, 0, 12), duct(14, 1, 14, 5), duct(4, 5, 4, 12), duct(12, 5, 12, 9), duct(5, 9.6, 11, 9.6)
ICE, AMB = [205, 228, 255], [255, 196, 120]
for i, j, on in [(1, 0, 1), (4, 0, 1), (7, 0, 0), (9, 0, 1), (13, 0, 1), (0, 3, 1), (0, 6, 1), (0, 10, 1), (2, 2, 1), (3.5, 2, 1), (5, 2, 1), (7, 2, 1), (8.6, 2, 1), (10, 3, 1), (12, 2, 1), (12, 4, 0), (14, 3, 1), (2, 5, 1), (4, 6, 1), (4, 9, 1),
                 (7, 4, 1), (6, 6, 1), (9, 6, 1), (6.5, 8.2, 1), (9.5, 8.4, 1), (12, 6, 1), (12, 8.6, 1), (13.5, 7, 1), (2, 9, 1), (2, 11, 0), (6, 10, 1), (9, 10, 1), (6, 11.5, 1), (8, 11.5, 1), (10.5, 11.5, 1), (12.6, 11, 1), (14, 10, 1), (6, 13, 1), (10, 13, 1), (2, 12, 1)]:
    r = M.room(int(i), int(j))
    if not r:
        continue
    ver = r == "a" and (M.room(int(i), int(j) - 1) == "a" and M.room(int(i), int(j) + 1) == "a")
    M.ceiling_lamp((i + 0.5) * G, (j + 0.5) * G, 90 if ver else 0, (9.8 if r == "H" else 9.5) + R.uniform(-0.5, 0.3), AMB if r in "GJ" else ICE, bool(on))
for i, j in ((8.5, 5.2), (0.5, 12.5), (14.5, 0.5), (12.5, 9.5)):
    M.lights.append(["PointLightComponent", [i * G, j * G, 300, 0, 0, 0, 1, 1, 1], {"intensity": 6.6, "attenuation_radius": 750.0, "cast_shadows": True}, RED])
M.save([8.5 * G, 7.6 * G, 120], -90)

# ================================================================== shopping centre (A43)
Ma = ["AAABBBsCCCCsDDDEE"] * 3 + ["hhhhhhhhhhhhhhhhh"] * 6 + ["FFFFGGGtKKKtMMMNN"] * 3 + ["ccccccccccccccccc"]
M = Map("Mall", Ma, dict({k: ("yellow", "yellow") for k in "ADFKN"}, **{k: ("blue", "blue") for k in "BCEGM"}, h=("green", "blue"), s=("green", "green"), t=("green", "green"), c=("green", "green")), 777)
dd = doors_of(Ma, [("A", "h", 0, 2), ("A", "h", 2, 2), ("B", "h", 3, 2), ("B", "h", 5, 2), ("C", "h", 7, 2), ("C", "h", 8, 2), ("C", "h", 10, 2), ("D", "h", 12, 2), ("D", "h", 14, 2), ("E", "h", 15, 2), ("s", "h", 6, 2), ("s", "h", 11, 2),
                   ("F", "h", 0, 8), ("F", "h", 2, 8), ("F", "h", 3, 8), ("G", "h", 4, 8), ("G", "h", 6, 8), ("t", "h", 7, 8), ("t", "h", 11, 8), ("K", "h", 8, 8), ("K", "h", 10, 8), ("M", "h", 12, 8), ("M", "h", 14, 8), ("N", "h", 16, 8),
                   ("t", "c", 7, 11), ("t", "c", 11, 11), ("F", "c", 1, 11), ("N", "c", 15, 11)])
ss = doors_of(Ma, [("A", "B", 2, 1), ("B", "s", 5, 0), ("s", "C", 6, 1), ("C", "s", 10, 0), ("s", "D", 11, 1), ("D", "E", 14, 1), ("F", "G", 3, 10), ("G", "t", 6, 10), ("K", "t", 10, 10), ("M", "t", 12, 10), ("M", "N", 14, 10), ("K", "c", 9, 11), ("M", "c", 13, 11)])
win = {}
for j in (3, 5, 7):
    win[(-1, j, "E")] = "wide2"
    win[(16, j, "E")] = "wide2"
for i in (1, 4, 8, 13, 15):
    win[(i, -1, "S")] = "wide"
shell(M, dd, ss, win, None, None, 0.62)
reach(M, dd | ss, (8, 5))
R = M.rnd
cells = collections.defaultdict(list)
for j in range(M.ny):
    for i in range(M.nx):
        cells[M.room(i, j)].append(((i + 0.5) * G, (j + 0.5) * G))
CHAIR = find("SM_Res_Furn_Chair_Metal_Armless_01")
for i in range(1, 17, 2):                                        # two rows of pillars carry the hall, seats between them
    for j in (5, 7):
        M.give(PIL, [PAINTS["green"]], [i * G, j * G, 0, 0, 0, 0, 1.9, 1.9, 1], True, True)
        k = R.random()
        if k < 0.45:
            for s_ in (-1, 1):
                M.prop("painted_wooden_bench", i * G + R.uniform(-8, 8), j * G + s_ * 75, 1, 0 if s_ > 0 else 180)
        elif k < 0.75:
            M.prop("metal_trash_can", i * G + 62, j * G + R.uniform(-20, 20), 1, R.uniform(0, 360))
            M.prop("trashbag", i * G + 70, j * G + 70, 1, R.uniform(0, 360), solid=False)
for q in range(4):                                               # stands in the middle of the hall: counters round a stack of goods
    x, y = (2.0 + q * 4.3) * G, 6 * G
    for a, b, yw in ((0, -105, 0), (0, 105, 180), (-150, 0, 90), (150, 0, 270)):
        if R.random() < 0.85:
            M.prop("metal_office_desk", x + a, y + b, 1, yw + R.uniform(-4, 4))
    for _ in range(4):
        M.prop(R.choice(["cardboard_box_01", "plastic_crate_02", "plastic_crate_01"]), x + R.uniform(-60, 60), y + R.uniform(-45, 45), 1, R.uniform(0, 360), solid=False)
    M.prop(R.choice(["vintage_radio_transceiver", "long_life_food"]), x, y - 105, 80, R.uniform(0, 360), solid=False)
for x, y in [(1.1, 4.0), (1.1, 6.2), (1.1, 8.1), (2.7, 4.3)]:    # food court at the west end
    M.prop("wooden_picnic_table", x * G, y * G, 1, R.uniform(0, 180))
for _ in range(46):
    x, y = R.choice(cells["h"])
    M.give(CHAIR, None, [x + R.uniform(-220, 220), y + R.uniform(-220, 220), 1 if R.random() < 0.6 else 22, 0, R.uniform(0, 360), 0 if R.random() < 0.6 else 90, 1, 1, 1], True, False)
for k, r in enumerate("ABCDEFGKMN"):                             # shops: rows of racks across the room, counter by the door, goods on the floor
    cs = cells[r]
    xs, ys = sorted({c[0] for c in cs}), sorted({c[1] for c in cs})
    kind = ["worn_metal_rack", "steel_frame_shelves_02", "drawer_cabinet"][k % 3]
    for y in (ys[0] + 60, ys[1] + 60):
        x = xs[0] - 90
        while x < xs[-1] + 110:
            if R.random() < 0.78 and not any(abs(x - c) < 75 for c in ((xs[0] + xs[-1]) / 2,)):
                M.prop(kind, x, y + R.uniform(-6, 6), 1, R.choice([0, 180]) + R.uniform(-4, 4))
                if R.random() < 0.3:
                    M.prop(kind, x, y + 62, 1, 180)
            x += R.uniform(112, 150)
    fy = ys[-1] + (40 if ys[0] < 6 * G else -40)
    M.prop("metal_office_desk", xs[-1] - 60, fy if ys[0] < 6 * G else ys[0] - 130, 1, R.choice([0, 180]))
    for _ in range(9):
        x, y = R.choice(cs)
        M.prop(R.choice(["cardboard_box_01", "cardboard_box_01", "plastic_crate_02", "plastic_crate_01", "trashbag"]), x + R.uniform(-220, 220), y + R.uniform(-220, 220), 1, R.uniform(0, 360), solid=False)
for w in [q for q in M.free if q[3] == "h" and not q[4]]:        # along the hall walls: shutters, phones, machines
    k = R.random()
    x, y = spot(w, 100, R.uniform(-100, 100))
    if k < 0.34:
        M.prop("rollershutter_window_01", *spot(w, 24, 0), 60, w[2] + 180, part="rollershutter_window_01" if R.random() < 0.5 else "rollershutter_window_01_graffiti", solid=False)
    elif k < 0.55:
        M.prop("utility_box_02", x, y, 1, w[2] + 180)
    elif k < 0.75:
        M.prop("painted_wooden_bench", x, y, 1, w[2] + 180)
for w in [q for q in M.free if q[3] in "stc" and not q[4]]:
    if R.random() < 0.55:
        x, y = spot(w, 110, R.uniform(-90, 90))
        M.prop(R.choice(["industrial_storage_cart", "tool_cart", "worn_metal_rack", "hand_truck", "metal_trash_can"]), x, y, 1, w[2] + 180)
for i, j in ((8.4, 4.1), (13.2, 7.4), (5.2, 7.9)):
    M.prop("WetFloorSign_01", i * G, j * G, 1, R.uniform(0, 360))
    M.prop("industrial_storage_cart", i * G + 190, j * G + 40, 1, R.uniform(0, 360))
for i in range(0, 17, 2):
    for j in (3.6, 5.5, 7.5):
        M.ceiling_lamp((i + 0.5) * G, j * G, 0, 10.7 + R.uniform(-0.5, 0.3), COLD, R.random() < 0.9)
for i, j, on in [(1, 1, 1), (4, 1, 1), (6, 1, 1), (8, 1, 1), (10, 1, 1), (11, 1, 0), (13, 1, 1), (15.5, 1, 1), (1, 10, 1), (3, 10, 0), (5, 10, 1), (7, 10, 1), (9, 10, 1), (11, 10, 1), (13, 10, 1), (15.5, 10, 1), (2, 12, 1), (6, 12, 1), (10, 12, 1), (14, 12, 1)]:
    M.ceiling_lamp((i + 0.5) * G, (j + 0.5) * G, 90 if M.room(int(i), int(j)) in "st" else 0, 10.2 + R.uniform(-0.5, 0.3), WARM if M.room(int(i), int(j)) in "ADFKN" else COLD, bool(on))
for i, j in ((0.3, 12.5), (16.7, 12.5), (6.5, 0.4), (16.6, 6)):
    M.lights.append(["PointLightComponent", [i * G, j * G, 300, 0, 0, 0, 1, 1, 1], {"intensity": 6.4, "attenuation_radius": 800.0, "cast_shadows": True}, RED])
M.save([8.5 * G, 6.9 * G, 120], -90)
