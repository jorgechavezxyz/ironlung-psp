// The packed files of the card: unfold to exactly the packer's files whatever the size of the parts that are read, and a damaged or cut off file is refused, never used and never a crash
#include "unpack.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Bytes; static Bytes file(const std::string& p) { Bytes b; if (FILE* f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END); b.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(b.data(), 1, b.size(), f) != b.size()) b.clear(); fclose(f); } return b; }
struct From { const Bytes* b; size_t at, part; Bytes piece; }; static int more(void* u, const uint8_t** q) { auto& r = *(From*)u; size_t n = std::min(r.part, r.b->size() - r.at); r.piece.assign(r.b->begin() + r.at, r.b->begin() + r.at + n); r.at += n; *q = r.piece.data(); return (int)n; }
static long held = 0; static void* get(uint32_t n) { held++; return malloc(n); } static void drop(void* p) { held--; free(p); }
int main(int, char** a) {
  std::string W = a[1]; int bad = 0; unsigned seed = 7; auto rnd = [&] { return seed = seed * 1664525u + 1013904223u, seed >> 8; };
  for (const char* n : {"room.bin", "dive.bin", "screens.bin", "photo.bin", "sound.bin"}) {
    Bytes c = file(W + "/data/card/" + n), want = file(W + "/data/psp/" + n); for (size_t part : {(size_t)65536, (size_t)4099}) { From r{&c, 0, part, {}}; uint32_t size = 0; void* b = unpack(more, &r, size, get, drop); bool ok = b && size == want.size() && !memcmp(b, want.data(), size); if (b) drop(b); bad += !ok; if (part == 65536) printf("%s %s: %zu -> %zu\n", ok ? "ok  " : "FAIL", n, c.size(), want.size()); }
    int used = 0, tries = c.size() > 1000000 ? 12 : 60; for (int i = 0; i < tries; i++) { Bytes d = c; if (i % 3 == 0) d.resize(rnd() % d.size()); else if (i % 3 == 1) d[rnd() % std::min<size_t>(d.size(), 1100)] ^= 1 << rnd() % 8; else for (int k = 0; k < 4; k++) d[rnd() % d.size()] ^= 1 << rnd() % 8; if (d == c) continue; From r{&d, 0, 65536, {}}; uint32_t size = 0; void* b = unpack(more, &r, size, get, drop); if (b) { used++; drop(b); } }
    if (used) printf("FAIL %s: %d of %d damaged files were used\n", n, used, tries), bad++; else printf("ok   %s: %d damaged files refused\n", n, tries); }
  if (held) printf("FAIL %ld pieces of memory lost\n", held), bad++; return bad != 0;
}
