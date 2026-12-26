"""build -> textures + .blend/.fbx with the skeleton of the game's zombies; optional preview. python3 export.py Kind [out] [preview]"""
import os
import sys
import time
import cv2
import numpy as np
import bpy
import mathutils
import gen
import mh

TEMPLATE = os.environ.get("ZTEMPLATE", "/mnt/user-data/uploads/coombiebodycam/SourceArt/Mixamo/Characters/Copzombie L Actisdato.fbx")
key, out = sys.argv[1], sys.argv[2]
prev = len(sys.argv) > 3
os.makedirs(out, exist_ok=True)
t0 = time.time()
R = gen.build(key)
col, nor, orm = R["atlas"]
u8 = lambda a: np.clip(a * 255 + .5, 0, 255).astype(np.uint8)
half = gen.N4 // 2
cv2.imwrite(out + "/T_%s_D.png" % key, u8(col)[..., [2, 1, 0, 3]])
nn = cv2.resize(nor, (half, half), interpolation=cv2.INTER_AREA)
nn /= np.maximum(np.linalg.norm(nn, axis=2, keepdims=True), 1e-6)
cv2.imwrite(out + "/T_%s_N.png" % key, u8(nn * .5 + .5)[..., ::-1])
cv2.imwrite(out + "/T_%s_ORM.png" % key, u8(cv2.resize(orm, (half, half), interpolation=cv2.INTER_AREA))[..., [2, 1, 0, 3]])
print("painted %.0f s" % (time.time() - t0))

if "arm" in R:
    arm = R["arm"]
    V = mathutils.Vector
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=TEMPLATE, automatic_bone_orientation=False)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    for o in [o for o in bpy.data.objects if o.type == "MESH"]:
        bpy.data.objects.remove(o)
    bpy.context.view_layer.objects.active = arm
    # joints move to our body; every bone keeps the axes the clips were made for, turned with the limb
    V = mathutils.Vector
    heads = {k: V(v[0]) for k, v in R["heads"].items()}
    tails = {k: V(v[1]) for k, v in R["heads"].items()}
    old = {b.name: (b.head_local.copy(), b.matrix_local.to_3x3()) for b in arm.data.bones}
    kids = {}
    for b in arm.data.bones:
        kids.setdefault(b.parent.name if b.parent else None, []).append(b.name)
    LIMB = ("Arm", "ForeArm", "Hand", "Thumb", "Index", "Middle", "Ring", "Pinky", "UpLeg", "Leg", "Shoulder")
    bpy.ops.object.mode_set(mode="EDIT")
    E = arm.data.edit_bones
    for b in E:
        b.use_connect = False
    new = {}


    def order(n):
        yield n
        for c in kids.get(n, []):
            yield from order(c)


    for n in order("mixamorig:Hips"):
        s = n.split(":")[1]
        side = s.startswith(("Left", "Right"))
        core = s.replace("Left", "", 1).replace("Right", "", 1) if side else s
        p = E[n].parent.name if E[n].parent else None
        if n in heads:
            h = heads[n]
        elif s in ("LeftEye", "RightEye"):
            h = V(R["body"].joint("joint-l-eye" if s[0] == "L" else "joint-r-eye"))
        elif p in tails and not (s == "HeadTop_End"):
            h = tails[p]
        else:
            h = V(R["heads"]["mixamorig:Head"][1])
        m = old[n][1]
        if side and any(core == q or (core.startswith("Hand") and len(core) > 4) for q in LIMB):
            a = tails.get(n)
            if core in ("Shoulder",):
                a = heads["mixamorig:" + s.replace("Shoulder", "Arm")]
            if core == "Hand":
                a = heads["mixamorig:" + s + "Middle1"]
            if a is None:      # fingertip: follow the parent
                q = new[p][2]
            else:
                q = m.col[1].rotation_difference((a - h).normalized()).to_matrix()
            m = q @ m
        else:
            q = mathutils.Matrix.Identity(3)
        new[n] = (h, m, q)
        L = max(2.0, E[n].length)
        M = m.to_4x4()
        M.translation = h
        E[n].matrix = M
        E[n].length = L
    bpy.ops.object.mode_set(mode="OBJECT")
if "arm" in R:
    for o in [o for o in bpy.data.objects if o.type == "MESH"]:
        bpy.data.objects.remove(o)
# mesh: one object, two material slots (solid / cut-out)
VV, NVs, T, TU, MI, WW = [], 0, [], [], [], []
for p in R["parts"]:
    used = np.unique(p.tv)
    mp = np.full(len(p.v), -1)
    mp[used] = np.arange(len(used)) + NVs
    VV.append(p.v[used])
    WW.append(p.w[used])
    T.append(mp[p.tv])
    uv = gen.auv(p.tile, p.vt)
    TU.append(uv[p.tt] / gen.N4)
    MI += [1 if p.kind in ("cloth", "hair") and p.tile != "shoes" else 0] * len(p.tv)
    NVs += len(used)
VV, WW, T, TU = np.concatenate(VV), np.concatenate(WW), np.concatenate(T), np.concatenate(TU)
TU[..., 1] = 1 - TU[..., 1]
me = bpy.data.meshes.new(key)
me.from_pydata(VV.tolist(), [], T.tolist())
me.uv_layers.new(name="UV").data.foreach_set("uv", TU.reshape(-1).astype(np.float32))
me.polygons.foreach_set("material_index", MI)
me.polygons.foreach_set("use_smooth", [True] * len(T))
ob = bpy.data.objects.new(key, me)
bpy.context.scene.collection.objects.link(ob)
ob.parent = arm
for j, n in enumerate(R["names"]):
    i = np.nonzero(WW[:, j] > .01)[0]
    if len(i):
        g = ob.vertex_groups.new(name=n)
        for a in i:
            g.add([int(a)], float(WW[a, j]), "REPLACE")
ob.modifiers.new("Armature", "ARMATURE").object = arm
for nm, cut in (("M_Zed_Solid", False), ("M_Zed_Cut", True)):
    m = bpy.data.materials.new(nm)
    me.materials.append(m)
print("mesh %d verts %d tris, height %.0f" % (len(VV), len(T), VV[:, 1].max()))
bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
ob.select_set(True)
bpy.ops.export_scene.fbx(filepath=out + "/%s.fbx" % key, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False, primary_bone_axis="Y", secondary_bone_axis="X",
                         mesh_smooth_type="FACE", use_tspace=False, path_mode="STRIP", armature_nodetype="NULL")
if prev:
    import preview
    preview.shoot(arm, ob, out, key)
print("done %.0f s" % (time.time() - t0))
