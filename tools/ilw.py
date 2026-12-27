"""Reads <scene>.ilw (layout: runtime/world.h)"""
import struct
import numpy as np
class O:
    def __init__(self, **k): self.__dict__.update(k)
def read(path):
    b = open(path, "rb").read(); at = 4; assert b[:4] == b"ILW1"
    def rd(f):
        nonlocal at; v = struct.unpack_from("<" + f, b, at); at += struct.calcsize("<" + f); return v
    def arr(t, n):
        nonlocal at; a = np.frombuffer(b, t, n, at); at += a.nbytes; return a
    def name():
        nonlocal at; s = b[at:at + 32].split(b"\0")[0].decode(); at += 32; return s
    W = O(tex=[], mat=[], mesh=[], draw=[], light=[], cam=[], zone=[], ground=None); nt, nm, nh, nd, nl, nc, g, nz = rd("8i")
    for _ in range(nt): n = name(); w, h, p, c = rd("4i"); W.tex.append(O(name=n, w=w, h=h, point=p, clamp=c, px=arr("u1", w * h * 4).reshape(h, w, 4)))
    for _ in range(nm): n = name(); k, t, e, m = rd("4i"); f = rd("12f"); W.mat.append(O(name=n, kind=k, tex=t, emTex=e, mode=m, tint=np.array(f[:4]), em=np.array(f[4:7]), st=f[7:11], cut=f[11]))
    for _ in range(nh): n = name(); v, s, i = rd("3i"); V = arr("<f4", v * 12).reshape(v, 12); S = arr("<i4", s * 2).reshape(s, 2); W.mesh.append(O(name=n, v=V, subs=S, idx=arr("<u4", i)))
    for _ in range(nd): n = name(); i, me, la, on, sh, k = rd("6i"); m = arr("<f4", 12).reshape(3, 4).astype(float); W.draw.append(O(name=n, id=i, mesh=me, layer=la, on=on and sh, m=m, mats=rd("%di" % k)))
    for _ in range(nl): n = name(); on, ty, mask, ck = rd("4i"); f = np.array(rd("15f")); W.light.append(O(name=n, on=on, type=ty, mask=mask, cookie=ck, pos=f[:3], dir=f[3:6], up=f[6:9], col=f[9:12], power=f[12], range=f[13], angle=f[14]))
    for _ in range(nc): n = name(); on, mask = rd("2i"); m = arr("<f4", 12).reshape(3, 4); W.cam.append(O(name=n, mask=mask, m=m, f=rd("7f")))
    for _ in range(nz): n = name(); W.zone.append(O(name=n, m=arr("<f4", 12).reshape(3, 4)))
    if g:
        res, la, tx, npr, ntr = rd("5i"); f = rd("9f"); W.ground = O(res=res, layer=la, tex=tx, pos=f[:3], scale=f[3:6], tile=f[6:8], far=f[8], h=arr("<i2", res * res).reshape(res, res), protos=[rd("2i3f") for _ in range(npr)], trees=arr("<f4", ntr * 8).reshape(ntr, 8))
    return W
