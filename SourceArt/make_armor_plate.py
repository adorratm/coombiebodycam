"""A42: the armour plate pickup (own work, CC0): 25 x 30 cm curved plate in a nylon cover -> SourceArt/Props/armor_plate.glb"""
import os
import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
W, H, T, R = 0.25, 0.30, 0.022, 0.42  # metres; R = bend
CUT = (0.062, 0.085)                  # shooter's cut at the top corners


def edge_y(x):
    """upper edge of the plate at x"""
    k = np.clip((np.abs(x) - (W / 2 - CUT[0])) / CUT[0], 0, 1)
    return H / 2 - CUT[1] * k


NX, NY = 48, 56
V, UV, F = [], [], []


def sheet(side, inset):
    base = len(V)
    for j in range(NY + 1):
        for i in range(NX + 1):
            x = (i / NX - 0.5) * W
            top, bot = edge_y(x), -H / 2
            y = bot + (top - bot) * j / NY
            # rounded rim: the sheet falls towards the middle plane at the edge
            d = min(W / 2 - abs(x), top - y, y - bot)
            q = np.clip(d / 0.012, 0, 1)
            t = T / 2 * np.sqrt(1 - (1 - q) ** 2)
            ang = x / R
            r = R + side * t
            z = r * np.cos(ang) - R
            V.append((r * np.sin(ang), y, z))
            u = (x / W + 0.5) * 0.5 + (0 if side > 0 else 0.5)
            UV.append((u, y / H + 0.5))
    for j in range(NY):
        for i in range(NX):
            a, b = base + j * (NX + 1) + i, base + j * (NX + 1) + i + 1
            c, d = a + NX + 1, b + NX + 1
            F.extend([(a, b, d), (a, d, c)] if side > 0 else [(a, d, b), (a, c, d)])


sheet(1, 0)
sheet(-1, 0)
# carry loop at the top: a flat webbing strap
base = len(V)
N = 24
for k in range(N + 1):
    s = k / N
    x = (s - 0.5) * 0.09
    y = H / 2 - 0.012 + 0.030 * np.sin(np.pi * s) ** 0.6
    for w in (-0.0011, 0.0011):
        for z in (-0.011, 0.011):
            V.append((x, y + w, z - 0.0))
            UV.append((0.02 + 0.2 * s, 0.02 + (z + 0.011) * 1.5))
for k in range(N):
    a, b = base + 4 * k, base + 4 * k + 4
    for p, q in ((0, 1), (1, 3), (3, 2), (2, 0)):
        F.extend([(a + p, b + p, b + q), (a + p, b + q, a + q)])

rng = np.random.default_rng(7)
S = 1024
yy, xx = np.mgrid[0:S, 0:S]
weave = (np.sin(xx * 2 * np.pi / 6) * np.sin(yy * 2 * np.pi / 6)) * 0.5 + 0.5
low = np.asarray(Image.fromarray((rng.random((24, 24)) * 255).astype("uint8")).resize((S, S), Image.BICUBIC)).astype(float) / 255
fine = rng.random((S, S))
base_c = np.array([74, 76, 58], float)
img = base_c[None, None] * (0.72 + 0.16 * weave + 0.26 * low + 0.08 * fine)[..., None]
im = Image.fromarray(np.clip(img, 0, 255).astype("uint8"))
dr = ImageDraw.Draw(im)
for half in (0, S // 2):  # stitching along the rim, both sides
    pts = []
    for x in np.linspace(-0.44, 0.44, 90):
        pts.append((x, 1))
    m = 0.045
    top = [((x + 0.5) * S / 2 + half, S * (0.5 - (edge_y(x * W) - 0.013) / H)) for x in np.linspace(-0.45, 0.45, 80)]
    low_ = [((x + 0.5) * S / 2 + half, S * m) for x in ()]
    poly = top + [((0.45 + 0.5) * S / 2 + half, S * (1 - m)), ((-0.45 + 0.5) * S / 2 + half, S * (1 - m)), top[0]]
    d = 0.0
    for a, b in zip(poly, poly[1:]):
        L = max(1, int(np.hypot(b[0] - a[0], b[1] - a[1])))
        for k in range(L):
            if int(d + k) % 9 < 6:
                p = (a[0] + (b[0] - a[0]) * k / L, a[1] + (b[1] - a[1]) * k / L)
                dr.ellipse((p[0] - 1.4, p[1] - 1.4, p[0] + 1.4, p[1] + 1.4), fill=(38, 39, 30))
        d += L
f = lambda n: ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", n)
dr.rectangle((128, 610, 384, 730), fill=(176, 172, 150))
dr.text((140, 618), "BALİSTİK PLAKA", fill=(35, 35, 32), font=f(25))
dr.text((140, 652), "SEVİYE IV   25 x 30", fill=(35, 35, 32), font=f(20))
dr.text((140, 682), "DIŞ YÜZ", fill=(140, 30, 24), font=f(32))
# dirt and worn rim
im = im.filter(ImageFilter.GaussianBlur(0.6))
a = np.asarray(im).astype(float)
dirt = np.asarray(Image.fromarray((rng.random((60, 60)) * 255).astype("uint8")).resize((S, S), Image.BICUBIC)).astype(float) / 255
a = a * (1 - 0.35 * np.clip(dirt * 1.6 - 0.8, 0, 1))[..., None] + np.array([70, 58, 42]) * (0.25 * np.clip(dirt * 1.6 - 0.8, 0, 1))[..., None]
im = Image.fromarray(np.clip(a, 0, 255).astype("uint8"))
gx = np.gradient(weave * 0.7 + low * 1.5, axis=1)
gy = np.gradient(weave * 0.7 + low * 1.5, axis=0)
n = np.dstack([-gx * 1.6, gy * 1.6, np.ones_like(gx)])
n /= np.linalg.norm(n, axis=2, keepdims=True)
nm = Image.fromarray(((n * 0.5 + 0.5) * 255).astype("uint8"))
mat = trimesh.visual.material.PBRMaterial(name="armor_plate", baseColorTexture=im, normalTexture=nm, metallicFactor=0.0, roughnessFactor=0.88, doubleSided=True)
m = trimesh.Trimesh(np.array(V), np.array(F), process=False, visual=trimesh.visual.TextureVisuals(uv=np.array(UV), material=mat))
m.fix_normals() if False else None
os.makedirs(os.path.join(HERE, "Props"), exist_ok=True)
m.export(os.path.join(HERE, "Props", "armor_plate.glb"))
im.save("/tmp/plate_tex.png")
print(m.bounds, len(F))
