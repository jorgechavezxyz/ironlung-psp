#!/usr/bin/env python3
"""pack_dive.py [port-work folder]: data/MainScene.json -> data/psp/dive.bin: the rules' numbers, places, triggers, things to bump into, buttons, letters, map and briefing
(layout: runtime/packed.h). Every number comes from the scene file; nothing is typed in by hand."""
import json, os, re, struct, sys
import numpy as np
from PIL import Image, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import native, unity as U
W = os.path.abspath(os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else "~/port-work/ironlung")); OUT = W + "/data/psp"; os.makedirs(OUT, exist_ok=True); A = W + "/game"
J = json.load(open(W + "/data/MainScene.json", encoding="utf-8"))["objects"]; by = {o["id"]: o for o in J}; P = U.Project(A); files = P.files()
xyz = lambda v: np.array([v["x"], v["y"], v["z"]], float); mat = lambda o: np.array(o["matrix"], float).reshape(3, 4)
def obj(name): r = [o for o in J if o["name"] == name]; assert len(r) == 1, (name, len(r)); return r[0]
TEXT = "TextMeshPro", "TextMeshProUGUI"
def comp(o, t): return next(c for c in (obj(o) if isinstance(o, str) else o)["comps"] if c["type"] in (t if isinstance(t, tuple) else (t,)))
class Blob:
    def __init__(self, head): self.b = bytearray(head)
    def add(self, x):
        while len(self.b) % 64: self.b.append(0)
        at = len(self.b); self.b += x if isinstance(x, (bytes, bytearray)) else np.asarray(x).tobytes(); return at
def swizzle(a): h, w = a.shape; return a.reshape(h // 8, 8, w // 16, 16).transpose(0, 2, 1, 3).tobytes()

# ---- places, triggers, solids
nodes = sorted((o for o in J if o["tag"] == "NodeTag"), key=lambda o: int("".join(filter(str.isdigit, o["name"])) or 0)); number = {o["name"]: i for i, o in enumerate(nodes)}
rule = {}                                                              # objects that exist only after (or only before) a photo
for o in J:
    for c in o["comps"]:
        if c["type"] == "SetBasedOnNode": rule[c["Object"]["name"]] = (number[c["Node"]["name"]], c["Reverse"])
SOUND = {n: i for i, (a, s, n) in enumerate(re.findall(r'X\((\w+), (\w), "([^"]+)"\)', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../runtime/sound.h"), encoding="utf-8").read())) if s in "MR"}      # the sounds' numbers in the program
KINDS = {"CheckpointTriggerScript": 0, "TeleportTriggerScript": 1, "OxygenTriggerScript": 2, "SteamTriggerScript": 3, "ProxTriggerScript": 4, "SoundTriggerScript": 5, "FireTriggerScript": 6, "RisingWaterTriggerScript": 7, "MonsterEyeTriggerScript": 8}
def box(o, c):
    M = mat(o); ax = M[:, :3]; ln = np.linalg.norm(ax, axis=0); return M @ np.append(xyz(c["m_Center"]), 1), (ax / ln).T, ln * xyz(c["m_Size"]) / 2
zones = []; zoneNames = []
for o in sorted((o for o in J if o["layer"] == 10), key=lambda o: o["name"]):
    s = next(c for c in o["comps"] if c["type"] in KINDS); c, ax, h = box(o, comp(o, "BoxCollider")); k = KINDS[s["type"]]; arg = (s["TeleportCoors"]["x"], s["TeleportCoors"]["y"], 0) if k == 1 else (s["MySteam"], 0, 0) if k == 3 else (s["Sensor"], s["ProxTime"], SOUND[s["Sound"]["name"]]) if k == 4 else (SOUND[s["MySound"]["name"]], 0, 0) if k == 5 else (0, 0, 0); assert comp(o, "BoxCollider")["m_IsTrigger"]
    n, rev = rule.get(o["name"], (-1, 0)); assert not rev; zones.append(struct.pack("<2i18f", k, n, *c, *ax.ravel(), *h, *arg)); zoneNames.append(o["name"])
solids = []
def tris(o, c):
    if c["type"] == "BoxCollider":
        z = xyz(c["m_Size"]); g = np.array([[x, y, w] for x in (-.5, .5) for y in (-.5, .5) for w in (-.5, .5)]) * z; f = np.array([[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])
        t = g[f]; out = (np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]) * t.mean(1)).sum(1) < 0; t[out] = t[out][:, ::-1]; t = t + xyz(c["m_Center"])
    else:
        a = c["m_Mesh"]["asset"]; m = U.solid(A, a[9:]) if a.startswith("built-in") else U.mesh(files[a]); t = m.pos[np.concatenate(m.subs).reshape(-1, 3).astype(int)]
    M = mat(o); t = t @ M[:, :3].T + M[:, 3]
    if np.linalg.det(M[:, :3]) < 0: t = t[:, ::-1]
    return t[np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) > 1e-9]
start = np.array(obj("FakeSub")["pos"]); REACH = 1.0
for o in J:
    if o["layer"] != 9 or not o["shown"]: continue
    for c in o["comps"]:
        if "Collider" not in c["type"] or not c.get("m_Enabled", 1) or c.get("m_IsTrigger"): continue
        if c["type"] == "BoxCollider":
            p, ax, h = box(o, c); up = (abs(ax[:, 1]) * h).sum()
            if abs(p[1] - start[1]) < up + REACH: solids.append(struct.pack("<i15f", 0, *p, *ax.ravel(), *h))
        elif c["type"] == "CapsuleCollider":
            M = mat(o); s = np.linalg.norm(M[:, :3], axis=0); d = c["m_Direction"]; r = c["m_Radius"] * max(s[k] for k in range(3) if k != d); half = max(c["m_Height"] * s[d] / 2 - r, 0); p = M @ np.append(xyz(c["m_Center"]), 1); u = M[:, d] / s[d]
            if abs(p[1] - start[1]) < abs(u[1]) * half + r + REACH: solids.append(struct.pack("<i15f", 1, *(p - u * half), *(p + u * half), r, *[0] * 8))
        else:
            for t in tris(o, c):
                if t[:, 1].min() < start[1] + REACH and t[:, 1].max() > start[1] - REACH: solids.append(struct.pack("<i15f", 2, *t.ravel(), *[0] * 6))
# ---- what the player's look can land on. tag: 0 only in the way, else what is used
USE = {"SubForward": 1, "SubBackward": 2, "SubLeftTurn": 3, "SubRightTurn": 4, "CameraButtonTake": 5, "Terminal": 6, "Note": 7, "FireExtinguisherManager": 8}; rays = []; tags = []
for o in J:
    if not o["shown"] or o["layer"] not in (0, 12) or abs(o["pos"][0] - 70) > 12 or abs(o["pos"][2] + 123.5) > 12: continue
    for c in o["comps"]:
        if c["type"] in ("BoxCollider", "MeshCollider") and c.get("m_Enabled", 1) and not c.get("m_IsTrigger") and (c["type"] == "BoxCollider" or c["m_Mesh"]): t = tris(o, c); rays.append(t.reshape(-1, 9)); tags += [USE.get(o["name"], 0)] * len(t)
rays = np.concatenate(rays); assert {USE[n] for n in USE} == set(tags) - {0}; assert all((o["name"] in USE) for o in J if o["tag"] == "InteractiveObject" and o["shown"])
use = [np.concatenate([rays[np.array(tags) == k].reshape(-1, 3).min(0) + rays[np.array(tags) == k].reshape(-1, 3).max(0)]) / 2 for k in range(1, 9)]
# ---- numbers
sub, man, comp_, ev, out, dep, inter, look = comp("FakeSub", "SubController"), comp("NodeManager", "NodeManagerScript"), comp("MainComputer", "MainComputerController"), comp("PlayerEventManager", "PlayerEventScript"), comp("OutsideManager", "OutsideManagerScript"), comp("DepthMeterMesh", "DepthMeterScript"), comp("PlayerCamera", "InteractScript"), comp("PlayerCamera", "MyMouseLook")
fade, note = comp("FirstFade", "FadeInCanvasGroup"), comp("CheckpointPrompt", "FadeInCanvasGroup"); btn = comp("SubForward", "SubMovementButtonScript"); g = out["AmbientTint"]
numbers = [*start, 0, sub["AccelSpeed"], sub["MaxMoveSpeed"], sub["DirectionDecay"], sub["RotateAccelSpeed"], sub["MaxRotSpeed"], sub["RotationDecay"], sub["ProximityMaxDistance"], sub["DeadWaitTime"], comp("FakeSub", "SphereCollider")["m_Radius"], man["PositionError"], man["AngleError"], comp_["PictureDelay"], inter["InteractDistance"], ev["FirstPauseSpeed"], ev["DepthIndicatorSpeed"], out["LerpSpeed"], out["HatchCloseSpeed"], look["RumbleDecrease"],
           fade["InitialPause"], fade["FadeSpeed"], note["InitialPause"], note["FadeSpeed"], btn["PressedY"] - obj("VisualButtonForward")["pos"][1], out["HatchOpenY"] - out["HatchClosedY"], (dep["Positions"]["y"] - dep["Positions"]["x"]) * obj("DepthMeterMesh")["local"][1][1], *(g["key0"][k] for k in "rgb")]
NAMES = "startX startY startZ startYaw accel maxSpeed slow turnAccel maxTurn turnSlow sense deadWait radius nearPlace nearAngle photoDelay reach pauseSpeed depthSpeed outsideSpeed hatchSpeed calm blackWait blackSpeed noteWait noteSpeed pressed hatchOpen depthWay skyR skyG skyB".split(); assert len(NAMES) == len(numbers)

# ---- fires, water, creature, ending
def ref(r): return by[next(o["id"] for o in J for c in o["comps"] if c["id"] == r["ref"])] if r["ref"] not in by else by[r["ref"]]
fm = comp("FireManager", "FireManagerScript"); fires = [ref(f) for f in fm["Fires"]]; burns = [next(o for o in J if o["parent"] == f["id"] and any(c["type"] == "FireDamagerScript" for c in o["comps"])) for f in fires]; dmg = [comp(b, "FireDamagerScript") for b in burns]; ball = [comp(b, "SphereCollider") for b in burns]; fb = [comp(f, "BoxCollider") for f in fires]
up = [mat(b)[:, 3] - mat(f)[:, 3] for b, f in zip(burns, fires)]; assert all(np.allclose(u, (0, u[1], 0), atol=1e-4) and abs(u[1] - up[0][1]) < 1e-4 for u in up) and len({(d["DamageTick"], d["MyDamage"]) for d in dmg}) == len({b["m_Radius"] for b in ball}) == 1; R3 = mat(fires[0])[:, :3]; assert all(np.allclose(mat(f)[:, :3], R3) and f_["m_Size"] == fb[0]["m_Size"] for f, f_ in zip(fires, fb))
rw, eyeBlock, pr, mt, mm, fc, tw = comp("RisingWater", "RisingWaterScript"), obj("FakeBlocker"), obj("ProxTriggerRight"), comp("MonsterModelTrigger", "MonsterModelTriggerScript"), comp("MonsterModel", "MonsterModelScript"), comp("FinalCanvas", "FinalCanvasScript"), comp("Void", "TwirlTrigger"); eff = obj("SubEffects"); wall = obj("MonsterBlocker"); wt = mat(wall); wm = U.mesh(files[comp(wall, "MeshCollider")["m_Mesh"]["asset"]]).pos @ wt[:, :3].T + wt[:, 3]
assert all(abs(abs(np.array(obj("ProxTrigger" + a)["pos"]) - eff["pos"]).max() - 2) < 1e-4 for a in ("Up", "Down", "Left", "Right")) and [z["MyGoal"] for o in J for z in o["comps"] if z["type"] == "RisingWaterTriggerScript"] == [0]
story = [*(v for f in fires for v in f["pos"]), up[0][1], ball[0]["m_Radius"], *(R3 @ xyz(fb[0]["m_Center"])), *(abs(R3 @ xyz(fb[0]["m_Size"])) / 2), fm["GrowFireSpeed"], fm["ExtinguishSpeed"], dmg[0]["DamageTick"], dmg[0]["MyDamage"], comp("Player", "PlayerHealthScript")["CurrentHealth"], comp("PlayerDamageImage", "FadeInCanvasGroup")["FadeSpeed"], obj("RisingWater")["pos"][1], *rw["Goals"], rw["MoveSpeed"],
         eyeBlock["pos"][0] - eff["pos"][0] - .5, 1.5, mt["AttackDelayTimer"], mt["FinalWaitTime"], obj("MonsterModel")["pos"][0], mm["MoveSpeed"], wm[:, 0].max() + .5, *fc["Times"], *fc["FadeTimes"], *obj("Void")["pos"], tw["MaxRange"], tw["MaxTwirl"]]

# ---- letters, from the game's own distance-field fonts
class Font:
    def __init__(self, name):
        d = U.load(f"{A}/MonoBehaviour/{name}.asset")[0].data; f = d["m_FaceInfo"]; self.size, self.asc, self.line, self.bold = f["m_PointSize"], f["m_AscentLine"], f["m_LineHeight"], d["boldSpacing"]; gl = {q["m_Index"]: q for q in d["m_GlyphTable"]}; self.g = {q["m_Unicode"]: gl[q["m_GlyphIndex"]] for q in d["m_CharacterTable"]}
        at = Image.open(P.path(d["m_AtlasTextures"][0])); self.px = np.asarray(at)[::-1, :, 3].astype(float) / 255; self.pad = d["m_AtlasPadding"]
    def sample(self, u, v): h, w = self.px.shape; u = np.clip(u - .5, 0, w - 1.001); v = np.clip(v - .5, 0, h - 1.001); a, b = u.astype(int), v.astype(int); x, y = u - a, v - b; q = self.px; return (q[b, a] * (1 - x) + q[b, a + 1] * x) * (1 - y) + (q[b + 1, a] * (1 - x) + q[b + 1, a + 1] * x) * y
    def glyph(self, c, s, bold, dx=0., dy=0.):
        """coverage picture of a letter at s pixels per font unit: rows from the top, and where its corner lies from the pen on the base line"""
        q = self.g[ord(c)]; m, r = q["m_Metrics"], q["m_GlyphRect"]
        if not r["m_Width"]: return None
        L, T = m["m_HorizontalBearingX"] * s + dx, m["m_HorizontalBearingY"] * s + dy; x0, x1, y0, y1 = int(np.floor(L - 1)), int(np.ceil(L + m["m_Width"] * s + 1)), int(np.floor(T - m["m_Height"] * s - 1)), int(np.ceil(T + 1)); S = 8
        X, Y = np.meshgrid(x0 + (np.arange((x1 - x0) * S) + .5) / S, y1 - (np.arange((y1 - y0) * S) + .5) / S); u, v = r["m_X"] + (X - L) / s, r["m_Y"] + r["m_Height"] - (T - Y) / s; k = self.pad; ok = (u > r["m_X"] - k) & (u < r["m_X"] + r["m_Width"] + k) & (v > r["m_Y"] - k) & (v < r["m_Y"] + r["m_Height"] + k)
        d = np.where(ok, self.sample(u, v), 0) - (.5 - (.75 / 4 * .9 / 2 if bold else 0)); a = np.clip(d * 2 * (k + 1) * s * S + .5, 0, 1); return a.reshape(y1 - y0, S, x1 - x0, S).mean((1, 3)), x0, y1
    def step(self, c, s, bold, space): return self.g[ord(c)]["m_Metrics"]["m_HorizontalAdvance"] * s + ((self.bold if bold else 0) + space) * s * self.size * .01
small = lambda c: (c.upper(), .8) if c.islower() else (c, 1.)            # the game writes in small capitals
pet, seg, plain = Font("smoothpet SDF"), Font("7segments SDF"), Font("LiberationSans SDF")      # the console font has no dot: Unity takes it from its standard font
class Sheet:
    def __init__(self, w, h): self.a = np.zeros((h, w)); self.x = self.y = self.row = 0
    def put(self, p):
        h, w = p.shape
        if self.x + w + 1 > self.a.shape[1]: self.x = 0; self.y += self.row + 1; self.row = 0
        assert self.y + h <= self.a.shape[0], "sheet full"; self.a[self.y:self.y + h, self.x:self.x + w] = p; r = self.x, self.y; self.x += w + 1; self.row = max(self.row, h); return r
sheet = Sheet(256, 128); glyphs = np.zeros((2, 128), dtype=[("u", "<i2"), ("v", "<i2"), ("w", "<i2"), ("h", "<i2"), ("x", "<i2"), ("y", "<i2"), ("step", "<f4")]); SIZES = (13., 10.)
for f, px in enumerate(SIZES):
    for k in range(32, 127):
        c, q = small(chr(k)); s = px / pet.size * q; r = pet.glyph(c, s, f == 0); st = pet.step(c, s, f == 0, -4)
        if r is None: glyphs[f, k] = (0, 0, 0, 0, 0, 0, st); continue
        u, v = sheet.put(r[0]); glyphs[f, k] = (u, v, r[0].shape[1], r[0].shape[0], r[1], -r[2], st)
def sprite(slot, name, size): im = Image.open(f"{A}/Texture2D/{name}.png").split()[3].resize((size, size), Image.BOX if size < 16 else Image.NEAREST); u, v = sheet.put(np.asarray(im) / 255); glyphs[0, slot] = (u, v, size, size, -(size // 2), -(size // 2), 0)
for k, a in enumerate((("Crosshair9", 9), ("Crosshair9", 13), ("NodeCheckTex", 9), ("NodeCheckTex", 15), ("JoystickCrosshair", 15), ("CursorTex", 6), ("CursorTex", 3))): sprite(1 + k, *a)
# console digits: one line of digits, with smaller copies for when they are far away
DIG = "0123456789.-"; CAP = 32; cell = 32; s = CAP / seg.asc; strip = np.zeros((64, 512)); digit = []; w3 = comp("xCoor", TEXT)["m_fontSize"] / seg.size * .1
for i, c in enumerate(DIG):
    f = seg if ord(c) in seg.g else plain; e = seg.size / f.size; a, x0, top = f.glyph(c, s * e, False); base = 48; strip[base - top:base - top + a.shape[0], i * 40 + 8 + x0:i * 40 + 8 + x0 + a.shape[1]] = a; digit.append(f.g[ord(c)]["m_Metrics"]["m_HorizontalAdvance"] * e)
lv = [strip]
while len(lv) < 3: b = lv[-1]; lv.append((b[::2, ::2] + b[1::2, ::2] + b[::2, 1::2] + b[1::2, 1::2]) / 4)
def line(name):
    """a number on the console: where its base line starts, the directions along and up, how it is lined up. In the game they lie 0.1 mm above their boxes, too little for the PSP's 16 bit corners and depth: 3 mm more"""
    o = obj(name); r = o["rect"]; M = mat(by[o["parent"]]); q = o["local"]; R = mat(o)[:, :3]; at = M @ np.array([r["AnchoredPosition"]["x"], r["AnchoredPosition"]["y"], q[0][2], 1]); t = comp(o, TEXT); k = t["m_fontSize"] / seg.size * .1; mid = t["m_HorizontalAlignment"] == 2; assert t["m_VerticalAlignment"] == 256 and t["m_fontAsset"]["asset"].startswith("7seg")
    p = at + R[:, 1] * (r["SizeDelta"]["y"] / 2 - seg.asc * k) + (0 if mid else R[:, 0] * -r["SizeDelta"]["x"] / 2) + (0, .003, 0); return struct.pack("<10f", *p, *(R[:, 0] * k), *(R[:, 1] * k), mid)
lines = [line(n) for n in ("xCoor", "yCoor", "SubAngle")]

# ---- the briefing, laid out for 480 x 272
def write(im, font, text, x, y, px, width, space, lead, para, bold=True, middle=False):
    cur = x; s0 = px / font.size
    for part in text.replace("\r", "").split("\n"):
        if not part.strip(): y += para; continue
        row = ""; rows = []; wide = lambda t: sum(font.step(small(c)[0], s0 * small(c)[1], bold, space) for c in t)
        for word in part.split():
            if wide(row + " " + word) > width: rows.append(row); row = word
            else: row = (row + " " + word).strip()
        for r in rows + [row]:
            cur = x + (width - wide(r)) / 2 if middle else x
            for c in r:
                k, q = small(c); g_ = font.glyph(k, s0 * q, bold, cur % 1)
                if g_: a, ox, top = g_; px0 = int(cur // 1) + ox; im[y - top:y - top + a.shape[0], px0:px0 + a.shape[1]] = np.maximum(im[y - top:y - top + a.shape[0], px0:px0 + a.shape[1]], a)
                cur += font.step(k, s0 * q, bold, space)
            y += lead
    return y
brief = comp("BriefingText", TEXT); text = np.zeros((272, 480)); end = write(text, pet, brief["m_text"], 22, 27, 13., 436, brief["m_characterSpacing"] + 2, 16, 7); assert end < 272, end
col = np.array([brief["m_fontColor"][k] for k in "rgb"]); glass = next(c for c in obj("TextBack (1)")["comps"] if c.get("m_Sprite")); gc = np.array([glass["m_Color"][k] for k in "rgba"]); scr = np.asarray(Image.open(f"{A}/Texture2D/crtscreen.png").resize((480, 272), Image.BILINEAR)) / 255.
order = next(k for k in ("over",)); back = scr[..., :3] * gc[:3] * (scr[..., 3:] * gc[3]); page = back + (col - back) * text[..., None]
def paletted(rgb, name, clear=None):      # clear: points that stay see-through
    im = Image.fromarray((np.clip(rgb, 0, 1) * 255 + .5).astype("u1")); q = im.quantize(256 if clear is None else 255, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE); p = np.zeros((256, 4), "u1"); r = np.array(q.getpalette()).reshape(-1, 3); p[:len(r), :3] = r; p[:, 3] = 255; ix = np.array(q); print(f"  picture {name}: {ix.shape[1]} x {ix.shape[0]}, mean error {abs(p[ix][..., :3].astype(int) - np.asarray(im)).mean():.2f}")
    if clear is not None: ix[clear] = 255; p[255] = 0
    return p, ix
map_ = Image.open(f"{A}/Texture2D/MapTex.png").convert("RGB"); pics = [paletted(np.pad(page, ((0, 0), (0, 0), (0, 0))), "briefing"), paletted(np.asarray(map_.resize((272, 272), Image.LANCZOS)) / 255, "map"), paletted(np.asarray(map_.resize((512, 512), Image.LANCZOS)) / 255, "map, large")]

# ---- file
F = Blob(512); nodeRows = b"".join(struct.pack("<3f", o["pos"][0], o["pos"][2], comp(o, "NodeScript")["PictureAngle"]) for o in nodes); hide = rule["MonsterModel (1)"]; assert hide[1] == 1
def pic(p, ix): h, w = ix.shape; h8 = (h + 7) // 8 * 8; return struct.pack("<2i2I", w, h, F.add(p), F.add(swizzle(np.pad(ix, ((0, h8 - h), (0, 0))).astype("u1"))))
packed = b"".join(pic(*x) for x in pics); lev = [F.add(swizzle((a * 255 + .5).astype("u1"))) for a in lv]
of = [F.add(nodeRows), F.add(b"".join(zones)), F.add(b"".join(solids)), F.add(rays.astype("<f4")), F.add(np.array(tags, "u1")), F.add(np.array(use, "<f4")), F.add(b"".join(lines)), F.add(glyphs), F.add(swizzle((sheet.a * 255 + .5).astype("u1"))), F.add(packed), F.add(np.array(digit, "<f4"))]; storyAt = F.add(np.array(story, "<f4")); F.add(b"")
head = b"ILD1" + struct.pack("<I", len(F.b)) + struct.pack("<6i", len(nodes), len(zones), len(solids), len(rays), len(use), hide[0]) + struct.pack("<11I", *of) + struct.pack("<3I", *lev) + struct.pack("<3f", s, seg.asc, w3) + struct.pack("<%df" % len(numbers), *numbers) + struct.pack("<I", storyAt); assert len(head) <= 512; F.b[:len(head)] = head
open(OUT + "/dive.bin", "wb").write(F.b); json.dump(dict(zones=zoneNames, nodes=[o["name"] for o in nodes], numbers=dict(zip(NAMES, map(float, numbers))), story=[round(float(v), 4) for v in story]), open(OUT + "/dive.json", "w", encoding="utf-8"), indent=1)
print(f"dive.bin {len(F.b) / 1024:.0f} KB: {len(nodes)} places, {len(zones)} triggers, {len(solids)} solids, {len(rays)} triangles to look at, briefing ends at line {end} of 272"); print("  " + ", ".join(f"{a} {b:g}" for a, b in zip(NAMES, numbers)))
if "--show" in sys.argv: S_ = sys.argv[-1]; Image.fromarray((page * 255).clip(0, 255).astype("u1")).save(S_ + "/brief.png"); Image.fromarray((sheet.a * 255).astype("u1")).save(S_ + "/sheet.png"); Image.fromarray((strip * 255).astype("u1")).save(S_ + "/digits.png")

# ---- the screens around the dive: screens.bin. Wording, pictures, colours and fonts all come from the scene files and scripts
SC = {n: json.load(open(f"{W}/data/{n}.json", encoding="utf-8"))["objects"] for n in ("Menu", "IntroScene")} | {"MainScene": J}
def texts(scene, parent, name=None):
    b = {o["id"]: o for o in SC[scene]}; return [c for o in SC[scene] for c in o["comps"] if isinstance(c.get("m_text"), str) and (b.get(o["parent"]) or {}).get("name") == parent and name in (None, o["name"])]
def one(*a): x = texts(*a); assert len(x) == 1, (a, len(x)); return x[0]
def tint(scene, name): return next(np.array([c["m_Color"][k] for k in "rgb"]) for o in SC[scene] if o["name"] == name for c in o["comps"] if c.get("m_Sprite") and c["m_Sprite"]["asset"])
def ink(c): return np.array([c["m_fontColor"][k] for k in "rgb"])
def image(name, w, h): return np.asarray(Image.open(f"{A}/Texture2D/{name}.png").convert("RGBA").resize((w, h), Image.LANCZOS)) / 255.
def over(page, im, x, y, col=1.):      # im with its middle at x, y
    h, w = im.shape[:2]; X, Y = int(round(x - w / 2)), int(round(y - h / 2)); a, b = max(0, -Y), max(0, -X); c, d = min(h, page.shape[0] - Y), min(w, page.shape[1] - X); q = im[a:c, b:d]; s = page[Y + a:Y + c, X + b:X + d]; s[:] = s + (q[..., :3] * col - s) * q[..., 3:]
def page_text(page, c, px, width, lead, para, y=None):
    m = np.zeros((900, 480)); n = write(m, pet, re.sub(r"<[^>]*>", "", c["m_text"]), (480 - width) / 2, 60, px, width, c["m_characterSpacing"] * .5, lead, para, middle=True); rows = np.nonzero(m.max(1) > 0)[0]; h = rows[-1] - rows[0] + 1; assert h <= 268, h; top = (272 - h) // 2 if y is None else y; k = np.zeros((272, 480)); k[top:top + h] = m[rows[0]:rows[-1] + 1]; page[:] = page + (ink(c) - page) * k[..., None]
backdrop = np.asarray(Image.fromarray(native.titlePicture(W + "/data/Menu.ilw", 960, 544)).resize((480, 272), Image.LANCZOS)) / 255.; scene_picture = lambda: backdrop
title = scene_picture().copy(); logo = image("Logo", 273, 103); lc = next(np.array([c["m_Color"][k] for k in "rgb"]) for o in SC["Menu"] if o["name"] == "Title" for c in o["comps"] if c.get("m_Sprite")); over(title, image("Logo", 273, 206), 98 + 40, 50, lc); by = next(c for o in SC["Menu"] if o["name"] == "Byline" for c in o["comps"] if isinstance(c.get("m_text"), str)); bm = np.zeros((272, 480)); write(bm, pet, re.sub(r"<[^>]*>", "", by["m_text"]).strip(), 300, 256, 11.5, 170, 1, 12, 0); title[:] = title + (ink(by) - title) * bm[..., None]
intro = image("IntroBackground", 480, 272)[..., :3] * tint("IntroScene", "Image"); page_text(intro, one("IntroScene", "Canvas", "Text (TMP)"), 12.5, 440, 15, 7, 12)
note = np.zeros((272, 480, 3)); hole = np.ones((272, 480), bool); hole[:, 130:351] = image("notebookpaperbg", 221, 272)[..., 3] < .5; over(note, image("notebookpaperbg", 221, 272), 240, 136, tint("MainScene", "NoteImage")); frame = scr[..., :3] * scr[..., 3:] * tint("MainScene", "Front")
last = np.zeros((272, 480, 3)); over(last, image("Logo", 354, 258), 240, 92); stars = image("StarsSprite", 480, 272); end_ = stars[..., :3] * stars[..., 3:] * tint("MainScene", "StarBack"); page_text(end_, one("MainScene", "StarBack", "EndText"), 11.5, 440, 14, 7)
shots = [paletted(x, n, hole if n == "note" else None) for x, n in ((title, "title"), (intro, "intro"), (note, "note"), (frame, "terminal"), (last, "last logo"), (end_, "end"))]
TX = json.load(open(A + "/texts.json", encoding="utf-8")); clean = lambda s: re.sub(r"<color=\"?red\"?>", "\x01", re.sub(r"</color>", "\x02", s)).replace("\r", "").encode("ascii", "replace").replace(b"?", b"'") if any(ord(c) > 127 for c in s) else re.sub(r"<color=\"?red\"?>", "\x01", re.sub(r"</color>", "\x02", s)).replace("\r", "").encode()
menuText = lambda n: one("Menu", n, "Text (TMP)")["m_text"]; label = lambda n: one("Menu", "SettingsCanvas", n)["m_text"]
T_ = [menuText("Start"), menuText("Load"), menuText("Settings"), menuText("Quit"), label("SensitivityLabel"), label("InvertLabel"), label("VolumeLabel"), label("FovLabel"), one("IntroScene", "Canvas", "ContinueText")["m_text"], one("MainScene", "FinalCanvas", "Text1")["m_text"], one("MainScene", "FinalCanvas", "Text2")["m_text"], one("MainScene", "MainCanvas", "CheckpointPrompt")["m_text"], one("MainScene", "ExitPromptBack", "Text (TMP)")["m_text"], TX["start"], TX["unknown"]]
ENT = next(c for o in J for c in o["comps"] if c["type"] == "TerminalScript")["Entries"]; cheat = [(k.split(">", 1)[1], v) for k, v in TX["cheats"]]; assert len(cheat) == 7 and len(ENT) == 15, (len(cheat), len(ENT))
tf = Font("TerminalFont"); ts = Sheet(256, 128); tg = np.zeros(128, dtype=glyphs.dtype); tpx = 11.
for k in range(32, 127):
    if k not in tf.g: continue
    q = tpx / tf.size; r = tf.glyph(chr(k), q, False); st = tf.step(chr(k), q, False, 4)
    if r is None: tg[k] = (0, 0, 0, 0, 0, 0, st); continue
    u, v = ts.put(r[0]); tg[k] = (u, v, r[0].shape[1], r[0].shape[0], r[1], -r[2], st)
F = Blob(128); words_ = bytearray()
def s_(x): at = len(words_); words_.extend((x if isinstance(x, bytes) else clean(x)) + b"\0"); return at
tab = [s_(x) for x in T_]; qs = []; ents = []
for e in ENT: ents += [s_(e["EntryText"]), len(qs), len(e["Queries"])]; qs += [s_(q.lower()) for q in e["Queries"]]
che = [s_(x) for c in cheat for x in c]; packed = b"".join(pic(*x) for x in shots); of = [F.add(packed), F.add(np.array(tab, "<u4")), F.add(np.array(ents, "<u4")), F.add(np.array(qs, "<u4")), F.add(np.array(che, "<u4")), F.add(bytes(words_)), F.add(tg), F.add(swizzle((ts.a * 255 + .5).astype("u1")))]; F.add(b"")
tcol = ink(one("MainScene", "mask", "TerminalText")); badge = [next(i for i, o in enumerate(nodes) if comp(o, "NodeScript").get("cheevotext") == n) for n in ("photo_skeleton", "photo_anomaly")]; wait = next(c for o in SC["IntroScene"] for c in o["comps"] if c["type"] == "IntroManager")["TimeUntilSceneChange"]; h = b"ILT1" + struct.pack("<I5i", len(F.b), len(shots), len(tab), len(ENT), len(qs), len(cheat)) + struct.pack("<8I", *of) + struct.pack("<3ff2i", *tcol, wait, *badge); F.b[:len(h)] = h; open(OUT + "/screens.bin", "wb").write(F.b)
print(f"screens.bin {len(F.b) / 1024:.0f} KB: {len(shots)} pictures, {len(tab)} labels, {len(ENT)} entries with {len(qs)} words, {len(cheat)} cheats; letters missing in the terminal: {''.join(sorted({chr(c) for c in words_ if c > 32} - {chr(k) for k in tf.g if k < 256}))!r}")
icon = scene_picture()[96:176, 60:204].copy() * .8; over(icon, image("Logo", 140, 102), 72, 40); Image.fromarray((icon.clip(0, 1) * 255).astype("u1")).save(OUT + "/icon.png"); Image.fromarray((scene_picture().clip(0, 1) * 255).astype("u1")).save(OUT + "/back.png")      # for the PSP's own menu
if "--show" in sys.argv:
    for n, x in zip(("title", "intro", "note", "terminal", "last", "end"), (title, intro, note, frame, last, end_)): Image.fromarray((x.clip(0, 1) * 255).astype("u1")).save(f"{S_}/s_{n}.png")
    Image.fromarray((ts.a * 255).astype("u1")).save(S_ + "/s_letters.png")
