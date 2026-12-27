#include "room.h"
#include <cmath>
void LIGHT_OLD(const RoomFile& r, float bulb, const RoomLook& look, RoomVtx* out, const float* fires, int from, int to) {
  int who[10], hot[10], nh = 0; if (fires) for (int i = 0; i < 10; i++) if (fires[i] > .004f) { who[nh] = i; hot[nh++] = (int)(fires[i] * r.warm * 4096 / 255 * 32 / 128 + .5f); } auto H = r.at<uint8_t>(r.fire);
  auto L = r.at<RoomLight>(r.light); auto B = r.at<RoomBatch>(r.batch); const int kk[3] = {(int)(bulb * look.tint[0] * 256 + .5f), (int)(bulb * look.tint[1] * 256 + .5f), (int)(bulb * look.tint[2] * 256 + .5f)};
  for (int b = from; b < r.nBatch && b < to; b++) { auto& q = B[b]; auto C = look.curve[q.flags & DOUBLE ? 1 : 0]; uint32_t a = (uint32_t)(q.alpha * 255 + .5f) << 24;
    for (int i = q.vert, e = q.vert + q.nVert; i < e; i++) { uint32_t c = a; int w = 0; auto h = H + i * 14; for (int j = 0; j < nh; j++) w += h[who[j]] * hot[j]; w >>= 5; for (int j = 0; j < 3; j++) { int v = ((L[i].bulb[j] * kk[j] >> 8) + L[i].fixed[j] + (w ? w * h[10 + j] : 0)) >> 1; c |= (uint32_t)C[v > 4096 ? 4096 : v] << j * 8; } if (look.grey) { uint32_t y = ((c & 255) * 54 + (c >> 8 & 255) * 183 + (c >> 16 & 255) * 19) >> 8; c = a | y * 0x10101u; } out[i].col = c; } }
}
