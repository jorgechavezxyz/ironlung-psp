#!/usr/bin/env python3
"""extract.py <game folder> <work folder>: takes what the port needs out of an installed copy of Iron Lung (Windows, Unity 2021.1) -> <work>/game/. The game's folder is only read.
index.json   reference ("file:number") -> file name here, for textures also: point, clamp
scenes/ Material/ Mesh/ MonoBehaviour/ GameObject/ ...   the objects with all their fields, as unity.py reads them; Texture2D/*.png; AudioClip/*.ogg (the game's own Vorbis sound in a normal file); texts.json: what only the program holds"""
import json, os, re, struct, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import ilstrings
SCENES = {"level0": "Menu", "level1": "IntroScene", "level2": "MainScene"}; DEFAULT, EXTRA = "unity default resources", "unity_builtin_extra"; SOLID = {"Cube", "Cylinder", "Sphere", "Capsule", "Plane", "Quad"}
TAGS = {0: "Untagged", 1: "Respawn", 2: "Finish", 3: "EditorOnly", 5: "MainCamera", 6: "Player", 7: "GameController"}      # Unity's own; the game's begin at 20000
THINGS = ("GameObject", "Transform", "RectTransform", "MonoBehaviour", "MeshFilter", "MeshRenderer", "BoxCollider", "SphereCollider", "CapsuleCollider", "MeshCollider", "CharacterController", "Rigidbody", "AudioSource", "Light", "Camera", "ParticleSystem", "ParticleSystemRenderer", "CanvasGroup", "Animator", "Terrain", "RenderSettings")      # what lives in a scene; everything else is an asset
class NotTheGame(Exception): pass

# ---- sound: the game keeps bare Vorbis packets; the tables every decoder needs first are the encoder library's own (libvorbis, BSD) and are kept beside this file by their checksum
def setups():
    b = open(HERE + "/vorbis_setup.bin", "rb").read(); p = 0; out = {}
    while p < len(b): c, n = struct.unpack_from("<2I", b, p); out[c] = b[p + 8:p + 8 + n]; p += 8 + n
    return out
CRC = []
for i in range(256):
    c = i << 24
    for _ in range(8): c = (c << 1 ^ (0x04c11db7 if c & 1 << 31 else 0)) & 0xffffffff
    CRC.append(c)
def page(packets, granule, flags, seq):
    lace = bytearray()
    for q in packets: lace += b"\xff" * (len(q) // 255) + bytes([len(q) % 255])
    h = bytearray(b"OggS\0" + bytes([flags]) + struct.pack("<q3IB", granule, 1, seq, 0, len(lace)) + lace + b"".join(packets)); c = 0
    for x in h: c = (c << 8 & 0xffffffff) ^ CRC[c >> 24 ^ x]
    h[22:26] = struct.pack("<I", c); return bytes(h)
RATE = {1: 8000, 2: 11000, 3: 11025, 4: 16000, 5: 22050, 6: 24000, 7: 32000, 8: 44100, 9: 48000}
def ogg(b, tables):
    """one FSB5 bank with one Vorbis sound -> the bytes of an Ogg file"""
    if b[:4] != b"FSB5": raise NotTheGame("a sound is not in the expected format")
    ver, num, heads, names, size, mode = struct.unpack_from("<6I", b, 4); q = struct.unpack_from("<Q", b, 60)[0]; more, rate, ch, total = q & 1, RATE[q >> 1 & 15], (q >> 5 & 3) + 1, q >> 34; p = 68; crc = None; assert mode == 15 and num == 1 and ch in (1, 2)
    while more:
        x = struct.unpack_from("<I", b, p)[0]; more = x & 1; n = x >> 1 & 0xffffff
        if x >> 25 == 11: crc = struct.unpack_from("<I", b, p + 4)[0]
        if x >> 25 == 1: ch = b[p + 4]
        if x >> 25 == 2: rate = struct.unpack_from("<I", b, p + 4)[0]
        p += 4 + n
    p = 60 + heads + names; end = p + size; out = [page([b"\1vorbis" + struct.pack("<IBI3iB", 0, ch, rate, 0, 0, 0, 0xb8) + b"\1"], 0, 2, 0), page([b"\3vorbis" + struct.pack("<I", 0) + struct.pack("<I", 0) + b"\1", tables[crc]], 0, 0, 1)]
    packets = []
    while p + 2 <= end:
        n = struct.unpack_from("<H", b, p)[0]
        if not n: break
        packets.append(b[p + 2:p + 2 + n]); p += 2 + n
    at = last = 0; group = []; lace = 0; seq = 2      # the last three packets get a page of their own: a decoder needs the page before to know where the sound ends
    for i, k in enumerate(packets):
        long = 2048 if k[0] >> 1 & 1 else 256; at += (last + long) // 4 if last else 0; last = long; group.append(k); lace += len(k) // 255 + 1; done = i == len(packets) - 1
        if done or i == len(packets) - 4 or lace + len(packets[i + 1]) // 255 + 1 > 255 or lace > 60: out.append(page(group, total if done else at, 4 if done else 0, seq)); seq += 1; group = []; lace = 0
    return b"".join(out)

# ---- objects
def plain(v):
    """fields as numbers, texts, lists and dicts; floats with the digits a 32 bit number has"""
    if isinstance(v, dict): return {k: plain(x) for k, x in v.items()}
    if isinstance(v, bool): return int(v)
    if isinstance(v, float): return float(str(np.float32(v))) if v == v and abs(v) < 3e38 else v
    if isinstance(v, (bytes, bytearray, memoryview)): return bytes(v).hex()
    if isinstance(v, (list, tuple)): return [plain(x) for x in v]
    return v
def reader():
    import types; sys.modules.setdefault("fmod_toolkit", types.ModuleType("fmod_toolkit"))      # UnityPy asks for this sound library (not free to pass on) even for pictures; ogg() above does without it
    import UnityPy, UnityPy.export.Texture2DConverter; return UnityPy
def layouts(version, folder):
    """how the game's own scripts are stored, worked out from its program files"""
    from UnityPy.helpers.TypeTreeGenerator import TypeTreeGenerator
    class Layouts(TypeTreeGenerator):
        def get_nodes(self, assembly, name):
            n = super().get_nodes(assembly, name)
            for i, x in enumerate(n):
                if x.m_Level == 1 and x.m_Name == "m_Enabled": x.m_MetaFlag |= 0x4000      # three empty bytes follow it; the library forgets them
                if x.m_Type == "string" and i + 3 < len(n) and n[i + 1].m_Level == x.m_Level + 1 and n[i + 1].m_Type == "Array" and n[i + 3].m_Type != "char": x.m_Type = "vector"      # a list of texts, which it calls a text
            return n
    g = Layouts(version); g.load_local_dll_folder(folder); return g
class Game:
    def __init__(self, folder, say=print):
        UnityPy = reader()
        self.dir = data(folder); self.say = say; self.env = UnityPy.load(self.dir); self.file = {os.path.basename(k): v for k, v in self.env.files.items() if hasattr(v, "objects")}; lack = [n for n in (*SCENES, "sharedassets0.assets", "sharedassets2.assets", "resources.assets", "globalgamemanagers.assets", DEFAULT, EXTRA) if n not in self.file]
        if lack: raise NotTheGame("these files are missing: " + ", ".join(lack))
        v = self.file["level2"].unity_version; self.version = v
        if not v.startswith("2021.1."): raise NotTheGame(f"this copy was made with Unity {v}; the port knows the one made with 2021.1")
        self.env.typetree_generator = layouts(v, self.dir + "/Managed"); m = self.file["globalgamemanagers"]; self.tags = next(o.read_typetree() for o in m.objects.values() if o.type.name == "TagManager")["tags"]; self.name = {}; self.used = {}; self.index = {}; self.tree = {}
    def read(self, f, i):
        k = f, i
        if k not in self.tree:
            o = self.file[f].objects[i]; t = o.read_typetree(); left = o.byte_start + o.byte_size - o.reader.Position
            if left: raise EOFError(f"{f}:{i} {o.type.name}: {left} bytes not understood")
            self.tree[k] = t
        return self.tree[k]
    def target(self, f, r):
        """what a reference in file f means: (file, number), None for nothing"""
        if not r["m_PathID"]: return None
        n = f if not r["m_FileID"] else os.path.basename(self.file[f].externals[r["m_FileID"] - 1].path); return n, r["m_PathID"]
    def kind(self, f, i): return self.file[f].objects[i].type.name
    def call(self, f, i):
        """the name of an asset's file here, made at its first use"""
        k = f, i
        if k not in self.name:
            if f not in self.file or i not in self.file[f].objects: return None
            t = self.kind(f, i); d = self.read(f, i) if t != "Shader" else None
            if t == "Shader": n, e = self.read(f, i)["m_ParsedForm"]["m_Name"].replace("/", "_"), "shader"
            elif t == "MonoScript": n, e = d["m_ClassName"], "cs"
            else: n, e = (d.get("m_Name") or t).replace("/", "_"), {"Texture2D": "png", "RenderTexture": "renderTexture", "Material": "mat", "AudioClip": "ogg", "AudioMixerController": "mixer", "AudioMixerGroupController": "mixer", "GameObject": "prefab", "TerrainLayer": "terrainlayer"}.get(t, "asset")
            c = self.used.setdefault((t, n.lower()), [0]); m = n if not c[0] else f"{n}_{c[0] - 1}"; c[0] += 1; self.name[k] = f"{t}/{m}.{e}"
        return self.name[k]
    def refs(self, f, v, scene):
        if isinstance(v, dict):
            if set(v) == {"m_FileID", "m_PathID"}:
                t = self.target(f, v)
                if not t: return {"fileID": 0}
                if t[0] in (DEFAULT, EXTRA): return {"fileID": t[1], "guid": "0" * 16 + ("e" if t[0] == DEFAULT else "f") + "0" * 15}
                if t[0] not in self.file or t[1] not in self.file[t[0]].objects: return {"fileID": 0}
                if t[0] == f and scene and self.kind(*t) in THINGS and (self.kind(*t) != "MonoBehaviour" or self.read(*t)["m_GameObject"]["m_PathID"]): return {"fileID": t[1]}
                self.index[f"{t[0]}:{t[1]}"] = self.call(*t); return {"fileID": t[1], "guid": f"{t[0]}:{t[1]}"}
            return {k: self.refs(f, x, scene) for k, x in v.items()}
        if isinstance(v, tuple) and len(v) == 2 and isinstance(v[0], str): return {v[0]: self.refs(f, v[1], scene)}      # one entry of a table with names
        if isinstance(v, (list, tuple)): return [self.refs(f, x, scene) for x in v] if v and isinstance(v[0], (dict, list, tuple)) else v
        return v
    def doc(self, f, i, scene=False):
        o = self.file[f].objects[i]; d = plain(self.refs(f, self.read(f, i), scene))
        if o.type.name == "GameObject": d["m_TagString"] = TAGS.get(d["m_Tag"]) or self.tags[d["m_Tag"] - 20000]
        if o.type.name == "Mesh" and d["m_StreamData"]["size"]: t = d["m_StreamData"]; d["m_VertexData"]["m_DataSize"] = self.piece(t["path"], t["offset"], t["size"]).hex()
        return [o.type.value, i, o.type.name, d]
    def piece(self, name, at, n):
        """part of one of the files beside the objects: corners, sounds"""
        with open(os.path.join(self.dir, os.path.basename(name)), "rb") as h: h.seek(at); b = h.read(n)
        if len(b) != n: raise NotTheGame(f"{os.path.basename(name)} is shorter than it should be; the copy of the game is damaged")
        return b

def data(folder):
    """the folder with the game's files: the one with the .exe, the one above, or the _Data folder itself"""
    folder = os.path.abspath(os.path.expanduser(str(folder)))
    for d in [folder, *(os.path.join(folder, x) for x in ("Iron Lung_Data", "Iron Lung/Iron Lung_Data"))]:
        if os.path.isfile(d + "/level2") and os.path.isfile(d + "/globalgamemanagers"):
            if os.path.isfile(d + "/Managed/Assembly-CSharp.dll"): return d
            raise NotTheGame("the game's Managed folder is missing")
    raise NotTheGame(f"Iron Lung was not found in {folder}. Choose the folder that has \"Iron Lung.exe\" in it.")

def save(path, x): os.makedirs(os.path.dirname(path), exist_ok=True); f = open(path, "w", encoding="utf-8"); json.dump(x, f, ensure_ascii=False); f.close()
def extract(folder, work, say=print):
    from concurrent.futures import ThreadPoolExecutor
    g = Game(folder, say); out = work + "/game"; wrote = set()
    for f, n in SCENES.items(): save(f"{out}/scenes/{n}.json", [g.doc(f, i, True) for i in sorted(g.file[f].objects) if g.kind(f, i) in THINGS])
    say("scenes read")
    for f in ("sharedassets0.assets", "sharedassets2.assets", "resources.assets", "sharedassets1.assets"):      # everything of these kinds, used by a reference or by name
        for i in sorted(g.file[f].objects) if f in g.file else []:
            if g.kind(f, i) in ("Texture2D", "AudioClip", "Material", "AudioMixerController"): g.index[f"{f}:{i}"] = g.call(f, i)
            if g.kind(f, i) == "MonoBehaviour" and "m_GlyphTable" in (t := tree(g, f, i)): g.index[f"{f}:{i}"] = g.call(f, i)
            if g.kind(f, i) == "GameObject" and "m_Component" in g.read(f, i): g.index[f"{f}:{i}"] = g.call(f, i)
    pics = []; clips = []; more = True
    while more:      # an asset may name others
        more = False
        for k, n in list(g.index.items()):
            if k in wrote: continue
            wrote.add(k); more = True; f, i = k.rsplit(":", 1); i = int(i); t = g.kind(f, i)
            if t == "Texture2D": pics.append((k, f, i, n))
            elif t == "AudioClip": clips.append((f, i, n))
            elif t == "GameObject": save(f"{out}/{n}", [g.doc(f, i, True)] + [g.doc(*g.target(f, c["component"]), True) for c in g.read(f, i)["m_Component"]])
            elif t in ("Material", "Mesh", "MonoBehaviour", "TerrainData", "TerrainLayer", "AudioMixerController", "AudioMixerGroupController", "Sprite"): save(f"{out}/{n}", [g.doc(f, i)])
    for n, i in ((o.read_typetree()["m_Name"], i) for i, o in g.file[DEFAULT].objects.items() if o.type.name == "Mesh"):
        if n in SOLID: save(f"{out}/Mesh/built-in {n}.asset", [g.doc(DEFAULT, i)])
    say("objects read"); os.makedirs(out + "/Texture2D", exist_ok=True); os.makedirs(out + "/AudioClip", exist_ok=True); flags = {}
    def load():      # all reading in one thread, for the objects of a file share one place to read from; only the decoding is shared out
        for k, f, i, n in pics:
            o = g.file[f].objects[i].read(); q, t = o.m_TextureSettings, o.m_StreamData; flags[k] = [n, int(q.m_FilterMode == 0), int(q.m_WrapU == 1)]
            if t and t.size: o.image_data = g.piece(t.path, t.offset, t.size); t.size = 0
            if o.m_Width: yield pic, o, n
        for f, i, n in clips: r = g.read(f, i)["m_Resource"]; yield clip, g.piece(r["m_Source"], r["m_Offset"], r["m_Size"]), n
    def pic(o, n): o.image.convert("RGBA").save(f"{out}/{n}", compress_level=1)
    tables = setups()
    def clip(b, n):
        with open(f"{out}/{n}", "wb") as h: h.write(ogg(b, tables))
    with ThreadPoolExecutor(8) as p:
        for j in [p.submit(*x) for x in load()]: j.result()
    say(f"{len(pics)} pictures, {len(clips)} sounds")
    c = ilstrings.Program(g.dir + "/Managed/Assembly-CSharp.dll"); save(out + "/texts.json", dict(start=c.texts("TerminalScript", "ClearText")[0], unknown=c.texts("TerminalScript", "CheckQuery")[-1], cheats=c.cases("TerminalScript", "CheatCheck")))
    save(out + "/index.json", {k: flags.get(k, [n, 0, 0]) for k, n in g.index.items() if n}); return g
def tree(g, f, i):
    try: return g.read(f, i)
    except EOFError: return {}      # settings of other programs in the game that cannot be read and are not needed
if __name__ == "__main__":
    import time; t = time.time()
    try: extract(sys.argv[1], os.path.abspath(os.path.expanduser(sys.argv[2])))
    except NotTheGame as e: sys.exit(str(e))
    print(f"done in {time.time() - t:.0f} s")
