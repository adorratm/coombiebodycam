"""an operator: gen.build(face / body) + for the men the realistic soldier body (SourceArt/Quantum, not in git) -> one skeletal mesh on a small UE5-named
skeleton (the game drives it by bone names, CBOperatorKit.cpp CBSoldier). python3 opbuild.py op_reis outdir [preview]"""
import os
import sys
import cv2
import numpy as np
import bpy
import mathutils
from scipy.spatial import cKDTree
import gen

Q = os.environ.get("ZQUANTUM", "/mnt/user-data/uploads/coombiebodycam/SourceArt/Quantum/FBX/SKM_Character.fbx")
key, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
R = gen.build(key)
sp = R["spec"]
u8 = lambda a: np.clip(a * 255 + .5, 0, 255).astype(np.uint8)
col, nor, orm = R["atlas"]
cv2.imwrite(out + "/T_%s_D.png" % key, u8(col)[..., [2, 1, 0, 3]])
cv2.imwrite(out + "/T_%s_N.png" % key, u8(nor * .5 + .5)[..., ::-1])
cv2.imwrite(out + "/T_%s_ORM.png" % key, u8(cv2.resize(orm, None, fx=.5, fy=.5, interpolation=cv2.INTER_AREA))[..., [2, 1, 0, 3]])
FING = ["%s_0%d" % (f, k) for f in ("thumb", "index", "middle", "ring", "pinky") for k in (1, 2, 3)]
CHAIN = [("root", None), ("pelvis", "root"), ("spine_01", "pelvis"), ("spine_02", "spine_01"), ("spine_03", "spine_02"), ("spine_04", "spine_03"), ("spine_05", "spine_04"), ("neck_01", "spine_05"), ("neck_02", "neck_01"), ("head", "neck_02")]
for s in "lr":
    CHAIN += [("clavicle_" + s, "spine_05"), ("upperarm_" + s, "clavicle_" + s), ("lowerarm_" + s, "upperarm_" + s), ("lowerarm_twist_01_" + s, "lowerarm_" + s), ("lowerarm_twist_02_" + s, "lowerarm_" + s), ("hand_" + s, "lowerarm_" + s)]
    CHAIN += [("%s_%s" % (f, s), "hand_" + s if f.endswith("1") else "%s%d_%s" % (f[:-1], int(f[-1]) - 1, s)) for f in FING]
    CHAIN += [("thigh_" + s, "pelvis"), ("calf_" + s, "thigh_" + s), ("foot_" + s, "calf_" + s), ("ball_" + s, "foot_" + s)]
NAMES = [c[0] for c in CHAIN]
IX = {n: i for i, n in enumerate(NAMES)}
MIX = {"Hips": "pelvis", "Spine": "spine_01", "Spine1": "spine_03", "Spine2": "spine_05", "Neck": "neck_01", "Head": "head"}
for s, q in (("Left", "l"), ("Right", "r")):
    MIX.update({s + a: b + "_" + q for a, b in (("Shoulder", "clavicle"), ("Arm", "upperarm"), ("ForeArm", "lowerarm"), ("Hand", "hand"), ("UpLeg", "thigh"), ("Leg", "calf"), ("Foot", "foot"), ("ToeBase", "ball"))})
    MIX.update({"%sHand%s%d" % (s, f, k): "%s_0%d_%s" % (g, k, q) for f, g in (("Thumb", "thumb"), ("Index", "index"), ("Middle", "middle"), ("Ring", "ring"), ("Pinky", "pinky")) for k in (1, 2, 3)})
z_up = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1)
men = sp.get("body") == "quantum"


def fold(name, parent_of):
    """helper / corrective bones -> the limb they belong to"""
    n = name
    if n in IX:
        return n
    s = n[-2:] if n[-2:] in ("_l", "_r") else ""
    for pre, to in (("thigh", "thigh"), ("calf", "calf"), ("ankle", "foot"), ("foot", "foot"), ("bigtoe", "ball"), ("indextoe", "ball"), ("middletoe", "ball"), ("ringtoe", "ball"), ("littletoe", "ball"), ("clavicle", "clavicle"), ("upperarm", "upperarm"), ("lowerarm", "lowerarm"), ("wrist", "hand"), ("hand", "hand")):
        if n.startswith(pre) and s:
            return to + s
    for f in FING:
        if n.startswith(f) and s:
            return f + s
    if "metacarpal" in n and s:
        return "hand" + s
    while n in parent_of:
        n = parent_of[n]
        if n in IX:
            return n
    print("  lost bone", name)
    return "pelvis"


meshes = []      # verts, tris, per-corner uv, weights, slot name, corner normals or None
pos = {}
bpy.ops.wm.read_factory_settings(use_empty=True)
if men:
    bpy.ops.import_scene.fbx(filepath=Q, automatic_bone_orientation=False)
    a = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    par = {b.name: b.parent.name for b in a.data.bones if b.parent}
    for b in a.data.bones:
        if b.name in IX:
            pos[b.name] = np.array(a.matrix_world @ b.head_local) * 100
    pos["root"] = np.zeros(3)
    bulk = sp.get("bulk", 0)

    def fat(v, w):
        core = w[:, [IX[n] for n in ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04")]].sum(1) + .5 * w[:, IX["spine_05"]] + .35 * w[:, [IX["thigh_l"], IX["thigh_r"]]].sum(1)
        prof = np.exp(-((v[:, 2] - 108) / 17) ** 2) + .35 * np.exp(-((v[:, 2] - 130) / 14) ** 2)
        d = v[:, :2] - [0, -1.0]
        n = d / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-3)
        front = 1 + .55 * np.clip(-n[:, 1], 0, 1)
        v = v.copy()
        v[:, :2] += n * (bulk * 1.6 * core * prof * front)[:, None]
        return v
    H = None
    for o in [o for o in bpy.data.objects if o.type == "MESH"]:
        if o.name not in sp["parts"] and o.name != "Head":
            continue
        me = o.data
        v = np.array([o.matrix_world @ x.co for x in me.vertices]) * 100
        w = np.zeros((len(v), len(NAMES)), np.float32)
        gm = {g.index: IX[fold(g.name, par)] for g in o.vertex_groups}
        for x in me.vertices:
            for g in x.groups:
                w[x.index, gm[g.group]] += g.weight
        w /= np.maximum(w.sum(1, keepdims=True), 1e-6)
        if o.name == "Head":
            H = (v, w)
            continue
        if o.name == "Cap":
            v = (v - [0, -4, 172]) * [1.05, 1.05, 1.03] + [0, -4, 172.6]
        me.calc_loop_triangles()
        uv = np.array([d.uv for d in me.uv_layers.active.data])
        N3 = o.matrix_world.to_3x3().normalized()
        cn = np.array([N3 @ x.vector for x in me.corner_normals])
        for mi, m in enumerate(me.materials):
            t = [q for q in me.loop_triangles if q.material_index == mi]
            if t:
                L = np.array([q.loops for q in t])
                meshes.append((fat(v, w), np.array([q.vertices for q in t]), uv[L], w, m.name, cn[L]))
    tree = cKDTree(H[0])
    B = R["body"]
    em = z_up(((B.joint("joint-l-eye") + B.joint("joint-r-eye")) / 2)[None])[0]
    top = B.v[:13380, 1].max()
    k = float(np.clip(11.6 / (top - em[2]), .95, 1.04))
    for p in R["parts"]:
        v = (z_up(p.v) - em) * k + [0, -8.6, 170.5]
        d, i = tree.query(v)
        wide = gen.ss(6.6, 8.2, np.hypot(v[:, 0], v[:, 1] + 2)) * (v[:, 1] > -7)      # neck muscles that would stick out of the collar
        t = np.maximum(1 - gen.ss(154.5, 160.0, v[:, 2]), (1 - gen.ss(158.5, 163.0, v[:, 2])) * wide)
        if p.kind == "skin":
            v = v + (H[0][i] - v) * (t * .97)[:, None]
        w = np.zeros((len(v), len(NAMES)), np.float32)
        w[:, IX["head"]] = 1
        u = 1 - gen.ss(159.0, 165.0, v[:, 2]) if p.kind == "skin" else np.zeros(len(v))
        w = w * (1 - u)[:, None] + H[1][i] * u[:, None]
        keep = (v[p.tv][:, :, 2].min(1) > 145) & (np.abs(v[p.tv][:, :, 0]).max(1) < 13)
        if p.kind != "skin":
            keep[:] = True
        meshes.append((v, p.tv[keep], None, w.astype(np.float32), "M_Op_Cut" if p.kind == "hair" else "M_Op", None, gen.auv(p.tile, p.vt)[p.tt[keep]] / gen.N4))
else:
    h = R["heads"]
    c = lambda n, e=0: z_up(h["mixamorig:" + n][e][None])[0]
    for m, u in MIX.items():
        pos[u] = c(m)
    pos["root"] = np.zeros(3)
    pos["spine_02"] = (pos["spine_01"] + pos["spine_03"]) / 2
    pos["spine_04"] = (pos["spine_03"] + pos["spine_05"]) / 2
    pos["neck_02"] = (pos["neck_01"] + pos["head"]) / 2
    for s in "lr":
        for q, f in (("02", .33), ("01", .66)):
            pos["lowerarm_twist_%s_%s" % (q, s)] = pos["lowerarm_" + s] * (1 - f) + pos["hand_" + s] * f
    T = [IX[MIX[n.split(":")[1]]] for n in R["names"]]
    if sp.get("kit"):
        # plate carrier / pouches / holster of the soldier, scaled to this body
        bpy.ops.import_scene.fbx(filepath=Q, automatic_bone_orientation=False)
        a = next(o for o in bpy.data.objects if o.type == "ARMATURE")
        par = {b.name: b.parent.name for b in a.data.bones if b.parent}
        qp = {b.name: np.array(a.matrix_world @ b.head_local) * 100 for b in a.data.bones if b.name in IX}
        cloth = np.concatenate([z_up(p.v) for p in R["parts"] if p.kind in ("skin", "cloth") and p.tile in ("top", "body")])
        cs, cr = pos["spine_05"], qp["spine_05"]
        sx = (pos["upperarm_l"][0] / qp["upperarm_l"][0]) * sp.get("kit_w", 1.02)
        sz = (pos["neck_01"][2] - pos["pelvis"][2]) / (qp["neck_01"][2] - qp["pelvis"][2])
        chest = cloth[(np.abs(cloth[:, 2] - (cs[2] - 6)) < 4) & (np.abs(cloth[:, 0]) < 12)]
        my, md = (chest[:, 1].min() + chest[:, 1].max()) / 2, chest[:, 1].max() - chest[:, 1].min()
        SH = np.zeros((36, 60)) + 99      # inner radius of the vest by angle and height
        for o in [o for o in bpy.data.objects if o.type == "MESH" and o.name in sp["kit"]]:
            me = o.data
            v = np.array([o.matrix_world @ x.co for x in me.vertices]) * 100
            w = np.zeros((len(v), len(NAMES)), np.float32)
            gm = {g.index: IX[fold(g.name, par)] for g in o.vertex_groups}
            for x in me.vertices:
                for g in x.groups:
                    w[x.index, gm[g.group]] += g.weight
            w /= np.maximum(w.sum(1, keepdims=True), 1e-6)
            if o.name in ("Bulletproof", "Drops_1"):
                sy = md / 21.5
                v = np.stack([v[:, 0] * sx, (v[:, 1] - (-.5)) * sy + my, (v[:, 2] - cr[2]) * sz + cs[2]], 1)
                if o.name == "Bulletproof":
                    ang = (np.degrees(np.arctan2(v[:, 0], -(v[:, 1] - my))) // 10).astype(int) % 36
                    hz = np.clip((v[:, 2] - cs[2] + 45) // 1.5, 0, 59).astype(int)
                    np.minimum.at(SH, (ang, hz), np.hypot(v[:, 0], v[:, 1] - my))
            else:
                th, tq = pos["thigh_r"], qp["thigh_r"]
                v = (v - tq) * [1.0, 1.0, (pos["thigh_r"][2] - pos["calf_r"][2]) / (tq[2] - qp["calf_r"][2])] + th
                f = np.clip((tq[2] - (v[:, 2] - th[2] + tq[2])) / 42, 0, 1)[:, None]
                v[:, :2] += ((pos["calf_r"] - th) - (qp["calf_r"] - tq))[None, :2] * f
            me.calc_loop_triangles()
            uv = np.array([d.uv for d in me.uv_layers.active.data])
            cn = np.array([x.vector for x in me.corner_normals])
            for mi, m in enumerate(me.materials):
                t = [q for q in me.loop_triangles if q.material_index == mi]
                if t:
                    L = np.array([q.loops for q in t])
                    meshes.append((v, np.array([q.vertices for q in t]), uv[L], w, m.name, None))

        def under(v):
            v = v.copy()
            ang = (np.degrees(np.arctan2(v[:, 0], -(v[:, 1] - my))) // 10).astype(int) % 36
            hz = np.clip((v[:, 2] - cs[2] + 45) // 1.5, 0, 59).astype(int)
            rr = np.hypot(v[:, 0], v[:, 1] - my)
            lim = SH[ang, hz] - .5
            inside = (v[:, 2] > cs[2] - 45) & (v[:, 2] < cs[2] + 44) & (rr < lim + 7) & (np.abs(v[:, 0]) < abs(pos["upperarm_l"][0]) - 1)
            f = np.where(inside & (rr > lim), np.maximum(lim, 4) / np.maximum(rr, 1e-3), 1)
            v[:, 0] *= f
            v[:, 1] = my + (v[:, 1] - my) * f
            return v
    for p in R["parts"]:
        w = np.zeros((len(p.v), len(NAMES)), np.float32)
        for j, t in enumerate(T):
            w[:, t] += p.w[:, j]
        v = z_up(p.v)
        for s in "lr":      # the skin of the forearm shares the roll of the hand
            a, b = pos["lowerarm_" + s], pos["hand_" + s]
            f = np.clip((v - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
            i = IX["lowerarm_" + s]
            base = w[:, i].copy()
            t2, t1 = gen.ss(.15, .45, f) * (1 - gen.ss(.45, .75, f)), gen.ss(.45, .75, f)
            w[:, IX["lowerarm_twist_02_" + s]] += base * t2
            w[:, IX["lowerarm_twist_01_" + s]] += base * t1
            w[:, i] = base * (1 - t1 - t2)
        if sp.get("kit") and p.kind in ("skin", "cloth"):
            v = under(v)
        meshes.append((v, p.tv, None, w, "M_Op_Cut" if p.kind in ("hair", "cloth") and p.tile != "shoes" else "M_Op", None, gen.auv(p.tile, p.vt)[p.tt] / gen.N4))
# --- one object
bpy.ops.wm.read_factory_settings(use_empty=True)
slots, VV, TT, UU, WW, MI, CN, nv = [], [], [], [], [], [], [], 0
for m in meshes:
    v, t, uv, w, s, cn = m[:6]
    if uv is None:
        uv = m[6].copy()
        uv[..., 1] = 1 - uv[..., 1]
    if s not in slots:
        slots.append(s)
    use = np.unique(t)
    mp = np.full(len(v), -1)
    mp[use] = np.arange(len(use)) + nv
    if cn is None:
        cn = gen.mh.normals(v, t)[t]
    VV.append(v[use]); WW.append(w[use]); TT.append(mp[t]); UU.append(uv); CN.append(cn)
    MI += [slots.index(s)] * len(t)
    nv += len(use)
VV, WW, TT, UU, CN = [np.concatenate(x) for x in (VV, WW, TT, UU, CN)]
ad = bpy.data.armatures.new("root")
arm = bpy.data.objects.new("Armature", ad)
bpy.context.scene.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
arm.scale = (.01, .01, .01)
bpy.ops.object.mode_set(mode="EDIT")
kid = {}
for n, p in CHAIN:
    kid.setdefault(p, []).append(n)
for n, p in CHAIN:
    b = ad.edit_bones.new(n)
    b.head = pos[n]
    k = [c for c in kid.get(n, []) if "twist" not in c]
    d = (pos[k[0]] - pos[n]) if len(k) >= 1 and n not in ("root",) else (np.array([0, 0, 10.0]) if n in ("root", "head") else (pos[n] - pos[p]))
    if np.linalg.norm(d) < .5:
        d = np.array([0, 0, 3.0])
    b.tail = pos[n] + d / np.linalg.norm(d) * max(2.0, np.linalg.norm(d))
    if p:
        b.parent = ad.edit_bones[p]
bpy.ops.object.mode_set(mode="OBJECT")
me = bpy.data.meshes.new(key)
me.from_pydata(VV.tolist(), [], TT.tolist())
me.uv_layers.new(name="UV").data.foreach_set("uv", UU.reshape(-1).astype(np.float32))
me.polygons.foreach_set("material_index", MI)
me.polygons.foreach_set("use_smooth", [True] * len(TT))
me.normals_split_custom_set(CN.reshape(-1, 3).tolist())
ob = bpy.data.objects.new(key, me)
bpy.context.scene.collection.objects.link(ob)
ob.parent = arm
for j, n in enumerate(NAMES):
    i = np.nonzero(WW[:, j] > .005)[0]
    if len(i):
        g = ob.vertex_groups.new(name=n)
        for a_ in i:
            g.add([int(a_)], float(WW[a_, j]), "REPLACE")
ob.modifiers.new("Armature", "ARMATURE").object = arm
for s in slots:
    me.materials.append(bpy.data.materials.new(s))
print("mesh %s %d verts %d tris slots %s height %.0f" % (key, len(VV), len(TT), slots, VV[:, 2].max()))
bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
ob.select_set(True)
bpy.ops.export_scene.fbx(filepath=out + "/%s.fbx" % key, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
if len(sys.argv) > 3:
    s = bpy.context.scene
    d, n, o = [bpy.data.images.load(os.path.abspath("%s/T_%s_%s.png" % (out, key, q))) for q in ("D", "N", "ORM")]
    n.colorspace_settings.name = o.colorspace_settings.name = "Non-Color"
    d.alpha_mode = "CHANNEL_PACKED"
    OUT = {"M_Shirt_RolledUp": (.32, .30, .26), "M_Jeans": (.22, .21, .17), "M_Bulletproof_Light": (.16, .16, .14), "M_Quantum_Arms": tuple(sp.get("arms", (.62, .42, .33))), "M_Cap": (.10, .11, .13)}
    for m in me.materials:
        m.use_nodes = True
        b = next(x for x in m.node_tree.nodes if x.type == "BSDF_PRINCIPLED")
        b.inputs["Roughness"].default_value = .7
        if m.name.startswith("M_Op"):
            t = m.node_tree.nodes.new("ShaderNodeTexImage")
            t.image = d
            m.node_tree.links.new(t.outputs[0], b.inputs["Base Color"])
            if "Cut" in m.name:
                m.node_tree.links.new(t.outputs[1], b.inputs["Alpha"])
            b.inputs["Roughness"].default_value = .5
        else:
            b.inputs["Base Color"].default_value = OUT.get(m.name, (.12, .12, .12)) + (1,)
    import preview
    preview.setup(s)
    for nm, tgt, p_, lens, rx, ry in (("body", (0, 0, .92), (1.1, -3.9, 1.35), 60, 420, 700), ("face", (0, -.02, 1.66), (.42, -.95, 1.70), 70, 700, 700)):
        cz = VV[:, 2].max() / 182.0
        c_ = s.camera
        c_.data.lens = lens
        T_, P_ = mathutils.Vector(tgt) * 1, mathutils.Vector(p_)
        if nm == "face":
            T_.z, P_.z = T_.z * (pos["head"][2] + 5) / 167.5, P_.z * (pos["head"][2] + 5) / 167.5
        c_.location = P_
        c_.rotation_euler = (T_ - P_).to_track_quat("-Z", "Y").to_euler()
        s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = rx, ry, 60
        s.render.filepath = os.path.abspath("%s/%s_%s.jpg" % (out, key, nm))
        bpy.ops.render.render(write_still=True)
