"""Extract one knife mesh from Sketchfab Ka-Bar pack into SourceArt/Weapons/melee_kabar.glb."""
from __future__ import annotations

import copy
import struct
from pathlib import Path

from pygltflib import GLTF2, BufferFormat

SRC = Path(r"c:\Users\adorr\Downloads\coombiebodycam\SourceArt\Sketchfab\kabar.glb")
DST = Path(r"c:\Users\adorr\Downloads\coombiebodycam\SourceArt\Weapons\melee_kabar.glb")


def accessor_byte_span(g: GLTF2, acc_idx: int) -> tuple[int, int]:
    acc = g.accessors[acc_idx]
    view = g.bufferViews[acc.bufferView]
    # crude size by component type / type
    comp = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}[acc.componentType]
    ncomp = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}.get(acc.type, 3)
    count = acc.count * comp * ncomp
    start = (view.byteOffset or 0) + (acc.byteOffset or 0)
    return start, start + count


def prim_score(g: GLTF2, prim) -> int:
    if prim.attributes and prim.attributes.POSITION is not None:
        return g.accessors[prim.attributes.POSITION].count
    return 0


def main() -> None:
    g = GLTF2().load(str(SRC))
    g.convert_buffers(BufferFormat.BINARYBLOB)
    blob = bytearray(g.binary_blob() or b"")

    best_i, best_s = 0, -1
    for i, m in enumerate(g.meshes):
        s = sum(prim_score(g, p) for p in (m.primitives or []))
        print(f"mesh[{i}] verts~{s}")
        if s > best_s:
            best_s, best_i = s, i
    print("picking mesh", best_i)

    out = GLTF2()
    out.asset = copy.deepcopy(g.asset)
    out.scene = 0
    mesh = copy.deepcopy(g.meshes[best_i])
    mesh.name = "melee_kabar"

    # Collect used accessors / views / materials / images / textures / samplers
    used_acc: set[int] = set()
    used_mat: set[int] = set()
    for p in mesh.primitives or []:
        attrs = p.attributes
        for name in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0", "TEXCOORD_1", "COLOR_0"):
            idx = getattr(attrs, name, None) if attrs else None
            if idx is not None:
                used_acc.add(idx)
        if p.indices is not None:
            used_acc.add(p.indices)
        if p.material is not None:
            used_mat.add(p.material)

    # Remap accessors into a packed buffer
    acc_map: dict[int, int] = {}
    new_accessors = []
    new_views = []
    new_blob = bytearray()

    def pack_accessor(old_idx: int) -> int:
        if old_idx in acc_map:
            return acc_map[old_idx]
        acc = copy.deepcopy(g.accessors[old_idx])
        view = g.bufferViews[acc.bufferView]
        start = (view.byteOffset or 0) + (acc.byteOffset or 0)
        # length: prefer bufferView.byteLength minus relative offset, else span
        rel = acc.byteOffset or 0
        length = (view.byteLength or 0) - rel
        if length <= 0:
            a, b = accessor_byte_span(g, old_idx)
            length = b - a
            start = a
        # align 4
        while len(new_blob) % 4:
            new_blob.append(0)
        off = len(new_blob)
        chunk = blob[start : start + length]
        new_blob.extend(chunk)
        nv = copy.deepcopy(view)
        nv.buffer = 0
        nv.byteOffset = off
        nv.byteLength = len(chunk)
        new_views.append(nv)
        acc.bufferView = len(new_views) - 1
        acc.byteOffset = 0
        acc_map[old_idx] = len(new_accessors)
        new_accessors.append(acc)
        return acc_map[old_idx]

    for p in mesh.primitives or []:
        attrs = p.attributes
        if attrs:
            for name in ("POSITION", "NORMAL", "TANGENT", "TEXCOORD_0", "TEXCOORD_1", "COLOR_0"):
                idx = getattr(attrs, name, None)
                if idx is not None:
                    setattr(attrs, name, pack_accessor(idx))
        if p.indices is not None:
            p.indices = pack_accessor(p.indices)

    # materials + textures
    mat_map: dict[int, int] = {}
    new_mats = []
    used_tex: set[int] = set()
    used_img: set[int] = set()
    used_samp: set[int] = set()
    for mi in sorted(used_mat):
        mat = copy.deepcopy(g.materials[mi])
        mat_map[mi] = len(new_mats)
        new_mats.append(mat)
        pbr = mat.pbrMetallicRoughness
        if pbr and pbr.baseColorTexture and pbr.baseColorTexture.index is not None:
            used_tex.add(pbr.baseColorTexture.index)
        if pbr and pbr.metallicRoughnessTexture and pbr.metallicRoughnessTexture.index is not None:
            used_tex.add(pbr.metallicRoughnessTexture.index)
        if mat.normalTexture and mat.normalTexture.index is not None:
            used_tex.add(mat.normalTexture.index)
        if mat.occlusionTexture and mat.occlusionTexture.index is not None:
            used_tex.add(mat.occlusionTexture.index)
        if mat.emissiveTexture and mat.emissiveTexture.index is not None:
            used_tex.add(mat.emissiveTexture.index)

    tex_map: dict[int, int] = {}
    new_tex = []
    for ti in sorted(used_tex):
        tex = copy.deepcopy(g.textures[ti])
        tex_map[ti] = len(new_tex)
        new_tex.append(tex)
        if tex.source is not None:
            used_img.add(tex.source)
        if tex.sampler is not None:
            used_samp.add(tex.sampler)

    img_map: dict[int, int] = {}
    new_imgs = []
    for ii in sorted(used_img):
        img = copy.deepcopy(g.images[ii])
        # image may be bufferView-backed
        if img.bufferView is not None:
            view = g.bufferViews[img.bufferView]
            start = view.byteOffset or 0
            length = view.byteLength or 0
            while len(new_blob) % 4:
                new_blob.append(0)
            off = len(new_blob)
            new_blob.extend(blob[start : start + length])
            nv = copy.deepcopy(view)
            nv.buffer = 0
            nv.byteOffset = off
            nv.byteLength = length
            new_views.append(nv)
            img.bufferView = len(new_views) - 1
        img_map[ii] = len(new_imgs)
        new_imgs.append(img)

    samp_map: dict[int, int] = {}
    new_samps = []
    for si in sorted(used_samp):
        samp_map[si] = len(new_samps)
        new_samps.append(copy.deepcopy(g.samplers[si]))

    for tex in new_tex:
        if tex.source is not None:
            tex.source = img_map[tex.source]
        if tex.sampler is not None:
            tex.sampler = samp_map[tex.sampler]

    for mat in new_mats:
        pbr = mat.pbrMetallicRoughness
        if pbr and pbr.baseColorTexture and pbr.baseColorTexture.index is not None:
            pbr.baseColorTexture.index = tex_map[pbr.baseColorTexture.index]
        if pbr and pbr.metallicRoughnessTexture and pbr.metallicRoughnessTexture.index is not None:
            pbr.metallicRoughnessTexture.index = tex_map[pbr.metallicRoughnessTexture.index]
        if mat.normalTexture and mat.normalTexture.index is not None:
            mat.normalTexture.index = tex_map[mat.normalTexture.index]
        if mat.occlusionTexture and mat.occlusionTexture.index is not None:
            mat.occlusionTexture.index = tex_map[mat.occlusionTexture.index]
        if mat.emissiveTexture and mat.emissiveTexture.index is not None:
            mat.emissiveTexture.index = tex_map[mat.emissiveTexture.index]

    for p in mesh.primitives or []:
        if p.material is not None:
            p.material = mat_map[p.material]

    from pygltflib import Buffer, Node, Scene

    out.buffers = [Buffer(byteLength=len(new_blob))]
    out.bufferViews = new_views
    out.accessors = new_accessors
    out.meshes = [mesh]
    out.materials = new_mats
    out.textures = new_tex
    out.images = new_imgs
    out.samplers = new_samps
    out.nodes = [Node(name="melee_kabar", mesh=0)]
    out.scenes = [Scene(nodes=[0])]
    out.set_binary_blob(bytes(new_blob))
    DST.parent.mkdir(parents=True, exist_ok=True)
    out.save(str(DST))
    print("wrote", DST, "bytes", DST.stat().st_size)


if __name__ == "__main__":
    main()
