#include "raster.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <zlib.h>
static const float RAD = 3.14159265f / 180;
View look(V3 pos, float yaw, float pitch) { View v; float a = yaw * RAD, b = pitch * RAD; v.pos = pos; v.fwd = {sinf(a) * cosf(b), -sinf(b), cosf(a) * cosf(b)}; v.right = {cosf(a), 0, -sinf(a)}; v.up = cross(v.fwd, v.right); return v; }      // pitch: down is positive, as in Unity
View viewOf(const Cam& c) { View v; v.pos = c.m.col(3); v.right = norm(c.m.col(0)); v.up = norm(c.m.col(1)); v.fwd = norm(c.m.col(2)); v.fov = c.fov; v.near_ = c.near_; v.far_ = c.far_; v.mask = c.mask; return v; }
struct C4 { float r, g, b, a; };
static C4 sample(const Texture& t, float u, float v) {
  auto at = [&](int x, int y) { if (t.clamp) { x = std::clamp(x, 0, t.w - 1); y = std::clamp(y, 0, t.h - 1); } else { x %= t.w; if (x < 0) x += t.w; y %= t.h; if (y < 0) y += t.h; } return &t.px[(y * t.w + x) * 4]; };
  float x = u * t.w, y = v * t.h; if (t.point) { auto p = at((int)floorf(x), (int)floorf(y)); return {p[0] / 255.f, p[1] / 255.f, p[2] / 255.f, p[3] / 255.f}; }
  x -= .5f; y -= .5f; int ix = (int)floorf(x), iy = (int)floorf(y); float fx = x - ix, fy = y - iy; auto a = at(ix, iy), b = at(ix + 1, iy), c = at(ix, iy + 1), d = at(ix + 1, iy + 1); float o[4];
  for (int i = 0; i < 4; i++) o[i] = ((a[i] * (1 - fx) + b[i] * fx) * (1 - fy) + (c[i] * (1 - fx) + d[i] * fx) * fy) / 255; return {o[0], o[1], o[2], o[3]};
}
struct Lamp { const Light* l; float power; V3 right; };
struct P { V3 c, w, n; float u, v, r, g, b, a; };                      // c: seen from the camera
static P mix(const P& a, const P& b, float t) { P o; const float *x = &a.c.x, *y = &b.c.x; float* z = &o.c.x; for (int i = 0; i < 15; i++) z[i] = x[i] + (y[i] - x[i]) * t; return o; }
struct Job { const World& w; const View& v; const Options& o; Picture& p; float fx, fy; Stat s; std::vector<Lamp> lamps; const Material* m; float tone = 1; };

// haze (for Unity's Standard material): its highlights as BRDF1_Unity_PBS works them out in gamma mode; even a dull surface has them, as a soft grey veil. The plain light then also follows Unity's (Disney's) formula
static V3 lightAt(const Job& j, V3 p, V3 n, V3* haze = nullptr, float gloss = 0) {
  V3 sum; if (j.o.bright) { float k = .35f + .65f * std::max(0.f, dot(n, norm({.4f, .8f, -.45f}))); return {k, k, k}; }
  for (auto& L : j.lamps) {
    const Light& l = *L.l; V3 d; float a = L.power; if (l.type == 1) d = l.dir * -1; else { d = l.pos - p; float r2 = dot(d, d), x2 = r2 / (l.range * l.range); if (x2 >= 1) continue; a *= 1 / (1 + 25 * x2) * std::min(1.f, (1 - sqrtf(x2)) * 5); if (r2 > 0) d = d * (1 / sqrtf(r2)); }      // Unity's falloff table, as a formula
    float k = dot(n, d); if (k <= 0) continue;
    if (l.type == 0) { V3 q = p - l.pos; float z = dot(q, l.dir); if (z <= 0) continue; float s = 1 / (z * tanf(l.angle * .5f * RAD) * 2), u = dot(q, L.right) * s + .5f, v = dot(q, l.up) * s + .5f; if (u < 0 || u > 1 || v < 0 || v > 1) continue;
      if (l.cookie >= 0) a *= sample(j.w.tex[l.cookie], u, v).a; else { float e = 2 * sqrtf((u - .5f) * (u - .5f) + (v - .5f) * (v - .5f)); a *= std::clamp((1 - e) * 5, 0.f, 1.f); } }
    if (haze) { V3 v = norm(j.v.pos - p), h = norm(v + d); const float nv = fabsf(dot(n, v)), nh = std::clamp(dot(n, h), 0.f, 1.f), lh = std::clamp(dot(d, h), 0.f, 1.f), rough = 1 - gloss, r = std::max(rough * rough, .002f), f5 = powf(1 - lh, 5), f90 = .5f + 2 * lh * lh * rough, V = .5f / (k * (nv * (1 - r) + r) + nv * (k * (1 - r) + r) + 1e-5f), q = (nh * r * r - nh) * nh + 1, D = r * r / (q * q + 1e-7f);
      *haze = *haze + l.col * (a * k * sqrtf(std::max(1e-4f, V * D)) * (.2209163f + .7790837f * f5)); k *= (1 + (f90 - 1) * powf(1 - k, 5)) * (1 + (f90 - 1) * powf(1 - nv, 5)); }
    sum = sum + l.col * (a * k);
  }
  return sum;
}
static void tri(Job& j, const P& a, const P& b, const P& c) {
  Picture& o = j.p; const P* t[3] = {&a, &b, &c}; float X[3], Y[3], Z[3]; for (int i = 0; i < 3; i++) { Z[i] = 1 / t[i]->c.z; X[i] = o.w * .5f + t[i]->c.x * Z[i] * j.fx; Y[i] = o.h * .5f - t[i]->c.y * Z[i] * j.fy; }
  float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (fabsf(area) < 1e-9f) return;
  int x0 = std::max(0, (int)ceilf(std::min({X[0], X[1], X[2]}) - .5f)), x1 = std::min(o.w - 1, (int)floorf(std::max({X[0], X[1], X[2]}) - .5f)), y0 = std::max(0, (int)ceilf(std::min({Y[0], Y[1], Y[2]}) - .5f)), y1 = std::min(o.h - 1, (int)floorf(std::max({Y[0], Y[1], Y[2]}) - .5f)); if (x0 > x1 || y0 > y1) return;
  j.s.drawn++; const Material& m = *j.m; const Texture* tx = m.tex >= 0 ? &j.w.tex[m.tex] : nullptr; const Texture* et = m.emTex >= 0 ? &j.w.tex[m.emTex] : nullptr; float ia = 1 / area, base = m.kind == STANDARD ? .7790837f : 1; bool own = m.kind == UNLIT || m.name == "ProBuilderDefault";      // the only shaders that look at the corners' colours      // Standard keeps 22 % for highlights in gamma mode
  for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
    float px = x + .5f, py = y + .5f, w0 = ((X[1] - px) * (Y[2] - py) - (X[2] - px) * (Y[1] - py)) * ia, w1 = ((X[2] - px) * (Y[0] - py) - (X[0] - px) * (Y[2] - py)) * ia, w2 = 1 - w0 - w1; if (w0 < 0 || w1 < 0 || w2 < 0) continue;
    float iz = w0 * Z[0] + w1 * Z[1] + w2 * Z[2]; int at = y * o.w + x; if (iz <= o.z[at] || iz * j.v.far_ < 1) continue;
    float k0 = w0 * Z[0] / iz, k1 = w1 * Z[1] / iz, k2 = 1 - k0 - k1; auto f = [&](float P::* q) { return a.*q * k0 + b.*q * k1 + c.*q * k2; }; C4 s{1, 1, 1, 1}, e{1, 1, 1, 1}; float u = f(&P::u) * m.st[0] + m.st[2], v = f(&P::v) * m.st[1] + m.st[3]; if (tx) s = sample(*tx, u, v); if (et) e = sample(*et, u, v);
    float alpha = s.a * m.tint[3] * (m.mode ? 1 : 0); if (m.mode == 1 && alpha < m.cut) continue; s.r *= m.tint[0]; s.g *= m.tint[1]; s.b *= m.tint[2]; if (own) { s.r *= f(&P::r); s.g *= f(&P::g); s.b *= f(&P::b); } V3 l{1, 1, 1}, h;
    if (m.kind != UNLIT) l = lightAt(j, a.w * k0 + b.w * k1 + c.w * k2, norm(a.n * k0 + b.n * k1 + c.n * k2), m.kind == STANDARD && j.o.haze ? &h : nullptr, m.gloss) * (base * j.tone);
    float q[3] = {s.r * l.x + e.r * m.em[0] + h.x, s.g * l.y + e.g * m.em[1] + h.y, s.b * l.z + e.b * m.em[2] + h.z}; uint32_t old = o.px[at], out = 0xff000000u;
    for (int i = 0; i < 3; i++) { float z = std::clamp(q[i], 0.f, 1.f); if (m.mode == 2) z = z * alpha + (old >> i * 8 & 255) / 255.f * (1 - alpha); if (m.mode == 3) z = fminf(z + (old >> i * 8 & 255) / 255.f, 1); out |= (uint32_t)(z * 255 + .5f) << i * 8; }
    o.px[at] = out; if (m.mode < 2) o.z[at] = iz;
  }
}
static P place(const Job& j, const Vtx& v, const M34& m, const V3 nm[3]) { P p; p.w = m.pt(v.p); V3 d = p.w - j.v.pos; p.c = {dot(d, j.v.right), dot(d, j.v.up), dot(d, j.v.fwd)}; p.n = nm[0] * v.n.x + nm[1] * v.n.y + nm[2] * v.n.z; p.u = v.u; p.v = v.v; p.r = v.r; p.g = v.g; p.b = v.b; p.a = v.a; return p; }
static void clipTri(Job& j, const P& a, const P& b, const P& c, float side) {
  j.s.tris++; if (dot(cross(b.w - a.w, c.w - a.w), j.v.pos - a.w) * side <= 0) return; const P* t[3] = {&a, &b, &c}; P o[4]; int n = 0; float N = j.v.near_; float ex = j.p.w * .5f / j.fx, ey = j.p.h * .5f / j.fy;
  auto out = [&](auto f) { return f(a) && f(b) && f(c); }; if (out([&](const P& p) { return p.c.z < N; }) || out([&](const P& p) { return p.c.z > j.v.far_; }) || out([&](const P& p) { return p.c.x > p.c.z * ex; }) || out([&](const P& p) { return -p.c.x > p.c.z * ex; }) || out([&](const P& p) { return p.c.y > p.c.z * ey; }) || out([&](const P& p) { return -p.c.y > p.c.z * ey; })) return;
  for (int i = 0; i < 3; i++) { const P &p = *t[i], &q = *t[(i + 1) % 3]; bool in = p.c.z >= N, next = q.c.z >= N; if (in) o[n++] = p; if (in != next) o[n++] = mix(p, q, (N - p.c.z) / (q.c.z - p.c.z)); }
  for (int i = 2; i < n; i++) tri(j, o[0], o[i - 1], o[i]);
}
static void pick(Job& j, int layer) { j.lamps.clear(); for (size_t i = 0; i < j.w.light.size(); i++) { auto& l = j.w.light[i]; float k = j.o.power.empty() ? (float)l.on : j.o.power[i]; if (k > 0 && (l.mask >> layer & 1)) j.lamps.push_back({&l, k * l.power, cross(l.up, l.dir)}); } }
static bool out(const Job& j, V3 c, float r) { V3 d = c - j.v.pos; float z = dot(d, j.v.fwd), ex = j.p.w * .5f / j.fx, ey = j.p.h * .5f / j.fy; return z < -r || z - r > j.v.far_ || fabsf(dot(d, j.v.right)) > std::max(z, 0.f) * ex + r * sqrtf(1 + ex * ex) || fabsf(dot(d, j.v.up)) > std::max(z, 0.f) * ey + r * sqrtf(1 + ey * ey); }
static void drawMesh(Job& j, const Mesh& m, const std::vector<int>& mats, const M34& t, int pass) {
  float det = t.det(); if (fabsf(det) < 1e-12f) return; V3 x = t.col(0), y = t.col(1), z = t.col(2), nm[3] = {cross(y, z), cross(z, x), cross(x, y)}; if (det < 0) for (auto& q : nm) q = q * -1; static thread_local std::vector<P> ps; ps.resize(m.v.size()); bool ready = false;
  for (size_t k = 0; k < mats.size(); k++) { j.m = &j.w.mat[mats[k]]; if (j.m->kind >= TEXT || (j.m->mode >= 2) != (pass == 1)) continue; if (!ready) { for (size_t i = 0; i < ps.size(); i++) ps[i] = place(j, m.v[i], t, nm); ready = true; }
    const Sub& s = m.subs[std::min(k, m.subs.size() - 1)]; for (int i = s.at; i + 2 < s.at + s.n; i += 3) clipTri(j, ps[m.idx[i]], ps[m.idx[i + 1]], ps[m.idx[i + 2]], det < 0 ? -1 : 1); }
}
static void ground(Job& j) {
  const Ground& g = j.w.ground; static thread_local Material m; m = {"ground", DIFFUSE, g.tex, -1, 0, {1, 1, 1, 1}, {0, 0, 0}, {1, 1, 0, 0}, .5f}; float R = std::min(j.v.far_, 400.f); auto lim = [&](float p, float o, float s) { return std::clamp((int)floorf((p - o) / s), 0, g.res - 2); };
  int x0 = lim(j.v.pos.x - R, g.pos.x, g.scale.x), x1 = lim(j.v.pos.x + R, g.pos.x, g.scale.x), z0 = lim(j.v.pos.z - R, g.pos.z, g.scale.z), z1 = lim(j.v.pos.z + R, g.pos.z, g.scale.z); static const V3 I[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; static const M34 one = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}};
  auto at = [&](int x, int z) { Vtx v{}; v.p = {g.pos.x + x * g.scale.x, g.at(x, z), g.pos.z + z * g.scale.z}; v.n = norm({(g.at(x - 1, z) - g.at(x + 1, z)) / (2 * g.scale.x), 1, (g.at(x, z - 1) - g.at(x, z + 1)) / (2 * g.scale.z)}); v.u = x * g.scale.x / g.tile[0]; v.v = z * g.scale.z / g.tile[1]; v.r = v.g = v.b = v.a = 1; return place(j, v, one, I); };
  for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) { V3 mid{g.pos.x + (x + .5f) * g.scale.x, g.at(x, z), g.pos.z + (z + .5f) * g.scale.z}; if (out(j, mid, 40)) continue; j.m = &m; P a = at(x, z), b = at(x, z + 1), c = at(x + 1, z + 1), d = at(x + 1, z); clipTri(j, a, b, c, 1); clipTri(j, a, c, d, 1); }
  static thread_local std::vector<int> mat(1); for (auto& t : g.trees) { const Proto& p = g.protos[(int)t.proto]; V3 q{g.pos.x + t.x, g.pos.y + t.y, g.pos.z + t.z}; V3 d = q - j.v.pos; if (dot(d, d) > std::min(g.far_, R) * std::min(g.far_, R) || out(j, q, 12)) continue; j.s.trees++; mat[0] = p.mat;
    float c = cosf(t.turn), s = sinf(t.turn), sx = t.w * p.scale.x, sy = t.h * p.scale.y, sz = t.w * p.scale.z; M34 m{{c * sx, 0, s * sz, q.x, 0, sy, 0, q.y, -s * sx, 0, c * sz, q.z}}; j.tone = t.tone; drawMesh(j, j.w.mesh[p.mesh], mat, m, 0); } j.tone = 1;
}
static void line(Job& j, V3 a, V3 b, uint32_t col) { auto cam = [&](V3 p) { V3 d = p - j.v.pos; return V3{dot(d, j.v.right), dot(d, j.v.up), dot(d, j.v.fwd)}; }; V3 p = cam(a), q = cam(b); float N = j.v.near_; if (p.z < N && q.z < N) return; if (p.z < N) p = p + (q - p) * ((N - p.z) / (q.z - p.z)); if (q.z < N) q = q + (p - q) * ((N - q.z) / (p.z - q.z));
  float x0 = j.p.w * .5f + p.x / p.z * j.fx, y0 = j.p.h * .5f - p.y / p.z * j.fy, x1 = j.p.w * .5f + q.x / q.z * j.fx, y1 = j.p.h * .5f - q.y / q.z * j.fy; int n = (int)std::min(4000.f, std::max(fabsf(x1 - x0), fabsf(y1 - y0))) + 1; for (int i = 0; i <= n; i++) { float t = (float)i / n; int x = (int)(x0 + (x1 - x0) * t), y = (int)(y0 + (y1 - y0) * t); if (x >= 0 && y >= 0 && x < j.p.w && y < j.p.h) j.p.px[y * j.p.w + x] = col; } }
Stat render(const World& w, const View& v, const Options& o, Picture& p) {
  std::fill(p.px.begin(), p.px.end(), 0xff000000u); std::fill(p.z.begin(), p.z.end(), 0.f); float f = p.h * .5f / tanf(v.fov * .5f * RAD); Job j{w, v, o, p, f, f, {}, {}, nullptr, 1}; auto has = [](const std::vector<int>& l, int id) { return std::find(l.begin(), l.end(), id) != l.end(); };
  if (o.ground && w.ground.res && (v.mask >> w.ground.layer & 1)) { pick(j, w.ground.layer); ground(j); }
  for (int pass = 0; pass < 2; pass++) for (auto& d : w.draw) { if (!(v.mask >> d.layer & 1) || has(o.hide, d.id) || (!(d.on && d.shown) && !has(o.show, d.id))) continue; const Mesh& m = w.mesh[d.mesh]; if (m.v.empty()) continue; pick(j, d.layer); if (!pass) j.s.objects++; drawMesh(j, m, d.mats, d.m, pass); }
  if (o.zones) for (auto& z : w.zone) for (int i = 0; i < 8; i++) for (int b = 1; b < 8; b <<= 1) if (!(i & b)) { auto c = [&](int k) { return z.m.pt({(k & 1 ? .5f : -.5f), (k & 2 ? .5f : -.5f), (k & 4 ? .5f : -.5f)}); }; line(j, c(i), c(i | b), 0xff00ffffu); }
  return j.s;
}
void darkEdges(Picture& p, float intensity, float smoothness) { for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) { float a = std::min(1.f, fabsf((x + .5f) / p.w - .5f) * intensity * 3), b = std::min(1.f, fabsf((y + .5f) / p.h - .5f) * intensity * 3), k = powf(std::max(0.f, 1 - a * a - b * b), smoothness * 5 / 2.2f);
    /* Unity darkens in linear light */ uint32_t c = p.px[y * p.w + x], o = 0xff000000u; for (int i = 0; i < 24; i += 8) o |= (uint32_t)((c >> i & 255) * k + .5f) << i; p.px[y * p.w + x] = o; } }
void grade(Picture& p, float contrast, float colour) {      // Unity's grading without a tone curve: contrast around 0.18 in linear light, then colour strength
  auto lin = [](float c) { return c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); }; auto gam = [](float c) { return c <= .0031308f ? c * 12.92f : 1.055f * powf(c, 1 / 2.4f) - .055f; };
  for (auto& c : p.px) { float q[3], y = 0; static const float Y[3] = {.2126f, .7152f, .0722f}; for (int i = 0; i < 3; i++) { q[i] = lin((c >> i * 8 & 255) / 255.f); q[i] = q[i] > 0 ? .18f * powf(q[i] / .18f, contrast) : 0; y += q[i] * Y[i]; } uint32_t o = 0xff000000u; for (int i = 0; i < 3; i++) o |= (uint32_t)(std::clamp(gam(std::max(0.f, y + (q[i] - y) * colour)), 0.f, 1.f) * 255 + .5f) << i * 8; c = o; }
}
void greyscale(Picture& p) { for (auto& c : p.px) { uint32_t g = (uint32_t)((c & 255) * .22f + (c >> 8 & 255) * .707f + (c >> 16 & 255) * .071f + .5f); c = 0xff000000u | g * 0x10101u; } }
bool savePng(const Picture& p, const char* path) {
  std::vector<uint8_t> raw; for (int y = 0; y < p.h; y++) { raw.push_back(0); for (int x = 0; x < p.w; x++) { uint32_t c = p.px[y * p.w + x]; raw.push_back(c); raw.push_back(c >> 8); raw.push_back(c >> 16); } } uLongf n = compressBound(raw.size()); std::vector<uint8_t> z(n); if (compress2(z.data(), &n, raw.data(), raw.size(), 6) != Z_OK) return false;
  FILE* f = fopen(path, "wb"); if (!f) return false; auto be = [](uint8_t* b, uint32_t v) { b[0] = v >> 24; b[1] = v >> 16; b[2] = v >> 8; b[3] = v; }; auto chunk = [&](const char* t, const uint8_t* d, uint32_t len) { uint8_t b[4]; be(b, len); fwrite(b, 1, 4, f); uLong c = crc32(crc32(0, (const Bytef*)t, 4), d, len); fwrite(t, 1, 4, f); if (len) fwrite(d, 1, len, f); be(b, (uint32_t)c); fwrite(b, 1, 4, f); };
  fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); uint8_t h[13] = {}; be(h, p.w); be(h + 4, p.h); h[8] = 8; h[9] = 2; chunk("IHDR", h, 13); chunk("IDAT", z.data(), (uint32_t)n); chunk("IEND", h, 0); return fclose(f) == 0;
}
