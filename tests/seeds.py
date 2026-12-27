# seeds.py <a whole save.bin> <out>: folders with whole and damaged files, for the tests of saving
import os, struct, sys
s = open(sys.argv[1], "rb").read(); assert s[:4] == b"ILS2"; o = sys.argv[2]
def put(d, n, b): os.makedirs(f"{o}/{d}", exist_ok=True); open(f"{o}/{d}/{n}", "wb").write(b)
def settings(preset, speed=1., won=0): b = b"ILST" + struct.pack("<3fi4BI", speed, 1, 1.15, 65, 0, 1, preset, 0, won); h = 2166136261; [h := ((h ^ c) * 16777619) & 0xffffffff for c in b]; return b + struct.pack("<I", h)
bad = bytearray(s); bad[20] ^= 4
put("cut", "save.bin", s); put("cut", "save.new", s[:len(s) // 2]); put("oldleft", "save.old", s); put("oldleft", "save.bin", bytes(bad)); put("soft", "soft", b""); put("onlynew", "save.new", s); put("damaged", "save.bin", bytes(bad)); put("damaged", "save.new", b""); put("preset2", "settings.bin", settings(1)); put("badset", "settings.bin", settings(1)[:-1] + b"x"); put("badset", "save.bin", s)
