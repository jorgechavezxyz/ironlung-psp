"""Reads what extract.py took out of the game: objects with all their fields, meshes, and which file a reference means."""
import json, os
import numpy as np

class Doc:
    __slots__ = ("cls", "id", "type", "data")
    def __init__(self, cls, id, type, data): self.cls, self.id, self.type, self.data = cls, id, type, data

def load(path):
    """-> list of Doc"""
    with open(path, encoding="utf-8") as f: return [Doc(*x) for x in json.load(f)]

class Project:
    def __init__(self, folder):
        self.dir = folder
        with open(folder + "/index.json", encoding="utf-8") as f: d = json.load(f)
        self.byGuid = {k: f"{folder}/{v[0]}" for k, v in d.items()}; self.flags = {f"{folder}/{v[0]}": v[1:] for v in d.values()}      # flags of a texture: drawn in points, held at the edge
    def path(self, ref): return self.byGuid.get(ref.get("guid")) if isinstance(ref, dict) else None
    def files(self): return {os.path.basename(p): p for p in self.byGuid.values()}

raw = lambda v: bytes.fromhex(v) if isinstance(v, str) else bytes(v)
FMT = {0: ("<f4", 4), 1: ("<f2", 2), 2: ("u1", 1)}

class Mesh:
    """pos, nrm, uv, col as arrays, subs = list of index arrays; Unity's axes"""
    def __init__(self, name, pos, nrm, uv, col, subs): self.name, self.pos, self.nrm, self.uv, self.col, self.subs = name, pos, nrm, uv, col, subs
    @property
    def tris(self): return sum(len(s) for s in self.subs) // 3

def mesh(path):
    d = load(path)[0].data; vd = d["m_VertexData"]; n = vd["m_VertexCount"]; b = np.frombuffer(raw(vd["m_DataSize"]), "u1")
    ch = vd["m_Channels"]; stride = 0
    for c in ch:
        if c["dimension"] & 15: assert c["stream"] == 0; stride = max(stride, c["offset"] + (c["dimension"] & 15) * FMT[c["format"]][1])
    stride = (stride + 3) & ~3
    if stride * n != len(b): raise ValueError(f"{path}: {stride}*{n} != {len(b)}")
    b = b.reshape(n, stride)
    def get(i, k):
        c = ch[i]; dim = c["dimension"] & 15
        if not dim: return None
        t, s = FMT[c["format"]]; a = b[:, c["offset"]:c["offset"] + dim * s].copy().view(t).astype("f4")
        if c["format"] == 2: a /= 255
        return a[:, :k]
    ib = np.frombuffer(raw(d["m_IndexBuffer"]), "<u2" if d["m_IndexFormat"] == 0 else "<u4").astype("u4"); w = 2 if d["m_IndexFormat"] == 0 else 4; subs = []
    for s in d["m_SubMeshes"]:
        assert s["topology"] == 0; a = s["firstByte"] // w; subs.append(ib[a:a + s["indexCount"]] + s["baseVertex"])
    return Mesh(d["m_Name"], get(0, 3), get(1, 3), get(4, 2), get(3, 4), subs)
def solid(folder, name): m = mesh(f"{folder}/Mesh/built-in {name}.asset"); m.name = name; return m      # one of Unity's own shapes

def trs(p, q, s):
    x, y, z, w = (q[k] for k in "xyzw"); n = (x * x + y * y + z * z + w * w) ** .5; x, y, z, w = x / n, y / n, z / n, w / n
    m = np.eye(4); m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * [s["x"], s["y"], s["z"]]
    m[:3, 3] = p["x"], p["y"], p["z"]; return m
