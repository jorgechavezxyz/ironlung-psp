#include "shade.h"
#include <algorithm>
#include <cmath>
namespace { struct Map { int w, h; std::vector<float> v; Map(int w, int h) : w(w), h(h), v(w * h) {} float at(int x, int y) const { return v[std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1)]; } }; 
inline float sat(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; } }
static Map half(const Map& m) { Map o((m.w + 1) / 2, (m.h + 1) / 2); for (int y = 0; y < o.h; y++) for (int x = 0; x < o.w; x++) o.v[y * o.w + x] = m.at(x * 2, y * 2); return o; }
// one size: every point looks at 36 others in a circle, 4 points apart, and asks how much of a ball around it is filled
static Map look(const Map& d, float wide, float strength) {
  static const int DX[7] = {2, 4, 1, 2, 3, 1, 2}, DY[7] = {0, 0, 1, 2, 3, 3, 4}, MANY[7] = {4, 4, 4, 4, 4, 8, 8}; float thick[7], weight[7], all = 0; const float unit = d.w / 4.f / (20 * wide);
  for (int i = 0; i < 7; i++) { float t = sqrtf(1 - .04f * (DX[i] * DX[i] + DY[i] * DY[i])); thick[i] = unit / t; weight[i] = MANY[i] * t; all += weight[i]; }
  Map o(d.w, d.h); for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) { const float inv = 1 / d.v[y * d.w + x]; float sum = 0;
    for (int i = 0; i < 7; i++) { const float range = thick[i] * inv, front = thick[i] - .5f; auto pair = [&](int a, int b) { float p = d.at(x + a * 4, y + b * 4) * range - front, q = d.at(x - a * 4, y - b * 4) * range - front, p0 = sat(-p), q0 = sat(-q); return sat(std::min(std::max(p, q0), 1.f) + std::min(std::max(q, p0), 1.f) - p0 * q0); };
      const int a = DX[i], b = DY[i]; float t = !b ? .5f * (pair(a, 0) + pair(0, a)) : a == b ? .5f * (pair(a, a) + pair(a, -a)) : .25f * (pair(a, b) + pair(a, -b) + pair(b, a) + pair(b, -a)); sum += t * weight[i]; }
    o.v[y * d.w + x] = sat(1 + strength * (sum / all - 1)); }
  return o;
}
// smooths the coarse size, but not across edges, and lays it over the finer one
static Map up(const Map& lo, const Map& ao, const Map& hi, const Map* fine) {
  const float S = 1920.f / lo.w; float tol = 1 - powf(10, -4.6f) * S; tol *= tol; auto blur = [&](const Map& in, int sx, int sy) { Map o(in.w, in.h); for (int y = 0; y < in.h; y++) for (int x = 0; x < in.w; x++) { float a[5], z[5]; for (int k = -2; k < 3; k++) { a[k + 2] = in.at(x + k * sx, y + k * sy); z[k + 2] = lo.at(x + k * sx, y + k * sy); }
    float d[4], l[4]; for (int k = 0; k < 4; k++) { d[k] = z[k + 1] - z[k]; l[k] = d[k] * d[k] + S; } auto flat = [&](int k) { float t = d[k] * d[k + 1] + S; return t * t > l[k] * l[k + 1] * tol; }; const bool L = flat(0), M = flat(1), R = flat(2);
    float b = L || M ? a[1] : a[2], e0 = L ? a[0] : b, c = R || M ? a[3] : a[2], e1 = R ? a[4] : c; o.v[y * in.w + x] = ((e0 + e1) * .5f + b + a[2] + c) * .25f; }
    return o; };
  Map s = blur(blur(ao, 1, 0), 0, 1), o(hi.w, hi.h); for (int y = 0; y < hi.h; y++) for (int x = 0; x < hi.w; x++) { const float z = hi.v[y * hi.w + x]; const int X = x >> 1, Y = y >> 1, ex = x & 1 ? 1 : -1, ey = y & 1 ? 1 : -1; static const float W[4] = {9, 3, 3, 1}; float n = 1, t = 1; for (int k = 0; k < 4; k++) { int a = X + (k & 1 ? ex : 0), b = Y + (k & 2 ? ey : 0); float w = W[k] / (fabsf(z - lo.at(a, b)) + 1e-12f); n += w; t += w * s.at(a, b); } o.v[y * hi.w + x] = t / n * (fine ? fine->v[y * hi.w + x] : 1); }
  return o;
}
std::vector<float> cornerShade(const std::vector<float>& z, int w, int h, float wide, float strength, float far_) {
  Map full(w, h); for (int i = 0; i < w * h; i++) full.v[i] = z[i] > 0 ? 1 / (z[i] * far_) : 1e5f; Map l1 = half(full), l2 = half(l1), l3 = half(l2), l4 = half(l3);
  Map a4 = look(l4, wide, strength), a3 = look(l3, wide, strength), a2 = look(l2, wide, strength), a1 = look(l1, wide, strength); Map c3 = up(l4, a4, l3, &a3), c2 = up(l3, c3, l2, &a2), c1 = up(l2, c2, l1, &a1); return up(l1, c1, full, nullptr).v;
}
