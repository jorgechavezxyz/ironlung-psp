// Walking inside the submarine. Built without -ffast-math: the same steps give the same bits on the Mac and the PSP.
#include "exact.h"
#include "room.h"
#include <cmath>
void walkStep(Walker& w, float right, float forward) {
  if (!w.ground) w.vy -= .4f; else w.vy = 0; if (w.vy < -20) w.vy = -20;
  float n = sqrtf(right * right + forward * forward), s, c; turnOf(w.yaw, s, c); if (n > 1) { right /= n; forward /= n; }
  w.vx += (c * right + s * forward) * 2; w.vz += (-s * right + c * forward) * 2; n = sqrtf(w.vx * w.vx + w.vz * w.vz); if (n > 4) { w.vx *= 4 / n; w.vz *= 4 / n; } w.vx /= 1.22f; w.vz /= 1.22f; if (n < 1e-3f) w.vx = w.vz = 0;
}
struct P3 { float x, y, z; }; static P3 sub(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } static float dt3(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static P3 mad(P3 a, P3 b, float t) { return {a.x + b.x * t, a.y + b.y * t, a.z + b.z * t}; }
static P3 onTriangle(P3 p, P3 a, P3 b, P3 c) {      // the point of the triangle nearest to p
  P3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a); float d1 = dt3(ab, ap), d2 = dt3(ac, ap); if (d1 <= 0 && d2 <= 0) return a; P3 bp = sub(p, b); float d3 = dt3(ab, bp), d4 = dt3(ac, bp); if (d3 >= 0 && d4 <= d3) return b;
  float vc = d1 * d4 - d3 * d2; if (vc <= 0 && d1 >= 0 && d3 <= 0) return mad(a, ab, d1 / (d1 - d3)); P3 cp = sub(p, c); float d5 = dt3(ab, cp), d6 = dt3(ac, cp); if (d6 >= 0 && d5 <= d6) return c;
  float vb = d5 * d2 - d1 * d6; if (vb <= 0 && d2 >= 0 && d6 <= 0) return mad(a, ac, d2 / (d2 - d6)); float va = d3 * d6 - d5 * d4; if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return mad(b, sub(c, b), (d4 - d3) / (d4 - d3 + d5 - d6));
  float s = 1 / (va + vb + vc); return mad(mad(a, ab, vb * s), ac, vc * s);
}
void walkMove(Walker& w, const RoomFile& r, float dt) {
  const float R = .5f, SKIN = .02f, HALF = .5f; auto T = r.at<float>(r.wall); float mx = w.vx * dt, my = w.vy * dt, mz = w.vz * dt; int n = (int)(sqrtf(mx * mx + my * my + mz * mz) / .1f) + 1; w.ground = false;
  for (int s = 0; s < n; s++) {      // short steps, then out of whatever the capsule touches; walls stay upright, so sloping pipes do not lift the player
    w.x += mx / n; w.y += my / n; w.z += mz / n;
    for (int pass = 0; pass < 6; pass++) { float deep = 1e-4f; P3 out{0, 0, 0};
      for (int i = 0; i < r.nWall; i++) { const float* t = T + i * 9; const float lo = w.y - HALF - R, hi = w.y + HALF + R; if ((t[1] > hi && t[4] > hi && t[7] > hi) || (t[1] < lo && t[4] < lo && t[7] < lo) || (t[0] > w.x + R && t[3] > w.x + R && t[6] > w.x + R) || (t[0] < w.x - R && t[3] < w.x - R && t[6] < w.x - R) || (t[2] > w.z + R && t[5] > w.z + R && t[8] > w.z + R) || (t[2] < w.z - R && t[5] < w.z - R && t[8] < w.z - R)) continue;
        P3 a{t[0], t[1], t[2]}, b{t[3], t[4], t[5]}, c{t[6], t[7], t[8]}; float h = 0; P3 q{}; for (int k = 0; k < 4; k++) { P3 p{w.x, w.y + h, w.z}; q = onTriangle(p, a, b, c); float g = q.y - w.y; g = g < -HALF ? -HALF : g > HALF ? HALF : g; if (fabsf(g - h) < 1e-4f) break; h = g; }      // nearest height on the capsule's middle line
        P3 d{w.x - q.x, w.y + h - q.y, w.z - q.z}; float l2 = dt3(d, d); if (l2 >= R * R || l2 < 1e-10f) continue; float l = sqrtf(l2), depth = R - l; P3 u{d.x / l, d.y / l, d.z / l};
        if (u.y > .707f) { if (depth > deep) { deep = depth; out = {0, depth / u.y, 0}; } w.ground = true; }      // slope limit 45 degrees
        else { float f = sqrtf(u.x * u.x + u.z * u.z); if (f < .2f) { if (depth > deep) { deep = depth; out = {0, u.y * depth, 0}; } } else if (depth > deep) { deep = depth; out = {u.x / f * depth, 0, u.z / f * depth}; } } }
      if (deep <= 1e-4f) break; w.x += out.x; w.y += out.y; w.z += out.z; }
  }
  (void)SKIN;
}
bool Flicker::step(float dt) { left -= dt; if (left > 0) return false; auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; }; left = rnd() * .3f; power = 1.1f + rnd() * .99f; return true; }
