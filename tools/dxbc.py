#!/usr/bin/env python3
"""dxbc.py <shader .asset exported as Yaml> [text]: list a compiled Unity shader (Direct3D 11) as readable steps. text: only variants whose keywords contain it, * for all.
Written to learn what the game's own shaders calculate: AssetRipper gives only an empty shell for them."""
import re, struct, sys
OPS = "add and break breakc call callc case continue continuec cut default deriv_rtx deriv_rty discard div dp2 dp3 dp4 else emit emitthencut endif endloop endswitch eq exp frc ftoi ftou ge iadd if ieq ige ilt imad imax imin imul ine ineg ishl ishr itof label ld ld_ms log loop lt mad min max customdata mov movc mul ne nop not or resinfo ret retc round_ne round_ni round_pi round_z rsq sample sample_c sample_c_lz sample_l sample_d sample_b sqrt switch sincos udiv ult uge umul umad umax umin ushr utof xor dcl_resource dcl_constantbuffer dcl_sampler dcl_indexrange dcl_gsoutputtopology dcl_gsinputprimitive dcl_maxvertexcount dcl_input dcl_input_sgv dcl_input_siv dcl_input_ps dcl_input_ps_sgv dcl_input_ps_siv dcl_output dcl_output_sgv dcl_output_siv dcl_temps dcl_indexabletemp dcl_globalflags".split()
REG = {0: "r", 1: "in", 2: "out", 3: "x", 4: "imm", 5: "imm64", 6: "s", 7: "t", 8: "cb", 9: "icb", 10: "label", 11: "primID", 12: "depth", 13: "null"}
def lz4(b):
    o = bytearray(); i = 0
    while i < len(b):
        t = b[i]; i += 1; l = t >> 4
        if l == 15:
            while True:
                x = b[i]; i += 1; l += x
                if x != 255: break
        o += b[i:i + l]; i += l
        if i >= len(b): break
        off = b[i] | b[i + 1] << 8; i += 2; m = t & 15
        if m == 15:
            while True:
                x = b[i]; i += 1; m += x
                if x != 255: break
        for _ in range(m + 4): o.append(o[-off])
    return bytes(o)
def operand(w, i):
    t = w[i]; i += 1; n = t & 3; sel = t >> 2 & 3; kind = t >> 12 & 255; dim = t >> 20 & 3; mod = 0; e = t >> 31
    while e: x = w[i]; i += 1; mod = x >> 6 & 255 if x & 63 == 1 else mod; e = x >> 31
    if kind == 4:
        k = 4 if n == 2 else 1; v = [struct.unpack("<f", struct.pack("<I", x))[0] for x in w[i:i + k]]; raw = w[i:i + k]; i += k
        return "(" + ", ".join("%g" % a if a == 0 or 1e-9 < abs(a) < 1e12 else "0x%x" % r for a, r in zip(v, raw)) + ")", i
    s = REG.get(kind, "?%d" % kind)
    for d in range(dim):
        rep = t >> 22 + 3 * d & 7; x = ""
        if rep in (0, 3): x = str(w[i]); i += 1
        if rep in (2, 3): y, i = operand(w, i); x = y + ("+" + x if x else "")
        s += x if d == 0 and rep == 0 else "[" + x + "]"
    if n == 2:
        if sel == 0: s += "." + "".join(c for k, c in enumerate("xyzw") if t >> 4 + k & 1)
        elif sel == 1: s += "." + "".join("xyzw"[t >> 4 + 2 * k & 3] for k in range(4))
        else: s += "." + "xyzw"[t >> 4 & 3]
    return {0: "%s", 1: "-%s", 2: "|%s|", 3: "-|%s|"}[mod & 3] % s, i
def code(b):
    n, = struct.unpack_from("<I", b, 28); out = []
    for o in struct.unpack_from("<%dI" % n, b, 32):
        tag, size = b[o:o + 4], struct.unpack_from("<I", b, o + 4)[0]; d = b[o + 8:o + 8 + size]
        if tag in (b"ISGN", b"OSGN"):
            for k in range(struct.unpack_from("<I", d)[0]):
                nm, ix, _, _, reg, mask = struct.unpack_from("<6I", d, 8 + 24 * k); out.append("  %s%d = %s%d.%s" % ("in" if tag == b"ISGN" else "out", reg, d[nm:d.index(b"\0", nm)].decode(), ix, "".join(c for q, c in enumerate("xyzw") if mask >> q & 1)))
        if tag in (b"SHDR", b"SHEX"):
            w = struct.unpack("<%dI" % (size // 4), d); i = 2; ind = 1
            while i < w[1]:
                t = w[i]; op = t & 2047; ln = t >> 24 & 127; name = OPS[op] if op < len(OPS) else "op%d" % op
                if op == 53: i += w[i + 1]; continue
                j = i + 1; e = t >> 31
                while e: e = w[j] >> 31; j += 1
                a = []
                if not name.startswith("dcl") and op < 107 or op > 109:
                    while j < i + ln: x, j = operand(w, j); a.append(x)
                if name in ("else", "endif", "endloop"): ind -= 1
                if name in ("if", "discard", "breakc", "retc"): name += "_nz" if t >> 18 & 1 else "_z"
                if not name.startswith("dcl"): out.append("  " * ind + name + ("_sat" if t >> 13 & 1 else "") + " " + ", ".join(a))
                if name.startswith("if") or name in ("else", "loop"): ind += 1
                i += ln or 1
    return "\n".join(out)
def variants(path):
    """(keywords, names of the constants, listing) of every program in the file"""
    t = open(path, encoding="utf-8").read(); u = lambda k: (lambda b: struct.unpack("<%dI" % (len(b) // 4), b))(bytes.fromhex(re.search(r"\n  %s:\s*(?:- )*([0-9a-f]*)" % k, t).group(1))); blob = bytes.fromhex(re.search(r"\n  compressedBlob: ([0-9a-f]*)", t).group(1)); seg = [lz4(blob[o:o + c]) for o, c in zip(u("offsets"), u("compressedLengths"))]; b = seg[0]
    for k in range(struct.unpack_from("<I", b)[0]):
        o, n, s = struct.unpack_from("<3I", b, 4 + 12 * k); e = seg[s][o:o + n]; p = e.find(b"DXBC"); head = e[:p if p >= 0 else n]
        if p < 0: yield k, head, [], ""; continue
        size = struct.unpack_from("<I", e, p + 24)[0]; tail = e[p + size:]; names = [x.decode() for x in re.findall(rb"[A-Za-z_$][\w$]{3,}", tail)]; yield k, [x.decode() for x in re.findall(rb"[A-Z_][A-Z_0-9]{4,}", head)], tail, code(e[p:p + size]) + "\n  names: " + " ".join(names)
if __name__ == "__main__":
    for k, kw, tail, c in variants(sys.argv[1]):
        if len(sys.argv) < 3 or sys.argv[2] == "*" or sys.argv[2] in " ".join(map(str, kw)): print(f"== {k} {kw}\n{c}")
