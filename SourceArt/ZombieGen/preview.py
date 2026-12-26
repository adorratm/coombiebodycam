"""quick looks: whole body in a walking pose, back, face"""
import math
import os
import bpy
import mathutils

ANIM = os.environ.get("ZANIM", "")


def shoot(arm, ob, out, key):
    s = bpy.context.scene
    d, n, o = [bpy.data.images.load(os.path.abspath("%s/T_%s_%s.png" % (out, key, q))) for q in ("D", "N", "ORM")]
    n.colorspace_settings.name = o.colorspace_settings.name = "Non-Color"
    for i, m in enumerate(ob.data.materials):
        m.use_nodes = True
        t = m.node_tree
        b = next(x for x in t.nodes if x.type == "BSDF_PRINCIPLED")
        a = {}
        for k, im in (("d", d), ("n", n), ("o", o)):
            a[k] = t.nodes.new("ShaderNodeTexImage")
            a[k].image = im
        d.alpha_mode = o.alpha_mode = "CHANNEL_PACKED"
        t.links.new(a["d"].outputs[0], b.inputs["Base Color"])
        sp = t.nodes.new("ShaderNodeSeparateColor")
        t.links.new(a["o"].outputs[0], sp.inputs[0])
        t.links.new(sp.outputs[1], b.inputs["Roughness"])
        inv = t.nodes.new("ShaderNodeSeparateColor")
        t.links.new(a["n"].outputs[0], inv.inputs[0])
        f = t.nodes.new("ShaderNodeMath")
        f.operation = "SUBTRACT"
        f.inputs[0].default_value = 1
        t.links.new(inv.outputs[1], f.inputs[1])
        c = t.nodes.new("ShaderNodeCombineColor")
        t.links.new(inv.outputs[0], c.inputs[0])
        t.links.new(f.outputs[0], c.inputs[1])
        t.links.new(inv.outputs[2], c.inputs[2])
        nm = t.nodes.new("ShaderNodeNormalMap")
        t.links.new(c.outputs[0], nm.inputs["Color"])
        t.links.new(nm.outputs[0], b.inputs["Normal"])
        b.inputs["Emission Color"].default_value = (1, .35, .08, 1)
        mu = t.nodes.new("ShaderNodeMath")
        mu.operation = "MULTIPLY"
        mu.inputs[1].default_value = 6
        t.links.new(a["o"].outputs[1], mu.inputs[0])
        t.links.new(mu.outputs[0], b.inputs["Emission Strength"])
        if i == 1:
            t.links.new(a["d"].outputs[1], b.inputs["Alpha"])
    arm.animation_data_clear()
    setup(s)
    look(s, arm, out, key, ('face',))
    if ANIM:
        k = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=ANIM, automatic_bone_orientation=False)
        src = next(x for x in set(bpy.data.objects) - k if x.type == "ARMATURE")
        for x in set(bpy.data.objects) - k:
            if x.type == "MESH":
                x.hide_render = True
        s.frame_set(int(os.environ.get("ZFRAME", "20")))
        bpy.context.view_layer.update()
        for b in arm.pose.bones:
            q = src.pose.bones.get(b.name)
            if q:      # absolute local rotation of the clip, own bone lengths: what the engine does
                if b.parent:
                    L = (q.parent.matrix.inverted() @ q.matrix).to_3x3()
                    M = (b.parent.matrix.to_3x3() @ L).to_4x4()
                    M.translation = b.parent.matrix @ (b.parent.bone.matrix_local.inverted() @ b.bone.head_local)
                else:
                    M = q.matrix.to_3x3().to_4x4()
                    M.translation = b.bone.head_local
                b.matrix = M
                bpy.context.view_layer.update()
    look(s, arm, out, key, ('front', 'back'))


def setup(s):
    s.render.engine = "CYCLES"
    s.cycles.samples = int(os.environ.get("ZSPP", "24"))
    s.view_settings.view_transform = "Standard"
    w = bpy.data.worlds.new("w")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (.30, .33, .38, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = .9
    for rot, en, cl in (((48, 0, 38), 3.2, (1, .95, .88)), ((65, 0, 205), 1.6, (.75, .85, 1))):
        l = bpy.data.objects.new("l", bpy.data.lights.new("l", "SUN"))
        l.data.energy, l.data.color, l.data.angle = en, cl, .06
        l.rotation_euler = [math.radians(a) for a in rot]
        s.collection.objects.link(l)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
    s.collection.objects.link(cam)
    s.camera = cam
    s.render.image_settings.file_format = "JPEG"
    s.render.image_settings.quality = 92


def look(s, arm, out, key, which):
    cam = s.camera
    hd = arm.matrix_world @ arm.pose.bones["mixamorig:Head"].head
    hf = (arm.matrix_world.to_3x3() @ arm.pose.bones["mixamorig:Head"].matrix.to_3x3() @ mathutils.Vector((0, 0, 1))).normalized()
    hp = arm.matrix_world @ arm.pose.bones["mixamorig:Hips"].head
    V = mathutils.Vector
    for nm, tgt, pos, lens, rx, ry in (("front", hp - V((0, 0, .05)), hp + V((1.3, -3.4, .35)), 60, 480, 800), ("back", hp - V((0, 0, .05)), hp + V((-1.4, 3.4, .35)), 60, 480, 800),
                                       ("face", hd + V((0, 0, .06)), hd + V((0, 0, .06)) + (hf + V((.35, 0, 0))).normalized() * .95, 75, 800, 800)):
        if nm not in which:
            continue
        cam.data.lens = lens
        cam.location = pos
        cam.rotation_euler = (tgt - pos).to_track_quat("-Z", "Y").to_euler()
        s.render.resolution_x, s.render.resolution_y = rx, ry
        s.render.resolution_percentage = int(os.environ.get("ZPCT", "50"))
        s.render.filepath = os.path.abspath("%s/%s_%s.jpg" % (out, key, nm))
        bpy.ops.render.render(write_still=True)
