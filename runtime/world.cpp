#include "world.h"
#include <cmath>
#include <cstdio>
#include <cstring>
V3 norm(V3 a) { float l = sqrtf(dot(a, a)); return l > 0 ? a * (1 / l) : a; }
bool World::load(const char* path) {
  FILE* f = fopen(path, "rb"); if (!f) return false; bool ok = true;
  auto rd = [&](void* p, size_t n) { if (n && fread(p, 1, n, f) != n) ok = false; }; auto str = [&] { char b[33] = {}; rd(b, 32); return std::string(b); }; char id[4]; int n[8]; rd(id, 4); rd(n, 32); if (!ok || memcmp(id, "ILW1", 4)) { fclose(f); return false; }
  tex.resize(n[0]); for (auto& t : tex) { t.name = str(); rd(&t.w, 16); if (!ok || t.w < 1 || t.h < 1 || t.w > 4096 || t.h > 4096) { ok = false; break; } t.px.resize((size_t)t.w * t.h * 4); rd(t.px.data(), t.px.size()); }
  if (ok) { mat.resize(n[1]); for (auto& m : mat) { m.name = str(); rd(&m.kind, 16); rd(m.tint, 48); static const struct { const char* n; float g; } G[] = {{"LightMat1", .5f}, {"TerminalScreenMat", .476f}, {"ProBuilderDefault", .48f}}; for (auto& g : G) if (m.name == g.n) m.gloss = g.g; } }      // _Glossiness; all others of the kind STANDARD have 0
  if (ok) { mesh.resize(n[2]); for (auto& m : mesh) { m.name = str(); int c[3]; rd(c, 12); if (!ok) break; m.v.resize(c[0]); m.subs.resize(c[1]); m.idx.resize(c[2]); rd(m.v.data(), c[0] * sizeof(Vtx)); rd(m.subs.data(), c[1] * 8); rd(m.idx.data(), c[2] * 4); } }
  if (ok) { draw.resize(n[3]); for (auto& d : draw) { d.name = str(); rd(&d.id, 20); int k = 0; rd(&k, 4); if (!ok) break; rd(d.m.m, 48); d.mats.resize(k); rd(d.mats.data(), k * 4); } }
  if (ok) { light.resize(n[4]); for (auto& l : light) { l.name = str(); rd(&l.on, 16); rd(&l.pos, 60); } }
  if (ok) { cam.resize(n[5]); for (auto& c : cam) { c.name = str(); rd(&c.on, 8); rd(c.m.m, 48); rd(&c.fov, 28); } }
  if (ok) { zone.resize(n[7]); for (auto& z : zone) { z.name = str(); rd(z.m.m, 48); } }
  if (ok && n[6]) { auto& g = ground; int c[5]; rd(c, 20); if (ok) { g.res = c[0]; g.layer = c[1]; g.tex = c[2]; rd(&g.pos, 36); g.h.resize((size_t)g.res * g.res); rd(g.h.data(), g.h.size() * 2); g.protos.resize(c[3]); rd(g.protos.data(), c[3] * 20); g.trees.resize(c[4]); rd(g.trees.data(), c[4] * 32); } }
  if (ok && fgetc(f) != EOF) ok = false; fclose(f); return ok;
}
