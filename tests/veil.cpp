// veil.cpp: the light on the glass of the two screens. Kept values must end up the same as values worked out from nothing, and never jump
#include "../runtime/room.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
int main() {
  std::string f = std::string(getenv("WORK") ? getenv("WORK") : std::string(getenv("HOME")) + "/port-work/ironlung") + "/data/psp/room.bin"; FILE* h = fopen(f.c_str(), "rb"); if (!h) return 1; fseek(h, 0, SEEK_END); std::vector<uint64_t> b(ftell(h) / 8 + 1); rewind(h); if (!fread(b.data(), 1, b.size() * 8, h)) return 1; fclose(h); auto& r = *(const RoomFile*)b.data(); RoomLook look; look.set(r.gain, 1.15f); auto dice = [] { return rand() / (float)RAND_MAX; };
  static Glass kept[2]; static VeilVtx A[Glass::MOST], B[Glass::MOST]; int bad = 0, seen = 0, most = 0, behind = 0; float fires[10];
  for (int t = 0; t < 4000; t++) { const float eye[3] = {68 + dice() * 2.8f, -9.7f + dice() * .1f, -124.2f + dice() * 1.1f}, bulb = dice() * 3; for (float& x : fires) x = dice() < .5f ? 0 : dice(); for (int i = 0; i < r.nVeil; i++) { bool a = false; for (int k = 0; k < 8; k++) a = veil(r, i, eye, bulb, look, fires, kept[i], A); static Glass fresh; fresh = {}; bool c = false; for (int k = 0; k < 8; k++) c = veil(r, i, eye, bulb, look, fires, fresh, B); if (a != c) bad++; if (!a) { behind++; continue; } seen++; auto& q = r.at<Veil>(r.veil)[i]; for (int j = 0; j < (q.w + 1) * (q.h + 1); j++) { if (memcmp(&A[j], &B[j], sizeof A[j])) bad++; for (int s = 0; s < 24; s += 8) most = std::max(most, (int)(A[j].col >> s & 255)); if (!std::isfinite(A[j].x)) bad++; } } }
  printf("%s glass of the screens: %d pictures, %d from behind, brightest %d, %d differences\n", bad || !seen ? "FAILED" : "ok    ", seen, behind, most, bad); return bad || !seen;
}
