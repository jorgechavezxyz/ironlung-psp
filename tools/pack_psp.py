#!/usr/bin/env python3
"""pack_psp.py [port-work folder]: data/MainScene.* -> data/psp/room.bin and photo.bin, laid out so the PSP can use them as they are (runtime/packed.h).
room.bin   the submarine with its light worked out beforehand, in two layers: the bulb (its strength changes) and the lights that stay the same.
photo.bin  everything the photo camera can see, in shades of grey (every photo is grey before the TV effect).
The game corrects the finished picture (contrast +9, colour -13). Contrast is a power curve in Unity's grading, and (texture x light)^c = texture^c x light^c,
so it goes into the textures here and into the light when it is added up: no extra pass over the screen."""
import json, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ilw, native, unity as U
W = os.path.abspath(os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else "~/port-work/ironlung")); OUT = W + "/data/psp"; os.makedirs(OUT, exist_ok=True); S = ilw.read(W + "/data/MainScene.ilw"); J = json.load(open(W + "/data/MainScene.json", encoding="utf-8"))["objects"]
STANDARD = .7790837; CONTRAST, COLOUR = 1.09, .87; GAIN = .18 ** ((1 - CONTRAST) / 2.2)
HIDDEN = {"FakeBlocker", "MonsterEye", "RisingWater", "JankAmbientOcclusionBlocker"}    # the water is made by the program, the eye belongs to the photo camera
EXTRA = {"FireExtinguisher": 18, "FireExtinguisherViewmodel": 19, "MonsterModel": 20, "Speaker": 21, "RealtimeScreen": 22}      # shown and hidden by the rules
PARTS = {n: i + 1 for i, n in enumerate("VisualButtonForward VisualButtonBackward VisualButtonLeft VisualButtonRight VisualCameraButton WindowHatch Cube.001 PlaceholderArrow ProxLightForward ProxLightRight ProxLightBackward ProxLightLeft".split() + ["OxI (3)", "OxI (2)", "OxI (1)", "OxI", "ExteriorColor"])} | EXTRA    # what moves or changes colour, as in runtime/packed.h
def script(o, t): return next(c for q in J if q["name"] == o for c in q["comps"] if c["type"] == t)
def paint(name):
    """the colour of a plain material"""
    q = dict(kv for x in U.load(f"{W}/game/Material/{name}")[0].data["m_SavedProperties"]["m_Colors"] for kv in x.items())["_Color"]; return np.array([q[k] for k in "rgb"])
unit = lambda a: a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-12)
lin = lambda c: np.where(c <= .04045, c / 12.92, ((np.maximum(c, 0) + .055) / 1.055) ** 2.4)
gam = lambda c: np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - .055)
def shine(l, p, n):
    """strength of point light l at points p with normals n; the same formula as runtime/raster.cpp"""
    d = l.pos - p; r2 = (d * d).sum(-1); x = r2 / l.range ** 2; a = np.where(x < 1, 1 / (1 + 25 * x) * np.minimum(1, (1 - np.sqrt(np.minimum(x, 1))) * 5), 0); return a * np.maximum((unit(n) * d).sum(-1) / np.sqrt(np.maximum(r2, 1e-12)), 0)
bulb = next(l for l in S.light if l.name == "Submarine/MainLight"); steady = [l for l in S.light if l.on and l.type == 2 and l.mask & 1 and l is not bulb and not l.name.startswith("Fire")]
def light(p, n, up=0): p = p + (0, up, 0); return shine(bulb, p, n), sum(shine(l, p, n)[..., None] * l.col * l.power for l in steady)
EYE = np.array((70.7, -9.61, -123.6))      # from where the light on dull surfaces is taken; it hardly depends on it
def dull(l, p, n):
    """Unity's Standard material without gloss (runtime/raster.cpp has the whole formula): what comes on top of the plain light, as a factor for it, and the grey veil of its highlight"""
    n = unit(n); d = unit(l.pos - p); v = unit(EYE - p); k = np.clip((n * d).sum(-1), 1e-4, 1); nv = abs((n * v).sum(-1)); lh = np.clip((d * unit(d + v)).sum(-1), 0, 1); f = 2 * lh ** 2 - .5
    return (1 + f * (1 - k) ** 5) * (1 + f * (1 - nv) ** 5), np.sqrt(np.maximum(.5 / (k + nv + 1e-5), 1e-4)) * (.2209163 + .7790837 * (1 - lh) ** 5)
fires = [next(l for l in S.light if l.name == ("Fire" if i == 0 else f"Fire ({i})") + "/Point Light") for i in range(10)]
# corner shading: a factor for the finished colour, as the mean of what the game shows from everywhere one can stand (tools/shade.cpp)
shadeAt = native.shadeAt
def shadeOf(p, n, t):
    """for the corners of a mesh; one that is never seen (behind a pipe) gets the mean of its neighbours"""
    s, ok = shadeAt(p, n); _, spot = np.unique(np.round(p, 6), axis=0, return_inverse=True); spot = spot.ravel(); e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); e = np.concatenate([e, e[:, ::-1]])
    if not ok.any(): return np.ones(len(p))
    for _ in range(60):
        if ok.all(): break
        add = np.zeros(spot.max() + 1); k = add.copy(); g = ok[e[:, 0]]; np.add.at(add, spot[e[g, 1]], s[e[g, 0]]); np.add.at(k, spot[e[g, 1]], 1); new = ~ok & (k[spot] > 0)
        if not new.any(): break
        s[new] = (add / np.maximum(k, 1))[spot[new]]; ok = ok | new
    return s
def ball(rings=6, sides=10):
    v = [(np.sin(np.pi * r / rings) * np.cos(2 * np.pi * s / sides) * .5, np.cos(np.pi * r / rings) * .5, np.sin(np.pi * r / rings) * np.sin(2 * np.pi * s / sides) * .5) for r in range(rings + 1) for s in range(sides + 1)]; t = []
    for r in range(rings):
        for s in range(sides): a = r * (sides + 1) + s; b = a + sides + 1; t += ([[a, a + 1, b + 1]] if r else []) + ([[a, b + 1, b]] if r < rings - 1 else [])
    v = np.array(v); t = np.array(t); c = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); f = (c * v[t].mean(1)).sum(1) < 0; t[f] = t[f][:, ::-1]; return v, unit(v), np.zeros((len(v), 2)), np.ones((len(v), 3)), t

def weld(p):
    """corners less than half a millimetre apart become one place, or rounding would open cracks between faces"""
    p = p.copy(); done = np.zeros(len(p), bool)
    for i in range(len(p)):
        if not done[i]: near = ~done & (abs(p - p[i]).max(1) < 5e-4); p[near] = p[i]; done |= near
    return p
def cut(p, n, uv, col, t, grey, limit, up=0, corners=True):
    """halves triangles across their longest edge until light changes evenly in them. An edge is always cut for everybody who shares it, so there are no cracks"""
    look = lambda q, m, s: (s * np.maximum((lambda s, r: (s[..., None] * bulb.col * bulb.power + r).max(-1))(*light(q, m, up)), 0) * grey) ** CONTRAST
    inside = [(.5, .5, 0), (0, .5, .5), (.5, 0, .5), (1 / 3, 1 / 3, 1 / 3), (.75, .25, 0), (.25, .75, 0), (0, .75, .25), (0, .25, .75), (.25, 0, .75), (.75, 0, .25), (.6, .2, .2), (.2, .6, .2), (.2, .2, .6)]
    for _ in range(40):
        S_ = shadeOf(p, n, t) if corners else np.ones(len(p)); A = look(p, n, S_); size = np.stack([np.linalg.norm(p[t[:, k]] - p[t[:, (k + 1) % 3]], axis=1) for k in range(3)]); err = np.zeros(len(t))
        
        for w in inside:
            q, m = (sum(x[t[:, k]] * w[k] for k in range(3)) for x in (p, n)); s = sum(S_[t[:, k]] * w[k] for k in range(3))
            if corners: s1, ok = shadeAt(q, m); s = np.where(ok, s1, s)
            err = np.maximum(err, abs(look(q, m, s) - sum(A[t[:, k]] * w[k] for k in range(3))))
        bad = ((err > limit) & (size.max(0) > .06)) | (size.max(0) > 1)
        if not bad.any(): break
        _, spot = np.unique(np.round(p, 6), axis=0, return_inverse=True); spot = spot.ravel(); e = np.sort(np.stack([np.stack([spot[t[:, k]], spot[t[:, (k + 1) % 3]]], 1) for k in range(3)]).reshape(-1, 2), 1); u, same = np.unique(e, axis=0, return_inverse=True); same = same.reshape(3, -1)
        rank = np.round(size, 5) + same * 1e-9; far = same[rank.argmax(0), np.arange(len(t))]; mark = np.zeros(len(u), bool); mark[far[bad]] = True      # equal lengths: neighbours still choose the same edge
        while True:
            more = mark[same].any(0) & ~mark[far]
            if not more.any(): break
            mark[far[more]] = True
        out = []; new = {}; add = [[], []]; at = len(p)
        def mid(a, b):
            k = (a, b) if a < b else (b, a)
            if k not in new: new[k] = at + len(new); add[0].append(k[0]); add[1].append(k[1])
            return new[k]
        for q in range(len(t)):
            x, y, z = t[q]; m = mark[same[:, q]]
            if not m.any(): out.append((x, y, z)); continue
            k = int(rank[:, q].argmax()); x, y, z = t[q][[k, (k + 1) % 3, (k + 2) % 3]]; m = m[[k, (k + 1) % 3, (k + 2) % 3]]; h = mid(x, y)      # x-y is the longest edge
            if m[1]: g = mid(y, z); out += [(h, y, g), (h, g, z)]
            else: out.append((h, y, z))
            if m[2]: g = mid(z, x); out += [(x, h, g), (h, z, g)]
            else: out.append((x, h, z))
        a, b = add; h = lambda x: np.concatenate([x, (x[a] + x[b]) / 2]); p, uv, col = h(p), h(uv), h(col); n = np.concatenate([n, unit(n[a] + n[b])]); t = np.array(out)
    return p, n, uv, col, t

class Blob:
    def __init__(self): self.b = bytearray()
    def add(self, x):
        while len(self.b) % 64: self.b.append(0)
        at = len(self.b); self.b += x if isinstance(x, (bytes, bytearray)) else x.tobytes(); return at
def swizzle(a): h, w = a.shape; return a.reshape(h // 8, 8, w // 16, 16).transpose(0, 2, 1, 3).tobytes()
def grade(c): c = lin(c); c = .18 * (c / .18) ** CONTRAST; y = (c * (.2126, .7152, .0722)).sum(-1, keepdims=True); return np.clip(gam(np.maximum(y + (c - y) * COLOUR, 0)), 0, 1)

def pale(c): l = lin(c); y = (l * (.2126, .7152, .0722)).sum(-1, keepdims=True); return gam(np.maximum(y + (l - y) * COLOUR, 0))      # the grading takes colour out of light and texture alike

LIMIT = float(os.environ.get("LIMIT", .016))      # how much light may differ inside a triangle
def room():
    assert native.shadeOpen(W + "/data/MainScene.ilw", 300)
    T = Blob(); texs = []; texAt = {}
    def tex(i):
        if i not in texAt:
            t = S.tex[i]; px = np.array(t.px); im = Image.fromarray(px); uniq = len(np.unique(px.reshape(-1, 4), axis=0)); small = max(t.w, t.h) > 512
            if small: im = im.resize((min(t.w, 512), min(t.h, 512)), Image.LANCZOS)
            if (px[..., 3] < 255).any(): q = im.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE) if uniq > 256 else None
            else: q = im.convert("RGB").quantize(256, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE) if uniq > 256 else None
            flat = np.asarray(im).reshape(-1, 4)
            if q is None: pal, ix = np.unique(flat, axis=0, return_inverse=True); ix = ix.reshape(im.size[1], im.size[0]).astype("u1")
            else: ix = np.asarray(q); pal = np.array([flat[ix.ravel() == k].mean(0) if (ix == k).any() else (0, 0, 0, 255) for k in range(256)])
            pal = np.vstack([pal, np.zeros((256 - len(pal), 4))]) / 255; back = abs(pal[ix][..., :3] * 255 - np.asarray(im)[..., :3]).mean(); out = np.concatenate([grade(pal[:, :3]), pal[:, 3:]], 1); texAt[i] = len(texs)
            texs.append((im.size[0], im.size[1], T.add((out * 255 + .5).astype("u1")), T.add(swizzle(ix)), 1 if t.point else 0, 1 if t.clamp else 0, t.name)); print(f"  texture {t.name:22s} {im.size[0]}x{im.size[1]} colours {uniq:6d} mean error {back:.2f}")
        return texAt[i]
    mm = script("MaterialManager", "MaterialManagerScript"); swap = {m["asset"][:-4]: t["asset"][:-4] for m, t in zip(mm["MaterialsToChange"], mm["MarkiplierTextures"]) if m and t}; altAt = {}      # the cheat with other pictures
    veils = []; parts = []; before = 0; ox = script("OxygenIndicator", "OxIndicatorScript"); om = script("OutsideManager", "OutsideManagerScript"); g = om["AmbientTint"]["key0"]; glow = {"ExteriorColor": np.array([g[k] for k in "rgb"]), **{i["name"]: paint(m["asset"]) for i, m in zip(ox["Indicators"], ox["Mats"])}}; on = paint("ProximityIndicatorOn.mat"); arrow = None
    for d in S.draw:
        if not (d.on or d.name in EXTRA) or d.layer not in (0, 12) or d.name in HIDDEN: continue
        m = S.mesh[d.mesh]; M = d.m[:, :3]; C = np.linalg.inv(M).T; det = np.linalg.det(M); part = PARTS.get(d.name, 0); up = om["HatchClosedY"] - om["HatchOpenY"] if d.name == "WindowHatch" else 0      # the hatch gets the light of the place where it ends up
        if d.name == "PlaceholderArrow": arrow = np.append((M / np.linalg.norm(M, axis=0)).ravel(), d.m[:, 3])
        for k, mi in enumerate(d.mats):
            mat = S.mat[mi]
            if mat.kind in (4, 5, 6): continue
            at, cnt = m.subs[min(k, len(m.subs) - 1)]; t = m.idx[at:at + cnt].reshape(-1, 3).astype(int); before += len(t); v, col = m.v, m.v[:, 8:11]
            if m.name == "Sphere": P, N, UV, col, t = ball(); 
            else: P, N, UV = v[:, :3], v[:, 3:6], v[:, 6:8]
            use, inv = np.unique(t, return_inverse=True); t = inv.reshape(-1, 3); P, N, UV, col = (x[use].astype(float) for x in (P, N, UV, col)); P = weld(P @ M.T + d.m[:, 3]); N = unit(N @ C.T)
            if det < 0: t = t[:, ::-1]
            if mat.name != "ProBuilderDefault": col = np.ones_like(col)       # only that shader looks at the corners' colours
            UV = UV * mat.st[:2] + mat.st[2:]; base = 0 if mat.kind == 3 else STANDARD if mat.kind == 1 else 1; screen = d.name in ("CameraScreen", "RealtimeScreen"); tx = -1 if screen or mat.tex < 0 else tex(mat.tex); grey = base * mat.tint[:3].max() * (np.array(S.tex[mat.tex].px)[..., :3].mean() / 255 if tx >= 0 else 1)
            if mat.kind != 3 and grey > 0: P, N, UV, col, t = cut(P, N, UV, col, t, grey, LIMIT, up, d.name not in EXTRA)
            s = np.ones(len(P)) if d.name in EXTRA and d.name != "FireExtinguisher" else shadeOf(P, N, t); a, b = light(P, N, up)
            if mat.name == "TerminalScreenMat" or d.name == "CameraScreen":      # the glass of the two screens: its light moves with the player and is laid over it while playing (room.cpp, veil)
                c = np.unique(np.round(P, 5), axis=0); nn = unit(N[0]); o = c[(c[:, 0] + c[:, 1]).argmin()]; al = c[(c[:, 0] - c[:, 1]).argmax()] - o; hi = c[(c[:, 1] - c[:, 0]).argmax()] - o; assert abs(c - o - al - hi).sum(1).min() < 1e-3; gl = .476 if mat.name == "TerminalScreenMat" else 0; w_, h_ = (20, 14) if gl else (8, 8)
                g = np.array([o + al * x / w_ + hi * y / h_ for y in range(h_ + 1) for x in range(w_ + 1)]); tt = np.array([[y * (w_ + 1) + x + e for e in q] for y in range(h_) for x in range(w_) for q in ((0, 1, w_ + 1), (1, w_ + 2, w_ + 1))]); veils.append((*o, *al, *hi, *nn, gl, 0 if gl else .1, w_, h_, np.round(shadeOf(g, np.tile(nn, (len(g), 1)), tt).clip(0, 1) * 255).astype("u1").tobytes()))
            if mat.kind == 1 and tx >= 0:      # labels, note, porthole: the veil goes into their light, divided by the mean colour of their picture
                px = np.array(S.tex[mat.tex].px).reshape(-1, 4) / 255.; mean = np.maximum((px[:, :3] * px[:, 3:]).sum(0) / px[:, 3].sum() * mat.tint[:3] * base, .05); k, z = dull(bulb, P, N); r = a; a = a * k; extra = r[:, None] * z[:, None] / mean; b = np.zeros((len(P), 3))
                for l in steady: k, z = dull(l, P, N); q = shine(l, P, N); b = b + q[:, None] * l.col * l.power * (k[:, None] + z[:, None] / mean)
            else: extra = np.zeros((len(P), 3))
            a = a[:, None] + extra; a = a * s[:, None]; b = b * s[:, None]; parts.append([tx, mat, screen, P, UV, col, a, b, t, base, part, pale(glow.get(d.name, on)), np.stack([shine(l, P + (0, up, 0), N) for l in fires], 1) * (mat.kind != 3) * s[:, None], s])
    def alt(name):
        n = swap.get(name)
        if n is None: return -1
        if n not in altAt: altAt[n] = tex_file(n, texs, T, 0)
        return altAt[n]
    V = []; L = []; I = []; B = []; H = []; warm = max((p[12].max() for p in parts))      # warm: the strongest light of a fire anywhere, 255 in the file
    org = np.array([(l.min(0) + l.max(0)) / 2 for l in [np.concatenate([p[3] for p in parts])]])[0]; ext = max(abs(p[3] - org).max() for p in parts) * 1.0001
    for tx, mat, screen, P, UV, col, a, b, t, base, part, shine_, burn, s in sorted(parts, key=lambda p: (p[1].mode == 2, p[0], p[1].name)):
        full = (a * bulb.col * bulb.power + b) * base * mat.tint[:3] * col + mat.em * s[:, None]; hot = (full * GAIN > 1).any(1) & (tx >= 0); th = hot[t].any(1)      # brighter than the texture itself: the chip can double colours, at half the fineness
        for two in (0, 1):
            tt = t[th] if two else t[~th]
            if not len(tt): continue
            use, inv = np.unique(tt, return_inverse=True); tt = inv.reshape(-1, 3); p, uv = P[use], UV[use]; off = np.floor(uv.min(0)); sc = max((uv - off).max(), 1e-3); fixed = (mat.tint[:3] * s[use, None] if mat.kind == 3 else b[use] * base * mat.tint[:3] * col[use]) + mat.em * s[use, None]; var = (a[use] * bulb.col * base * mat.tint[:3] * col[use])
            v = np.zeros(len(use), dtype=[("uv", "<i2", 2), ("c", "<u4"), ("p", "<i2", 3), ("pad", "<i2")]); v["uv"] = np.round((uv - off) / sc * 32767); v["p"] = np.round((p - org) / ext * 32767); l = np.zeros((len(use), 6), "<u2"); l[:, :3] = np.clip(np.round(pale(var) * 4096), 0, 65535); l[:, 3:] = np.clip(np.round(pale(fixed) * 4096), 0, 65535)
            c = (p.min(0) + p.max(0)) / 2; B.append((tx, (1 if mat.mode == 2 else 2 if mat.mode == 1 else 0) | 4 * two | 8 * screen, sum(map(len, V)), len(v), sum(map(len, I)), tt.size, sc, off[0] / 1, off[1] / 1, mat.tint[3], *c, np.linalg.norm(p - c, axis=1).max(), part, *shine_, alt(mat.name) if tx >= 0 else -1)); V.append(v); L.append(l); h = np.zeros((len(use), 14), "u1"); h[:, :10] = np.round(burn[use] / warm * 255); h[:, 10:13] = np.clip(np.round(pale(fires[0].col * base * mat.tint[:3] * col[use]) * 128), 0, 255); H.append(h); I.append(tt.ravel().astype("<u2"))
    pt = [tex_file(n, texs, T) for n in ("SmokeParticleTex", "flame_01", "RainPartTex", "BubbleTexture", "WhiteSprite")]; w = next(d for d in S.draw if d.name == "RisingWater"); wm = S.mat[w.mats[0]]; wt = tex(wm.tex); f = dict(kv for x in U.load(W + "/game/Material/RisingWaterMat.mat")[0].data["m_SavedProperties"]["m_Floats"] for kv in x.items()); wave = [f[k] for k in ("_SpeedX", "_SpeedY", "_Scale", "_TileX", "_TileY")]
    col = walls(); F = Blob(); F.b = bytearray(256); n = [len(texs), sum(map(len, V)), sum(map(len, I)), len(B), len(col)]
    tp = F.add(T.b); of = [F.add(b"".join(struct.pack("<2i2I2i", w, h, p + tp, q + tp, a, c) for w, h, p, q, a, c, _ in texs)), F.add(np.concatenate(V)), F.add(np.concatenate(L)), F.add(np.concatenate(I)), F.add(b"".join(struct.pack("<6i8fi3fi", *x) for x in B)), F.add(col.astype("<f4"))]
    F.add(b""); at_fire = F.add(np.concatenate(H)); F.add(b""); lamps = F.add(b"".join(struct.pack("<7f", *l.pos, l.range, *(pale(l.col) * (1 if l is bulb else l.power))) for l in [bulb] + steady + fires)); assert len(veils) == 2; F.add(b""); sh = [F.add(v[-1]) for v in veils]; F.add(b""); at_veil = F.add(b"".join(struct.pack("<14f2iI", *v[:-1], o) for v, o in zip(veils, sh))); F.add(b""); F.b[:256] = (b"ILR2" + struct.pack("<5i6I", *n, *of) + struct.pack("<4f", *org, ext) + struct.pack("<2f", bulb.power, GAIN) + struct.pack("<I", len(F.b)) + struct.pack("<12f", *arrow) + struct.pack("<If5ii", at_fire, warm * fires[0].power, *pt, wt) + struct.pack("<3f", *pale(wm.tint[:3] * 2)) + struct.pack("<4f", w.m[0, 3] - 3.5, w.m[2, 3] - 3.5, 7, wm.st[0]) + struct.pack("<5f", *wave) + struct.pack("<3f", *next(d for d in S.draw if d.name == "MonsterModel").m[:, 3]) + struct.pack("<2I2i", at_veil, lamps, len(veils), 1 + len(steady) + len(fires))).ljust(256, b"\0"); assert {b[14] for b in B} == {0, *PARTS.values()}, {b[14] for b in B}; open(OUT + "/room.bin", "wb").write(F.b)
    print(f"room.bin {len(F.b) / 1024:.0f} KB: {len(texs)} textures, {len(B)} batches, {n[1]} corners, {n[2] // 3} triangles (before cutting {before}), {n[4]} wall triangles")

def tex_file(name, texs, T, clamp=1):
    """a particle's picture: its see-through parts count, so the 256 steps are spent on colour and alpha together"""
    im = Image.open(f"{W}/game/Texture2D/{name}.png").convert("RGBA"); im = im if clamp else im.transpose(Image.Transpose.FLIP_TOP_BOTTOM); im = im.resize((min(512, im.size[0]), min(512, im.size[1])), Image.LANCZOS) if max(im.size) > 512 else im; a = np.asarray(im); flat = a.reshape(-1, 4); pal, ix = np.unique(flat, axis=0, return_inverse=True)
    if len(pal) > 256: q = im.quantize(256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE); ix = np.asarray(q).ravel(); pal = np.array([flat[ix == k].mean(0) if (ix == k).any() else (0, 0, 0, 0) for k in range(256)])
    pal = np.vstack([pal, np.zeros((256 - len(pal), 4))]) / 255; texs.append((*im.size, T.add((np.concatenate([grade(pal[:, :3]), pal[:, 3:]], 1) * 255 + .5).astype("u1")), T.add(swizzle(ix.ravel().reshape(im.size[1], im.size[0]).astype("u1"))), 0, clamp, name)); print(f"  particle {name:21s} {im.size[0]}x{im.size[1]}"); return len(texs) - 1

def walls():
    """what the player bumps into, as triangles"""
    out = []; shape = {}; names = U.Project(W + "/game").files()
    for o in J:
        if not o["shown"] or o["layer"] != 0 or abs(o["pos"][0] - 70) > 12 or abs(o["pos"][2] + 123.5) > 12: continue
        M = np.array(o["matrix"]).reshape(3, 4)
        for c in o["comps"]:
            if not c.get("m_Enabled", 1) or c.get("m_IsTrigger"): continue
            if c["type"] == "BoxCollider":
                q, z = (np.array([c[k][a] for a in "xyz"]) for k in ("m_Center", "m_Size")); g = np.array([[x, y, w] for x in (-.5, .5) for y in (-.5, .5) for w in (-.5, .5)]) * z + q; f = np.array([[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])
            elif c["type"] == "MeshCollider" and c["m_Mesh"]:
                a = c["m_Mesh"]["asset"]
                if a not in shape: m = U.solid(W + "/game", a[9:]) if a.startswith("built-in") else U.mesh(names[a]); shape[a] = m.pos, np.concatenate(m.subs).reshape(-1, 3).astype(int)
                g, f = shape[a]
            else: continue
            out.append((g @ M[:, :3].T + M[:, 3])[f])
    t = np.concatenate(out); return t[np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) > 1e-9].reshape(-1, 9)

def photo():
    T = Blob(); texs = []; texAt = {}; meshes = []; meshAt = {}; draws = []; Y = np.array((.22, .707, .071));      # the weights of the grey filter, which works on the finished colours
    F = Blob(); F.b = bytearray(192)
    def tex(i, tint=(1, 1, 1)):
        key = i, tuple(np.round(tint, 3))
        if key not in texAt:
            t = S.tex[i]; g = (np.array(t.px)[..., :3] / 255 * tint * Y).sum(-1); a = np.array(t.px)[..., 3] / 255; lv = []
            while True:
                lv.append(np.stack([g, a]) if i == bark else g[None])
                if t.point or min(g.shape) <= 4: break
                h = lambda x: (x[::2, ::2] + x[1::2, ::2] + x[::2, 1::2] + x[1::2, 1::2]) / 4
                g, a = h(g), h(a)
            holes = i == bark and (np.array(t.px)[..., 3] < 255).any(); texAt[key] = len(texs); of = [F.add((x[0] * 255 + .5).astype("u1")) for x in lv]; texs.append((t.w, t.h, 1 if t.point else 0, len(lv), *(of + [0] * 10)[:10])); print(f"  grey texture {t.name:18s} {t.w}x{t.h} levels {len(lv)}{' HAS HOLES' if holes else ''}")
        return texAt[key]
    bark = next((m.tex for m in S.mat if m.name.startswith("Optimized Bark")), -1)
    def mesh(i):
        if i not in meshAt: m = S.mesh[i]; meshAt[i] = len(meshes); c = (m.v[:, :3].min(0) + m.v[:, :3].max(0)) / 2; meshes.append((len(m.v), len(m.idx), F.add(m.v[:, :8].astype("<f4")), F.add(m.idx.astype("<u2")), *c, np.linalg.norm(m.v[:, :3] - c, axis=1).max())); assert len(m.v) < 65536
        return meshAt[i]
    def look(mat): own = mat.tex >= 0; return (tex(mat.tex, mat.tint[:3]) if own else -1), (-STANDARD if mat.kind == 1 else 1) * (1 if own else float((np.array(mat.tint[:3]) * Y).sum())), mat.st
    mm = script("MaterialManager", "MaterialManagerScript"); swap = {m["asset"][:-4]: t["asset"] for m, t in zip(mm["MaterialsToChange"], mm["MarkiplierTextures"]) if m and t}; alt = {}      # the cheat with other pictures
    def other(mat, t):
        if t < 0 or mat.name not in swap or t in alt: return
        w, h, point, n = texs[t][:4]; im = np.asarray(Image.open(f"{W}/game/Texture2D/{swap[mat.name]}").convert("RGB").transpose(Image.Transpose.FLIP_TOP_BOTTOM).resize((w, h), Image.LANCZOS)) / 255; g = (im * mat.tint[:3] * Y).sum(-1); lv = [g]
        while len(lv) < n: x = lv[-1]; lv.append((x[::2, ::2] + x[1::2, ::2] + x[::2, 1::2] + x[1::2, 1::2]) / 4)
        alt[t] = len(texs); texs.append((w, h, point, n, *([F.add((x.clip(0, 1) * 255 + .5).astype("u1")) for x in lv] + [0] * 10)[:10])); print(f"  other picture for {mat.name}")
    gone = []
    for d in S.draw:
        if not d.on or d.layer != 9 or d.name in HIDDEN: continue
        m = S.mesh[d.mesh]
        for k, mi in enumerate(d.mats):
            mat = S.mat[mi]; at, cnt = m.subs[min(k, len(m.subs) - 1)]
            if mat.kind in (4, 5, 6): continue
            if d.name == "MonsterModel (1)": gone.append(len(draws))      # SetBasedOnNode: there until place 8 is photographed
            t, b, st = look(mat); other(mat, t); draws.append(struct.pack("<4i5f12f", mesh(d.mesh), t, at, cnt, b, *st, *d.m.ravel()))
    eye = next(d for d in S.draw if d.name == "MonsterEye"); mat = S.mat[eye.mats[0]]; home = next(c for c in S.cam if c.name == "SubCamera").m[:, 3]; em = eye.m.copy(); em[:, 3] -= home; t, b, st = look(mat); other(mat, t); eyeAt = len(draws); draws.append(struct.pack("<4i5f12f", mesh(eye.mesh), t, 0, len(S.mesh[eye.mesh].idx), b, *st, *em.ravel()))      # hangs on the camera: its place is relative to it, the last one
    G = S.ground; pr = G.protos[0]; t, b, st = look(S.mat[pr[1]]); tm = mesh(pr[0]); tree = G.trees; assert gone == list(range(gone[0], gone[0] + len(gone))); assert len(G.protos) == 1; CELL = 32
    cx, cz = (tree[:, 0] / CELL).astype(int), (tree[:, 2] / CELL).astype(int); n = 32; o = np.lexsort((cx, cz)); key = (cz * n + cx)[o]; first = np.searchsorted(key, np.arange(n * n + 1)).astype("<u4"); tt = np.zeros(len(tree), dtype=[("x", "<u2"), ("z", "<u2"), ("y", "<i2"), ("w", "u1"), ("h", "u1"), ("turn", "u1"), ("tone", "u1")]); q = tree[o]; print("  trees: size", q[:, 3:5].min(0), q[:, 3:5].max(0), "y", q[:, 1].min(), q[:, 1].max())
    tt["x"], tt["z"], tt["y"] = np.round(q[:, 0] * 64), np.round(q[:, 2] * 64), np.round(q[:, 1] * 128); tt["w"], tt["h"] = np.round(q[:, 3] * 100), np.round(q[:, 4] * 100); tt["turn"] = np.round(q[:, 5] / (2 * np.pi) * 256) % 256; tt["tone"] = np.round(q[:, 7] * 255)
    ck = next(l.cookie for l in S.light if l.name == "SubCamera/Spot Light"); c = Image.fromarray(np.array(S.tex[ck].px)[..., 3]).resize((128, 128), Image.BOX); border = Image.open(W + "/game/Texture2D/TV_Border.png").convert("RGB").resize((320, 180), Image.BILINEAR)
    lamp = next(l for l in S.light if l.name == "SubCamera/Spot Light"); gt = tex(G.tex)
    of = [F.add(b"".join(struct.pack("<4i10I", *x) for x in texs)), F.add(b"".join(struct.pack("<2i2I4f", *x) for x in meshes)), F.add(b"".join(draws)), F.add(G.h), F.add(tt), F.add(first), F.add(np.asarray(c)), F.add(np.asarray(border)[..., 0]), F.add(np.stack([curve(k) for k in ("red", "green", "blue")])), F.add(snow())]; F.add(b"")
    F.b[:192] = (b"ILP1" + struct.pack("<8i", len(texs), len(meshes), len(draws), G.res, gt, tm, t, len(tree)) + struct.pack("<10I", *of) + struct.pack("<8f", *G.pos, *G.scale, *G.tile) + struct.pack("<8f", b, *pr[2:5], lamp.power, lamp.range, lamp.angle, G.far) + struct.pack("<I3i", len(F.b), gone[0], len(gone), eyeAt) + struct.pack("<8i", *(sum(([a, b] for a, b in alt.items()), []) + [-1] * 8)[:8])).ljust(192, b"\0"); open(OUT + "/photo.bin", "wb").write(F.b)
    b3 = np.asarray(border).astype(int); print(f"photo.bin {len(F.b) / 1024:.0f} KB: {len(texs)} textures, {len(meshes)} meshes, {len(draws)} objects, {len(tree)} trees; TV border {b3.min()}..{b3.max()}, colour in it {abs(b3[..., 0] - b3[..., 2]).max()}")

def snow():
    """the aerial's noise: it depends only on the place in the picture, so every photo of the game has the same pattern"""
    u, v = np.meshgrid((np.arange(320) + .5) / 320, (179.5 - np.arange(180)) / 180); r = np.sin(u * 12.9898 + v * 78.233) * 43758.5; r -= np.floor(r); return np.clip((2 * r * (1 - .05 * np.sin(u * 320)) - 1 + 1.1) * 115 + .5, 0, 255).astype("u1")
def curve(which):
    """Unity's animation curve of the photo's colour correction, as 256 steps"""
    c = next(c for o in J if o["name"] == "SubCamera" for c in o["comps"] if c["type"] == "ColorCorrectionCurves")[which + "Channel"]["m_Curve"]; k = [(q["time"], q["value"], q["inSlope"], q["outSlope"]) for q in c]; x = np.arange(256) / 255; y = np.zeros(256) + k[0][1]
    for (a, p, _, m), (b, q, n, _) in zip(k, k[1:]): d = b - a; t = np.clip((x - a) / d, 0, 1); s = (x >= a); y[s] = ((2 * t ** 3 - 3 * t ** 2 + 1) * p + (t ** 3 - 2 * t ** 2 + t) * d * m + (3 * t ** 2 - 2 * t ** 3) * q + (t ** 3 - t ** 2) * d * n)[s]
    print("  curve", which, k); return (np.clip(y, 0, 1) * 255 + .5).astype("u1")
def main(): room(); photo()
if __name__ == "__main__": main()
