// A new brightness for a photo that is finished, or in the middle of being made: it must come out as if it had been taken with that brightness
#include "photo.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static uint32_t tick; static uint32_t clock_() { return tick += 50; }
int main(int, char** a) {
  FILE* f = fopen(a[1], "rb"); if (!f) return 1; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); void* d = malloc(n); if (fread(d, 1, n, f) != (size_t)n) return 1; fclose(f); static Photo p; if (!p.open(d, (uint32_t)n)) return 1; static uint32_t out[320 * 180], want[320 * 180]; p.out = out; int bad = 0;
  auto bright = [&](float b) { for (int i = 0; i < 256; i++) p.after[i] = (uint8_t)(powf(i / 255.f, 1.09f / b) * 255 + .5f); }; auto all = [&] { while (!p.step(clock_, 1000)) { } }; auto go = [&] { p.start(613, -2.55f, 197, 55, 5); };
  bright(1.6f); go(); all(); memcpy(want, out, sizeof want); bright(1); go(); all(); bool other = memcmp(want, out, sizeof want); bright(1.6f); p.again(); all(); bool done = !memcmp(want, out, sizeof want); printf("%s finished photo\n", other && done ? "ok  " : "FAIL"); bad += !(other && done);
  int same = 0, tries = 0; for (int stop = 1; stop < 4000; stop += 37) { bright(1); go(); bool over = false; for (int k = 0; k < stop && !over; k++) over = p.step(clock_, 1); bright(1.6f); p.again(); all(); tries++; same += !memcmp(want, out, sizeof want); if (over) break; } printf("%s changed at %d different moments, right each time: %d\n", same == tries ? "ok  " : "FAIL", tries, same); return bad || same != tries;
}
