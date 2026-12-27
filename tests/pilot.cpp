// pilot <data/psp> <out.rec> [all|crash]: plays the dive with the real buttons only (stick, D-pad, holding USE on the console) and writes down every input.
// all: map, briefing, then all ten places, photographing each. crash: drives north until the hull hits something. The route is planned here; the game does not help.
#include "../runtime/record.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <queue>
#include <string>
#include <vector>
static std::vector<char> file(const std::string& p) { FILE* f = fopen(p.c_str(), "rb"); if (!f) { printf("cannot open %s\n", p.c_str()); exit(1); } std::vector<char> b; char t[65536]; size_t n; while ((n = fread(t, 1, sizeof t, f))) b.insert(b.end(), t, t + n); fclose(f); return b; }
static const int N = 1001; static std::vector<uint8_t> cost; static Dive g; static std::vector<RecRow> rec; static uint32_t seen; static int teleports; static bool alarm_, eye_;      // teleports: counts everything that breaks off a journey
static std::vector<std::string> notes;
static void step(uint16_t keys, int sx = 128, int sy = 128) {
  Pad p{keys, (uint8_t)std::clamp(sx, 1, 255), (uint8_t)std::clamp(sy, 1, 255)}; if (rec.empty() || memcmp(&rec.back(), &p, 4)) rec.push_back({p.keys, p.x, p.y, 1}); else rec.back().ticks++; g.tick(p); seen |= g.events; char t[200];
  if (g.events & E_TELEPORT) { teleports++; snprintf(t, 200, "%7.1f s  moved to %.0f %.0f", g.tickNo / 60., g.x, g.z); puts(t); } if (g.events & E_SAVE) printf("%7.1f s  checkpoint at %.0f %.0f\n", g.tickNo / 60., g.x, g.z); if (g.events & E_PLACE) printf("%7.1f s  photo at %.1f %.1f angle %.1f, %d of 10\n", g.tickNo / 60., g.x, g.z, g.yaw, __builtin_popcount(g.places));
  if (g.events & E_FIRED) { auto Z = g.d->at<Zone3>(g.d->zone); static const char* K[] = {"checkpoint", "teleport", "oxygen", "steam", "passing", "sound", "fire", "flood", "eye"}; for (int i = 0; i < g.d->nZone; i++) if (g.fired >> i & 1) { printf("%7.1f s  trigger %d: %s\n", g.tickNo / 60., i, K[Z[i].kind]); if (Z[i].kind == FIRE) alarm_ = true, teleports++; if (Z[i].kind == EYE) eye_ = true, teleports++; } }
  static const struct { uint32_t e; const char* s; } SAY[] = {{E_SCREAM, "the eye is photographed"}, {E_ATTACK, "the blow, emergency light"}, {E_HURT, "burnt"}, {E_GRAB, "extinguisher"}, {E_BREACH, "the creature breaks in"}, {E_FINAL, "the end"}, {E_PAGE, "note"}, {E_TERMINAL, "terminal"}, {E_LEAVE, "back to the menu"}}; for (auto& s : SAY) if (g.events & s.e) printf("%7.1f s  %s\n", g.tickNo / 60., s.s);
  if (g.events & E_CRASH) printf("%7.1f s  crash at %.1f %.1f\n", g.tickNo / 60., g.x, g.z); if (g.tickNo > 60u * 60 * 60) { puts("FAILED: an hour has passed"); exit(1); }
}
static float turnTo(float a, float b) { float d = fmodf(b - a + 540, 360); if (d < 0) d += 360; return d - 180; }
static int stickFor(float want, float full) {      // the stick position whose turn in one tick is closest to `want` degrees
  float m = std::min(fabsf(want) / full, 1.f), lo = 0, hi = 1; if (m < .004f) return 128; for (int i = 0; i < 20; i++) { float k = (lo + hi) / 2; (k * k * .6f + k * .4f < m ? lo : hi) = k; } int v = (int)((.22f + lo * .78f) * 127 + .999f); return want < 0 ? 128 - v : 128 + v;
}
static void aimStick(float ax, float ay, float az, int& sx, int& sy) { float dx = ax - g.me.x, dy = ay - (g.me.y + .775f), dz = az - g.me.z, k = (g.aim && g.taste.help ? .5f : 1.f) / 60; sx = stickFor(turnTo(g.me.yaw, atan2f(dx, dz) * 57.29578f) * .5f, 130 * k); sy = stickFor((-atan2f(dy, sqrtf(dx * dx + dz * dz)) * 57.29578f - g.me.pitch) * .5f, 100 * k); }
// stand near (x, z) with the look on `use`; hold: keep the D-pad out of it once there
static bool goTo(float tx, float tz, float near_, uint16_t& k) { float dx = tx - g.me.x, dz = tz - g.me.z, a = g.me.yaw * .01745329f, f = dx * sinf(a) + dz * cosf(a), r = dx * cosf(a) - dz * sinf(a); if (hypotf(dx, dz) < near_) return true; if (f > .08f) k |= K_UP; if (f < -.08f) k |= K_DOWN; if (r > .08f) k |= K_RIGHT; if (r < -.08f) k |= K_LEFT; return false; }
static bool aimAt(int use, uint16_t keys) {
  static const float SPOT[8][2] = {{70.97f, -123.45f}, {70.97f, -123.45f}, {70.97f, -123.45f}, {70.97f, -123.45f}, {68.35f, -123.5f}, {68.2f, -123.1f}, {68.9f, -123.5f}, {69.9f, -123.4f}}; const float* c = g.d->at<float>(g.d->use) + (use - 1) * 3; const bool photo = use == U_PHOTO, drive = use <= U_RIGHT; float dx = SPOT[use - 1][0] - g.me.x, dz = SPOT[use - 1][1] - g.me.z; uint16_t k = 0;
  if (photo ? dx < -.12f : drive ? dx > .12f || fabsf(dz) > .25f : hypotf(dx, dz) > .2f) goTo(SPOT[use - 1][0], SPOT[use - 1][1], 0, k);
  int sx, sy; aimStick(c[0], c[1], c[2], sx, sy); bool on = g.aim == use && !k; step(on ? keys | k : k, sx, sy); return on;
}
static void press(int use) { int n = 0; while (!aimAt(use, 0)) if (++n > 1200) { printf("FAILED: cannot reach %d (player %.2f %.2f yaw %.0f pitch %.0f, looks at %d)\n", use, g.me.x, g.me.z, g.me.yaw, g.me.pitch, g.aim); exit(1); } step(K_X); step(0); step(0); }
static void fight() {      // fetch the extinguisher, put out every fire, hang it back
  alarm_ = false; press(U_EXTINGUISHER); if (!g.held) { puts("FAILED: no extinguisher"); exit(1); } int n = 0;
  for (;;) { int b = -1; for (int i = 0; i < 10; i++) if (g.fire[i] > 0 && !(g.growing && i == g.fireAt) && (b < 0 || g.fire[i] < g.fire[b])) b = i;      /* the one still growing cannot be put out; the weakest of the others first */ if (b < 0 && !g.growing) break; if (++n > 60 * 120) { puts("FAILED: the fire wins"); exit(1); } if (b < 0) { step(0); continue; }
    float q = g.fire[b], x = g.s->fire[b][0] + g.s->fireMid[0] * q, y = g.s->fire[b][1] + g.s->fireMid[1] * q, z = g.s->fire[b][2] + g.s->fireMid[2] * q; uint16_t k = 0; goTo(x < 69.4f ? 70.4f : 68.2f, -123.5f, .3f, k); int sx, sy; aimStick(x, y, z, sx, sy); float off = fabsf(turnTo(g.me.yaw, atan2f(x - g.me.x, z - g.me.z) * 57.29578f)); static bool on; on = !g.aim && off < 6 && (g.raised || g.spraying) ? true : false; step(k | (on ? K_X : 0), sx, sy); }
  step(0); step(0); press(U_EXTINGUISHER); if (g.held) { puts("FAILED: still holding the extinguisher"); exit(1); } printf("%7.1f s  the fire is out, health %.0f\n", g.tickNo / 60., g.health);
}
static void hold(int use, std::function<bool()> go) { int guard = 0; while (go()) { aimAt(use, K_R); if (++guard > 60 * 400) { printf("FAILED: button %d does not get there (player %.2f %.2f yaw %.0f, looks at %d)\n", use, g.me.x, g.me.z, g.me.yaw, g.aim); exit(1); } if (g.dead) return; } }
static void rest() { while ((g.vx != 0 || g.vz != 0 || g.turn != 0) && !g.dead) step(0); }
static void turnSub(float want) {      // turn the submarine and wait until it is still
  for (int n = 0; n < 6 && fabsf(turnTo(g.yaw, want)) > .15f && !g.dead; n++) { int way = turnTo(g.yaw, want) > 0 ? 1 : -1; while (!aimAt(way > 0 ? U_RIGHT : U_LEFT, 0)) { } hold(way > 0 ? U_RIGHT : U_LEFT, [&] { float left = turnTo(g.yaw, want) * way, w = g.turn * way; return left > w * w / (2 * g.d->turnSlow) * 360 + .02f && left < 200; }); rest(); }
}
struct Pt { float x, z; };
static bool open_(Pt a, Pt b, int limit) { float d = hypotf(b.x - a.x, b.z - a.z); int n = (int)(d * 2) + 1; for (int i = 0; i <= n; i++) { int x = (int)lroundf(a.x + (b.x - a.x) * i / n), z = (int)lroundf(a.z + (b.z - a.z) * i / n); if (cost[z * N + x] > limit) return false; } return true; }
static std::vector<Pt> route(Pt from, Pt to, float* length = nullptr) {      // A* over a one metre grid, then pulled straight
  std::vector<float> best(N * N, 1e9f); std::vector<int> back(N * N, -1); int s = (int)lroundf(from.z) * N + (int)lroundf(from.x), e = (int)lroundf(to.z) * N + (int)lroundf(to.x); auto est = [&](int c) { return hypotf(float(c % N - e % N), float(c / N - e / N)); }; std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> q; best[s] = 0; q.push({est(s), s});
  while (!q.empty()) { auto [f, c] = q.top(); q.pop(); if (c == e) break; if (f > best[c] + est(c) + .01f) continue; for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) { int x = c % N + dx, z = c / N + dz; if ((!dx && !dz) || x < 0 || z < 0 || x >= N || z >= N) continue; int o = z * N + x; if (cost[o] > 60) continue; float w = best[c] + hypotf(dx, dz) * cost[o]; if (w < best[o] - 1e-4f) { best[o] = w; back[o] = c; q.push({w + est(o), o}); } } }
  std::vector<Pt> p; if (length) *length = best[e]; if (back[e] < 0) return p; for (int c = e; c != s; c = back[c]) p.push_back({float(c % N), float(c / N)}); p.push_back(from); std::reverse(p.begin(), p.end()); p.back() = to;
  std::vector<Pt> out; size_t i = 0; while (i + 1 < p.size()) { size_t j = i + 1; int worst = 1; for (size_t k = i + 1; k < p.size(); k++) { worst = std::max(worst, (int)cost[(int)lroundf(p[k].z) * N + (int)lroundf(p[k].x)]); if (open_(p[i], p[k], worst)) j = k; } out.push_back(p[j]); i = j; } return out;
}
static void meet() {      // something touches the hull in the east: photograph that side, then wait for what follows
  eye_ = false; turnSub(90); if (!g.eyeShown) { puts("FAILED: the eye is not there"); exit(1); } while (!aimAt(U_PHOTO, 0)) { } step(K_X); while (g.shooting) step(0); if (!g.shotEye || !g.coming) { puts("FAILED: the photo does not show the eye"); exit(1); } while (g.coming) step(0); if (!g.dark || g.eye) { puts("FAILED: no blow after the photo"); exit(1); } while (g.rumble > 0) step(0);
}
static bool travel(Pt to) {      // false: moved elsewhere on the way, plan again
  if (alarm_) { rest(); fight(); } if (eye_) { rest(); meet(); } int t0 = teleports; while (!g.finale && hypotf(to.x - g.x, to.z - g.z) > .9f && !g.dead) { auto w = route({g.x, g.z}, to); if (w.empty()) { printf("FAILED: no way from %.0f %.0f to %.0f %.0f\n", g.x, g.z, to.x, to.z); exit(1); } Pt a = w[0]; bool last = w.size() == 1;
    turnSub(atan2f(a.x - g.x, a.z - g.z) * 57.29578f); if (teleports != t0) return false; Pt b{g.x, g.z}; float l = hypotf(a.x - b.x, a.z - b.z), ux = (a.x - b.x) / l, uz = (a.z - b.z) / l; while (!aimAt(U_FORWARD, 0)) { }
    hold(U_FORWARD, [&] { float gone = (g.x - b.x) * ux + (g.z - b.z) * uz, off = fabsf((g.x - b.x) * uz - (g.z - b.z) * ux), v = hypotf(g.vx, g.vz); return teleports == t0 && !g.finale && off < .5f && l - gone > v * v / (2 * g.d->slow) + (last ? .3f : .5f); }); rest(); if (teleports != t0) return false; }
  return !g.dead;
}
int main(int argc, char** argv) {
  if (argc < 3) return 1; std::string D = argv[1], mode = argc > 3 ? argv[3] : "all"; auto dv = file(D + "/dive.bin"), rm = file(D + "/room.bin"), ph = file(D + "/photo.bin"); auto& d = *(DiveFile*)dv.data(); if (!d.ok(dv.size())) { puts("dive.bin is damaged"); return 1; } g.begin(d, *(RoomFile*)rm.data(), *(PhotoFile*)ph.data()); auto P = d.at<Place>(d.place);
  cost.assign(N * N, 255); long clear = 0; for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) { auto& c = cost[z * N + x]; if (g.touches(x, g.y, z, 1.3f)) continue; clear++; c = g.touches(x, g.y, z, 2.2f) ? 40 : g.touches(x, g.y, z, 4) ? 6 : 1; } printf("free: %.1f%% of the map\n", clear * 100. / (N * N));
  while (g.pause) step(0); int n = 0; auto tap = [&](uint16_t k) { step(k); for (int i = 0; i < 20; i++) step(0); };
  if (mode == "walk") { rec.clear(); press(U_TERMINAL); for (auto& r : rec) { std::string k; for (int i = 0; i < 11; i++) if (r.keys >> i & 1) k += "udlrXOQTLRS"[i]; fprintf(stderr, "%d %s %d %d\n", (int)r.ticks, k.empty() ? "-" : k.c_str(), r.x, r.y); } return g.terminal ? 0 : 1; }      // from the start to the terminal, as lines for pad.txt
  if (mode == "crash") { while (!aimAt(U_FORWARD, 0)) { } hold(U_FORWARD, [&] { return !g.dead; }); while (!(g.events & E_LEAVE)) step(0); }
  else { tap(K_SQUARE); tap(K_RIGHT); tap(K_UP); for (int i = 0; i < 60; i++) step(0, 200, 70); tap(K_TRIANGLE); tap(K_O); tap(K_START); tap(K_O);
    // the shortest order that ends at the last place, by the lengths of the ways between them
    std::vector<std::vector<float>> len(11, std::vector<float>(11)); for (int a = 0; a <= 10; a++) for (int b = 0; b < 10; b++) if (a != b) { Pt s = a == 10 ? Pt{g.x, g.z} : Pt{P[a].x, P[a].z}; route(s, {P[b].x, P[b].z}, &len[a][b]); if (len[a][b] > 9e8f) printf("no way from %d to %d\n", a, b); }
    std::vector<int> o{0, 1, 2, 3, 4, 5, 6, 7, 8}, best; float bl = 1e9f; do { float l = len[10][o[0]]; for (int i = 0; i < 8 && l < bl; i++) l += len[o[i]][o[i + 1]]; l += len[o[8]][9]; if (l < bl) bl = l, best = o; } while (std::next_permutation(o.begin(), o.end())); best.push_back(9); printf("order:"); for (int i : best) printf(" %d", i); printf(", weighted length %.0f\n", bl);
    press(U_NOTE); for (int i = 0; i < 90; i++) step(0); tap(K_X); press(U_TERMINAL); for (int i = 0; i < 60; i++) step(0); tap(K_O); if (g.paper || g.terminal) { puts("FAILED: note or terminal does not close"); return 1; }
    for (int i : best) { while (!travel({P[i].x, P[i].z})) if (g.dead) { puts("FAILED: crashed"); return 1; } if (i == 9) break; if (alarm_) { rest(); fight(); } turnSub(P[i].angle); while (!aimAt(U_PHOTO, 0)) { } step(K_X); while (g.shooting) step(0); if (!(g.places >> i & 1)) { printf("FAILED: place %d not photographed from %.2f %.2f angle %.2f\n", i, g.x, g.z, g.yaw); return 1; } n++; for (int k = 0; k < 40; k++) step(0); }
    rest(); if (n != 9 || !g.finale) { printf("FAILED: %d places, last place noticed: %d\n", n, g.finale); return 1; } for (int i = 0; i < 60; i++) step(0);
    while (!(g.events & E_LEAVE)) { step(0, g.over ? 128 : stickFor(turnTo(g.me.yaw, 270) * .5f, 130 / 60.f), g.over ? 128 : stickFor(-g.me.pitch * .5f, 100 / 60.f)); } }
  FILE* f = fopen(argv[2], "wb"); uint32_t h[2] = {0x31524c49, (uint32_t)rec.size()}; fwrite(h, 4, 2, f); fwrite(rec.data(), sizeof(RecRow), rec.size(), f); h[0] = g.hash(); fwrite(h, 4, 1, f); fclose(f); printf("%.1f minutes, %u ticks, %zu rows (%zu KB), %d photos, places %03x, zones %08x, end %08x\n", g.tickNo / 3600., g.tickNo, rec.size(), rec.size() * 8 / 1024, g.photos, g.places, g.zones, g.hash()); return 0;
}
