// The corner shading of the submarine, seen from everywhere a player can stand. The game works it out on the finished picture, so it depends a little on where one stands; the PSP gets the mean.
// Built and used by pack_psp.py. shadeOpen draws the room from many places, shadeAt answers for points in it.
#include "../runtime/raster.h"
#include "../runtime/shade.h"
#include <algorithm>
#include <cmath>
#include <thread>
static const int W = 1920, H = 1088, SMALL = 2, w = W / SMALL, h = H / SMALL; static const float FOV = 65, WIDE = tanf(FOV * .5f * 3.14159265f / 180) * W / H, HIGH = tanf(FOV * .5f * 3.14159265f / 180);
struct Look { View v; std::vector<float> z; std::vector<uint8_t> shade; }; static std::vector<Look> looks;
extern "C" int shadeOpen(const char* scene, int count) {
  static World world; if (!world.load(scene)) return 0; Options o; for (auto& d : world.draw) for (const char* s : {"FakeBlocker", "MonsterModel", "MonsterEye", "FireExtinguisherViewmodel", "RisingWater", "JankAmbientOcclusionBlocker"}) if (d.name == s) o.hide.push_back(d.id); o.power.assign(world.light.size(), 0);
  looks.assign(count, {}); auto part = [](int i, float k) { float v = .5f + (i + 1) * k; return v - floorf(v); }; auto work = [&](int from, int step) { for (int i = from; i < count; i += step) { auto& l = looks[i]; l.v = look(V3{67.92f + 2.98f * part(i, .8191725f), -9.68f, -124.25f + 1.18f * part(i, .6710436f)}, 360 * part(i, .5497005f), -45 + 95 * part(i, .4503f)); l.v.fov = FOV; l.v.mask = 6647; Picture p(W, H); render(world, l.v, o, p);
    auto s = cornerShade(p.z, W, H, WIDE, .45f, 30); l.z.resize(w * h); l.shade.resize(w * h); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int at = y * SMALL * W + x * SMALL; l.z[y * w + x] = p.z[at]; l.shade[y * w + x] = (uint8_t)(s[at] * 255 + .5f); } } };
  std::vector<std::thread> t; const int n = std::max(1, (int)std::thread::hardware_concurrency() - 2); for (int i = 0; i < n; i++) t.emplace_back(work, i, n); for (auto& q : t) q.join(); return count;
}
extern "C" void shadeAt(const double* p, const double* n, int count, float* out, int* seen) {      // seen: from how many places. A point counts where the picture shows it and not something in front
  auto work = [&](int from, int to) { for (int i = from; i < to; i++) { double sum = 0; int m = 0; V3 q{(float)p[i * 3], (float)p[i * 3 + 1], (float)p[i * 3 + 2]}, f{(float)n[i * 3], (float)n[i * 3 + 1], (float)n[i * 3 + 2]}; for (auto& l : looks) { V3 d = q - l.v.pos; if (dot(d, f) > -.05f * sqrtf(dot(d, d))) continue; const float z = dot(d, l.v.fwd); if (z < .3f) continue; const float X = (dot(d, l.v.right) / z / WIDE + 1) * .5f * w, Y = (1 - dot(d, l.v.up) / z / HIGH) * .5f * h; if (X < 1 || Y < 1 || X > w - 2 || Y > h - 2) continue;
      float s = 0, k = 0; const int x0 = (int)(X - .5f), y0 = (int)(Y - .5f); for (int e = 0; e < 4; e++) { const int at = (y0 + e / 2) * w + x0 + e % 2; if (l.z[at] > 0 && fabsf(1 / l.z[at] - z) < .012f + z * .01f) { s += l.shade[at]; k++; } } if (k) { sum += s / k / 255; m++; } }
    out[i] = m ? (float)(sum / m) : 1; seen[i] = m; } };
  std::vector<std::thread> t; const int c = std::max(1, (int)std::thread::hardware_concurrency() - 2); for (int i = 0; i < c; i++) t.emplace_back(work, (int)((long)count * i / c), (int)((long)count * (i + 1) / c)); for (auto& q : t) q.join();
}
