#!/usr/bin/env python3
"""check_data.py [port-work folder]: is the exported data complete and does it make sense? Ends with an error if not.
Also writes data/shots_photos.txt (the ten photo places) and, with --map file.png, the ground from above next to the game's own map."""
import json, os, re, struct, sys
import numpy as np
args = [a for a in sys.argv[1:]]; mp = args.pop(args.index("--map") + 1) if "--map" in args else None; args = [a for a in args if a != "--map"]
W = os.path.expanduser(args[0] if args else "~/port-work/ironlung"); D = W + "/data"; bad = 0
def ok(what, cond, more=""):
    global bad; bad += not cond; print("ok    " if cond else "FAILED", what, more)
C = json.load(open(D + "/counts.json"))["MainScene"]; S = json.load(open(D + "/MainScene.json"))["objects"]; by = {o["id"]: o for o in S}; named = {}
for o in S: named.setdefault(o["name"], o)
comp = lambda o, t: next((c for c in o["comps"] if c["type"] == t), None); having = lambda t: [(o, comp(o, t)) for o in S if comp(o, t)]
# 1. totals, first counted by a separate script straight from the scene's text (PLAN.md, section 2)
ok("submarine: 72 objects, 6547 triangles", C["shown"]["0"] == [72, 6547], C["shown"]["0"]); ok("outside: 93 objects, 13512 triangles", C["shown"]["9"] == [93, 13512], C["shown"]["9"])
ok("15303 trees, 513 x 513 heights", (C["trees"], C["heights"]) == (15303, 513)); ok("18 lights, 3 cameras, 56 sounds, 27 particle systems", (C["lights"], C["cameras"], C["components"]["AudioSource"], C["components"]["ParticleSystem"]) == (18, 3, 56, 27))
raw = [x[2] for x in json.load(open(W + "/game/scenes/MainScene.json", encoding="utf-8"))]; n = raw.count("GameObject"); ok("every object of the scene is in the .json", n == len(S), f"{len(S)} of {n}")
n = raw.count("MonoBehaviour"); m = sum(v for k, v in C["components"].items() if k not in "BoxCollider SphereCollider CapsuleCollider MeshCollider CharacterController Rigidbody AudioSource Light Camera ParticleSystem CanvasGroup Animator".split()); ok("every script too", n == m, f"{m} of {n}")
# 2. the packed file: read again here, with nothing shared with the writer
b = open(D + "/MainScene.ilw", "rb").read(); at = 4
def rd(f):
    global at; v = struct.unpack_from("<" + f, b, at); at += struct.calcsize("<" + f); return v
nt, nm, nh, nd, nl, nc, g, nz = rd("8i"); wrong = []
for _ in range(nt): at += 32; w, h, *_r = rd("4i"); at += w * h * 4; wrong += ["texture"] * (w > 1024 or h > 1024)
for _ in range(nm): at += 32; k, t, e, mode = rd("4i"); at += 48; wrong += ["material"] * (t >= nt or e >= nt or not 0 <= k <= 6)
subs = []
for _ in range(nh):
    name = b[at:at + 32].split(b"\0")[0].decode(); at += 32; v, s, i = rd("3i"); a = np.frombuffer(b, "<f4", v * 12, at).reshape(v, 12); at += v * 48; at += s * 8; x = np.frombuffer(b, "<u4", i, at); at += i * 4; subs.append(s)
    wrong += [name] * bool(not np.isfinite(a).all() or (len(x) and x.max() >= v) or i % 3 != 0 or abs(a[:, :3]).max() > 1e4)
    l = np.linalg.norm(a[:, 3:6], axis=1); wrong += [name + " normals"] * bool(l.max() > 0 and (l.min() < .9 or l.max() > 1.1))
for _ in range(nd):
    at += 32; _g, mesh, layer, on, sh, k = rd("6i"); m = np.array(rd("12f")); mats = rd("%di" % k); wrong += ["draw"] * (not np.isfinite(m).all() or not 0 <= mesh < nh or any(not 0 <= q < nm for q in mats))
at += nl * (32 + 16 + 60) + nc * (32 + 8 + 48 + 28) + nz * 80; res, layer, tex, np_, ntr = rd("5i"); f = rd("9f"); H = np.frombuffer(b, "<i2", res * res, at).reshape(res, res); at += res * res * 2 + np_ * 20; T = np.frombuffer(b, "<f4", ntr * 8, at).reshape(-1, 8); at += ntr * 32
ok("packed file: all numbers, links and normals valid", not wrong, wrong[:6]); ok("packed file: nothing left over", at == len(b))
# 3. the game's rules against the ground: what must be true if places, axes and heights are right
pos, scale = f[:3], f[3:6]; sub = named["FakeSub"]["pos"]; Y = sub[1]; R = .5
def height(x, z):
    u, v = (x - pos[0]) / scale[0], (z - pos[2]) / scale[2]; i, k = min(int(u), res - 2), min(int(v), res - 2); u -= i; v -= k; h = H[k:k + 2, i:i + 2] / 32766 * scale[1]; return pos[1] + float((h[0, 0] * (1 - u) + h[0, 1] * u) * (1 - v) + (h[1, 0] * (1 - u) + h[1, 1] * u) * v)
free = lambda x, z: height(x, z) < Y - R; k = np.abs(T[:, 1] - [height(x + pos[0], z + pos[2]) - pos[1] for x, z in T[:, [0, 2]]]); ok("trees stand on the ground", np.median(k) < .1, f"median {np.median(k):.3f} m, {int((k > 1).sum())} more than 1 m off")
ok("the submarine starts in open water", free(sub[0], sub[2])); nodes = having("NodeScript"); ok("ten photo places", len(nodes) == 10)
blocked = [(o["name"], round(height(o["pos"][0], o["pos"][2]) - Y, 2)) for o, c in nodes if not free(o["pos"][0], o["pos"][2])]; ok("all in open water", not blocked, blocked)
tele = having("TeleportTriggerScript"); ok("both teleports end in open water", len(tele) == 2 and all(free(c["TeleportCoors"]["x"], c["TeleportCoors"]["y"]) for o, c in tele))
kinds = "CheckpointTriggerScript TeleportTriggerScript OxygenTriggerScript SteamTriggerScript FireTriggerScript RisingWaterTriggerScript ProxTriggerScript SoundTriggerScript MonsterEyeTriggerScript".split(); trig = [(o, t) for t in kinds for o, _ in having(t)]; miss = []
for o, t in trig:
    bx = comp(o, "BoxCollider"); m = np.array(o["matrix"]).reshape(3, 4)
    if not bx: miss.append((o["name"], "no box")); continue
    s, c = (np.array([bx[k][a] for a in "xyz"]) for k in ("m_Size", "m_Center")); ys = [float((m @ [*(c + s * [i, j, k]), 1])[1]) for i in (-.5, .5) for j in (-.5, .5) for k in (-.5, .5)]; q = m[:, :3] * s; path = [m @ [*(c + s * [u, 0, w]), 1] for u in np.linspace(-.5, .5, 41) for w in np.linspace(-.5, .5, 41)]
    if min(ys) > Y + R or max(ys) < Y - R: miss.append((o["name"], "wrong height"))
    elif not any(0 < p[0] < 1000 and 0 < p[2] < 1000 and free(p[0], p[2]) for p in path): miss.append((o["name"], "inside rock"))
ok(f"all {len(trig)} triggers can be reached at the submarine's depth", len(trig) == 31 and not miss, miss)
ref = lambda v: [v] if isinstance(v, dict) and "ref" in v else [y for x in (v.values() if isinstance(v, dict) else v if isinstance(v, list) else []) for y in ref(x)]
lost = [(o["name"], c["type"]) for o in S for c in o["comps"] for r in ref({k: v for k, v in c.items()}) if r["name"] is None]; ok("no setting points at a missing object", not lost, lost[:5]); ent = comp(named["TerminalCanvas"], "TerminalScript")["Entries"]; ok("15 terminal entries with their words", len(ent) == 15 and all(e["EntryText"] and e["Queries"] for e in ent))
with open(D + "/shots_photos.txt", "w") as s:
    for o, c in sorted(nodes, key=lambda x: x[0]["name"]): s.write("photo_%s photo %g %g %g %g 5 60 normal 512 512\n" % (re.sub(r"\D", "", o["name"]) or "0", o["pos"][0], Y, o["pos"][2], c["PictureAngle"]))
if mp:
    from PIL import Image, ImageDraw
    N = 700; a = np.array([[height(x, z) < Y - R for x in np.linspace(1, 999, N)] for z in np.linspace(999, 1, N)]); im = Image.new("RGB", (N * 2 + 10, N)); im.paste(Image.fromarray((a * 160).astype("u1")), (0, 0)); m = Image.open(W + "/game/Texture2D/MapTex.png").convert("RGB").resize((N, N)); im.paste(m, (N + 10, 0)); d = ImageDraw.Draw(im)
    for off in (0, N + 10):
        for o, c in nodes: x, y = off + o["pos"][0] * N / 1000, N - o["pos"][2] * N / 1000; d.ellipse([x - 5, y - 5, x + 5, y + 5], outline=(255, 0, 0), width=2)
        for o, t in trig: x, y = off + o["pos"][0] * N / 1000, N - o["pos"][2] * N / 1000; d.rectangle([x - 2, y - 2, x + 2, y + 2], fill=(0, 200, 255))
        x, y = off + sub[0] * N / 1000, N - sub[2] * N / 1000; d.ellipse([x - 5, y - 5, x + 5, y + 5], fill=(0, 255, 0))
    im.save(mp)
print("%d problems" % bad); sys.exit(1 if bad else 0)
