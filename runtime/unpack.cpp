#include "unpack.h"
#include <cstring>
#include <zlib.h>
#ifdef __PSP__
static inline int least(int a, int b) { int r; asm("min %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; } static inline int most(int a, int b) { int r; asm("max %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }      // the compiler does not know these instructions
#else
static inline int least(int a, int b) { return a < b ? a : b; } static inline int most(int a, int b) { return a > b ? a : b; }
#endif
static bool undo(uint8_t* b, uint32_t size, const PackPiece& p, void* (*get)(uint32_t), void (*drop)(void*)) {
  if (p.at > size || p.n > size - p.at) return false; uint8_t* a = b + p.at; const uint32_t n = p.n, s = p.step, w = p.w;
  if (p.kind == STEP) { if (!s) return false; for (uint32_t i = s; i < n; i++) a[i] += a[i - s]; return true; }
  if (p.kind == HALF) { const uint32_t h = w ? n / w : 0; if (!w || p.from > size || n * 4 > size - p.from) return false; const uint8_t* f = b + p.from; for (uint32_t y = 0; y < h; y++) { const uint8_t *u = f + y * w * 4, *v = u + w * 2; uint8_t* o = a + y * w; for (uint32_t x = 0; x < w; x++) o[x] += (u[x * 2] + u[x * 2 + 1] + v[x * 2] + v[x * 2 + 1] + 2) >> 2; } return true; }
  if (p.kind == PLANES) { if (!s || n % s) return false; auto t = (uint8_t*)get(n); if (!t) return false; const uint32_t r = n / s; const uint8_t* q = a; for (uint32_t k = 0; k < s; k++) { uint8_t c = 0; for (uint32_t i = 0; i < r; i++) t[i * s + k] = c += *q++; } memcpy(a, t, n); drop(t); return true; }
  if (p.kind != PICTURE && p.kind != BLOCKS) return false; if (!w || n % w) return false; const uint32_t h = n / w;
  for (uint32_t x = 1; x < w; x++) a[x] += a[x - 1];
  for (uint32_t y = 1; y < h; y++) { uint8_t *o = a + y * w; const uint8_t* u = o - w; int l = o[0] = (uint8_t)(o[0] + u[0]), c = u[0]; uint8_t* const e = o + w; const uint8_t* q = u + 1; for (uint8_t* p = o + 1; p < e; p++) { const int t = *q++, s = l + t - c; c = t; l = (*p + most(least(l, t), least(most(l, t), s))) & 255; *p = (uint8_t)l; } }
  if (p.kind == BLOCKS) { if (w % 16 || h % 8) return false; auto t = (uint8_t*)get(n); if (!t) return false; uint8_t* o = t; for (uint32_t y = 0; y < h; y += 8) for (uint32_t x = 0; x < w; x += 16) for (uint32_t j = 0; j < 8; j++, o += 16) memcpy(o, a + (y + j) * w + x, 16); memcpy(a, t, n); drop(t); }
  return true;
}
void* unpack(PackRead read, void* who, uint32_t& size, void* (*get)(uint32_t), void (*drop)(void*)) {
  const uint8_t* q; int n = read(who, &q); PackHead H; PackPiece P[96]; if (n < (int)sizeof H) return nullptr; memcpy(&H, q, sizeof H); const uint32_t head = sizeof H + H.nPiece * sizeof(PackPiece); if (memcmp(H.id, "ILZ1", 4) || H.nPiece > 96 || (uint32_t)n < head || H.bytes < 64 || H.bytes > 24u << 20) return nullptr; memcpy(P, q + sizeof H, H.nPiece * sizeof(PackPiece)); if (adler32(1, (const Bytef*)P, H.nPiece * sizeof(PackPiece)) != H.sum) return nullptr;
  auto b = (uint8_t*)get(H.bytes); if (!b) return nullptr; z_stream z; memset(&z, 0, sizeof z); if (inflateInit(&z) != Z_OK) { drop(b); return nullptr; } z.next_out = b; z.avail_out = H.bytes; z.next_in = (Bytef*)q + head; z.avail_in = n - head; int e;
  while ((e = inflate(&z, Z_NO_FLUSH)) == Z_OK || e == Z_BUF_ERROR) { if (z.avail_in) break; if ((n = read(who, &q)) <= 0) break; z.next_in = (Bytef*)q; z.avail_in = n; }
  bool ok = e == Z_STREAM_END && z.total_out == H.bytes; inflateEnd(&z);      // the stream ends with a sum over everything, so a damaged file is noticed here
  for (uint32_t i = 0; ok && i < H.nPiece; i++) ok = undo(b, H.bytes, P[i], get, drop);
  if (!ok) { drop(b); return nullptr; } size = H.bytes; return b;
}
