#include "sound.h"
#include <cmath>
#include <cstring>
#include <initializer_list>
Voice voices[SOURCE_COUNT]; Song songs[SONGS]; SoundStat soundStat; const char* const SONG_FILES[] = {"IntroTrack", "Track1", "AmbientTrack", "Track2", "EndTrack", "MenuTrack", "MenuAmbience"};
static const int16_t STEP[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int8_t MOVE[8] = {-1, -1, -1, -1, 2, 4, 6, 8}; static int16_t DELTA[89][16]; static int8_t NEXT[89][16];
struct Play { unsigned plays, stops; bool on; int clip; uint32_t at; int now, before, index; uint32_t frac; int left, right; };      // left, right: the loudness reached so far, 12 more bits than Voice's
static Play play_[SOURCE_COUNT + 1]; static const SoundFile* F; static int limit = 4096;      // the extra one is the other side of the sea's sound
bool sndOpen(const SoundFile& f, int16_t* rings) {
  for (int i = 0; i < 89; i++) for (int c = 0; c < 16; c++) { int s = STEP[i], q = (s >> 3) + (c & 4 ? s : 0) + (c & 2 ? s >> 1 : 0) + (c & 1 ? s >> 2 : 0), n = i + MOVE[c & 7]; if (q > 32767) q = 32767; DELTA[i][c] = (int16_t)(c & 8 ? -q : q); NEXT[i][c] = (int8_t)(n < 0 ? 0 : n > 88 ? 88 : n); }
  for (int i = 0; i < SONGS; i++) { songs[i].ring = rings + i * RING * 2; songs[i].source = -1; } for (auto& v : voices) v.step = 65536; F = &f; return true;
}
static void begin_(Play& p, const SoundClip& c) { p.at = 0; p.now = p.before = c.first; p.index = c.index; p.frac = 65536; }
static bool voice(Play& p, const SoundClip& c, bool loop, uint32_t step, int toL, int toR, int* out, int n) {      // false: over
  const uint8_t* d = F->at<uint8_t>(F->data) + c.at; int l = p.left, r = p.right; const int dl = ((toL << 12) - l) / n, dr = ((toR << 12) - r) / n; uint32_t at = p.at, frac = p.frac; int now = p.now, before = p.before, index = p.index; bool more = true;
  for (int i = 0; i < n; i++) {
    while (frac >= 65536) { frac -= 65536; if (at >= c.n) { if (!loop) { more = false; break; } at = 0; index = c.index; before = now; now = c.first; } int q = at & 1 ? d[at >> 1] >> 4 : d[at >> 1] & 15; before = now; now += DELTA[index][q]; now = now > 32767 ? 32767 : now < -32768 ? -32768 : now; index = NEXT[index][q]; at++; }
    if (!more) break; int s = before + ((now - before) * (int)(frac >> 2) >> 14); out[i * 2] += s * (l >> 12) >> 12; out[i * 2 + 1] += s * (r >> 12) >> 12; l += dl; r += dr; frac += step;
  }
  p.at = at; p.frac = frac; p.now = now; p.before = before; p.index = index; p.left = more ? toL << 12 : 0; p.right = more ? toR << 12 : 0; return more;
}
void sndMix(int16_t* out, int n) {
  static int sum[BLOCK * 2]; memset(sum, 0, n * 8); if (!F) { memset(out, 0, n * 4); return; } auto S = F->at<SoundSource>(F->source); auto C = F->at<SoundClip>(F->clip); int count = 0;
  for (int i = 0; i < SOURCE_COUNT; i++) { auto& v = voices[i]; auto& p = play_[i]; if (S[i].clip < 0) continue; const SoundClip& c = C[S[i].clip]; if (v.stops != p.stops) { p.stops = v.stops; p.on = false; } if (v.plays != p.plays) { p.plays = v.plays; p.on = true; begin_(p, c); p.left = v.left << 12; p.right = v.right << 12; if (i == S_AMBIENCE) { begin_(play_[SOURCE_COUNT], C[S[i].clip + 1]); play_[SOURCE_COUNT].left = play_[SOURCE_COUNT].right = 0; } }
    if (p.on) { int l = v.left, r = v.right; if (!(S[i].loop && !l && !r && !p.left && !p.right)) { uint32_t step = (uint32_t)((uint64_t)c.step * (uint32_t)v.step >> 16); count++; if (i == S_AMBIENCE) { p.right = 0; voice(play_[SOURCE_COUNT], C[S[i].clip + 1], true, step, 0, r, sum, n); r = 0; } p.on = voice(p, c, S[i].loop, step, l, r, sum, n); } } v.on = p.on; }
  for (auto& s : songs) { if (s.want != s.served || s.source < 0) continue; auto& v = voices[s.source]; auto& p = play_[s.source]; uint32_t got = s.got; int have = (int)(s.put - got), m = have < 0 ? 0 : have < n ? have : n; if (m < n) { if (s.done) { if (!m) { v.on = p.on = false; continue; } } else if (p.on && p.plays == s.want) soundStat.late++; } if (m) { p.on = true; p.plays = s.want; }      // before a song's first samples there is nothing to miss
    if (!m) continue; count++; asm volatile("" ::: "memory");
    int l = v.left, r = v.right, a = p.left >> 12, b = p.right >> 12; for (int i = 0; i < m; i++) { const int16_t* q = s.ring + ((got + i) & (RING - 1)) * 2; sum[i * 2] += q[0] * (a + (l - a) * i / m) >> 12; sum[i * 2 + 1] += q[1] * (b + (r - b) * i / m) >> 12; } p.left = l << 12; p.right = r << 12; s.got = got + m; }
  int most = 0; for (int i = 0; i < n * 2; i++) { int a = sum[i] < 0 ? -sum[i] : sum[i]; if (a > most) most = a; } int need = most > 32767 ? (int)((int64_t)32767 * 4096 / most) : 4096, from = limit; if (need < limit) limit = need, soundStat.limited++; else limit += (need - limit + 63) >> 6;
  const int ramp = n < 64 ? n : 64; for (int i = 0; i < n; i++) { int k = i < ramp ? from + (limit - from) * i / ramp : limit; for (int j = 0; j < 2; j++) { int x = (int)((int64_t)sum[i * 2 + j] * k >> 12); if (x > 32767) x = 32767, soundStat.clipped++; if (x < -32768) x = -32768, soundStat.clipped++; out[i * 2 + j] = (int16_t)x; } } if (count > soundStat.most) soundStat.most = count;
}
// ---- who plays when: the scripts named at each line
float Ears::rnd() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; }
void Ears::next(int s) { auto& q = f->at<SoundSource>(f->source)[s]; wait[s] = q.wait[0] + (q.wait[1] - q.wait[0]) * rnd(); }
void Ears::open(const SoundFile& file) { f = &file; for (int i = 0; i < SOURCE_COUNT; i++) wait[i] = left_[i] = 0; }
void Ears::volume(float v) { v = v < .001f ? .001f : v > 1 ? 1 : v; master = powf(10, logf(v)); }      // PersistScript.TranslateVolume: ln(v) * 20 decibels
void Ears::set(int s, float vol, float pitch, const float* pos, const Walker* ear) {
  auto& q = f->at<SoundSource>(f->source)[s]; auto& v = voices[s]; float g = vol * f->gain[q.group] * master; if (ended && q.group != G_FINAL) g = 0; float l = g, r = g;      // MonsterModelTriggerScript: at the end the other groups go silent
  if (!q.flat && ear) { float x = pos[0] - ear->x, y = pos[1] - (ear->y + .775f), z = pos[2] - ear->z, d = sqrtf(x * x + y * y + z * z), k = q.roll ? (d >= q.most ? 0 : d <= q.least ? 1 : (q.most - d) / (q.most - q.least)) : d <= q.least ? 1 : q.least / (d < q.most ? d : q.most), a = ear->yaw * .01745329f, side = d > .001f ? (x * cosf(a) - z * sinf(a)) / d * (1 - q.narrow) : 0; g *= k; a = (side + 1) * .7853982f; l = g * cosf(a); r = g * sinf(a); }
  v.left = (int)(l * 4096 + .5f); v.right = (int)(r * 4096 + .5f); v.step = (int)(pitch * 65536);
}
void Ears::play(int s) {
  auto& q = f->at<SoundSource>(f->source)[s]; if (q.song < 0) { auto& c = f->at<SoundClip>(f->clip)[q.clip]; left_[s] = q.loop ? 1e9f : c.n / (44100.f * c.step / 65536) / q.pitch; voices[s].plays = voices[s].plays + 1; return; }
  Song* to = nullptr; for (auto& t : songs) if (t.source == s) to = &t; for (auto& t : songs) if (!to && (t.source < 0 || (t.want == t.served && t.done && !voices[t.source].on))) to = &t; if (!to) return; voices[s].on = true; to->source = s; to->song = q.song; to->loop = q.loop; to->done = false; asm volatile("" ::: "memory"); to->want = to->want + 1;
}
void Ears::stop(int s) { left_[s] = 0; auto& q = f->at<SoundSource>(f->source)[s]; if (q.song < 0) { voices[s].stops = voices[s].stops + 1; return; } for (auto& t : songs) if (t.source == s) { t.source = -1; asm volatile("" ::: "memory"); t.want = t.want + 1; } }
void Ears::quiet() { for (int s = 0; s < SOURCE_COUNT; s++) stop(s); dive = false; ended = false; }
void Ears::menu(bool from) { dive = false; ended = false; menuFade = 1; fading = false; auto S = f->at<SoundSource>(f->source); for (int s : {S_CLICK, S_CLICK2, S_MENU_AIR, S_MENU_MUSIC}) set(s, S[s].vol, 1, nullptr, nullptr); if (from) { play(S_MENU_MUSIC); play(S_MENU_AIR); } }
void Ears::leaveMenu() { fading = true; stop(S_MENU_AIR); }      // MenuMusicScript.FadeOut
void Ears::menuTick(float dt) { if (fading && menuFade > 0) { menuFade -= dt * .06f; if (menuFade <= 0) { menuFade = 0; stop(S_MENU_MUSIC); } } auto S = f->at<SoundSource>(f->source); for (int s : {S_CLICK, S_CLICK2, S_MENU_AIR, S_MENU_MUSIC}) set(s, S[s].vol * (s == S_MENU_MUSIC ? menuFade : 1), 1, nullptr, nullptr); }
void Ears::begin(const Dive& g, bool first) {
  for (int s = 0; s < S_CLICK; s++) stop(s); dive = true; ended = false; seed = seed * 31 + g.tickNo + 7; auto S = f->at<SoundSource>(f->source); for (int s = 0; s < S_CLICK; s++) { if (S[s].wait[1] > 0) next(s); if (S[s].loop && s != S_SPRAY && !(s >= S_STEAM0 && s <= S_STEAM2)) play(s); } if (first) { play(S_RADIO); play(S_MUSIC0); } tick(g, 0);      // PlayerEventScript.LateUpdate
}
void Ears::tick(const Dive& g, float dt) {
  if (!f || !dive) return; menuTick(dt); auto S = f->at<SoundSource>(f->source); const uint32_t e = g.events; auto when = [&](uint32_t bit, int s) { if (e & bit) play(s); };
  when(E_BUTTON, S_BUTTON); when(E_PUSH, S_BUTTON2); when(E_SHUTTER, S_SHUTTER); when(E_BLINK, S_BLINK); when(E_OXYGEN, S_OXYGEN_); when(E_HATCH, S_HATCH); when(E_TELEPORT, S_TELEPORT_); when(E_PAGE, S_PAGE); when(E_CRASH, S_DIE); when(E_HURT, S_BURNT); when(E_GRAB, S_GRAB); when(E_SPRAY, S_SPRAY); when(E_SCREAM, S_ATTACK); when(E_ATTACK, S_IMPACT); when(E_ATTACK, S_MUSIC2); when(E_BREACH, S_BREACH); when(E_BREACH, S_GASP); if (e & E_SPRAYED) stop(S_SPRAY);
  if (e & E_FIRED) { auto Z = g.d->at<Zone3>(g.d->zone); for (int i = 0; i < g.d->nZone; i++) if (g.fired >> i & 1) { int k = Z[i].kind, a = (int)Z[i].arg[0]; if (k == SOUND) play(a); if (k == PASSING) play((int)Z[i].arg[2]); if (k == STEAM) { play(S_STEAM0 + a); play(S_BURST0 + a); } } }
  if (e & E_FINAL) { ended = true; play(S_FINAL); }
  const float v = sqrtf(g.vx * g.vx + g.vz * g.vz) / g.d->maxSpeed, w = fabsf(g.turn) / g.d->maxTurn; float hot = 0; for (float x : g.fire) hot += x / 10; float s, c; { float a = g.yaw * .01745329f; s = sinf(a); c = cosf(a); }
  for (int i = 0; i < S_CLICK; i++) {
    auto& q = S[i]; if (left_[i] > 0 && !q.loop) left_[i] -= dt; if (q.wait[1] > 0 && left_[i] <= 0) { wait[i] -= dt; if (wait[i] <= 0) { play(i); next(i); } }      // InteriorSoundscapeScript
    float vol = q.vol, pitch = q.pitch, p[3] = {q.pos[0], q.pos[1], q.pos[2]}; if (i >= S_WATER_F && i <= S_MOTOR_R) { int k = (i - S_WATER_F) % 3; float n = !k ? v : (k == 1) == (g.turn >= 0) ? w : 0; n = n > 1 ? 1 : n; pitch = q.ends[0] + (q.ends[1] - q.ends[0]) * n; vol = q.ends[2] + (q.ends[3] - q.ends[2]) * n; }      // SubSoundScript, SubController
    if (i == S_FIRE_) vol = hot; if (i >= S_PASS1 && i <= S_FAR4) { float x = p[0] - g.x, y = p[1] - g.y, z = p[2] - g.z; if (i == S_PASS1) x = y = 0, z = 2; if (i == S_PASS2) y = z = 0, x = 2; p[0] = f->centre[0] + (x * s + z * c); p[1] = f->centre[1] + y; p[2] = f->centre[2] - (x * c - z * s); }      // RemoteSoundScript: where it lies outside, seen from the submarine
    set(i, vol, pitch, p, &g.me);
  }
}
