#include "effects.h"
#include <cmath>
#include <cstring>
enum { STEAM_, FIRE__, DUST, DROP, BUBBLE, FLAKE, FOAM, BURST, BLOOD, KINDS };
static const float TAU = 6.2831853f;
float Effects::rnd() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; }
void Effects::clear() { for (auto& q : s) q.kind = 255; top = next = 0; for (float& d : due) d = 0; alive = 0; }
Speck* Effects::add(int kind, int from, const float* p, const float* v, float life, float size) { for (int& i = next; i < MAX; i++) if (s[i].kind == 255) { auto& q = s[i]; memcpy(q.p, p, 12); memcpy(q.v, v, 12); q.age = 0; q.life = life; q.size = size; q.turn = rnd() * TAU; q.spin = 0; q.tone = rnd(); q.kind = (uint8_t)kind; q.from = (uint8_t)from; if (i >= top) top = i + 1; return &q; } return nullptr; }
void Effects::cone(const float* a, float deg, float* v) {      // a direction at most deg from a
  float t = sqrtf(rnd()) * deg * TAU / 360, r = rnd() * TAU, u[3] = {fabsf(a[1]) < .9f ? 0.f : 1.f, fabsf(a[1]) < .9f ? 1.f : 0.f, 0}, x[3] = {a[1] * u[2] - a[2] * u[1], a[2] * u[0] - a[0] * u[2], a[0] * u[1] - a[1] * u[0]}, l = 1 / sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]); for (float& c : x) c *= l; float y[3] = {a[1] * x[2] - a[2] * x[1], a[2] * x[0] - a[0] * x[2], a[0] * x[1] - a[1] * x[0]}; for (int i = 0; i < 3; i++) v[i] = a[i] * cosf(t) + (x[i] * cosf(r) + y[i] * sinf(r)) * sinf(t);
}
static const float LEAK[3][6] = {{70.45f, -10.64f, -124.5f, 0, .65f, .76f}, {71.81f, -10.66f, -122.83f, 0, .57f, -.82f}, {68.24f, -9.4f, -124.21f, 0, -.85f, .53f}}, DRIP[4][4] = {{71.32f, -9.07f, -122.95f, .2f}, {69.37f, -9.07f, -123.78f, .3f}, {71.52f, -9.07f, -124.07f, .3f}, {67.63f, -9.07f, -124.21f, .25f}};
void Effects::step(const Dive& g, float dt, const float* nozzle) {
  time += dt; next = 0; const float down[3] = {0, -1, 0}, up[3] = {0, 1, 0}, front[3] = {1, 0, 0}; alive = 0;
  for (int i = 0; i < top; i++) { auto& q = s[i]; if (q.kind == 255) continue; q.age += dt; if (q.age >= q.life) { q.kind = 255; continue; } alive++; float k = 1; if (q.kind == STEAM_) { float t = q.age / q.life / .962f; k = 1 - .959f * (t < 1 ? t : 1); } if (q.kind == BURST) q.v[1] -= 9.81f * .43f * 1.6129f * dt; if (q.kind == BLOOD) q.v[1] -= 9.81f * .54f * 1.6129f * dt; for (int c = 0; c < 3; c++) q.p[c] += q.v[c] * k * dt; q.turn += q.spin * dt; }
  while (top && s[top - 1].kind == 255) top--;
  auto each = [&](int slot, float rate, auto f) { for (due[slot] += rate * dt; due[slot] >= 1; due[slot] -= 1) f(); }; float p[3], v[3];
  for (int i = 0; i < 3; i++) if (g.steam >> i & 1) each(i, 10, [&] { cone(LEAK[i] + 3, 9.27f, v); for (float& c : v) c *= 2.3f; add(STEAM_, i, LEAK[i], v, .66f, 1); });      // Steam
  for (int i = 0; i < 10; i++) if (float k = g.fire[i]; k > .02f) each(3 + i, 105, [&] { float r = sqrtf(rnd()) * .17f * k, a = rnd() * TAU; const float* F = g.s->fire[i]; p[0] = F[0] + cosf(a) * r; p[1] = F[1]; p[2] = F[2] + sinf(a) * r; v[0] = (rnd() - .5f) * .3f * k; v[1] = 1.47f * 1.5f * k; v[2] = (rnd() - .5f) * .3f * k; if (Speck* q = add(FIRE__, i, p, v, 1.01f / 1.5f, (.5f + rnd() * .5f) * k)) q->spin = (rnd() * 2 - 1) * TAU * 1.5f; });      // Fire
  each(13, 25, [&] { p[0] = 70.32f + (rnd() - .5f) * 6.8f; p[1] = -10.19f + (rnd() - .5f) * 2.04f; p[2] = -123.49f + (rnd() - .5f) * 2.64f; for (float& c : v) c = (rnd() - .5f) * .07f; add(DUST, 0, p, v, 5, .01f); });      // Dust
  for (int i = 0; i < 4; i++) each(14 + i, DRIP[i][3] * .6f, [&] { for (int c = 0; c < 3; c++) v[c] = down[c] * 7.2f; add(DROP, i, DRIP[i], v, .8f, .25f); });      // BloodParts
  if (g.hatch < 1) { auto out = [&](int kind, float lo, float hi) { p[0] = 72.8f; p[1] = -10.46f; p[2] = -123.59f + (rnd() - .5f) * 1; p[0] += (rnd() - .5f) * .2f; float k = lo + (hi - lo) * rnd(); for (int c = 0; c < 3; c++) v[c] = up[c] * k; add(kind, 0, p, v, 1.5f / k < 5 ? 1.5f / k : 5, .1f * (kind == BUBBLE ? k / 2 : k)); }; each(18, 40, [&] { out(BUBBLE, .4f, 2); }); each(19, 50, [&] { out(FLAKE, .1f, .5f); }); }      // ExteriorBubbles, ExteriorParticles, seen through the porthole while it is open
  if (g.spraying && nozzle) each(20, 500, [&] { for (int c = 0; c < 3; c++) v[c] = nozzle[3 + c] * 17; add(FOAM, 0, nozzle, v, .12f, 1); });      // ExtinguisherParts
  if (g.events & E_BREACH) for (int i = 0; i < 200; i++) { float r = sqrtf(rnd()), a = rnd() * TAU; p[0] = 68.02f; p[1] = -10.41f + r * cosf(a); p[2] = -123.45f + r * sinf(a); cone(front, 25, v); for (float& c : v) c *= 3.91f * 1.27f; add(BURST, 0, p, v, 1 / 1.27f, .1f + rnd() * .9f); if (i < 100) { float t = rnd() * .8f; p[0] = 66.95f; cone(front, 42, v); for (int c = 0; c < 3; c++) { v[c] *= 4.97f; p[c] += v[c] * t; } add(BLOOD, 0, p, v, 2, 1.45f); } }      // BloodBreach2
  if (g.breach) each(21, 127, [&] { float r = sqrtf(rnd()), a = rnd() * TAU; p[0] = 66.95f; p[1] = -10.41f + r * cosf(a); p[2] = -123.45f + r * sinf(a); cone(front, 42, v); for (float& c : v) c *= 3.91f * 1.27f; add(BLOOD, 0, p, v, 2, 1.45f); });      // BloodBreach1
}
static float ramp(float t, const float* k, int n) { for (int i = 1; i < n; i++) if (t < k[i * 2]) { float a = k[i * 2 - 2]; return k[i * 2 - 1] + (k[i * 2 + 1] - k[i * 2 - 1]) * (t < a ? 0 : (t - a) / (k[i * 2] - a)); } return k[n * 2 - 1]; }
int Effects::sprites(const Dive&, const uint8_t* tone, Sprite* out, int max) const {
  int n = 0; for (int i = 0; i < top && n < max; i++) { auto& q = s[i]; if (q.kind == 255) continue; auto& o = out[n]; float t = q.age / q.life, c[3] = {1, 1, 1}, a = 1; o.size = q.size; o.tex = 0; o.add = 0; o.along[0] = o.along[1] = o.along[2] = 0; o.turn = q.turn;
    switch (q.kind) {
      case STEAM_: { static const float A[] = {0, 0, .388f, 1, 1, 0}; c[0] = .585f; c[1] = .565f; c[2] = .4f; a = .612f * ramp(t, A, 3); o.size = .059f + .941f * t; break; }
      case FIRE__: { static const float A[] = {0, 0, .218f, 1, .735f, 0}, R[] = {.115f, 0, .156f, .908f, .279f, 1, 1, 1}, G[] = {.115f, .438f, .156f, 1, .279f, .365f, 1, 1}, B[] = {.115f, 1, .156f, 0, .279f, 0, 1, 1}; a = ramp(t, A, 3); c[0] = ramp(t, R, 4); c[1] = ramp(t, G, 4) * (1 - .187f * q.tone); c[2] = ramp(t, B, 4) * (1 - .467f * q.tone); o.size = q.size * (1 - t); o.tex = 1; o.add = 1; break; }
      case DUST: { static const float A[] = {0, 0, .456f, 1, 1, 0}; c[0] = c[1] = c[2] = .431f; a = .631f * q.tone * ramp(t, A, 3); o.tex = 4; break; }
      case DROP: c[0] = .425f; c[1] = c[2] = 0; a = .467f; o.tex = 2; o.along[1] = 1; break;
      case BUBBLE: a = .318f * q.tone; o.tex = 3; break;
      case FLAKE: a = .271f * q.tone; o.tex = 4; break;
      case FOAM: { static const float A[] = {0, 0, .271f, 1, 1, 1}; a = .49f * ramp(t, A, 3); o.size = .129f + .871f * (t < .944f ? t / .944f : 1); break; }
      default: c[0] = .292f + .387f * q.tone; c[1] = c[2] = 0; break; }
    if (a < .004f) continue; memcpy(o.p, q.p, 12); uint32_t k = (uint32_t)(a * 255 + .5f) << 24; for (int j = 0; j < 3; j++) k |= (uint32_t)tone[(int)((c[j] < 0 ? 0 : c[j] > 1 ? 1 : c[j]) * 255 + .5f)] << j * 8; o.col = k; n++; }
  return n;
}
