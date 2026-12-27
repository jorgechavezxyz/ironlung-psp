#!/usr/bin/env python3
"""squeeze(bytes) -> bytes: takes the padding out of an mp3 file. Every frame keeps its music bits exactly as they are and only gets the smallest frame that holds them (the bits may lie up to 511 bytes ahead, in the frames before), so every decoder plays the same samples.
For files as lame writes them: layer 3, 44.1 kHz, two channels, no check sums, an Info frame first."""
import struct
RATE = [0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320]; SIDE = 32
def crc16(b, c=0):
    for x in b:
        c ^= x
        for _ in range(8): c = c >> 1 ^ (0xA001 if c & 1 else 0)
    return c
def frames(b):
    p = 0; out = []
    while p + 4 <= len(b):
        h = int.from_bytes(b[p:p + 4], "big"); assert h >> 17 == 0x7ffd and h >> 16 & 1 and not h >> 10 & 3 and h >> 6 & 3 != 3, p; n = 144000 * RATE[h >> 12 & 15] // 44100 + (h >> 9 & 1); out.append(b[p:p + n]); p += n
    return out
def squeeze(b):
    F = frames(b); info = bytearray(F[0]); assert info[36:40] == b"Info"; body = b""; M = []; S = []
    for f in F[1:]:
        s = int.from_bytes(f[4:36], "big"); back = s >> 247; bits = sum(s >> (256 - 20 - 59 * k - 12) & 4095 for k in range(4)); at = len(body) - back; assert at >= 0; body += f[36:]; m = body[at:at + (bits + 7) // 8]; assert len(m) == (bits + 7) // 8; M.append(m); S.append(s)
    need = [0] * (len(M) + 1)      # what must be free before a frame, so that the dense ones after it find enough
    for i in range(len(M) - 1, -1, -1): need[i] = max(0, need[i + 1] + len(M[i]) - 1008); assert need[i] <= 511, i
    out = []; stream = bytearray(); room = 0      # room: end of the places for music bits so far
    for i, (f, m, s) in enumerate(zip(F[1:], M, S)):
        at = max(len(stream), room - 511); stream += bytes(at - len(stream)); back = room - at; ok = False; h = int.from_bytes(f[:4], "big") & ~0xf200
        for r in range(1, 15):
            for pad in (0, 1):
                n = 144000 * RATE[r] // 44100 + pad - 36
                if room + n >= at + len(m) + need[i + 1]: ok = True; break
            if ok: break
        assert ok, i; s = s & ((1 << 247) - 1) | back << 247; out.append((h | r << 12 | pad << 9, s, n)); stream += m; room += n
    stream += bytes(max(0, room - len(stream))); p = 0; res = []
    for h, s, n in out: res.append(h.to_bytes(4, "big") + s.to_bytes(32, "big") + bytes(stream[p:p + n])); p += n
    # the Info frame: number of bytes, table for jumping, its own sum. "Xing" says that the frames differ in size
    info[36:40] = b"Xing"; flags = int.from_bytes(info[40:44], "big"); assert flags & 15 == 15; assert int.from_bytes(info[44:48], "big") == len(res); total = len(info) + sum(map(len, res)); info[48:52] = total.to_bytes(4, "big"); at = [len(info)]
    for x in res: at.append(at[-1] + len(x))
    info[52:152] = bytes(min(255, at[len(res) * i // 100] * 256 // total) for i in range(100)); lame = 156; info[lame + 28:lame + 32] = total.to_bytes(4, "big"); info[lame + 32:lame + 34] = crc16(b"".join(res)).to_bytes(2, "big"); info[lame + 34:lame + 36] = crc16(info[:lame + 34]).to_bytes(2, "big"); return bytes(info) + b"".join(res)
if __name__ == "__main__":
    import sys; b = open(sys.argv[1], "rb").read(); c = squeeze(b); open(sys.argv[2], "wb").write(c); print(f"  {sys.argv[1].split('/')[-1]:20s} {len(b):8d} -> {len(c):8d}")
