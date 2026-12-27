"""Finds the texts a C# program holds inside its methods: a few lines the game's terminal answers with are nowhere else. Reads only what is needed of a .NET file."""
import struct

class Program:
    def __init__(self, path):
        b = self.b = open(path, "rb").read(); pe = struct.unpack_from("<I", b, 60)[0]; n, opt = struct.unpack_from("<H", b, pe + 6)[0], struct.unpack_from("<H", b, pe + 20)[0]; o = pe + 24; dirs = o + (112 if struct.unpack_from("<H", b, o)[0] == 0x20b else 96)
        self.sec = [struct.unpack_from("<4I", b, o + opt + 40 * i + 8) for i in range(n)]; cli = self.at(struct.unpack_from("<I", b, dirs + 14 * 8)[0]); m = self.at(struct.unpack_from("<I", b, cli + 8)[0]); assert b[m:m + 4] == b"BSJB"
        p = m + 16 + struct.unpack_from("<I", b, m + 12)[0]; count = struct.unpack_from("<H", b, p + 2)[0]; p += 4; heap = {}
        for _ in range(count): a, _s = struct.unpack_from("<2I", b, p); e = b.index(b"\0", p + 8); heap[b[p + 8:e].decode()] = m + a; p = p + 8 + (e - p - 8 + 4) // 4 * 4
        self.us, self.names = heap["#US"], heap["#Strings"]; t = heap["#~"]; big, there = b[t + 6], struct.unpack_from("<Q", b, t + 8)[0]; p = t + 24; rows = [0] * 64
        for i in range(64):
            if there >> i & 1: rows[i] = struct.unpack_from("<I", b, p)[0]; p += 4
        S, G, B = (4 if big & k else 2 for k in (1, 2, 4)); idx = lambda *t_, bits=0: 4 if max(rows[i] for i in t_) >= 1 << 16 - bits else 2; ref = idx(2, 1, 27, bits=2)
        size = {0: 2 + S + 3 * G, 1: idx(0, 26, 35, 1, bits=2) + 2 * S, 2: 4 + 2 * S + ref + idx(4) + idx(6), 3: idx(4), 4: 2 + S + B, 5: idx(6), 6: 8 + S + B + idx(8)}; at = {}
        for i in range(7): at[i] = p; p += size[i] * rows[i]
        num = lambda q, w: struct.unpack_from("<I" if w == 4 else "<H", b, q)[0]; self.methods = {}
        first = [num(at[2] + size[2] * i + 4 + 2 * S + ref + idx(4), idx(6)) - 1 for i in range(rows[2])] + [rows[6]]
        for i in range(rows[2]):
            for k in range(first[i], first[i + 1]): q = at[6] + size[6] * k; self.methods[self.name(num(at[2] + size[2] * i + 4, S)), self.name(num(q + 8, S))] = num(q, 4)
    def at(self, rva): return next(rva - v + raw for size, v, rs, raw in self.sec if v <= rva < v + max(size, rs))
    def name(self, i): p = self.names + i; return self.b[p:self.b.index(b"\0", p)].decode()
    def text(self, token):
        p = self.us + (token & 0xffffff); n = self.b[p]; k = 1
        if n & 0x80: n, k = (((n & 0x3f) << 8 | self.b[p + 1]), 2) if not n & 0x40 else (int.from_bytes(self.b[p:p + 4], "big") & 0x1fffffff, 4)
        return self.b[p + k:p + k + n - 1].decode("utf-16-le")
    def code(self, cls, method):
        """-> (place, order, value) of every step of a method; value: the text of a ldstr, the target of a jump"""
        p = self.at(self.methods[cls, method]); h = self.b[p]; n, p = (h >> 2, p + 1) if h & 3 == 2 else (struct.unpack_from("<I", self.b, p + 4)[0], p + 12); o = p; out = []
        while p < o + n:
            at, c = p - o, self.b[p]; p += 1
            if c == 0xfe: c = 0xfe00 | self.b[p]; p += 1; w = {0x06: 4, 0x07: 4, 0x15: 4, 0x16: 4, 0x1c: 4, **dict.fromkeys(range(0x09, 0x0f), 2), 0x12: 1}.get(c & 255, 0)
            elif c == 0x45: k = struct.unpack_from("<I", self.b, p)[0]; p += 4 + 4 * k; out.append((at, c, None)); continue
            else: w = 1 if 0x0e <= c <= 0x13 or c == 0x1f or 0x2b <= c <= 0x37 or c == 0xde else 8 if c in (0x21, 0x23) else 4 if c in (0x20, 0x22, 0x27, 0x28, 0x29, 0x8c, 0x8d, 0x8f, 0xa3, 0xa4, 0xa5, 0xc2, 0xc6, 0xd0, 0xdd) or 0x38 <= c <= 0x44 or 0x6f <= c <= 0x75 or c == 0x79 or 0x7b <= c <= 0x81 else 0
            v = int.from_bytes(self.b[p:p + w], "little", signed=0x2b <= c <= 0x44 or c in (0xdd, 0xde)) if w else None; p += w
            out.append((at, c, self.text(v) if c == 0x72 else p - o + v if 0x2b <= c <= 0x44 or c in (0xdd, 0xde) else v))
        return out
    def texts(self, cls, method): return [v for _, c, v in self.code(cls, method) if c == 0x72]
    def cases(self, cls, method):
        """a choice between texts -> [(case, the last text its branch uses)] in the order of the branches"""
        k = self.code(cls, method); out = []
        for i in range(len(k) - 2):
            if k[i][1] == 0x72 and k[i + 1][1] == 0x28 and k[i + 2][1] in (0x2c, 0x39, 0x2d, 0x3a):      # is it this text? if not, go on elsewhere (or: if so, go there)
                at = k[i + 3][0] if k[i + 2][1] in (0x2c, 0x39) else k[i + 2][2]; s = [x for x in k if x[0] >= at]; e = next(j for j, x in enumerate(s) if x[1] == 0x2a); out.append((at, k[i][2], [x[2] for x in s[:e] if x[1] == 0x72][-1]))
        return [(v, t) for _, v, t in sorted(out)]
