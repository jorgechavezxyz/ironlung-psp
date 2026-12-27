#include "photo.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
static const float RAD = 3.14159265f / 180, NEAR = .3f, FAR = 50;
static inline int down(float v) { int i = (int)v; return i - (v < i); }
static inline float quickLog2(float v) { union { float f; uint32_t i; } q = {v}; float e = (float)((int)(q.i >> 23) - 127); q.i = (q.i & 0x7fffff) | 0x3f800000; return e + (q.f - 1) * (1.33f - .33f * (q.f - 1)); }
bool Photo::open(const void* data, uint32_t bytes) {
  f = (const PhotoFile*)data; if (!f->ok(bytes)) return false; int n = 0; for (int i = 0; i < 256; i++) after[i] = (uint8_t)i; auto M = f->at<GreyMesh>(f->mesh); for (int i = 0; i < f->nMesh; i++) n = std::max(n, M[i].nVert); nBuf = n;
  z = (float*)malloc(W * H * 4); grey = (uint8_t*)malloc(W * H); noise = f->at<uint8_t>(f->noise); buf = (C*)malloc(n * sizeof(C)); line = (float*)malloc((W + 20) * 4 * 6); if (!z || !grey || !buf || !line) return false;
  static const int SW[4] = {160, 80, 40, 20}, SH[4] = {90, 45, 23, 12}; float* m = (float*)malloc((14400 + 3600 + 920 + 240) * 8 + 14400 * 4); if (!m) return false; for (int i = 0; i < 4; i++) { const int c = SW[i] * SH[i]; size[i] = {SW[i], SH[i], m, m + c}; m += c * 2; } soft = m; for (int i = 0; i <= 256; i++) dim[i] = powf(i / 256.f, .86f);      // dim: the shading comes before the contrast of -14, which is already in the picture
  static const float LU[9] = {-.002f, -.0009f, .0038f, .0178f, .0445f, .0817f, .1214f, .1519f, .1634f}, CH[9] = {.0046f, .0082f, .0182f, .0353f, .0501f, .0832f, .1062f, .1222f, .128f}; memset(luma, 0, sizeof luma); memset(chroma, 0, sizeof chroma);
  for (int i = 0; i < 9; i++) for (int s = -1; s < 2; s += 2) { if (i == 8 && s > 0) continue; float p = s * (8 - i) * 1.25f; int k = (int)floorf(p); float g = p - k; for (int e = 0; e < 2; e++) { float w = e ? g : 1 - g; if (w > 0) { luma[k + e + 10] += LU[i] * w; chroma[k + e + 10] += CH[i] * w; } } }      // taps 1.25 points apart, read between two points
  for (int i = 0; i < 6; i++) { float p = (i + .5f) * 1.0472f + 1.0472f; wave[0][i] = cosf(p) * 1.33333f; wave[1][i] = sinf(p) * 1.33333f; }      // the colour carrier: 60 degrees a point, 120 a line, read at their middle
  for (int i = 0; i <= 1024; i++) { float v = i / 512.f, l = v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); l = l > 0 ? .18f * powf(l / .18f, .86f) : 0; v = l <= .0031308f ? l * 12.92f : 1.055f * powf(l, 1 / 2.4f) - .055f; contrast[i] = (uint8_t)std::clamp(v * 255 * .998f + .5f, 0.f, 255.f); }      // contrast -14, then the grey filter
  return true;
}
void Photo::start(float x, float y, float zz, float yaw, float pitch, bool gone, bool eye) {
  hide = gone; eyes = eye;  float a = yaw * RAD, b = pitch * RAD, sa = sinf(a), ca = cosf(a), sb = sinf(b), cb = cosf(b); eyeYaw = yaw; cam[0] = x; cam[1] = y; cam[2] = zz; const float r[9] = {ca, 0, -sa, sa * sb, cb, ca * sb, sa * cb, -sb, ca * cb}; memcpy(R, r, sizeof R);
  float t = tanf(30 * RAD); fy = H * .5f / t; fx = W * .5f / t; lampScale = 1 / (2 * tanf(f->lampAngle * .5f * RAD)); fog = fogRow = part = row = 0; stage = 0; nBig = 0; longest = 0; at = sub = 0; tris = trees = 0; auto lim = [&](float p, int k) { return std::clamp((int)floorf((p - f->gPos[k]) / f->gScale[k]), 0, f->res - 2); }; x0 = lim(x - FAR, 0); x1 = lim(x + FAR, 0); z0 = lim(zz - FAR, 2); z1 = lim(zz + FAR, 2);
}
float Photo::depth(float x, float y, float zz) const { return (x - cam[0]) * R[6] + (y - cam[1]) * R[7] + (zz - cam[2]) * R[8]; }
bool Photo::outside(const float* m, float r) const { float dx = m[0] - cam[0], dy = m[1] - cam[1], dz = m[2] - cam[2], zz = dx * R[6] + dy * R[7] + dz * R[8]; if (zz < -r || zz - r > FAR) return true; float e = std::max(zz, 0.f) * .57735f + r * 1.1547f; return fabsf(dx * R[0] + dy * R[1] + dz * R[2]) > e || fabsf(dx * R[3] + dy * R[4] + dz * R[5]) > e; }
void Photo::put(C& c, const float* p, const float* n) const { float x = p[0] - cam[0], y = p[1] - cam[1], zz = p[2] - cam[2]; c.x = x * R[0] + y * R[1] + zz * R[2]; c.y = x * R[3] + y * R[4] + zz * R[5]; c.z = x * R[6] + y * R[7] + zz * R[8]; c.nx = n[0] * R[0] + n[1] * R[1] + n[2] * R[2]; c.ny = n[0] * R[3] + n[1] * R[4] + n[2] * R[5]; c.nz = n[0] * R[6] + n[1] * R[7] + n[2] * R[8]; }
void Photo::triangle(const C& a, const C& b, const C& c, const GreyTex* t, float base) {
  const C* v[3] = {&a, &b, &c}; if ((a.z < NEAR && b.z < NEAR && c.z < NEAR) || (a.z > FAR && b.z > FAR && c.z > FAR)) return; const float E = .57735f; if ((a.x > a.z * E && b.x > b.z * E && c.x > c.z * E) || (-a.x > a.z * E && -b.x > b.z * E && -c.x > c.z * E) || (a.y > a.z * E && b.y > b.z * E && c.y > c.z * E) || (-a.y > a.z * E && -b.y > b.z * E && -c.y > c.z * E)) return;
  if (a.z >= NEAR && b.z >= NEAR && c.z >= NEAR) { raster(a, b, c, t, base); return; }
  C o[4]; int n = 0; for (int i = 0; i < 3; i++) { const C &p = *v[i], &q = *v[(i + 1) % 3]; bool in = p.z >= NEAR; if (in) o[n++] = p; if (in != (q.z >= NEAR)) { float k = (NEAR - p.z) / (q.z - p.z); const float *s = &p.x, *e = &q.x; float* d = &o[n++].x; for (int j = 0; j < 8; j++) d[j] = s[j] + (e[j] - s[j]) * k; } } for (int i = 2; i < n; i++) raster(o[0], o[i - 1], o[i], t, base);
}
// large triangles wait in a list and are drawn a few lines at a time, so that no picture of the room comes late. row: which part
void Photo::raster(const C& a, const C& b, const C& c, const GreyTex* t, float base, int row) {
  const C* v[3] = {&a, &b, &c}; float X[3], Y[3], Z[3]; for (int i = 0; i < 3; i++) { Z[i] = 1 / v[i]->z; X[i] = W * .5f + v[i]->x * Z[i] * fx; Y[i] = H * .5f - v[i]->y * Z[i] * fy; }
  float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (area <= 1e-6f) return;      // clockwise in Unity = towards us
  int ax = std::max(0, (int)ceilf(std::min({X[0], X[1], X[2]}) - .5f)), bx = std::min(W - 1, down(std::max({X[0], X[1], X[2]}) - .5f)), ay = std::max(0, (int)ceilf(std::min({Y[0], Y[1], Y[2]}) - .5f)), by = std::min(H - 1, down(std::max({Y[0], Y[1], Y[2]}) - .5f)); if (ax > bx || ay > by) { if (row >= 0) big[nBig - 1].row = 999; return; }
  if (row < 0) { tris++; if ((bx - ax + 1) * (by - ay + 1) > 250 && nBig < 48) { big[nBig++] = {a, b, c, t, base, 0}; return; } } else { int step = std::max(1, 250 / (bx - ax + 1)); ay += row; if (ay + step <= by) { by = ay + step - 1; big[nBig - 1].row = row + step; } else big[nBig - 1].row = 999; if (ay > by) return; }
  float ia = 1 / area, d0x = (Y[1] - Y[2]) * ia, d1x = (Y[2] - Y[0]) * ia;  const uint8_t* cookie = f->at<uint8_t>(f->cookie); const uint8_t* px[10]; int tw = 0, th = 0, levels = 0; bool point = true; float lod = 0;
  if (t) { tw = t->w; th = t->h; levels = t->levels; point = t->point; for (int i = 0; i < levels; i++) px[i] = f->at<uint8_t>(t->level[i]); if (levels > 1) { float w3 = Z[0] * Z[1] * Z[2], j = fabsf((b.u - a.u) * (c.v - a.v) - (c.u - a.u) * (b.v - a.v)) * ia * tw * th * w3; lod = j > 0 ? .5f * quickLog2(j) : -9; } }      // size of a screen point in texture points: lod + 1.5 log2(depth)
  float ir = 1 / f->lampRange, power = f->lampPower * fabsf(base); const bool standard = base < 0;      // Unity's Standard material (bones, rocks): its plain light grows towards the edges, and a grey veil lies over it (raster.cpp has the whole formula; here for a dull surface with the lamp near the camera)
  for (int y = ay; y <= by; y++) {
    float py = y + .5f, w0 = ((X[1] - ax - .5f) * (Y[2] - py) - (X[2] - ax - .5f) * (Y[1] - py)) * ia, w1 = ((X[2] - ax - .5f) * (Y[0] - py) - (X[0] - ax - .5f) * (Y[2] - py)) * ia; int s = ax, e = bx;
    auto edge = [&](float w, float d) { if (d > 0) { if (w < 0) s = std::max(s, ax + (int)std::min(ceilf(-w / d), 9999.f)); } else if (d < 0) e = std::min(e, ax + (int)std::max(std::min(floorf(-w / d), 9999.f), -1.f)); else if (w < 0) e = -1; }; edge(w0, d0x); edge(w1, d1x); edge(1 - w0 - w1, -d0x - d1x);
    float* zr = z + y * W; uint8_t* gr = grey + y * W; float ry = (H * .5f - py) / fy;
    for (int x = s; x <= e; x++) {
      float q0 = w0 + d0x * (x - ax), q1 = w1 + d1x * (x - ax), iz = q0 * Z[0] + q1 * Z[1] + (1 - q0 - q1) * Z[2]; if (iz <= zr[x] || iz * FAR < 1) continue; float d = 1 / iz, k0 = q0 * Z[0] * d, k1 = q1 * Z[1] * d, k2 = 1 - k0 - k1, tone = 1;
      if (t) { float u = a.u * k0 + b.u * k1 + c.u * k2, vv = a.v * k0 + b.v * k1 + c.v * k2;
        if (point) { int ix = down(u * tw) & (tw - 1), iy = down(vv * th) & (th - 1); tone = px[0][iy * tw + ix]; }
        else { int l = 0; float fl = 0; if (levels > 1) { float g = lod + 1.5f * quickLog2(d); g = g < 0 ? 0 : g > levels - 1 ? levels - 1 : g; l = (int)(g + .5f); (void)fl; } int lw = std::max(tw >> l, 1), lh = std::max(th >> l, 1); float gx = u * lw - .5f, gy = vv * lh - .5f; int ix = down(gx), iy = down(gy); gx -= ix; gy -= iy; const uint8_t *r0 = px[l] + (iy & (lh - 1)) * lw, *r1 = px[l] + (iy + 1 & (lh - 1)) * lw; int i0 = ix & (lw - 1), i1 = ix + 1 & (lw - 1); tone = (r0[i0] * (1 - gx) + r0[i1] * gx) * (1 - gy) + (r1[i0] * (1 - gx) + r1[i1] * gx) * gy; }
        tone *= 1 / 255.f; }
      float cx = (x + .5f - W * .5f) / fx * d, cy = ry * d, lx = -cx, ly = -.625f - cy, lz = -d, r2 = lx * lx + ly * ly + lz * lz, nx = a.nx * k0 + b.nx * k1 + c.nx * k2, ny = a.ny * k0 + b.ny * k1 + c.ny * k2, nz = a.nz * k0 + b.nz * k1 + c.nz * k2, nl = nx * lx + ny * ly + nz * lz; float shade = 0, veil = 0;
      if (nl > 0) { float g = lampScale * iz, cu = cx * g + .5f, cv = (cy + .625f) * g + .5f; if (cu >= 0 && cu < 1 && cv >= 0 && cv < 1) { float x2 = r2 * ir * ir, gx = cu * 128 - .5f, gy = cv * 128 - .5f; int ix = down(gx), iy = down(gy); gx -= ix; gy -= iy; int i0 = ix < 0 ? 0 : ix, i1 = ix > 126 ? 127 : ix + 1; const uint8_t *r0 = cookie + (iy < 0 ? 0 : iy) * 128, *r1 = cookie + (iy > 126 ? 127 : iy + 1) * 128;
        float ck = ((r0[i0] * (1 - gx) + r0[i1] * gx) * (1 - gy) + (r1[i0] * (1 - gx) + r1[i1] * gx) * gy) * (1 / 255.f), fade = (1 - sqrtf(x2)) * 5; const float n2 = nx * nx + ny * ny + nz * nz, k = nl / sqrtf(r2 * n2), a = power * ck / (1 + 25 * x2) * (fade < 1 ? fade : 1); shade = k * a;
        if (standard) { const float nv = fabsf(nx * cx + ny * cy + nz * d) / sqrtf((cx * cx + cy * cy + d * d) * n2), p = 1 - k, q = 1 - nv, p2 = p * p, q2 = q * q; veil = shade * (.2209163f / .7790837f) * sqrtf(.5f / (k + nv + 1e-5f)); shade *= (1 + 1.5f * p2 * p2 * p) * (1 + 1.5f * q2 * q2 * q); } } }
      int g = (int)((tone * shade + veil) * 512 + .5f); zr[x] = iz; gr[x] = contrast[g > 1024 ? 1024 : g];
    }
  }
}
void Photo::ground(int row) {
  const int16_t* h = f->at<int16_t>(f->height); int res = f->res; const float *P = f->gPos, *S = f->gScale; const float up = S[1] / 32766; auto H_ = [&](int x, int zz) { return h[std::clamp(zz, 0, res - 1) * res + std::clamp(x, 0, res - 1)] * up; }; const GreyTex* t = f->at<GreyTex>(f->tex) + f->groundTex; float wz = P[2] + (row + .5f) * S[2];
  for (int cells = 0; sub <= x1 && cells < 4; sub++) { const int x = sub; float m[3] = {P[0] + (x + .5f) * S[0], 0, wz}; float a = H_(x, row), b = H_(x + 1, row), c = H_(x, row + 1), d = H_(x + 1, row + 1), lo = std::min({a, b, c, d}), hi = std::max({a, b, c, d}); m[1] = P[1] + (lo + hi) * .5f; if (outside(m, 1.4f + (hi - lo) * .5f)) continue; cells++;
    C q[4]; for (int i = 0; i < 4; i++) { int gx = x + (i >> 1), gz = row + (i == 1 || i == 2); float p[3] = {P[0] + gx * S[0], P[1] + H_(gx, gz), P[2] + gz * S[2]}, n[3] = {(H_(gx - 1, gz) - H_(gx + 1, gz)) / (2 * S[0]), 1, (H_(gx, gz - 1) - H_(gx, gz + 1)) / (2 * S[2])}; float l = 1 / sqrtf(n[0] * n[0] + 1 + n[2] * n[2]); for (auto& e : n) e *= l; put(q[i], p, n); q[i].u = gx * S[0] / f->gTile[0]; q[i].v = gz * S[2] / f->gTile[1]; }
    triangle(q[0], q[1], q[2], t, 1); triangle(q[0], q[2], q[3], t, 1); }
}
// a mesh in pieces: first all its corners, then its triangles; true when done
bool Photo::mesh(const GreyMesh& m, const float* M, const GreyTex* t, float base, const float* st, int first, int count) {
  const float* v = f->at<float>(m.vert); const uint16_t* ix = f->at<uint16_t>(m.idx); float c0[3] = {M[0], M[4], M[8]}, c1[3] = {M[1], M[5], M[9]}, c2[3] = {M[2], M[6], M[10]}; auto cr = [](const float* a, const float* b, float* o) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }; float n0[3], n1[3], n2[3]; cr(c1, c2, n0); cr(c2, c0, n1); cr(c0, c1, n2); float det = c0[0] * n0[0] + c0[1] * n0[1] + c0[2] * n0[2], sg = det < 0 ? -1.f : 1.f;
  if (sub < m.nVert) { int e = std::min(m.nVert, sub + 100); for (; sub < e; sub++) { const float* q = v + sub * 8; float p[3] = {M[0] * q[0] + M[1] * q[1] + M[2] * q[2] + M[3], M[4] * q[0] + M[5] * q[1] + M[6] * q[2] + M[7], M[8] * q[0] + M[9] * q[1] + M[10] * q[2] + M[11]}, n[3]; for (int k = 0; k < 3; k++) n[k] = (n0[k] * q[3] + n1[k] * q[4] + n2[k] * q[5]) * sg; float l = n[0] * n[0] + n[1] * n[1] + n[2] * n[2]; l = l > 0 ? 1 / sqrtf(l) : 0; for (auto& e2 : n) e2 *= l; put(buf[sub], p, n); buf[sub].u = q[6] * st[0] + st[2]; buf[sub].v = q[7] * st[1] + st[3]; } return false; }
  int i = (sub - m.nVert) * 3, e = std::min(count, i + 36); for (; i < e; i += 3) { const C &a = buf[ix[first + i]], &b = buf[ix[first + i + 1]], &c = buf[ix[first + i + 2]]; if (det < 0) triangle(a, c, b, t, base); else triangle(a, b, c, t, base); } sub = m.nVert + i / 3; return i >= count;
}
// The game's corner shading (runtime/shade.cpp has it step by step): for each of four sizes, every point looks at 36 others around it and asks how much of a ball around it is filled. The four results are smoothed and multiplied.
// The reach is that of the game's 512 x 512 picture; ours has 320 x 180 points for the same view. A row at a time; true: finished
void Photo::shadeUp(int k, int y) {      // lays size k over the next finer one, or over the picture. Of the four nearest coarse points the one at the same distance counts most
  const Size& s = size[k]; const int w = k ? size[k - 1].w : W; const float* d = k ? size[k - 1].d + y * w : z + y * w; const int y0 = std::min(y >> 1, s.h - 1), y1 = std::clamp(y0 + (y & 1 ? 1 : -1), 0, s.h - 1); const float *d0 = s.d + y0 * s.w, *d1 = s.d + y1 * s.w, *a0 = s.a + y0 * s.w, *a1 = s.a + y1 * s.w; float* a = k ? size[k - 1].a + y * w : nullptr; uint8_t* g = grey + y * W;
  for (int x = 0; x < w; x++) { const int i = std::min(x >> 1, s.w - 1), j = std::clamp(i + (x & 1 ? 1 : -1), 0, s.w - 1); const float e = d[x], b0 = 9 / (fabsf(e - d0[i]) + 1e-5f), b1 = 3 / (fabsf(e - d0[j]) + 1e-5f), b2 = 3 / (fabsf(e - d1[i]) + 1e-5f), b3 = 1 / (fabsf(e - d1[j]) + 1e-5f), v = (b0 * a0[i] + b1 * a0[j] + b2 * a1[i] + b3 * a1[j]) / (b0 + b1 + b2 + b3); if (a) a[x] *= v; else g[x] = (uint8_t)(g[x] * dim[(int)(v * 256)] + .5f); }
}
bool Photo::corners() {
  static const int8_t DX[18] = {2, 0, 4, 0, 1, 1, 2, 2, 3, 3, 1, 1, 3, 3, 2, 2, 4, 4}, DY[18] = {0, 2, 0, 4, 1, -1, 2, -2, 3, -3, 3, -3, 1, -1, 4, -4, 2, -2}; const float FARTHEST = 5e6f; auto next = [&](int rows) { if (++row >= rows) { row = 0; part++; } };
  if (part == 0) { float* q = z + row * W; for (int x = 0; x < W; x++) q[x] = q[x] > 0 ? 1 / q[x] : FARTHEST; next(H); }
  else if (part == 1) { for (int k = 0; k < 4; k++) if (row < size[k].h) { const Size& s = size[k]; for (int x = 0; x < s.w; x++) s.d[row * s.w + x] = z[std::min(row << k + 1, H - 1) * W + (x << k + 1)]; } next(size[0].h); }
  else if (part < 6) { const int k = 5 - part, step = 8 << k, cy = std::min(row << k + 1, H - 1); const Size& s = size[k]; const float unit = 512 / step / (20 * .57735f); float thick[18], weight[18], all = 0; int ox[18], oy[18]; for (int i = 0; i < 18; i++) { const float t = sqrtf(1 - .04f * (DX[i] * DX[i] + DY[i] * DY[i])); thick[i] = unit / t; weight[i] = t; all += weight[i]; ox[i] = (int)floorf(DX[i] * step * (W / 512.f) + .5f); oy[i] = (int)floorf(DY[i] * step * (H / 512.f) + .5f); }
    for (int x = 0; x < s.w; x++) { const int cx = x << k + 1; const float c = s.d[row * s.w + x]; float sum = 0; if (c >= FARTHEST) { s.a[row * s.w + x] = 1; continue; } const float inv = 1 / c;
      for (int i = 0; i < 18; i++) { const float range = thick[i] * inv, front = thick[i] - .5f; const float p = z[std::clamp(cy + oy[i], 0, H - 1) * W + std::clamp(cx + ox[i], 0, W - 1)] * range - front, q = z[std::clamp(cy - oy[i], 0, H - 1) * W + std::clamp(cx - ox[i], 0, W - 1)] * range - front, p0 = p > 0 ? 0 : p < -1 ? 1 : -p, q0 = q > 0 ? 0 : q < -1 ? 1 : -q, a = p > q0 ? p : q0, b = q > p0 ? q : p0, t = (a < 1 ? a : 1) + (b < 1 ? b : 1) - p0 * q0; sum += (t > 1 ? 1 : t) * weight[i]; }
      const float v = 1 + 1.64f * (sum / all - 1); s.a[row * s.w + x] = v < 0 ? 0 : v; } next(s.h); }
  else if (part < 18) { const int k = 3 - (part - 6) / 3, what = (part - 6) % 3; const Size& s = size[k]; const float edge = .354f * 1920 / (256 >> k);      // not smoothed where the distance jumps
    if (what < 2) { const float *in = what ? soft : s.a; float* o = what ? s.a : soft; for (int x = 0; x < s.w; x++) { float a[5], d[5]; for (int e = 0; e < 5; e++) { const int i = what ? std::clamp(row + e - 2, 0, s.h - 1) * s.w + x : row * s.w + std::clamp(x + e - 2, 0, s.w - 1); a[e] = in[i]; d[e] = s.d[i]; }
      auto flat = [&](int e) { return fabsf(d[e + 2] - 2 * d[e + 1] + d[e]) < edge; }; const bool l = flat(0), m = flat(1), r = flat(2); const float b = l || m ? a[1] : a[2], c = r || m ? a[3] : a[2]; o[row * s.w + x] = (((l ? a[0] : b) + (r ? a[4] : c)) * .5f + b + a[2] + c) * .25f; } next(s.h); }
    else { shadeUp(k, row); next(k ? size[k - 1].h : H); } }
  return part >= 18;
}
bool Photo::mist() {      // the particle system Void: 100 a second for 0.32 s, thrown outwards, each drawn as a soft streak along its way. Eight rows of one streak at a time; true: finished
  float d0[3] = {cloud[0] - cam[0], cloud[1] - cam[1], cloud[2] - cam[2]}; if (d0[0] * d0[0] + d0[1] * d0[1] + d0[2] * d0[2] > 40 * 40 || fog >= 32) return true; uint32_t s = 77; auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; };
  for (int i = 0; i < fog * 4; i++) rnd();
  { float h = rnd() * 2 - 1, a = rnd() * 6.2831853f, r = sqrtf(1 - h * h), n[3] = {r * cosf(a), h, r * sinf(a)}, t = rnd() * .32f, tone = (.387f + .613f * rnd()) * 255, p[3], v[3]; for (int k = 0; k < 3; k++) { v[k] = n[k] * 7.49f; p[k] = cloud[k] + n[k] * .18f + v[k] * t; } p[1] -= 5.886f * t * t; v[1] -= 11.77f * t; float l = 5.29f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); C e, b; float q[3] = {p[0] - v[0] * l, p[1] - v[1] * l, p[2] - v[2] * l}; put(e, p, n); put(b, q, n); if (e.z < .6f && b.z < .6f) { fog++; fogRow = 0; return false; } if (e.z < .6f || b.z < .6f) { C &g = e.z < b.z ? e : b, &w = e.z < b.z ? b : e; float k = (.6f - g.z) / (w.z - g.z); g.x += (w.x - g.x) * k; g.y += (w.y - g.y) * k; g.z = .6f; }
    float x0_ = W * .5f + e.x / e.z * fx, y0 = H * .5f - e.y / e.z * fy, x1_ = W * .5f + b.x / b.z * fx, y1 = H * .5f - b.y / b.z * fy, z_ = (e.z + b.z) * .5f, half = .5f / z_ * fy, dx = x1_ - x0_, dy = y1 - y0, L = std::max(sqrtf(dx * dx + dy * dy), 1.f); dx /= L; dy /= L; int ax = std::max(0, (int)(std::min(x0_, x1_) - half)), bx = std::min(W - 1, (int)(std::max(x0_, x1_) + half)), ay = std::max(0, (int)(std::min(y0, y1) - half)), by = std::min(H - 1, (int)(std::max(y0, y1) + half));
    const int from = ay + fogRow, to = std::min(by, from + 7); fogRow += 8; if (to >= by) { fog++; fogRow = 0; }
    for (int y = from; y <= to; y++) for (int x = ax; x <= bx; x++) { if (z[y * W + x] < z_) continue; float u = ((x - x0_) * dx + (y - y0) * dy) / L * 2 - 1, w = ((y - y0) * dx - (x - x0_) * dy) / half, d = u * u + w * w; if (d >= 1) continue; d = (1 - d) * (1 - d); uint8_t& g = grey[y * W + x]; g = (uint8_t)(g + (tone - g) * d); } }
  return false;
}
void Photo::tv(int y) {      // the game's aerial, colour carrier and TV: the picture comes out with snow, and with colour where it changes quickly, which the grey filter behind it takes out again
  const int P = 10, N = W + 2 * P; float *Y = line + P, *I = Y + N, *Q = I + N, *L = Q + N, *A = L + N, *B = A + N; const uint8_t *g = grey + y * W, *n = noise + y * W, *edge = f->at<uint8_t>(f->border) + y * W, *cu = f->at<uint8_t>(f->curve); uint32_t* o = out + y * stride;
  for (int x = 0; x < W; x++) { float v = g[x] * (1 / 255.f) + .36f * (n[x] * (1 / 115.f) - 1.1f); int k = (x + y * 2) % 6; Y[x] = v; I[x] = v * wave[0][k]; Q[x] = v * wave[1][k]; }
  for (int i = 1; i <= P; i++) for (float* q : {Y, I, Q}) { q[-i] = q[0]; q[W - 1 + i] = q[W - 1]; }
  for (int x = 0; x < W; x++) { float l = Y[x] * luma[P], i = I[x] * chroma[P], q = Q[x] * chroma[P]; for (int k = 1; k <= P; k++) { l += (Y[x - k] + Y[x + k]) * luma[P + k]; i += (I[x - k] + I[x + k]) * chroma[P + k]; q += (Q[x - k] + Q[x + k]) * chroma[P + k]; } L[x] = l; A[x] = i; B[x] = q; }
  L[-1] = L[-2] = L[0]; L[W] = L[W + 1] = L[W - 1];
  // then the grey filter (0.22, 0.707, 0.071 of the decoded colours: nearly all of their colour cancels out), and last the curves, which make dark points bluish and bright ones warm
  for (int x = 0; x < W; x++) { const float l = L[x] + 1.99f * (2 * L[x] - L[x - 2] - L[x + 2]), g = .998f * l - .0605f * A[x] - .1999f * B[x]; const int i = (int)((g * .98f + .02f) * edge[x] + .5f), k = i < 0 ? 0 : i > 255 ? 255 : i; const float r = cu[k], h = cu[k + 256], b = cu[k + 512], m = .299f * r + .587f * h + .114f * b; Y[x] = m; A[x] = r - m; B[x] = b - m; }
  // the player sees the screen through the game's video effect, whose colour (not its brightness) runs sideways a little: three points here. Measured on the developer's own pictures
  for (float* q : {A, B}) { float p = q[0]; for (int x = 0; x < W; x++) { float c = q[x], n = q[x + 1 < W ? x + 1 : x]; q[x] = (p + c + n) * (1 / 3.f); p = c; } }
  auto to = [&](float v) { int k = (int)(v + .5f); return (uint32_t)after[v < 0 ? 0 : k > 255 ? 255 : k]; }; for (int x = 0; x < W; x++) { float m = Y[x], r = A[x], b = B[x]; o[x] = to(m + r) | to(m - (.299f * r + .114f * b) * (1 / .587f)) << 8 | to(m + b) << 16 | 0xff000000u; }
}
int Photo::other(int tex) const { if (marks) for (auto& s : f->swap) if (s[0] == tex) return s[1]; return tex; }
bool Photo::step(uint32_t (*clock)(), uint32_t limit) {
  uint32_t t0 = clock(); auto T = f->at<GreyTex>(f->tex); auto Ms = f->at<GreyMesh>(f->mesh); static const float plain[4] = {1, 1, 0, 0};
  for (uint32_t before = t0; stage < 5;) { const int was = nBig ? 10 : stage;
    if (nBig) { Big q = big[nBig - 1]; raster(q.a, q.b, q.c, q.t, q.base, q.row); if (big[nBig - 1].row >= 999) nBig--; }
    else if (stage == 0) { memset(z, 0, W * H * 4); memset(grey, 0, W * H); stage = 1; at = z0; sub = x0; }
    else if (stage == 1) { if (at > z1) { stage = 2; at = sub = 0; } else { ground(at); if (sub > x1) { sub = x0; at++; } } }
    else if (stage == 2) { if (at >= f->nDraw) { stage = 3; at = sub = 0; } else if ((hide && at >= f->goneDraw && at < f->goneDraw + f->goneCount) || (at == f->eyeDraw && !eyes)) at++;
      else { auto& d = f->at<GreyDraw>(f->draw)[at]; auto& m = Ms[d.mesh]; const float* M = d.m; float E[12]; if (at == f->eyeDraw) { const float a = eyeYaw * RAD, s = sinf(a), c = cosf(a); for (int k = 0; k < 4; k++) { E[k] = c * M[k] + s * M[8 + k]; E[4 + k] = M[4 + k]; E[8 + k] = c * M[8 + k] - s * M[k]; } for (int k = 0; k < 3; k++) E[k * 4 + 3] += cam[k]; M = E; } if (!sub) { float c[3], s = 0; for (int k = 0; k < 3; k++) { c[k] = M[k * 4] * m.mid[0] + M[k * 4 + 1] * m.mid[1] + M[k * 4 + 2] * m.mid[2] + M[k * 4 + 3]; s = std::max(s, M[k] * M[k] + M[k + 4] * M[k + 4] + M[k + 8] * M[k + 8]); } if (outside(c, sqrtf(s) * m.radius)) { at++; continue; } }
        if (mesh(m, M, d.tex < 0 ? nullptr : T + other(d.tex), d.base, d.st, d.idx, d.nIdx)) { at++; sub = 0; } } }
    else if (stage == 3) {      // trees are sorted into squares of 32 m
      int cx = std::max(0, (int)((cam[0] - f->gPos[0] - FAR) / 32)), cz = std::max(0, (int)((cam[2] - f->gPos[2] - FAR) / 32)), nx = std::min(31, (int)((cam[0] - f->gPos[0] + FAR) / 32)) - cx + 1, nz = std::min(31, (int)((cam[2] - f->gPos[2] + FAR) / 32)) - cz + 1, cell = at >> 16, k = at & 65535; if (nx < 1 || nz < 1 || cell >= nx * nz) { if (corners() && mist()) { stage = 4; at = 0; } goto timed; }
      const uint32_t* c = f->at<uint32_t>(f->cell) + (cz + cell / nx) * 32 + cx + cell % nx; if (c[0] + k >= c[1]) { at = (cell + 1) << 16; continue; } auto& q = f->at<PackedTree>(f->tree)[c[0] + k]; float x = f->gPos[0] + q.x / 64.f, y = f->gPos[1] + q.y / 128.f, zz = f->gPos[2] + q.z / 64.f, a = q.turn * 6.2831853f / 256, ca = cosf(a), sa = sinf(a), sx = q.w * .01f * f->treeScale[0], sy = q.h * .01f * f->treeScale[1], sz = q.w * .01f * f->treeScale[2]; const float M[12] = {ca * sx, 0, sa * sz, x, 0, sy, 0, y, -sa * sx, 0, ca * sz, zz}; auto& m = Ms[f->treeMesh];
      if (!sub) { float c2[3] = {M[0] * m.mid[0] + M[2] * m.mid[2] + x, sy * m.mid[1] + y, M[8] * m.mid[0] + M[10] * m.mid[2] + zz}; if (outside(c2, m.radius * std::max(sx, sy))) { at++; continue; } trees++; } if (mesh(m, M, f->treeTex < 0 ? nullptr : T + f->treeTex, f->treeBase * q.tone * (1 / 255.f), plain, 0, m.nIdx)) { at++; sub = 0; } }
    else { if (at >= H) { stage = 5; break; } tv(at++); }
    timed: uint32_t t = clock(); if (t - before > longest) { longest = t - before; longestStage = was; } before = t; if (t - t0 >= limit) return stage >= 5;
  }
  return true;
}
