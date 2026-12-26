"""a finished Mixamo body (soldier, special police) repainted as one of our dead: own rig, own mesh, new textures"""
import os
import zlib
import bpy
import cv2
import numpy as np
import gen
import mh

DIR = os.environ.get("ZEXT", "/mnt/user-data/uploads/coombiebodycam/SourceArt/Mixamo")


class Fake:
    pass


def build(key):
    sp = dict(gen.SPECS[key])
    seed = zlib.crc32(key.encode()) & 0x7fffffff
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(DIR, sp["src"]), automatic_bone_orientation=False)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    H = {b.name: np.array(b.head_local) for b in arm.data.bones}
    names = [b.name for b in arm.data.bones]
    tmp = "/tmp/zext_%s" % key
    os.makedirs(tmp, exist_ok=True)
    parts = []
    allv = []
    inv = arm.matrix_world.inverted()
    for o in [o for o in bpy.data.objects if o.type == "MESH"]:
        me = o.data
        me.calc_loop_triangles()
        M = np.array(inv @ o.matrix_world)
        v = np.array([p.co for p in me.vertices]) @ M[:3, :3].T + M[:3, 3]
        allv.append(v)
        w = np.zeros((len(v), len(names)), np.float32)
        gi = {g.index: names.index(g.name) for g in o.vertex_groups if g.name in names}
        for p in me.vertices:
            for g in p.groups:
                if g.group in gi:
                    w[p.index, gi[g.group]] = g.weight
        w /= np.maximum(w.sum(1, keepdims=True), 1e-6)
        uv = np.array([d.uv for d in me.uv_layers.active.data])
        for mi, m in enumerate(me.materials):
            kind, tile = sp["mats"][m.name]
            t = [q for q in me.loop_triangles if q.material_index == mi]
            if not t:
                continue
            tex = {}
            for l in m.node_tree.links:
                if l.from_node.type == "TEX_IMAGE" and l.to_socket.name in ("Base Color", "Color"):
                    f = os.path.join(tmp, l.from_node.image.name.replace(" ", "_") + ".png")
                    if not os.path.exists(f):
                        l.from_node.image.filepath_raw = f
                        l.from_node.image.file_format = "PNG"
                        l.from_node.image.save()
                    tex["dif" if l.to_socket.name == "Base Color" else "nor"] = f
            parts.append(gen.Part(m.name, kind, tile, v, uv, np.array([q.vertices for q in t]), np.array([q.loops for q in t]), w, tex))
    v = np.concatenate(allv)
    h, top = H["mixamorig:Head"], H["mixamorig:HeadTop_End"]
    b = Fake()
    b.v = np.zeros((mh.NB, 3))
    hv = v[(v[:, 1] > h[1]) & (np.abs(v[:, 0]) < 3)]
    fz = hv[:, 2].max()
    mouth = np.array([0, h[1] + .16 * (top[1] - h[1]), fz - 2.0])
    pick = v[np.linspace(0, len(v) - 1, 13380).astype(int)]
    b.v[:13380] = pick
    b.v[14992:15128] = mouth
    ey = h[1] + .44 * (top[1] - h[1])
    b.joint = lambda c: np.array([3.2 if "-l-" in c else -3.2, ey, fz - 3.0])
    lm = gen.landmarks(b, lambda n: H["mixamorig:" + n])
    wounds = [(lm[n] + np.array(o, float), r, d) for n, o, r, d in sp.get("wounds", [])]
    atlas = gen.paint(parts, sp, seed, wounds, lm)
    return dict(parts=parts, atlas=atlas, names=names, spec=sp, arm=arm)
