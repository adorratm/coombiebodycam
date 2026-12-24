"""A28: footstep set from real recordings -> SourceArt/Sfx/player/step_<surface>_<walk|run>_<1..6>.wav (48 kHz mono)
Usage: python3 make_footsteps.py <cdogs sounds/footsteps> <Fantozzi flac dir> <kenney ogg dir>   (sources: see Sfx/CREDITS.md)"""
import glob
import os
import subprocess
import sys
import wave
import numpy as np
from scipy.signal import butter, sosfilt
CD, FA, KE = sys.argv[1:4]
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Sfx", "player")
SR = 48000


def load(p):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", p, "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"], capture_output=True).stdout
    a = np.frombuffer(r, np.float32).astype(np.float64)
    e = np.convolve(a * a, np.ones(96) / 96, "same") ** 0.5
    a = a[max(0, np.where(e > e.max() * 0.06)[0][0] - 60):]   # start on the hit
    return a / abs(a).max()


def flt(a, kind, f):
    return sosfilt(butter(2, f, kind, fs=SR, output="sos"), a)


def pitch(a, k):
    return np.interp(np.arange(0, len(a) - 1, k), np.arange(len(a)), a)


def mix(parts, length):
    o = np.zeros(int(length * SR))
    for a, db, delay in parts:
        i = int(delay * SR)
        n = min(len(a), len(o) - i)
        o[i:i + n] += a[:n] * 10 ** (db / 20.0)
    return o


def save(name, a, rms_db):
    a = flt(a, "highpass", 45)
    n = int(0.03 * SR)
    a[-n:] *= np.linspace(1, 0, n)
    a[:24] *= np.linspace(0, 1, 24)
    w = a[:int(0.2 * SR)]
    a = a * 10 ** (rms_db / 20.0) / (np.mean(w * w) ** 0.5)
    a = np.where(abs(a) > 0.7, np.sign(a) * (0.7 + 0.28 * np.tanh((abs(a) - 0.7) / 0.28)), a)  # soft peak limit
    f = wave.open(os.path.join(OUT, name + ".wav"), "wb")
    f.setnchannels(1), f.setsampwidth(2), f.setframerate(SR)
    f.writeframes((np.clip(a, -1, 1) * 32767).astype("<i2").tobytes())
    f.close()


def bank(pattern):
    l = [load(p) for p in sorted(glob.glob(pattern))]
    assert l, pattern
    return l


stone, sand = bank(FA + "/*Stone*.flac"), bank(FA + "/*Sand*.flac")
B = {k: bank("%s/%s/*.ogg" % (CD, k)) for k in ("boots", "gravel", "metal", "water", "wood")}
snow = bank(KE + "/footstep_snow_*.ogg")
rng = np.random.default_rng(3)
for i in range(6):
    st, sa, bo = stone[i % len(stone)], sand[i % len(sand)], B["boots"][i % len(B["boots"])]
    gr, g2 = B["gravel"][i % len(B["gravel"])], B["gravel"][(i + 4) % len(B["gravel"])]
    me, wa, wo, sn = B["metal"][i % len(B["metal"])], B["water"][i % len(B["water"])], flt(B["wood"][i % len(B["wood"])], "highpass", 60), snow[i % len(snow)]
    k = 1 + rng.uniform(-0.05, 0.05)
    for run in (0, 1):
        t, L, db = ("run", 0.34, -15.0) if run else ("walk", 0.42, -19.0)
        body = -3 if run else -9                       # weight behind the heel
        soft = (lambda a: a) if run else (lambda a: flt(a, "lowpass", 5200))
        p = lambda a, x=1.0: pitch(a, k * x * (0.94 if run else 1.0))
        toe = 0.045 if run else 0.085                  # heel, then the sole rolls down
        save("step_concrete_%s_%d" % (t, i + 1), mix([(soft(p(st)), 0, 0), (p(bo, 0.9), body, 0), (flt(p(gr), "highpass", 900), -17, toe)], L), db)
        save("step_rubble_%s_%d" % (t, i + 1), mix([(p(gr, 0.92), 0, 0), (p(g2), -5, toe), (soft(p(st)), -7, 0), (p(bo, 0.85), body - 2, 0)], L + 0.04), db)
        save("step_metal_%s_%d" % (t, i + 1), mix([(p(me, 0.85), 0, 0), (p(bo, 0.8), body - 1, 0), (soft(p(st)), -10, 0)], L + 0.06), db)
        save("step_water_%s_%d" % (t, i + 1), mix([(p(wa, 0.95), 0, 0), (soft(p(st)), -11, 0), (p(bo, 0.9), body - 3, 0)], L + 0.04), db)
        save("step_wood_%s_%d" % (t, i + 1), mix([(soft(p(st, 0.8)), -2, 0), (p(bo, 0.7), body + 3, 0), (wo, -4, 0)], L), db)
        save("step_grass_%s_%d" % (t, i + 1), mix([(flt(p(sa, 0.8), "lowpass", 5500), 0, 0), (p(bo, 0.75), body - 1, 0)], L), db - 1.5)
        save("step_snow_%s_%d" % (t, i + 1), mix([(p(sn, 0.9), 0, 0), (flt(p(sa, 0.7), "lowpass", 3500), -8, 0.01), (p(bo, 0.7), body - 3, 0)], L + 0.05), db - 1)
import shutil
shutil.copy(OUT + "/step_concrete_run_1.wav", OUT + "/footstep.wav")   # vault / slide / landing still play these names
shutil.copy(OUT + "/step_rubble_run_2.wav", OUT + "/footstep2.wav")
print(len(glob.glob(OUT + "/step_*.wav")), "files")
