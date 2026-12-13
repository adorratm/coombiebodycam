# A11.4: one voice per weapon. Every gun in the game gets its own real recording from
# The Free Firearm Sound Library (CC0) - matched by calibre/action - plus a little EQ/pitch so
# no two guns sound alike. Output: Weapons/g/<variant>{,2,3}.wav (near) and <variant>_far{,2}.wav.
# Run from SourceArt/Audio:  python3 cb_make_weapon_voices.py   (numpy only)
import os, struct, numpy as np

SRC = 'FreeFirearm/Prepared SFX Library'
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


def shape(y, pitch, low, high, lp, maxlen):
    if pitch != 1.0: y = resample(y, 1.0 / pitch)
    n = len(y)
    F = np.fft.rfftfreq(n, 1.0 / SR)
    g_db = low / (1 + (F / 180.0) ** 2) + high / (1 + (4500.0 / np.maximum(F, 1)) ** 2)
    g = 10 ** (g_db / 20)
    if lp: g *= 1 / np.sqrt(1 + (F / lp) ** 4)
    y = np.stack([np.fft.irfft(np.fft.rfft(y[:, c]) * g, n) for c in range(y.shape[1])], 1)
    y = y[: int(SR * maxlen)]
    f = int(len(y) * 0.35); y[-f:] *= np.linspace(1, 0, f)[:, None] ** 2
    y[: int(SR * 0.002)] *= np.linspace(0, 1, int(SR * 0.002))[:, None]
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
    'pistol': ('ppq', 1.00, 0, 0, 0, 1.2),           # 9 mm service pistol
    'viper9': ('bersa', 1.05, -1, 2, 0, 1.0),        # light compact
    'magnum44': ('1911', 0.90, 4, -1, 0, 1.5),       # heavy .45
    'altin_kartal': ('sw642', 0.80, 6, -2, 0, 1.7),  # .50 hand cannon
    'arc_pistol': ('mk3', 1.00, 1, 3, 0, 1.0),
    'flare': ('six', 0.72, 4, -6, 3500, 1.2),        # flare pop
    'civi_tabancasi': ('mk3', 1.30, -3, 1, 6000, 0.6),  # nail gun
    # SMGs
    'smg': ('m45', 1.00, 0, 0, 0, 1.0),
    'vector': ('m45', 1.12, -1, 2, 0, 0.9),
    'compact_mp': ('ppsh', 1.12, -1, 1, 0, 0.9),
    'cryo_smg': ('m45', 0.95, 1, -2, 7000, 1.0),
    'bulldog_pdw': ('ppsh', 0.95, 2, 0, 0, 1.0),
    'toxin_smg': ('m45', 1.05, 0, -3, 6000, 0.9),
    'sirt_pompasi': ('ppsh', 1.04, 0, -1, 0, 0.9),
    'nazar_puskurtucu': ('m45', 1.18, -2, 1, 0, 0.8),
    'sok_pdw': ('ppsh', 1.20, -2, 2, 0, 0.8),
    # rifles
    'rifle': ('ar15', 1.00, 0, 0, 0, 1.5),           # M4 5.56
    'carbine_m4': ('ar15', 0.96, 1, 1, 0, 1.5),
    'sahin_karabina': ('ar15', 1.05, -1, 1, 0, 1.4),
    'ak_ravager': ('ak', 1.00, 1, 0, 0, 1.6),        # 7.62x39
    'bullpup_f2': ('ak', 1.07, 0, 2, 0, 1.4),        # short-barrel Krinkov crack
    'inferno_ar': ('sks', 1.00, 1, 0, 0, 1.5),
    'buzul_bullpup': ('sks', 1.06, 0, 1, 0, 1.4),
    'dmr_burst': ('marlin', 0.97, 2, 0, 0, 1.8),
    'g3_avci': ('w94', 0.90, 3, 0, 0, 1.9),          # 7.62 NATO battle rifle
    # shotguns
    'shotgun': ('nova', 1.00, 0, 0, 0, 1.8),
    'double_barrel': ('mossberg', 0.90, 3, -1, 0, 2.0),
    'saiga_auto': ('cd', 1.05, 0, 1, 0, 1.5),
    'dragons_breath': ('m12', 0.90, 2, -2, 0, 2.0),
    'mezbaha': ('m12', 0.96, 3, 0, 0, 1.9),
    'frag12': ('cd', 0.92, 4, -1, 0, 1.9),
    'boru_havan': ('mossberg', 0.70, 6, -6, 2500, 2.2),  # pipe mortar thump
    'thumper_gl': ('mossberg', 0.60, 6, -8, 1800, 1.8),  # 40 mm bloop
    # precision
    'sniper': ('tikka', 1.00, 0, 0, 0, 2.3),
    'hunter_bolt': ('mosin', 0.92, 2, 0, 0, 2.4),    # .338
    'anti_materiel': ('m1917', 0.75, 7, -2, 0, 2.6), # .50 BMG
    'rail_tufegi': ('arisaka', 0.82, 4, 3, 0, 2.3),
    # machine guns
    'lmg': ('akb', 0.94, 2, 0, 0, 1.4),              # RPK
    'shredder': ('ar15', 0.90, 2, 1, 0, 0.7),        # minigun: short, dense
    'kara_tufek': ('sks', 0.88, 3, 0, 0, 1.4),
    'cehennem_m60': ('mosin', 1.08, 2, 0, 0, 1.3),   # 7.62x51 belt-fed
}

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    cache = {}
    for name, (rec, pitch, low, high, lp, maxlen) in V.items():
        if rec not in cache:
            near, far = G[rec]
            cache[rec] = (shots(f'{SRC}/{near}.wav', 2.8), shots(f'{SRC}/{far}.wav', 3.0))
        ns, fs = cache[rec]
        # each weapon sharing a recording starts on a different take
        off = sum(ord(c) for c in name)
        for i in range(min(3, len(ns))):
            y = shape(ns[(off + i) % len(ns)], pitch, low, high, lp, maxlen)
            writewav(f'{OUT}/{name}{"" if i == 0 else i + 1}.wav', y)
        for i in range(min(2, len(fs))):
            y = shape(fs[(off + i) % len(fs)], pitch, low, high - 2, lp, maxlen + 0.6) * 0.8
            writewav(f'{OUT}/{name}_far{"" if i == 0 else i + 1}.wav', y)
        print(name, rec, len(ns), 'near', len(fs), 'far', flush=True)
