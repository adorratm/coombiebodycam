"""A28: zombie voices and bare feet from real recordings -> SourceArt/Sfx/zombie/*.wav (48 kHz mono)
Usage: python3 make_zombie_sounds.py <CC-Sounds dir> <oga zombies dir> <rpg pack "gutteral beast" dir>   (sources: Sfx/CREDITS.md)
A voice = a human take, a slower and lower copy of itself under it, breath in the gaps and a rattle of the throat."""
import glob
import os
import subprocess
import sys
import wave
import numpy as np
from scipy.signal import butter, sosfilt
CC, OGA, BEAST = sys.argv[1:4]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Sfx", "zombie")
SR = 48000
rng = np.random.default_rng(11)


def load(p):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", p, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True).stdout
    a = np.frombuffer(r, np.float32).astype(np.float64)
    a = sosfilt(butter(2, 55, "highpass", fs=SR, output="sos"), a)
    e = np.convolve(a * a, np.ones(960) / 960, "same") ** 0.5
    on = np.where(e > e.max() * 0.05)[0]
    a = a[max(0, on[0] - 400):on[-1] + 1200]
    n = min(400, len(a) // 4)
    a[:n] *= np.linspace(0, 1, n)
    a[-n:] *= np.linspace(1, 0, n)
    return a / abs(a).max()


def flt(a, kind, f):
    return sosfilt(butter(2, f, kind, fs=SR, output="sos"), a)


def pitch(a, semi):
    k = 2 ** (semi / 12.0)
    return np.interp(np.arange(0, len(a) - 1, k), np.arange(len(a)), a)


def rattle(a, depth, rate):
    """irregular 22-38 Hz flutter: air through a wet throat"""
    n = len(a)
    ph = np.cumsum(rate * (1 + 0.35 * np.interp(np.arange(n), np.linspace(0, n, max(4, n // 1800)), rng.standard_normal(max(4, n // 1800))))) / SR
    m = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * ph)) * np.abs(np.sin(2 * np.pi * ph)) ** 0.5
    return a * (1 - depth + depth * m)


def lay(parts):
    n = max(int(d * SR) + len(a) for a, _, d in parts)
    o = np.zeros(n)
    for a, db, d in parts:
        i = int(d * SR)
        o[i:i + len(a)] += a * 10 ** (db / 20.0)
    return o


def room(a, amt=0.10):
    """three early reflections: the takes are dead dry"""
    o = np.concatenate([a, np.zeros(int(0.09 * SR))])
    for d, g in ((0.017, 1.0), (0.031, 0.7), (0.053, 0.5)):
        i = int(d * SR)
        o[i:i + len(a)] += flt(a, "lowpass", 2600) * amt * g
    return o


def save(name, a, rms_db):
    a = np.tanh(1.6 * a / abs(a).max()) if name[0] != "~" else a      # a pushed voice, not a clean one
    e = np.convolve(a * a, np.ones(4800) / 4800, "same").max() ** 0.5
    a = a * 10 ** (rms_db / 20.0) / e
    a = np.where(abs(a) > 0.75, np.sign(a) * (0.75 + 0.22 * np.tanh((abs(a) - 0.75) / 0.22)), a)
    n = int(0.02 * SR)
    a[-n:] *= np.linspace(1, 0, n)
    f = wave.open(os.path.join(OUT, name.lstrip("~") + ".wav"), "wb")
    f.setnchannels(1), f.setsampwidth(2), f.setframerate(SR)
    f.writeframes((np.clip(a, -1, 1) * 32767).astype("<i2").tobytes())
    f.close()


cc = lambda p: [load(x) for x in sorted(glob.glob(os.path.join(CC, p)))]
Z = {int(os.path.basename(p)[7:-4]): load(p) for p in glob.glob(OGA + "/zombie-*.wav")}
B = {int(os.path.basename(p)[5:-4]): load(p) for p in glob.glob(BEAST + "/mnstr*.wav")}
groan, death = cc("speech/zombie/*.ogg"), cc("mon_death/zombie_death/*.ogg")
breath = cc("speech/ferals/*breathing*.ogg")
mscream, fscream = cc("speech/ferals/male_scream*.ogg"), cc("speech/ferals/female_scream*.ogg")
bite, gib, hurt = cc("mon_bite/bite_hit/*.ogg"), cc("mon_death/zombie_gibbed/*.ogg"), cc("deal_damage/hurt_m/*.ogg")
air = lambda i: flt(breath[i % len(breath)], "highpass", 500)
wet = lambda i: flt(bite[i % len(bite)], "bandpass", (300, 6000)) if False else sosfilt(butter(2, (300, 6000), "bandpass", fs=SR, output="sos"), bite[i % len(bite)])
for f in glob.glob(OUT + "/*.wav"):
    os.remove(f)


def voice(main, low, semi, i, rat=0.45, rate=29.0, wetdb=-22, pre=0.0, tail=True):
    m = rattle(pitch(main, semi), rat, rate)
    parts = [(m, 0, pre), (rattle(flt(pitch(low, semi - 7), "lowpass", 1400), rat, rate * 0.7), -7, pre), (pitch(wet(i), -4), wetdb, pre + 0.05)]
    if tail:
        parts.append((pitch(air(i), semi * 0.6), -13, pre + len(m) / SR * 0.75))
    if pre:
        parts.append((pitch(air(i + 2), -2), -15, 0))
    return room(lay(parts))


idle_src = groan + [Z[1], Z[2], Z[14]]
for i in range(8):
    a = idle_src[i % len(idle_src)]
    save("grunt_idle%s" % ("" if i == 0 else i + 1), voice(a, a, (-3, -5, -4, -2, -4, -5, -3, -6)[i], i, 0.5, 26 + 2 * (i % 4), pre=0.35 if i % 2 else 0.0), -20)
att = [Z[9], Z[10], Z[11], Z[12], Z[19], mscream[0][:int(1.0 * SR)], Z[8], mscream[1][:int(0.9 * SR)]]
for i, a in enumerate(att):
    save("grunt_attack%s" % ("" if i == 0 else i + 1), voice(a, B[1 + i % 15], (-2, -3, -3, -2, -3, -4, -2, -5)[i], i, 0.35, 34, -14, tail=False), -14)
hs = [hurt[0], hurt[1], hurt[3], Z[4], Z[13], Z[24]]
for i, a in enumerate(hs):
    save("grunt_hurt%s" % ("" if i == 0 else i + 1), voice(a, a, (-5, -4, -6, -2, -3, -3)[i], i, 0.4, 31, -12, tail=False), -16)
ds = death + [Z[21], Z[17], Z[15]]
for i, a in enumerate(ds):
    save("grunt_death%s" % ("" if i == 0 else i + 1), voice(a, a, (-3, -3, -4, -4, -2, -2, -4)[i], i, 0.5, 24, -12), -15)
# wet ones: more throat, more liquid
for k, src, db in (("idle", [groan[2], groan[3], Z[3], Z[7]], -20), ("attack", [Z[16], B[5], B[8], Z[10]], -14), ("hurt", [Z[15], hurt[2], Z[5]], -16), ("death", [Z[17], death[1], death[3]], -14)):
    for i, a in enumerate(src):
        v = voice(a, a, -5 - i % 2, i, 0.75, 19 + 2 * i, -4, tail=k in ("idle", "death"))
        save("acid_%s%s" % (k, "" if i == 0 else i + 1), lay([(v, 0, 0), (pitch(sosfilt(butter(2, (200, 3500), "bandpass", fs=SR, output="sos"), gib[i % 2]), -5), -9 if k == "death" else -16, 0.05)]), db)
# big ones: an octave down
for k, src, db in (("idle", [Z[18], B[14], Z[20]], -18), ("growl", [B[14], B[5], B[9]], -16), ("attack", [Z[20], B[11], Z[19]], -13), ("hurt", [Z[19], B[13], Z[22]], -15),
                   ("death", [Z[21], death[3], Z[17]], -13), ("roar", [mscream[0], B[9], mscream[1]], -11)):
    for i, a in enumerate(src):
        save("boss_%s%s" % (k, "" if i == 0 else i + 1), voice(a, B[1 + (i * 4) % 15], -9 - i % 2, i, 0.45, 21, -16, tail=k in ("idle", "death")), db)
for i, a in enumerate(fscream + [Z[11]]):     # screamer
    save("scream%s" % ("" if i == 0 else i + 1), voice(a, a, -1 - i, i, 0.35, 38, -24, tail=False), -13)
for i, a in enumerate(bite):
    save("bite%s" % ("" if i == 0 else i + 1), lay([(a, 0, 0), (rattle(pitch(groan[i % len(groan)], -4), 0.5, 27), -10, 0.03)]), -15)
# feet: bare soles and a foot that drags
bare = cc("plmove/walk_barefoot_*.ogg")
dirt = cc("plmove/walk_dirt_*.ogg")
for i in range(8):
    b, d = bare[i % len(bare)], dirt[i % len(dirt)]
    save("~foot_%d" % (i + 1), lay([(pitch(b, -2), 0, 0), (flt(pitch(d, -3), "lowpass", 4000), -9, 0.01)]), -21)
    drag = np.concatenate([pitch(d, -6), pitch(dirt[(i + 2) % len(dirt)], -7)])
    drag *= np.interp(np.arange(len(drag)), [0, len(drag) * 0.35, len(drag)], [0.25, 1, 0])
    save("~drag_%d" % (i + 1), lay([(flt(drag, "lowpass", 3800), 0, 0), (pitch(b, -3), -5, 0.02)]), -22)
    save("~heavy_%d" % (i + 1), lay([(pitch(b, -9), 0, 0), (flt(pitch(d, -9), "lowpass", 1800), -5, 0.0)]), -16)
print(len(glob.glob(OUT + "/*.wav")), "files")
