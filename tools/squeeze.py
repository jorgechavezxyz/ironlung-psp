#!/usr/bin/env python3
"""squeeze.py [port-work folder]: data/psp/*.bin -> data/card/*.bin, the same files packed for the memory card without losing a bit (runtime/unpack.h says how), and the songs without their padding (mp3_squeeze.py).
Each picture, mesh and table is stored as the difference to what its neighbours let expect, whichever way comes out smallest; then everything goes through deflate (7zz's when it is there, it packs a little tighter but takes half a minute; QUICK=1: without)."""
import os, shutil, struct, subprocess, sys, zlib
from concurrent.futures import ProcessPoolExecutor
import mp3_squeeze
import numpy as np
W = os.path.abspath(os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else "~/port-work/ironlung")); IN, OUT = W + "/data/psp", W + "/data/card"; H = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.makedirs(OUT + "/music", exist_ok=True)
STEP, PLANES, PICTURE, BLOCKS, HALF = 1, 2, 3, 4, 5
u1 = lambda b: np.frombuffer(b, "u1"); Z = lambda b: len(zlib.compress(b, 9))
def steps(b, s): a = u1(b).copy(); a[s:] -= u1(b)[:-s]; return a.tobytes()
def planes(b, s): t = u1(b).reshape(-1, s).T.ravel().reshape(s, -1); d = t.copy(); d[:, 1:] -= t[:, :-1]; return d.tobytes()
def picture(a):
    a = a.astype(int); r = a.copy(); r[0, 1:] -= a[0, :-1]; r[1:, 0] -= a[:-1, 0]; W_, N, C = a[1:, :-1], a[:-1, 1:], a[:-1, :-1]; lo, hi = np.minimum(W_, N), np.maximum(W_, N)
    r[1:, 1:] -= np.where(C >= hi, lo, np.where(C <= lo, hi, W_ + N - C)); return r.astype("u1").tobytes()
def flat(b, w): return u1(b).reshape(-1, w // 16, 8, 16).swapaxes(1, 2).reshape(-1, w)      # blocks of 16 x 8 -> lines
def half(a, big): f = big.astype(int); return ((a - ((f[::2, ::2] + f[1::2, ::2] + f[::2, 1::2] + f[1::2, 1::2] + 2) >> 2)) & 255).astype("u1").tobytes()
def deflate(b):
    best = zlib.compress(b, 9)
    if shutil.which("7zz") and not os.environ.get("QUICK"):
        g = subprocess.run(["7zz", "a", "-tgzip", "-mx=9", "-mfb=258", "-mpass=15", "-si", "-so", "x.gz"], input=b, capture_output=True, check=True).stdout; assert g[:3] == b"\x1f\x8b\x08"; p = 10
        if g[3] & 4: p += 2 + struct.unpack_from("<H", g, p)[0]
        for f in (8, 16):
            if g[3] & f: p = g.index(b"\0", p) + 1
        if g[3] & 2: p += 2
        c = b"\x78\xda" + g[p:-8] + struct.pack(">I", zlib.adler32(b)); assert zlib.decompress(c) == b; best = min(best, c, key=len)
    return best
class File:
    def __init__(s, name): s.name = name; s.raw = open(f"{IN}/{name}", "rb").read(); s.b = bytearray(s.raw); s.p = []; s.used = []
    def put(s, kind, at, new, step=0, w=0, src=0): s.b[at:at + len(new)] = new; s.p.append(struct.pack("<2BH3I", kind, step, w, at, len(new), src)); s.used.append((at, at + len(new)))
    def table(s, at, n, sizes):      # rows of numbers
        if n < 256: return
        o = s.raw[at:at + n]; c = [(Z(o), 0, 0, o)] + [(Z(f(o, k)), t, k, f(o, k)) for k in sizes if n % k == 0 for t, f in ((STEP, steps), (PLANES, planes))]; m = min(c, key=lambda x: x[0])
        if m[1] and m[0] < c[0][0] - 24: s.put(m[1], at, m[3], step=m[2])
    def pic(s, at, w, h, blocks=False):
        o = s.raw[at:at + w * h]
        if blocks: c = [(Z(o), 0, o), (Z(picture(flat(o, w))), BLOCKS, picture(flat(o, w)))]
        else: c = [(Z(o), 0, o), (Z(picture(u1(o).reshape(h, w))), PICTURE, picture(u1(o).reshape(h, w)))]
        m = min(c, key=lambda x: x[0])
        if m[1] and m[0] < c[0][0] - 24: s.put(m[1], at, m[2], w=w)
    def smaller(s, at, w, h, src): s.put(HALF, at, half(u1(s.raw[at:at + w * h]).reshape(h, w), u1(s.raw[src:src + w * h * 4]).reshape(h * 2, w * 2)), w=w, src=src)
    def close(s):
        for (a, b), (c, d) in zip(sorted(s.used), sorted(s.used)[1:]): assert b <= c
        assert len(s.p) <= 96, len(s.p); z = deflate(bytes(s.b)); open(f"{OUT}/{s.name}", "wb").write(b"ILZ1" + struct.pack("<3I", len(s.raw), len(s.p), zlib.adler32(b"".join(s.p))) + b"".join(s.p) + z); print(f"  {s.name:12s} {len(s.raw):8d} -> {len(z) + 16 + 16 * len(s.p):8d}  ({len(s.p)} pieces)"); return s.name
def photo():
    f = File("photo.bin"); b = f.raw; n = struct.unpack_from("<8i10I", b, 4); nT, nM, nD, res, nTree = *n[:4], n[7]; tex, mesh, draw, height, tree, cell, cookie, border, curve, noise = n[8:]
    for i in range(nT):
        w, h, pt, lv, *at = struct.unpack_from("<4i10I", b, tex + 56 * i)
        two = lv > 1 and at[1] - at[0] >= 2 * w * h - 64      # colour and holes one behind the other
        for l in range(lv):
            for k in range(2 if two else 1):
                o = at[l] + k * w * h
                if l and w * h >= 256: f.smaller(o, w, h, at[l - 1] + k * w * h * 4)
                elif not l: f.pic(o, w, h)
            w //= 2; h //= 2
    for i in range(nM): v, x, a, c = struct.unpack_from("<2i2I", b, mesh + 32 * i); f.table(a, v * 32, (4, 32)); f.table(c, x * 2, (2, 6))
    f.table(draw, nD * 84, (4, 84)); f.table(tree, nTree * 10, (2, 10)); f.pic(cookie, 128, 128); f.pic(border, 320, 180); f.pic(noise, 320, 180)
    f.table(height, res * res * 2, (2, 4)); return f.close()
def room():
    f = File("room.bin"); b = f.raw; nT, nV, nI, nB, nW, tex, vert, light, idx, batch, wall = struct.unpack_from("<5i6I", b, 4)
    for i in range(nT): w, h, pal, pix = struct.unpack_from("<2i2I", b, tex + 24 * i); f.pic(pix, w, h, True)
    fire = struct.unpack_from("<I", b, 48 + 24 + 4 + 48)[0]; f.table(vert, nV * 16, (2, 16)); f.table(light, nV * 12, (2, 12)); f.table(idx, nI * 2, (2, 6)); f.table(fire, nV * 14, (14,)); f.table(wall, nW * 36, (4, 36)); return f.close()
def pages(name, at, n):      # full-screen pictures
    f = File(name); t = struct.unpack_from("<I", f.raw, at)[0]
    for i in range(n): w, h, pal, pix = struct.unpack_from("<2i2I", f.raw, t + 16 * i); assert 64 <= w <= 512 and 64 <= h <= 512, (name, w, h); f.pic(pix, w, h)
    return f.close()
def song(n): b = open(f"{IN}/music/{n}", "rb").read(); c = mp3_squeeze.squeeze(b); open(f"{OUT}/music/{n}", "wb").write(c); return n, len(b), len(c)
def dive(): return pages("dive.bin", 4 + 4 + 24 + 9 * 4, 3)
def screens(): return pages("screens.bin", 28, 6)
def sound(): return File("sound.bin").close()
def main():
    print("packing for the card:")
    with ProcessPoolExecutor(min(8, os.cpu_count() or 2)) as many: todo = [many.submit(f) for f in (photo, room, sound, screens, dive)]; songs = list(many.map(song, sorted(os.listdir(IN + "/music")))); todo = [j.result() for j in todo]      # the longest first
    for n in set(os.listdir(OUT + "/music")) - {s[0] for s in songs}: os.remove(f"{OUT}/music/{n}")
    print(f"  music        {sum(s[1] for s in songs):8d} -> {sum(s[2] for s in songs):8d}  ({len(songs)} songs, only padding taken out)")
    import native
    for n in todo: assert native.comesBack(open(f"{OUT}/{n}", "rb").read(), open(f"{IN}/{n}", "rb").read()), n + " does not come back"
    print("  every file comes back byte for byte")
if __name__ == "__main__": main()
