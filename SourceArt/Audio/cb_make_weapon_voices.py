# A11.3: one voice per weapon. Every gun in the game gets its own real recording from
# The Free Firearm Sound Library (CC0) - matched by calibre/action - plus a little EQ/pitch so
# no two guns sound alike. Output: Weapons/g/<variant>{,2,3}.wav (near) and <variant>_far{,2}.wav.
# Run from SourceArt/Audio:  python3 cb_make_weapon_voices.py [library dir]   (numpy + scipy)
# DSP is causal (biquad shelves, butterworth) - a zero-phase FFT EQ smeared every shot with pre-echo.
import os, struct, numpy as np

import sys
SRC = sys.argv[1] if len(sys.argv) > 1 else 'FreeFirearm/Prepared SFX Library'
OUT = 'Weapons/g'
SR = 48000


def readwav(p):
    b = open(p, 'rb').read(); i = 12
    while i < len(b):
        cid = b[i:i+4]; sz = struct.unpack('<I', b[i+4:i+8])[0]; d = b[i+8:i+8+sz]
        if cid == b'fmt ': tag, ch, sr, _, _, bits = struct.unpack('<HHIIHH', d[:16])
        if cid == b'data': data = d
        i += 8 + sz + (sz & 1)
    if bits == 24:
        a = np.frombuffer(data, dtype=np.uint8)[:len(data)//3*3].reshape(-1, 3)
        x = a[:, 0].astype(np.int32) | (a[:, 1].astype(np.int32) << 8) | (a[:, 2].astype(np.int32) << 16)
        x = np.where(x >= 1 << 23, x - (1 << 24), x) / float(1 << 23)
    else:
        x = np.frombuffer(data, dtype='<i2') / 32768.0
    return sr, x.reshape(-1, ch)


def writewav(p, x):
    x = np.clip(x, -1, 1); pcm = (x * 32767).astype('<i2').tobytes()
    ch = x.shape[1]
    with open(p, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(pcm)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, ch, SR, SR*ch*2, ch*2, 16) + b'data' + struct.pack('<I', len(pcm)) + pcm)


def resample(x, ratio):
    """ratio > 1 = longer / lower (pitch down)"""
    n = int(len(x) * ratio); t = np.linspace(0, len(x) - 1, n)
    return np.stack([np.interp(t, np.arange(len(x)), x[:, c]) for c in range(x.shape[1])], 1)


def shots(path, maxlen):
    sr, x = readwav(path)
    m = np.abs(x).max(1); w = int(sr * 0.003)
    env = np.convolve(m, np.ones(w) / w, 'same'); thr = env.max() * 0.35
    on = np.where((env[1:] > thr) & (env[:-1] <= thr))[0]
    o = []
    for v in on:
        if not o or v - o[-1] > sr * 0.9: o.append(v)
    out = []
    for k, v in enumerate(o):
        s = max(0, v - int(sr * 0.004))
        e = min(len(x), s + int(sr * maxlen))
        if k + 1 < len(o): e = min(e, o[k + 1] - int(sr * 0.03))
        y = x[s:e].copy()
        if len(y) < sr * 0.25: continue
        if sr != SR: y = resample(y, SR / sr)
        out.append(y)
    return out


def biquad_shelf(kind, f0, db, q=0.707):
    """RBJ cookbook low/high shelf -> (b, a). Causal: no pre-echo before the shot."""
    A = 10 ** (db / 40.0); w = 2 * np.pi * f0 / SR; cw, sw = np.cos(w), np.sin(w); al = sw / (2 * q)
    sA = 2 * np.sqrt(A) * al
    if kind == 'low':
        b = [A*((A+1)-(A-1)*cw+sA), 2*A*((A-1)-(A+1)*cw), A*((A+1)-(A-1)*cw-sA)]
        a = [(A+1)+(A-1)*cw+sA, -2*((A-1)+(A+1)*cw), (A+1)+(A-1)*cw-sA]
    else:
        b = [A*((A+1)+(A-1)*cw+sA), -2*A*((A-1)+(A+1)*cw), A*((A+1)+(A-1)*cw-sA)]
        a = [(A+1)-(A-1)*cw+sA, 2*((A-1)-(A+1)*cw), (A+1)-(A-1)*cw-sA]
    return np.array(b) / a[0], np.array(a) / a[0]


def shape(y, pitch, low, high, lp, maxlen, sub=0.0):
    from scipy.signal import lfilter, butter, sosfilt
    if pitch != 1.0: y = resample(y, 1.0 / pitch)
    if low: b, a = biquad_shelf('low', 160.0, low); y = lfilter(b, a, y, axis=0)
    if high: b, a = biquad_shelf('high', 5000.0, high); y = lfilter(b, a, y, axis=0)
    if lp: y = sosfilt(butter(2, lp, fs=SR, output='sos'), y, axis=0)
    if sub > 0:
        # chest thump of a heavy calibre: short decaying low sine locked to the onset (causal)
        on = int(np.argmax(np.abs(y).max(1) > 0.3 * np.abs(y).max()))
        n = int(SR * 0.25); t = np.arange(n) / SR
        th = np.sin(2 * np.pi * (58 - 18 * t / 0.25) * t) * np.exp(-t * 22) * (1 - np.exp(-t * 900))
        pk = np.abs(y).max()
        seg = y[on:on + n]
        seg += (th[:len(seg)] * sub * pk * 0.9)[:, None]
    y = y[: int(SR * maxlen)]
    f = int(len(y) * 0.3); y[-f:] *= np.linspace(1, 0, f)[:, None] ** 2
    y[: int(SR * 0.001)] *= np.linspace(0, 1, int(SR * 0.001))[:, None]
    return y * (0.89 / max(1e-6, np.abs(y).max()))


G = {
    'ppq': ('Walther PPQ/X_39P', 'Walther PPQ/X_31P'), 'bersa': ('Bersa/F_47P', 'Bersa/F_41P'),
    '1911': ('1911/A_42P', '1911/A_34P'), 'sw642': ('Smith & Wesson 642/V_27P', 'Smith & Wesson 642/V_22P'),
    'mk3': ('Ruger Mark III/R_35P', 'Ruger Mark III/R_30P'), 'six': ('Ruger Single Six/S_14P', 'Ruger Single Six/S_11P'),
    'm45': ('Carl Gustav M45/G_31P', 'Carl Gustav M45/G_20P'), 'ppsh': ('PPSh/P_30P', 'PPSh/P_16P'),
    'ar15': ('AR-15/D_32P', 'AR-15/D_24P'), 'ak': ('AK-47/C_28P', 'AK-47/C_31P'), 'akb': ('AK-47/C_29P', 'AK-47/C_31P'),
    'sks': ('SKS/U_14P', 'SKS/U_19P'), 'marlin': ('Marlin 336/I_22P', 'Marlin 336/I_17P'), 'w94': ('Model 1894/L_23P', 'Model 1894/L_17P'),
    'nova': ('Nova/O_21P', 'Nova/O_17P'), 'mossberg': ('Mossberg/N_30P', 'Mossberg/N_26P'), 'cd': ('CD/H_21P', 'CD/H_16P'),
    'm12': ('Model 12/K_22P', 'Model 12/K_17P'), 'tikka': ('Tikka/W_29P', 'Tikka/W_24P'), 'mosin': ('Mosin Nagant/M_21P', 'Mosin Nagant/M_26P'),
    'm1917': ('1917/B_24P', '1917/B_16P'), 'arisaka': ('Arisaka/E_25P', 'Arisaka/E_18P'),
}
# variant: (recording, pitch, low-shelf dB, high-shelf dB, low-pass Hz or 0, max seconds)
V = {
    # handguns
    'pistol': ('ppq', 1.00, 0, 0, 0, 1.3, 0),           # 9 mm M9
    'viper9': ('bersa', 1.00, -1, 1, 0, 1.1, 0),        # light .380
    'magnum44': ('1911', 0.98, 2, 0, 0, 1.6, 0.35),     # heavy .45
    'altin_kartal': ('sw642', 0.97, 3, 0, 0, 1.8, 0.6), # .50 hand cannon
    'arc_pistol': ('mk3', 1.00, 0, 1, 0, 1.1, 0),
    'flare': ('six', 0.80, 2, -6, 3500, 1.2, 0.3),      # flare pop
    'civi_tabancasi': ('mk3', 1.25, -3, 0, 6000, 0.6, 0),  # nail gun
    # SMGs
    'smg': ('m45', 1.00, 0, 0, 0, 1.1, 0),
    'vector': ('m45', 1.03, -1, 1, 0, 1.0, 0),
    'compact_mp': ('ppsh', 1.03, 0, 1, 0, 1.0, 0),
    'cryo_smg': ('m45', 0.98, 1, -2, 9000, 1.1, 0),
    'bulldog_pdw': ('ppsh', 0.98, 1, 0, 0, 1.1, 0),
    'toxin_smg': ('m45', 1.01, 0, -2, 9000, 1.0, 0),
    'sirt_pompasi': ('ppsh', 1.00, 0, 0, 0, 1.0, 0),
    'nazar_puskurtucu': ('m45', 1.04, -1, 1, 0, 0.9, 0),
    'sok_pdw': ('ppsh', 1.04, -1, 1, 0, 0.9, 0),
    # rifles
    'rifle': ('ar15', 1.00, 0, 0, 0, 1.6, 0),           # M4 5.56
    'carbine_m4': ('ar15', 0.99, 1, 0, 0, 1.6, 0.15),
    'sahin_karabina': ('ar15', 1.02, 0, 1, 0, 1.5, 0),
    'ak_ravager': ('ak', 1.00, 1, 0, 0, 1.7, 0.25),     # 7.62x39
    'bullpup_f2': ('ak', 1.02, 0, 2, 0, 1.5, 0.15),     # short-barrel crack
    'inferno_ar': ('sks', 1.00, 1, 0, 0, 1.6, 0.2),
    'buzul_bullpup': ('sks', 1.02, 0, 1, 0, 1.5, 0.1),
    'dmr_burst': ('marlin', 1.00, 1, 0, 0, 1.9, 0.3),
    'g3_avci': ('w94', 0.98, 2, 0, 0, 2.0, 0.4),        # 7.62 NATO
    # shotguns
    'shotgun': ('nova', 1.00, 0, 0, 0, 1.9, 0.3),
    'double_barrel': ('mossberg', 0.98, 2, 0, 0, 2.1, 0.5),
    'saiga_auto': ('cd', 1.01, 0, 1, 0, 1.6, 0.25),
    'dragons_breath': ('m12', 0.98, 1, -1, 0, 2.0, 0.4),
    'mezbaha': ('m12', 1.00, 2, 0, 0, 2.0, 0.45),
    'frag12': ('cd', 0.98, 2, 0, 0, 2.0, 0.5),
    'boru_havan': ('mossberg', 0.75, 4, -6, 2500, 2.2, 0.8),  # pipe mortar thump
    'thumper_gl': ('mossberg', 0.65, 4, -8, 1800, 1.8, 0.8),  # 40 mm bloop
    # precision
    'sniper': ('tikka', 1.00, 0, 0, 0, 2.4, 0.4),
    'hunter_bolt': ('mosin', 0.98, 1, 0, 0, 2.5, 0.5),  # .338
    'anti_materiel': ('m1917', 0.94, 3, 0, 0, 2.8, 1.0),# .50 BMG
    'rail_tufegi': ('arisaka', 0.97, 2, 2, 0, 2.4, 0.6),
    # machine guns
    'lmg': ('akb', 0.99, 1, 0, 0, 1.5, 0.25),           # RPK
    'shredder': ('ar15', 0.98, 1, 0, 0, 0.8, 0.1),      # minigun: short, dense
    'kara_tufek': ('sks', 0.97, 2, 0, 0, 1.5, 0.3),
    'cehennem_m60': ('mosin', 1.02, 1, 0, 0, 1.4, 0.4), # 7.62x51 belt-fed
}

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    cache = {}
    for name, (rec, pitch, low, high, lp, maxlen, sub) in V.items():
        if rec not in cache:
            near, far = G[rec]
            cache[rec] = (shots(f'{SRC}/{near}.wav', 2.8), shots(f'{SRC}/{far}.wav', 3.0))
        ns, fs = cache[rec]
        # each weapon sharing a recording starts on a different take
        off = sum(ord(c) for c in name)
        for i in range(min(3, len(ns))):
            y = shape(ns[(off + i) % len(ns)], pitch, low, high, lp, maxlen, sub)
            writewav(f'{OUT}/{name}{"" if i == 0 else i + 1}.wav', y)
        for i in range(min(2, len(fs))):
            y = shape(fs[(off + i) % len(fs)], pitch, low, high - 1, lp, maxlen + 0.6, sub * 0.5) * 0.8
            writewav(f'{OUT}/{name}_far{"" if i == 0 else i + 1}.wav', y)
        print(name, rec, len(ns), 'near', len(fs), 'far', flush=True)
