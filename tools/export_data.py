#!/usr/bin/env python3
"""export_data.py <port-work folder>: turns what extract.py took out of the game (game/) into data/ for the viewer and the port.
data/<scene>.json   every object with its place in the world and all its settings: triggers, speeds, sounds, texts
data/<scene>.ilw    what is drawn: textures, materials, meshes, placed objects, lights, cameras, ground, trees (layout: runtime/world.h)
data/counts.json    totals, for tests/check_data.py"""
import collections, json, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unity as U

W = os.path.abspath(os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else "~/port-work/ironlung")); A = W + "/game"; OUT = W + "/data"; os.makedirs(OUT, exist_ok=True)
prj = U.Project(A)
SHAPES = {10202: "Cube", 10206: "Cylinder", 10207: "Sphere", 10208: "Capsule", 10209: "Plane", 10210: "Quad"}
# how a material is lit. 0 lit without highlights, 1 Unity's Standard, 2 old Diffuse, 3 not lit, 4 water, 5 text, 6 particles
KIND = {"My Shaders_GenericNoSpecular.shader": 0, "My Shaders_WaterShader.shader": 4, "OceanShader.shader": 4, "ProBuilder_Standard Vertex Color.shader": 1, "TextMeshPro_Distance Field.shader": 5, "TextMeshPro_Sprite.shader": 5, "Standard.shader": 1, "Hidden_Nature_Tree Creator Bark Optimized.shader": 2, "Unlit_Color.shader": 3, "Unlit_Texture.shader": 3, "Particles_Standard Unlit.shader": 6}
BUILTIN = {46: 1, 10303: 1, 7: 2, 10604: 2, 10755: 3, 10752: 3, 211: 6}
rgba = lambda c, d=(1, 1, 1, 1): [c.get(k, d[i]) for i, k in enumerate("rgba")] if c else list(d)
xyz = lambda v: [v["x"], v["y"], v["z"]]

class Tables:
    def __init__(self): self.tex, self.mat, self.mesh = [], [], []; self.at = {}; self.notes = collections.Counter()
    def texture(self, ref):
        p = prj.path(ref)
        if not p: return -1
        if p.endswith(".renderTexture"): return -2                     # the photo camera's live picture
        if p not in self.at: self.at[p] = len(self.tex); self.tex.append((os.path.basename(p)[:-4], Image.open(p).convert("RGBA"), *prj.flags[p]))
        return self.at[p]
    def material(self, ref):
        p = prj.path(ref); key = p or "builtin %s" % ref.get("fileID")
        if key in self.at: return self.at[key]
        self.at[key] = i = len(self.mat)
        if not p: self.notes["built-in material " + str(ref.get("fileID"))] += 1; self.mat.append(dict(name=key, kind=1, tex=-1, emTex=-1, tint=[1, 1, 1, 1], em=[0, 0, 0], st=[1, 1, 0, 0], mode=0, cut=.5)); return i
        d = U.load(p)[0].data; sh = d["m_Shader"]; s = d["m_SavedProperties"]; f = {}; c = {}; t = {}
        for src, dst in (("m_Floats", f), ("m_Colors", c), ("m_TexEnvs", t)):
            v = s.get(src) or {}
            for kv in ([v] if isinstance(v, dict) else v): dst.update(kv)
        sp = prj.path(sh); kind = KIND.get(os.path.basename(sp), 1) if sp else BUILTIN.get(sh["fileID"], 1)
        if (os.path.basename(sp) if sp else sh["fileID"]) not in (KIND if sp else BUILTIN): self.notes["unknown shader in " + d["m_Name"]] += 1
        kw = str(d.get("m_ShaderKeywords") or ""); own = kind == 0; te = t.get("_Main" if own else "_MainTex") or {}; sc, of = te.get("m_Scale") or {"x": 1, "y": 1}, te.get("m_Offset") or {"x": 0, "y": 0}
        glow = "_EMISSION" in kw; ti = self.texture(te.get("m_Texture")); et = (t.get("_EmissionMap") or {}).get("m_Texture")
        self.mat.append(dict(name=d["m_Name"], kind=kind, tex=ti, emTex=self.texture(et) if glow else -1, tint=rgba(c.get("_Tint" if own else "_Color")) if kind != 5 else rgba(c.get("_FaceColor")), em=rgba(c.get("_EmissionColor"))[:3] if glow and kind != 3 else [0, 0, 0],
                             st=[sc["x"], sc["y"], of["x"], of["y"]], mode=1 if "_ALPHATEST_ON" in kw else 2 if "_ALPHABLEND_ON" in kw else 0, cut=f.get("_Cutoff", .5)))
        if own and (t.get("_Large") or {}).get("m_Texture", {}).get("fileID") and f.get("_LargeScaleValue"): self.notes["second texture used by " + d["m_Name"]] += 1
        return i
    def getMesh(self, ref):
        own = ref.get("fileID") in SHAPES and not prj.path(ref); p = SHAPES[ref["fileID"]] if own else prj.path(ref)
        if not p: return -1
        if p not in self.at: self.at[p] = len(self.mesh); self.mesh.append(U.solid(A, p) if own else U.mesh(p))
        return self.at[p]

def clean(v, names):
    """settings for the .json: Unity's housekeeping left out, references as names"""
    if isinstance(v, dict):
        if "fileID" in v and set(v) <= {"fileID", "guid", "type"}:
            if not v["fileID"]: return None
            if str(v.get("guid", "")).startswith("0" * 16): return {"asset": "built-in " + str(SHAPES.get(v["fileID"], v["fileID"]))}
            if v.get("guid"): p = prj.path(v); return {"asset": os.path.basename(p) if p else "%s:%s" % (v["guid"][:8], v["fileID"])}
            return {"ref": v["fileID"], "name": names.get(v["fileID"])}
        return {k: clean(x, names) for k, x in v.items() if k not in SKIP}
    if isinstance(v, list): return [clean(x, names) for x in v]
    if isinstance(v, float) and v != v: return None
    return v
SKIP = {"m_ObjectHideFlags", "m_CorrespondingSourceObject", "m_PrefabInstance", "m_PrefabAsset", "m_GameObject", "m_EditorHideFlags", "m_EditorClassIdentifier", "serializedVersion", "m_Script", "m_StaticBatchInfo", "m_StaticBatchRoot"}
KEEP = {"MonoBehaviour", "BoxCollider", "SphereCollider", "CapsuleCollider", "MeshCollider", "CharacterController", "Rigidbody", "AudioSource", "Light", "Camera", "ParticleSystem", "CanvasGroup", "Animator"}

def export(scene):
    docs = U.load(f"{A}/scenes/{scene}.json"); by = {d.id: d for d in docs}; T = Tables(); go = {d.id: d.data for d in docs if d.type == "GameObject"}; tr = {}; names = {}
    for d in docs:
        g = d.data.get("m_GameObject"); names[d.id] = d.data["m_Name"] if d.type == "GameObject" else go[g["fileID"]]["m_Name"] if g and g["fileID"] in go else None
        if d.type in ("Transform", "RectTransform"): tr[d.data["m_GameObject"]["fileID"]] = d
    parent = {g: by[t.data["m_Father"]["fileID"]].data["m_GameObject"]["fileID"] if t.data["m_Father"]["fileID"] else 0 for g, t in tr.items()}; world = {}; act = {}
    def place(g):
        if g not in world: d = tr[g].data; m = U.trs(d["m_LocalPosition"], d["m_LocalRotation"], d["m_LocalScale"]); world[g] = place(parent[g]) @ m if parent[g] else m
        return world[g]
    def active(g):
        if g not in act: act[g] = bool(go[g]["m_IsActive"]) and (not parent[g] or active(parent[g]))
        return act[g]
    comp = collections.defaultdict(list)
    for d in docs:
        g = d.data.get("m_GameObject")
        if g and g["fileID"] in go: comp[g["fileID"]].append(d)
    objs = []; zones = []; draws = []; lights = []; cams = []; ground = None
    for g, d in go.items():
        m = place(g); o = dict(id=g, name=str(d["m_Name"]), layer=d["m_Layer"], tag=d["m_TagString"], active=d["m_IsActive"], shown=active(g), parent=parent[g], pos=[round(float(x), 6) for x in m[:3, 3]], local=[xyz(tr[g].data[k]) for k in ("m_LocalPosition", "m_LocalScale")] + [[tr[g].data["m_LocalRotation"][k] for k in "xyzw"]], matrix=[round(float(x), 6) for x in m[:3].ravel()], comps=[])
        if tr[g].type == "RectTransform": o["rect"] = {k[2:]: tr[g].data[k] for k in ("m_AnchorMin", "m_AnchorMax", "m_AnchoredPosition", "m_SizeDelta", "m_Pivot")}
        mf = mr = None
        for c in comp[g]:
            if c.type == "MeshFilter": mf = c.data
            elif c.type == "MeshRenderer": mr = c.data
            elif c.type == "Terrain": ground = (g, c.data)
            if c.type in KEEP:
                s = prj.path(c.data.get("m_Script")) if c.type == "MonoBehaviour" else None; o["comps"].append(dict(id=c.id, type=os.path.basename(s).rsplit(".", 1)[0] if s else c.type, **{k: v for k, v in clean(c.data, names).items() if k not in ("id", "type")}))
            if c.type == "Light": l = c.data; lights.append(dict(name=(names[parent[g]] + "/" if parent[g] else "") + o["name"], on=bool(l["m_Enabled"]) and active(g), type=l["m_Type"], pos=m[:3, 3], dir=m[:3, 2] / np.linalg.norm(m[:3, 2]), up=m[:3, 1] / np.linalg.norm(m[:3, 1]), col=rgba(l["m_Color"])[:3], power=l["m_Intensity"], range=l["m_Range"], angle=l["m_SpotAngle"], mask=l["m_CullingMask"]["m_Bits"], cookie=T.texture(l["m_Cookie"])))
            if c.type in ("BoxCollider", "SphereCollider") and c.data["m_IsTrigger"] and d["m_Layer"] == 10:
                k = np.eye(4); z = c.data["m_Size"] if c.type == "BoxCollider" else dict.fromkeys("xyz", 2 * c.data["m_Radius"]); k[:3, :3] = np.diag(xyz(z)); k[:3, 3] = xyz(c.data["m_Center"]); zones.append((o["name"], m @ k))
            if c.type == "Camera": l = c.data; cams.append(dict(name=o["name"], on=bool(l["m_Enabled"]) and active(g), m=m, fov=l["field of view"], near=l["near clip plane"], far=l["far clip plane"], mask=l["m_CullingMask"]["m_Bits"], bg=rgba(l["m_BackGroundColor"])))
        if mf and mr and mf["m_Mesh"] and mf["m_Mesh"].get("fileID"):
            k = T.getMesh(mf["m_Mesh"])
            if k < 0: T.notes["mesh not found for " + o["name"]] += 1
            else: draws.append(dict(name=o["name"], go=g, mesh=k, mats=[T.material(x) for x in mr["m_Materials"] if x and x.get("fileID")], layer=d["m_Layer"], on=bool(mr["m_Enabled"]), shown=active(g), m=m)); o["mesh"] = T.mesh[k].name
        objs.append(o)
    hills = None
    if ground and active(ground[0]):
        g, t = ground; td = U.load(prj.path(t["m_TerrainData"]))[0].data; h = td["m_Heightmap"]; res = h["m_Resolution"]; H = np.array(h["m_Heights"], "<i2"); assert len(H) == res * res; sc = xyz(h["m_Scale"]); size = [(res - 1) * sc[0], sc[1], (res - 1) * sc[2]]
        lay = [U.load(prj.path(x))[0].data for x in td["m_SplatDatabase"]["m_TerrainLayers"]]
        db = td["m_DetailDatabase"]; tree = np.array([[p["position"]["x"] * size[0], p["position"]["y"] * size[1], p["position"]["z"] * size[2], p["widthScale"], p["heightScale"], p["rotation"], p["index"], (p["color"]["rgba"] & 255) / 255] for p in db["m_TreeInstances"] or []], "f4").reshape(-1, 8); protos = []
        for p in db["m_TreePrototypes"] or []:
            q = {x.type: x.data for x in U.load(prj.path(p["prefab"]))}; protos.append((T.getMesh(q["MeshFilter"]["m_Mesh"]), T.material(q["MeshRenderer"]["m_Materials"][0]), q["Transform"]["m_LocalScale"]))
        hills = dict(pos=place(g)[:3, 3], res=res, scale=sc, H=H, layer=d_layer(g, go), tex=T.texture(lay[0]["m_DiffuseTexture"]) if lay else -1, tile=[lay[0]["m_TileSize"]["x"], lay[0]["m_TileSize"]["y"]] if lay else [1, 1], trees=tree, protos=protos, far=t["m_TreeDistance"]); T.notes["ground layers"] += len(lay)
    json.dump(dict(scene=scene, objects=objs), open(f"{OUT}/{scene}.json", "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    write(f"{OUT}/{scene}.ilw", T, draws, lights, cams, hills, zones)
    see = [d for d in draws if d["on"] and d["shown"]]; per = collections.defaultdict(lambda: [0, 0])
    for d in see: per[d["layer"]][0] += 1; per[d["layer"]][1] += T.mesh[d["mesh"]].tris
    own = collections.defaultdict(lambda: [0, 0])                      # as the first count did: the object's own switch, whatever its parents say
    for d in draws:
        if d["on"] and go[d["go"]]["m_IsActive"]: own[d["layer"]][0] += 1; own[d["layer"]][1] += T.mesh[d["mesh"]].tris
    kinds = collections.Counter(c["type"] for o in objs for c in o["comps"])
    return dict(objects=len(objs), textures=len(T.tex), materials=len(T.mat), meshes=len(T.mesh), draws=len(draws), shown={str(k): v for k, v in sorted(per.items())}, ownSwitch={str(k): v for k, v in sorted(own.items())}, lights=len(lights), cameras=len(cams), zones=len(zones), trees=len(hills["trees"]) if hills else 0, heights=hills["res"] if hills else 0, components=dict(kinds.most_common()), notes=dict(T.notes))

def d_layer(g, go): return go[g]["m_Layer"]

def write(path, T, draws, lights, cams, hills, zones):
    f = open(path, "wb"); w = lambda fmt, *a: f.write(struct.pack("<" + fmt, *a)); s = lambda n: f.write(str(n).encode("ascii", "replace")[:31].ljust(32, b"\0"))
    f.write(b"ILW1"); w("8i", len(T.tex), len(T.mat), len(T.mesh), len(draws), len(lights), len(cams), 1 if hills else 0, len(zones))
    for n, im, point, clamp in T.tex: s(n); w("4i", *im.size, point, clamp); f.write(im.transpose(Image.FLIP_TOP_BOTTOM).tobytes())          # first row = bottom, as Unity counts v
    for m in T.mat: s(m["name"]); w("4i", m["kind"], m["tex"], m["emTex"], m["mode"]); w("12f", *m["tint"], *m["em"], *m["st"], m["cut"])
    for m in T.mesh:
        n = len(m.pos); nrm = m.nrm if m.nrm is not None else np.zeros((n, 3)); uv = m.uv if m.uv is not None else np.zeros((n, 2)); col = m.col if m.col is not None else np.ones((n, 4))
        s(m.name); w("3i", n, len(m.subs), sum(map(len, m.subs))); f.write(np.hstack([m.pos, nrm, uv, col]).astype("<f4").tobytes()); at = 0
        for x in m.subs: w("2i", at, len(x)); at += len(x)
        f.write(np.concatenate(m.subs).astype("<u4").tobytes())
    for d in draws: s(d["name"]); w("6i", d["go"], d["mesh"], d["layer"], d["on"], d["shown"], len(d["mats"])); f.write(d["m"][:3].astype("<f4").tobytes()); w("%di" % len(d["mats"]), *d["mats"])
    for l in lights: s(l["name"]); w("4i", l["on"], l["type"], l["mask"] - (1 << 32) if l["mask"] >= 1 << 31 else l["mask"], l["cookie"]); w("15f", *l["pos"], *l["dir"], *l["up"], *l["col"], l["power"], l["range"], l["angle"])
    for c in cams: s(c["name"]); w("2i", c["on"], c["mask"] - (1 << 32) if c["mask"] >= 1 << 31 else c["mask"]); f.write(c["m"][:3].astype("<f4").tobytes()); w("7f", c["fov"], c["near"], c["far"], *c["bg"])
    for n, m in zones: s(n); f.write(m[:3].astype("<f4").tobytes())
    if hills:
        h = hills; w("5i", h["res"], h["layer"], h["tex"], len(h["protos"]), len(h["trees"])); w("9f", *h["pos"], *h["scale"], *h["tile"], h["far"]); f.write(h["H"].tobytes())
        for m, a, k in h["protos"]: w("2i3f", m, a, k["x"], k["y"], k["z"])
        f.write(h["trees"].astype("<f4").tobytes())
    f.close()

def main():
    all = {s: export(s) for s in ("MainScene", "Menu", "IntroScene")}; json.dump(all, open(OUT + "/counts.json", "w", encoding="utf-8"), indent=1)
    for s, c in all.items(): print(s, {k: v for k, v in c.items() if k != "components"})
if __name__ == "__main__": main()
