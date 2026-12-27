# whole.py <folder>...: is at least one whole save in each folder?
import struct, sys
bad = 0
for d in sys.argv[1:]:
    ok = []
    for n in ("save.new", "save.bin", "save.old"):
        try: b = open(f"{d}/{n}", "rb").read()
        except OSError: continue
        h = 2166136261
        for c in b[:-4]: h = ((h ^ c) * 16777619) & 0xffffffff
        ok.append((n, len(b), len(b) > 8 and b[:4] == b"ILS2" and h == struct.unpack("<I", b[-4:])[0]))
    good = any(o[2] for o in ok); bad += not good; print("ok    " if good else "FAILED", d.split("ppsspp-iron-")[-1].split("/")[0], ok)
sys.exit(bad > 0)
