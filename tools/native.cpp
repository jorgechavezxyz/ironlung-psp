// The packers' slow parts, as one library (built and called by native.py; the finished builder brings it ready-made): the corner shading (shade.cpp), 4 bit sound (adpcm.cpp), the picture behind the title, and the PSP's own unpacker to check the packed files with.
#include "shade.cpp"
#include "adpcm.cpp"
#include "../runtime/unpack.h"
#include <cstdlib>
extern "C" int titlePicture(const char* scene, int W, int H, uint8_t* rgb) {      // what the menu's camera sees, first row on top
  World w; if (!w.load(scene)) return 0; const Cam* eye = nullptr; for (auto& c : w.cam) if (c.name == "PlayerCamera" || c.name == "Main Camera") eye = &c; if (!eye) return 0;
  Options o; for (auto& l : w.light) o.power.push_back(!l.name.compare(0, 4, "Fire") ? 0 : l.name.find("MainLight") != std::string::npos ? 1 : l.name.find("EmergencyLight") != std::string::npos ? 0 : l.on);
  const V3 f = eye->m.col(2); const float n = sqrtf(dot(f, f)); View v = look(eye->m.col(3), atan2f(eye->m.m[2], eye->m.m[10]) * 57.29578f, -asinf(eye->m.m[6] / n) * 57.29578f); v.fov = 55; v.mask = eye->mask; v.near_ = eye->near_; v.far_ = eye->far_;
  Picture p(W, H); render(w, v, o, p); darkEdges(p, .442f, .108f); grade(p, 1.09f, .87f); for (int i = 0; i < W * H; i++) for (int k = 0; k < 3; k++) rgb[i * 3 + k] = p.px[i] >> k * 8; return 1;
}
struct Bytes { const uint8_t* b; uint32_t n; }; static int more(void* who, const uint8_t** at) { auto& q = *(Bytes*)who; const uint32_t k = q.n < 65536 ? q.n : 65536; *at = q.b; q.b += k; q.n -= k; return (int)k; }
extern "C" int comesBack(const uint8_t* packed, uint32_t n, const uint8_t* whole, uint32_t size) {      // does the PSP get the same bytes back?
  Bytes q{packed, n}; uint32_t got = 0; void* b = unpack(more, &q, got, [](uint32_t k) { return malloc(k); }, free); const int same = b && got == size && !memcmp(b, whole, size); free(b); return same;
}
