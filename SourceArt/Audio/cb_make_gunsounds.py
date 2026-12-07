# Cuts single shots out of The Free Firearm Sound Library (CC0, Ben Jaszczak et al.) into game one-shots.
import glob, os, struct, numpy as np
SRC = 'FreeFirearm/Prepared SFX Library'
OUT = 'Weapons'
SR = 48000

def readwav(p):
    b = open(p, 'rb').read(); i = 12
    while i < len(b):
        cid = b[i:i+4]; sz = struct.unpack('<I', b[i+4:i+8])[0]; d = b[i+8:i+8+sz]
        if cid == b'fmt ': tag, ch, sr, _, _, bits = struct.unpack('<HHIIHH', d[:16])
        if cid == b'data': data = d
        i += 8 + sz + (sz & 1)
    a = np.frombuffer(data, dtype=np.uint8)[:len(data)//3*3].reshape(-1, 3)
    x = a[:, 0].astype(np.int32) | (a[:, 1].astype(np.int32) << 8) | (a[:, 2].astype(np.int32) << 16)
    x = np.where(x >= 1 << 23, x - (1 << 24), x) / float(1 << 23)
    return sr, x.reshape(-1, ch)

def writewav(p, x):
    x = np.clip(x, -1, 1); pcm = (x * 32767).astype('<i2').tobytes()
    ch = x.shape[1]
    with open(p, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(pcm)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, ch, SR, SR*ch*2, ch*2, 16) + b'data' + struct.pack('<I', len(pcm)) + pcm)

def resample(x, sr):
    n = int(len(x) * SR / sr); t = np.linspace(0, len(x) - 1, n)
    return np.stack([np.interp(t, np.arange(len(x)), x[:, c]) for c in range(x.shape[1])], 1)

def shots(path, maxlen, gap):
    sr, x = readwav(path)
    m = np.abs(x).max(1); w = int(sr * 0.003)
    env = np.convolve(m, np.ones(w) / w, 'same'); thr = env.max() * 0.35
    on = np.where((env[1:] > thr) & (env[:-1] <= thr))[0]
    o = []
    for v in on:
        if not o or v - o[-1] > sr * gap: o.append(v)
    out = []
    for k, v in enumerate(o):
        s = max(0, v - int(sr * 0.004))
        e = min(len(x), s + int(sr * maxlen))
        if k + 1 < len(o): e = min(e, o[k + 1] - int(sr * 0.03))
        y = x[s:e].copy()
        if len(y) < sr * 0.25: continue
        f = int(len(y) * 0.35); y[-f:] *= np.linspace(1, 0, f)[:, None] ** 2
        y[:int(sr*0.002)] *= np.linspace(0, 1, int(sr*0.002))[:, None]
        y = resample(y, sr); y *= 0.89 / max(1e-6, np.abs(y).max())
        out.append(y)
    return out

# class -> (files, max seconds per shot, onset grouping gap)
NEAR = {
    'pistol':  (['Walther PPQ/X_39P', 'Bersa/F_47P', '1911/A_42P'], 1.3, 1.0),
    'rifle':   (['AR-15/D_32P', 'AK-47/C_28P', 'SKS/U_19P'], 1.6, 1.0),
    'smg':     (['Carl Gustav M45/G_31P', 'PPSh/P_30P'], 1.2, 1.0),
    'shotgun': (['Nova/O_21P', 'CD/H_21P', 'Model 12/K_22P'], 1.9, 1.0),
    'sniper':  (['Tikka/W_29P', 'Mosin Nagant/M_21P', 'Savage 10 .300 Blackout/T_27P'], 2.4, 1.0),
    'lmg':     (['AK-47/C_28P', 'Mosin Nagant/M_21P'], 1.5, 1.0),
}
# mid-distance recordings carry the slapback / tail: used for distant shooters and as the outdoor tail layer
FAR = {
    'pistol':  ['Walther PPQ/X_31P', '1911/A_34P'],
    'rifle':   ['AR-15/D_24P', 'AK-47/C_31P'],
    'smg':     ['Carl Gustav M45/G_20P'],
    'shotgun': ['Nova/O_17P', 'CD/H_16P'],
    'sniper':  ['Tikka/W_24P', 'Mosin Nagant/M_26P'],
    'lmg':     ['AK-47/C_31P'],
}
os.makedirs(OUT, exist_ok=True)
for cls, (files, maxlen, gap) in NEAR.items():
    vs = []
    for f in files: vs += shots(f'{SRC}/{f}.wav', maxlen, gap)
    if cls == 'lmg': vs = [resample(v, int(SR * 1.08)) for v in vs]  # a touch heavier
    vs = vs[:8]
    for i, v in enumerate(vs): writewav(f'{OUT}/{cls}{"" if i == 0 else i + 1}.wav', v)
    far = []
    for f in FAR[cls]: far += shots(f'{SRC}/{f}.wav', 2.6, 0.9)
    for i, v in enumerate(far[:4]): writewav(f'{OUT}/{cls}_far{"" if i == 0 else i + 1}.wav', v * 0.8)
    print(cls, len(vs), 'near', len(far[:4]), 'far')

# brass casings hitting the ground: synthesized metallic pings with bounces
rng = np.random.default_rng(7)
for i in range(4):
    n = int(SR * 0.9); t = np.arange(n) / SR; y = np.zeros(n)
    tb = 0.0
    for b in range(rng.integers(3, 5)):
        amp = 0.9 * (0.55 ** b); s = int(tb * SR); tt = t[: n - s]
        ping = sum(np.sin(2 * np.pi * f * tt + rng.random() * 6) * np.exp(-tt * d) for f, d in
                   [(rng.uniform(3800, 4300), 38), (rng.uniform(6100, 6900), 55), (rng.uniform(9000, 10200), 80), (rng.uniform(2300, 2600), 30)])
        click = rng.normal(0, 1, len(tt)) * np.exp(-tt * 900)
        y[s:] += amp * (ping * 0.25 + click * 0.4)
        tb += rng.uniform(0.07, 0.16) * (0.75 ** b)
    y *= 0.7 / np.abs(y).max()
    st = np.stack([y, np.roll(y, 12) * 0.9], 1)
    writewav(f'{OUT}/casing{"" if i == 0 else i + 1}.wav', st)
# shotgun hulls: duller plastic tock
for i in range(2):
    n = int(SR * 0.5); t = np.arange(n) / SR
    y = (np.sin(2*np.pi*rng.uniform(700, 900)*t) * np.exp(-t*60) + rng.normal(0, 1, n) * np.exp(-t*400) * 0.6)
    y += np.roll(y, int(SR * 0.11)) * 0.4
    y *= 0.6 / np.abs(y).max()
    writewav(f'{OUT}/hull{"" if i == 0 else i + 1}.wav', np.stack([y, y], 1))
print(sorted(os.listdir(OUT)))
