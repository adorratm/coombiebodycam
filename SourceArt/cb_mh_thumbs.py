"""A31: pull the preview picture out of each MetaHuman preset package -> Saved/mh_thumbs/*.png|jpg"""
import os
import unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
E = unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_dir())
d = os.path.join(E, "Plugins", "MetaHuman", "MetaHumanCharacter", "Content", "Optional", "Presets")
o = os.path.join(P, "Saved", "mh_thumbs")
os.makedirs(o, exist_ok=True)
log = []
for f in sorted(os.listdir(d)):
    b = open(os.path.join(d, f), "rb").read()
    n, i = 0, 0
    while n < 4:
        i = b.find(b"\x89PNG\r\n\x1a\n", i)
        if i < 0:
            break
        e = b.find(b"IEND", i)
        open(os.path.join(o, "%s_%d.png" % (f[:-7], n)), "wb").write(b[i:e + 8])
        n, i = n + 1, e
    j = 0
    while n < 4:
        j = b.find(b"\xff\xd8\xff", j)
        if j < 0:
            break
        e = b.find(b"\xff\xd9", j)
        if e - j > 2000:
            open(os.path.join(o, "%s_%d.jpg" % (f[:-7], n)), "wb").write(b[j:e + 2])
            n += 1
        j += 3
    log.append("%s %d" % (f, n))
open(os.path.join(o, "log.txt"), "w").write("\n".join(log))
