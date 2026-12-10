"""COOMBIE BODYCAM - split the magazine off each CC0 flat gun.
Writes <name>_body.glb + <name>_mag.glb (same origin as the source: +Z barrel, +Y up, origin = top of the grip)
and weapon_parts.json (mag bounds in metres, reload type). Regions are (Z, Y) polygons read off side views.
Usage: python split_mags.py <Weapons dir> <out dir>"""
import sys, glob, os, json, numpy as np, trimesh

def sub(g, idx):
    # keeps the glTF material (metal / polymer ...), unlike Trimesh.submesh
    h = g.copy(); keep = np.zeros(len(g.faces), bool); keep[idx] = True
    h.update_faces(keep); h.remove_unreferenced_vertices(); return h

def with_mat(m, g):
    if m is not None and hasattr(g.visual, 'material'):
        m.visual = trimesh.visual.TextureVisuals(uv=np.zeros((len(m.vertices), 2)), material=g.visual.material)
    return m
from matplotlib.path import Path

REGIONS = {
 'rifle_assault_east': [(0.093,0.082),(0.16,0.082),(0.218,-0.06),(0.16,-0.108),(0.128,-0.09)],
 'rifle_assault_west': [(0.042,0.054),(0.106,0.054),(0.112,-0.062),(0.05,-0.082),(0.038,-0.06)],
 'rifle_battle_east':  [(0.068,0.046),(0.138,0.05),(0.198,-0.04),(0.162,-0.098),(0.124,-0.088)],
 'rifle_battle_west':  [(0.032,0.026),(0.122,0.026),(0.122,-0.082),(0.032,-0.082)],
 'shotgun_auto_east':  [(0.103,0.076),(0.187,0.076),(0.232,-0.065),(0.165,-0.112),(0.123,-0.09)],
 'shotgun_auto_west':  [(0.066,0.078),(0.164,0.078),(0.164,-0.1),(0.066,-0.1)],
 'smg_compact_east':   [(0.116,0.003),(0.154,0.003),(0.154,-0.08),(0.116,-0.08)],
 'smg_compact_west':   [(-0.002,0.008),(0.044,0.008),(0.044,-0.07),(-0.002,-0.07)],
 'smg_full_east':      [(0.104,0.05),(0.152,0.05),(0.192,-0.086),(0.165,-0.104),(0.14,-0.088)],
 'smg_full_west':      [(0.108,0.045),(0.162,0.045),(0.162,-0.097),(0.108,-0.097)],
 'sniper_material_east': [(-0.218,0.008),(-0.052,0.008),(-0.052,-0.064),(-0.218,-0.064)],
 'sniper_material_west': [(0.006,0.036),(0.164,0.036),(0.164,-0.084),(0.006,-0.084)],
 'sniper_rifle_east':  [(0.048,0.03),(0.132,0.03),(0.132,-0.057),(0.048,-0.057)],
 'sniper_rifle_west':  [(-0.002,-0.004),(0.118,-0.004),(0.118,-0.037),(-0.002,-0.037)],
}
RAISE = {'rifle_assault_east': 0.0}
# faces shared by the mag and the magwell: cut them with a horizontal plane at the region top
SLICE = {'rifle_battle_west', 'smg_compact_east', 'sniper_rifle_east', 'smg_compact_west'}
RELOAD = {'pistol':'pistol_mag','rifle':'box_mag','smg':'box_mag','shotgun_auto':'box_mag','shotgun_pump':'tube_shells','sniper_material':'box_mag','sniper_rifle':'box_mag_bolt'}

def reload_type(n):
    for k in sorted(RELOAD, key=len, reverse=True):
        if n.startswith(k): return RELOAD[k]
    return 'none'

def split(path, out):
    name = os.path.basename(path)[:-4]
    parts = trimesh.load(path, force='scene').dump()
    cent = np.vstack([g.triangles_center for g in parts])
    y = cent[:, 1]
    extra = None
    if name.startswith('pistol'):
        mask = y < y.min() + 0.007
        # mag body hidden inside the grip while seated; follows the grip rake (~4 deg going up)
        bp = cent[mask]
        cz, cx, top = bp[:, 2].mean(), bp[:, 0].mean(), bp[:, 1].max()
        extra = trimesh.creation.box(extents=[0.022, 0.085, 0.028])
        extra.apply_transform(trimesh.transformations.rotation_matrix(np.radians(-4), [1, 0, 0]))
        extra.apply_translation([cx, top + 0.0425, cz + 0.002])
        extra.visual = trimesh.visual.TextureVisuals(uv=np.zeros((len(extra.vertices), 2)), material=trimesh.visual.material.PBRMaterial(name='polymer', baseColorFactor=[40, 40, 42, 255]))
    elif name in REGIONS:
        poly = REGIONS[name]
        mask = Path(poly).contains_points(cent[:, [2, 1]])
        # long faces whose centroid falls outside: keep them if every corner sits in the region
        # (top edge raised 2 cm, since the mag top is hidden inside the magwell)
        top = max(p[1] for p in poly)
        rz = RAISE.get(name, 0.022)
        raised = Path([(z, y + rz if y >= top - 1e-6 else y) for z, y in poly])
        tri = np.vstack([g.triangles for g in parts])[:, :, [2, 1]].reshape(-1, 2)
        allin = raised.contains_points(tri, radius=0.003).reshape(-1, 3).all(axis=1)
        mask |= allin
    else:
        mask = np.zeros(len(y), bool)
    body, mag = trimesh.Scene(), trimesh.Scene()
    i = 0
    for k, g in enumerate(parts):
        n = len(g.faces); m = mask[i:i + n]; i += n
        if (~m).any(): body.add_geometry(sub(g, np.where(~m)[0]), geom_name=f'body{k}')
        if m.any(): mag.add_geometry(sub(g, np.where(m)[0]), geom_name=f'mag{k}')
    if name in SLICE:
        poly = Path(REGIONS[name]); top = max(p[1] for p in REGIONS[name])
        body2 = trimesh.Scene(); i = 0
        for k, g in enumerate(parts):
            n = len(g.faces); m = mask[i:i + n]; i += n
            touch = poly.contains_points(g.triangles[:, :, [2, 1]].reshape(-1, 2), radius=0.002).reshape(-1, 3).any(axis=1)
            straddle = ~m & touch & (g.triangles[:, :, 1].min(axis=1) < top)
            keep = ~m & ~straddle
            if keep.any(): body2.add_geometry(sub(g, np.where(keep)[0]), geom_name=f'body{k}')
            if straddle.any():
                sm = sub(g, np.where(straddle)[0])
                lo = trimesh.intersections.slice_mesh_plane(sm, [0, -1, 0], [0, top, 0])
                hi = trimesh.intersections.slice_mesh_plane(sm, [0, 1, 0], [0, top, 0])
                lo = with_mat(lo, g); hi = with_mat(hi, g)
                if lo is not None and len(lo.faces): mag.add_geometry(lo, geom_name=f'magcut{k}'); mask[i - n:i] |= straddle
                if hi is not None and len(hi.faces): body2.add_geometry(hi, geom_name=f'bodycut{k}')
        body = body2
    if extra is not None: mag.add_geometry(extra, geom_name='mag_body')
    info = {'reload': reload_type(name), 'magFaces': int(mask.sum())}
    if len(mag.geometry):
        b = trimesh.util.concatenate(list(mag.geometry.values())).bounds
        info['magMinM'] = b[0].round(4).tolist(); info['magMaxM'] = b[1].round(4).tolist()
        body.export(os.path.join(out, name + '_body.glb')); mag.export(os.path.join(out, name + '_mag.glb'))
    return name, info, parts, mask

if __name__ == '__main__':
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
    from matplotlib.collections import PolyCollection
    files = sorted(f for f in glob.glob(os.path.join(src, '*.glb')) if not os.path.basename(f).startswith('melee') and '_body' not in f and '_mag' not in f)
    res = {}
    fig, ax = plt.subplots((len(files) + 1) // 2, 2, figsize=(14, 2.6 * ((len(files) + 1) // 2)))
    for a, f in zip(ax.flat, files):
        name, info, parts, mask = split(f, out); res[name] = info
        d = trimesh.util.concatenate(parts)
        a.add_collection(PolyCollection(d.triangles[:, :, [2, 1]], facecolor=np.where(mask[:, None], [[1, .15, .15, 1]], [[.82, .82, .82, 1]]), edgecolor='k', linewidth=0.05))
        a.autoscale(); a.set_aspect('equal'); a.set_title(f'{name} ({info["reload"]})', fontsize=8); a.tick_params(labelsize=5)
    plt.tight_layout(); plt.savefig(os.path.join(out, 'split_preview.png'), dpi=65)
    json.dump(res, open(os.path.join(out, 'weapon_parts.json'), 'w'), indent=1)
    print({k: (v['reload'], v['magFaces']) for k, v in res.items()})
