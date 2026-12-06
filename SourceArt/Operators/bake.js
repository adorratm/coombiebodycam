// Bakes the web game's humanoid animation library (VRM-normalized, Mixamo-sourced) into the Rocketbox
// operator GLBs, exactly like src/humanoidRig.ts drives them at runtime, so Unreal imports
// mesh + skeleton + all 34 clips. Also: rig bones renamed to humanoid names, webp -> png, cm -> m.
const fs = require('fs');
const path = require('path');
const { NodeIO } = require('@gltf-transform/core');
const { ALL_EXTENSIONS } = require('@gltf-transform/extensions');
const sharp = require('sharp');

const [, , animPath, outDir, ...inputs] = process.argv;
const lib = JSON.parse(fs.readFileSync(animPath, 'utf8'));

const HP = { hips: null, spine: 'hips', chest: 'spine', upperChest: 'chest', neck: 'upperChest', head: 'neck',
  leftUpperLeg: 'hips', leftLowerLeg: 'leftUpperLeg', leftFoot: 'leftLowerLeg', leftToes: 'leftFoot',
  rightUpperLeg: 'hips', rightLowerLeg: 'rightUpperLeg', rightFoot: 'rightLowerLeg', rightToes: 'rightFoot' };
for (const s of ['left', 'right']) {
  HP[`${s}Shoulder`] = 'upperChest'; HP[`${s}UpperArm`] = `${s}Shoulder`; HP[`${s}LowerArm`] = `${s}UpperArm`; HP[`${s}Hand`] = `${s}LowerArm`;
  HP[`${s}ThumbMetacarpal`] = `${s}Hand`; HP[`${s}ThumbProximal`] = `${s}ThumbMetacarpal`; HP[`${s}ThumbDistal`] = `${s}ThumbProximal`;
  for (const f of ['Index', 'Middle', 'Ring', 'Little']) {
    HP[`${s}${f}Proximal`] = `${s}Hand`; HP[`${s}${f}Intermediate`] = `${s}${f}Proximal`; HP[`${s}${f}Distal`] = `${s}${f}Intermediate`;
  }
}

// quaternion math [x,y,z,w]
const qmul = (a, b) => [
  a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
  a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
  a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
const qinv = (a) => [-a[0], -a[1], -a[2], a[3]];
const qnorm = (a) => { const l = Math.hypot(...a) || 1; return a.map((v) => v / l); };
function slerp(a, b, t) {
  let d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
  let bb = b;
  if (d < 0) { d = -d; bb = b.map((v) => -v); }
  if (d > 0.9995) return qnorm(a.map((v, i) => v + (bb[i] - v) * t));
  const th = Math.acos(d), s = Math.sin(th);
  const wa = Math.sin((1 - t) * th) / s, wb = Math.sin(t * th) / s;
  return a.map((v, i) => v * wa + bb[i] * wb);
}
function sampleQ(tr, time) {
  const t = tr.t, n = t.length;
  if (time <= t[0]) return tr.q.slice(0, 4);
  if (time >= t[n - 1]) return tr.q.slice((n - 1) * 4, n * 4);
  let i = 1; while (t[i] < time) i++;
  const k = (time - t[i - 1]) / (t[i] - t[i - 1] || 1);
  return slerp(tr.q.slice((i - 1) * 4, i * 4), tr.q.slice(i * 4, i * 4 + 4), k);
}
function sampleV(tr, time) {
  const t = tr.t, n = t.length;
  if (time <= t[0]) return tr.v.slice(0, 3);
  if (time >= t[n - 1]) return tr.v.slice((n - 1) * 3, n * 3);
  let i = 1; while (t[i] < time) i++;
  const k = (time - t[i - 1]) / (t[i] - t[i - 1] || 1);
  return [0, 1, 2].map((c) => tr.v[(i - 1) * 3 + c] * (1 - k) + tr.v[i * 3 + c] * k);
}

(async () => {
  const io = new NodeIO().registerExtensions(ALL_EXTENSIONS);
  fs.mkdirSync(outDir, { recursive: true });
  for (const file of inputs) {
    const doc = await io.read(file);
    const root = doc.getRoot();
    const scene = root.listScenes()[0];
    const meta = scene.getExtras().protocolZ;
    const nodes = root.listNodes();
    const byName = new Map(nodes.map((n) => [n.getName(), n]));
    const parentOf = new Map();
    for (const n of nodes) for (const c of n.listChildren()) parentOf.set(c, n);
    const restWorld = new Map();
    const worldQ = (n) => {
      if (restWorld.has(n)) return restWorld.get(n);
      const p = parentOf.get(n);
      const q = p ? qmul(worldQ(p), n.getRotation()) : n.getRotation().slice();
      restWorld.set(n, q); return q;
    };

    const rig = new Map(); // name -> bone
    for (const [name, h] of Object.entries(meta.humanoid)) {
      const raw = byName.get(h.node);
      if (raw) rig.set(name, { name, raw, tpose: h.wq });
    }
    const rawToRig = new Map([...rig.values()].map((b) => [b.raw, b]));
    for (const b of rig.values()) {
      let hp = HP[b.name] ?? null;
      while (hp && !rig.has(hp)) hp = HP[hp] ?? null;
      b.humanParent = hp ? rig.get(hp) : null;
      const p = parentOf.get(b.raw);
      b.rawParent = p ? rawToRig.get(p) ?? null : null;
      b.staticParent = !b.rawParent && p ? worldQ(p) : [0, 0, 0, 1];
    }
    // raw hierarchy order
    const order = [];
    const walk = (n) => { if (rawToRig.has(n)) order.push(rawToRig.get(n)); n.listChildren().forEach(walk); };
    scene.listChildren().forEach(walk);
    const hips = rig.get('hips');
    const hipsRest = hips.raw.getTranslation().slice();
    const hipsH = meta.hipsHeight, footY = meta.footY;
    // proxy hips rest = raw rest (model frame) relative to ground; hips parent is the root (identity)
    const proxyRest = [hipsRest[0], hipsRest[1] - footY, hipsRest[2]];

    const buffer = root.listBuffers()[0];
    const FPS = 30;
    for (const [clipId, c] of Object.entries(lib.clips)) {
      const frames = Math.max(2, Math.round(c.duration * FPS) + 1);
      const times = new Float32Array(frames);
      const rot = new Map(order.map((b) => [b, new Float32Array(frames * 4)]));
      const pos = new Float32Array(frames * 3);
      let drift0 = null, drift1 = null;
      if (c.hipsPos && c.hipsPos.t.length && c.speed > 0.05) { drift0 = sampleV(c.hipsPos, 0); drift1 = sampleV(c.hipsPos, c.duration); }
      for (let f = 0; f < frames; f++) {
        const time = Math.min(c.duration, f / FPS);
        times[f] = time;
        for (const b of order) {
          const tr = c.tracks[b.name];
          const q = tr && tr.t && tr.t.length && tr.q.length === tr.t.length * 4 ? sampleQ(tr, time) : [0, 0, 0, 1];
          b.nWorld = b.humanParent ? qmul(b.humanParent.nWorld, q) : q;
          b.world = qmul(b.nWorld, b.tpose);
          const pw = b.rawParent ? b.rawParent.world : b.staticParent;
          rot.get(b).set(qnorm(qmul(qinv(pw), b.world)), f * 4);
        }
        let p = proxyRest;
        if (c.hipsPos && c.hipsPos.t.length) {
          let v = sampleV(c.hipsPos, time);
          if (drift0) { const k = time / c.duration; v = v.map((x, i) => (i === 1 ? x : x - (drift0[i] + (drift1[i] - drift0[i]) * k) + drift0[i])); }
          // remove forward travel entirely for in-place play (x/z back to the clip start)
          p = [v[0] * hipsH, v[1] * hipsH, v[2] * hipsH];
        }
        pos.set([p[0], p[1] + footY, p[2]], f * 3);
      }
      const anim = doc.createAnimation(clipId);
      const input = doc.createAccessor().setType('SCALAR').setArray(times).setBuffer(buffer);
      for (const b of order) {
        const out = doc.createAccessor().setType('VEC4').setArray(rot.get(b)).setBuffer(buffer);
        const s = doc.createAnimationSampler().setInput(input).setOutput(out).setInterpolation('LINEAR');
        anim.addSampler(s).addChannel(doc.createAnimationChannel().setTargetNode(b.raw).setTargetPath('rotation').setSampler(s));
      }
      const outP = doc.createAccessor().setType('VEC3').setArray(pos).setBuffer(buffer);
      const sp = doc.createAnimationSampler().setInput(input).setOutput(outP).setInterpolation('LINEAR');
      anim.addSampler(sp).addChannel(doc.createAnimationChannel().setTargetNode(hips.raw).setTargetPath('translation').setSampler(sp));
    }
    // humanoid bone names (UE sockets/bones: hips, upperChest, rightHand, head ...)
    for (const b of rig.values()) b.raw.setName(b.name);
    // centimetres -> metres (root scale). UE Interchange warns that parent scale is ignored on
    // non-root skinned meshes; idle clips still bind correctly once CBOperatorKit matches names.
    for (const n of scene.listChildren()) n.setScale(n.getScale().map((v) => v * 0.01));
    // webp -> png (Unreal's glTF importer has no webp)
    for (const t of root.listTextures()) {
      if (t.getMimeType() === 'image/webp') {
        t.setImage(await sharp(Buffer.from(t.getImage())).png().toBuffer()).setMimeType('image/png');
        t.setURI((t.getURI() || t.getName() || 'tex').replace(/\.webp$/, '') + '.png');
      }
    }
    for (const e of root.listExtensionsUsed()) if (e.extensionName === 'EXT_texture_webp') e.dispose();
    scene.setExtras({});
    const out = path.join(outDir, path.basename(file));
    await io.write(out, doc);
    console.log('baked', out, Object.keys(lib.clips).length, 'clips', fs.statSync(out).size);
  }
})().catch((e) => { console.error(e); process.exit(1); });
