// replay <data/psp> <name> <recording> [folder for the photos]: plays a recorded dive on the Mac and prints the lines that the PSP must print too ("= ...").
#include "../runtime/photo.h"
#include "../runtime/record.h"
#include <cstdio>
#include <string>
#include <vector>
static std::vector<char> file(const std::string& p) { std::vector<char> b; FILE* f = fopen(p.c_str(), "rb"); if (!f) { printf("cannot open %s\n", p.c_str()); return b; } char t[65536]; size_t n; while ((n = fread(t, 1, sizeof t, f))) b.insert(b.end(), t, t + n); fclose(f); return b; }
static uint32_t still() { return 0; }
int main(int argc, char** a) {
  if (argc < 4) return 2; std::string D = a[1]; auto dv = file(D + "/dive.bin"), rm = file(D + "/room.bin"), ph = file(D + "/photo.bin"), rec = file(a[3]); if (dv.empty() || rm.empty() || ph.empty() || rec.size() < 8) return 2; auto& d = *(DiveFile*)dv.data(); if (!d.ok(dv.size())) return 2; static Dive g; g.begin(d, *(RoomFile*)rm.data(), *(PhotoFile*)ph.data()); Replay r{(RecFile*)rec.data()}; Pad k; int shots = 0; Photo photo; std::vector<uint32_t> px(320 * 180); if (!photo.open(ph.data(), ph.size())) return 2; photo.out = px.data(); for (int i = 0; i < 256; i++) photo.after[i] = i;
  while (r.next(k)) { bool gone = g.places >> d.hideAfter & 1; g.tick(k); if (g.events & (E_PHOTO | E_SAVE | E_TELEPORT | E_CRASH | E_PLACE | E_LEAVE)) printf("= %u event %x hash %08x\n", g.tickNo, g.events, g.hash()); else if (g.tickNo % 3600 == 0) printf("= %u hash %08x\n", g.tickNo, g.hash());
    if (g.events & E_PHOTO && argc > 4) { memcpy(photo.cloud, g.s->voidAt, 12); photo.start(g.shotX, g.y, g.shotZ, g.shotYaw, 5, gone, g.shotEye); while (!photo.step(still, 1)) { } FILE* f = fopen((std::string(a[4]) + "/" + a[2] + "_photo" + std::to_string(shots++) + ".raw").c_str(), "wb"); if (f) { fwrite(px.data(), 4, px.size(), f); fclose(f); } } }
  printf("= end %u hash %08x\n", g.tickNo, g.hash()); return 0;
}
