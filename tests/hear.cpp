// hear <data/psp> <run.rec> <out.wav>: plays a recorded dive without pictures and writes what it sounds like; prints which sounds played, and how loud the result is
#include "../runtime/record.h"
#include "../runtime/sound.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
static std::vector<char> file(const std::string& p) { FILE* f = fopen(p.c_str(), "rb"); if (!f) { printf("cannot open %s\n", p.c_str()); exit(1); } std::vector<char> b; char t[65536]; size_t n; while ((n = fread(t, 1, sizeof t, f))) b.insert(b.end(), t, t + n); fclose(f); return b; }
int main(int argc, char** a) {
  if (argc < 4) return 2; std::string D = a[1]; auto dv = file(D + "/dive.bin"), rm = file(D + "/room.bin"), ph = file(D + "/photo.bin"), sd = file(D + "/sound.bin"), rec = file(a[2]); auto& f = *(SoundFile*)sd.data(); if (!f.ok(sd.size())) { puts("sound.bin is damaged"); return 1; }
  std::vector<int16_t> rings(SONGS * RING * 2); sndOpen(f, rings.data()); if (!songOpen((D + "/music").c_str())) { puts("no music"); return 1; } static Dive g; g.begin(*(DiveFile*)dv.data(), *(RoomFile*)rm.data(), *(PhotoFile*)ph.data()); Ears ears; ears.open(f); ears.volume(1); ears.begin(g, true);
  static const char* NAME[] = {
#define X(a, s, n) #a,
    SOURCES(X)
#undef X
  }; unsigned count[SOURCE_COUNT] = {}, seen[SOURCE_COUNT]; for (int i = 0; i < SOURCE_COUNT; i++) seen[i] = voices[i].plays; unsigned songSeen[SONGS] = {};
  FILE* o = fopen(a[3], "wb"); uint32_t h[11] = {0x46464952, 0, 0x45564157, 0x20746d66, 16, 0x20001, 44100, 176400, 0x100004, 0x61746164, 0}; fwrite(h, 4, 11, o); int16_t out[BLOCK * 2]; double mixed = 0, full = 0; long samples = 0; int minute = 0; double sum = 0; long nsum = 0; std::vector<double> loud; uint32_t rows = *(uint32_t*)(rec.data() + 4); auto R = (RecRow*)(rec.data() + 8);
  auto work = [&] { while (songWork()) { } sndMix(out, BLOCK); fwrite(out, 4, BLOCK, o); samples += BLOCK; mixed += BLOCK; for (int i = 0; i < BLOCK * 2; i++) { double x = out[i] / 32768.; sum += x * x; if (fabs(x) > full) full = fabs(x); } nsum += BLOCK * 2; };
  for (uint32_t i = 0; i < rows; i++) for (int k = 0; k < (int)R[i].ticks; k++) { g.tick({R[i].keys, R[i].x, R[i].y}); ears.tick(g, 1 / 60.f); for (int s = 0; s < SOURCE_COUNT; s++) if (voices[s].plays != seen[s]) { count[s] += voices[s].plays - seen[s]; seen[s] = voices[s].plays; } for (int s = 0; s < SONGS; s++) if (songs[s].want != songSeen[s]) { songSeen[s] = songs[s].want; if (songs[s].source >= 0) count[songs[s].source]++; } while (mixed < g.tickNo * 735.) work(); if ((int)(g.tickNo / 3600) > minute) { minute++; loud.push_back(10 * log10(sum / nsum + 1e-12)); sum = nsum = 0; } }
  h[1] = 36 + (uint32_t)samples * 4; h[10] = (uint32_t)samples * 4; rewind(o); fwrite(h, 4, 11, o); fclose(o); printf("played:"); for (int i = 0; i < SOURCE_COUNT; i++) if (count[i]) printf(" %s %u", NAME[i], count[i]); printf("\nnever played:"); for (int i = 0; i < SOURCE_COUNT; i++) if (!count[i]) printf(" %s", NAME[i]); printf("\nloudness per minute (dB):"); for (double d : loud) printf(" %.0f", d);
  printf("\n%.1f minutes, peak %.2f, at most %d sounds at once, limiter used in %d blocks, %d samples cut, %d times too late, %u read errors, end %08x\n", samples / 44100. / 60, full, soundStat.most, soundStat.limited, soundStat.clipped, soundStat.late, songFails, g.hash()); return soundStat.clipped > 0 || soundStat.late > 0 || songFails;
}
