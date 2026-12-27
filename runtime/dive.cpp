#include "dive.h"
#include "exact.h"
#include <cmath>
#include <cstddef>
#include <cstring>
static const float DT = 1 / 60.f;
static float least(float a, float b) { return a < b ? a : b; } static float most(float a, float b) { return a > b ? a : b; } static float len(float a, float b) { return sqrtf(a * a + b * b); }
void Dive::begin(const DiveFile& f, const RoomFile& r, const PhotoFile& p) {
  memset((void*)this, 0, sizeof *this); d = &f; room = &r; hills = p.at<int16_t>(p.height); res = p.res; for (int k = 0; k < 3; k++) hillAt[k] = p.gPos[k], hillScale[k] = p.gScale[k];
  x = f.startX; y = f.startY; z = f.startZ; yaw = f.startYaw; deadLeft = f.deadWait; for (auto& n : near_) n = f.sense; oxygen = 3; saveDelay = 1; me = Walker(); pause = true; pauseLeft = 1; black = 1; seed = 1; curPlace = -1; curX = curZ = 500; for (int& b : pressed) b = 5; pushed = 9;
  s = f.at<Story>(f.story); health = s->health; water = s->water; monster = s->monsterX; attackLeft = s->attackWait; finalLeft = s->finalWait; creditShown[0] = 1; for (float& b : burn) b = rnd() * s->burnTick; taste = Taste();
}
uint32_t Dive::sum(const Saved& s) { uint32_t h = 2166136261u; for (size_t i = 0; i < offsetof(Saved, sum); i++) h = (h ^ ((const uint8_t*)&s)[i]) * 16777619u; return h; }
Saved Dive::save() const { Saved s; memset(&s, 0, sizeof s); memcpy(s.id, "ILS2", 4); s.x = lastX; s.z = lastZ; s.yaw = yaw; s.depth = depth; s.outside = outside; s.hatch = hatch; s.places = places; auto Z = d->at<Zone3>(d->zone); for (int i = 0; i < d->nZone; i++) if (Z[i].kind != CHECKPOINT) s.zones |= zones & 1u << i; s.oxygen = oxygen; s.pause = pause; s.map = pressedMap; s.briefing = pressedBriefing; s.dark = dark; s.sum = sum(s); return s; }
void Dive::load(const Saved& s) { x = s.x; z = s.z; yaw = s.yaw; depth = s.depth; outside = s.outside; hatch = s.hatch; places = s.places; zones = s.zones; oxygen = s.oxygen; pause = s.pause; pressedMap = s.map; pressedBriefing = s.briefing; dark = s.dark; }
float Dive::rnd() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) * (1 / 16777216.f); }

// ---- what is out there: the ground (each square cut from its south-west to its north-east corner) and the solid things on it
float Dive::ground(float px, float pz) const {
  float u = (px - hillAt[0]) / hillScale[0], v = (pz - hillAt[2]) / hillScale[2]; if (u < 0 || v < 0 || u >= res - 1 || v >= res - 1) return -1000; int i = (int)u, j = (int)v; u -= i; v -= j; const int16_t* h = hills + j * res + i; float a = h[0], c = h[res + 1], up = hillScale[1] * (1 / 32766.f), b = u > v ? h[1] : h[res];
  return hillAt[1] + up * (u > v ? a + (b - a) * u + (c - b) * v : a + (b - a) * v + (c - b) * u);
}
struct P3 { float x, y, z; }; static P3 sub(P3 a, P3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } static float dt3(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static P3 mad(P3 a, P3 b, float t) { return {a.x + b.x * t, a.y + b.y * t, a.z + b.z * t}; } static P3 crs(P3 a, P3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } static P3 get(const float* f) { return {f[0], f[1], f[2]}; }
static float rayTri(P3 o, P3 u, const float* t, float far_) {      // front faces only, as Unity's rays
  P3 a = get(t), e = sub(get(t + 3), a), f = sub(get(t + 6), a), n = crs(e, f); float q = dt3(n, u); if (q > -1e-12f) return far_; P3 s = sub(a, o); float k = dt3(n, s) / q; if (k < 0 || k >= far_) return far_; P3 p = mad(o, u, k), w = sub(p, a);
  P3 g = crs(w, f), h = crs(e, w); float l = dt3(n, n), b = dt3(g, n), c = dt3(h, n); return b >= 0 && c >= 0 && b + c <= l ? k : far_;
}
static float rayBox(P3 o, P3 u, const float* f, float far_) { P3 w = sub(o, get(f)); float lo = 0, hi = far_; for (int k = 0; k < 3; k++) { P3 a = get(f + 3 + k * 3); float p = dt3(a, w), q = dt3(a, u), h = f[12 + k]; if (fabsf(q) < 1e-9f) { if (fabsf(p) > h) return far_; continue; } float s = (-h - p) / q, e = (h - p) / q; lo = most(lo, least(s, e)); hi = least(hi, most(s, e)); } return lo < hi ? lo : far_; }
static float rayBall(P3 o, P3 u, P3 c, float r, float far_) { P3 w = sub(o, c); float b = dt3(w, u), q = b * b - dt3(w, w) + r * r; if (q < 0) return far_; float k = -b - sqrtf(q); return k >= 0 && k < far_ ? k : far_; }
static float rayCapsule(P3 o, P3 u, const float* f, float far_) {
  P3 a = get(f), b = get(f + 3), ax = sub(b, a), w = sub(o, a); float r = f[6], l = dt3(ax, ax), best = least(rayBall(o, u, a, r, far_), rayBall(o, u, b, r, far_)); if (l < 1e-12f) return best; float au = dt3(ax, u), aw = dt3(ax, w), A = l - au * au, B = l * dt3(w, u) - aw * au, C = l * (dt3(w, w) - r * r) - aw * aw, q = B * B - A * C; if (A < 1e-9f || q < 0) return best;
  float k = (-B - sqrtf(q)) / A, m = aw + k * au; return k >= 0 && k < best && m > 0 && m < l ? k : best;
}
float Dive::ray(float px, float py, float pz, float dx, float dy, float dz, float far_) const {      // the sensors look level along the axes; dy is 0
  P3 o{px, py, pz}, u{dx, dy, dz}; float best = far_; auto S = d->at<Solid>(d->solid); for (int i = 0; i < d->nSolid; i++) { const float* f = S[i].f; best = S[i].kind == 0 ? rayBox(o, u, f, best) : S[i].kind == 1 ? rayCapsule(o, u, f, best) : rayTri(o, u, f, best); }
  bool alongX = dx != 0; int a = alongX ? 0 : 2, b = 2 - a; float cell = hillScale[a], u0 = ((alongX ? px : pz) - hillAt[a]) / cell, w = ((alongX ? pz : px) - hillAt[b]) / hillScale[b]; int s = (alongX ? dx : dz) > 0 ? 1 : -1, i = (int)u0, j = (int)w, last = -1; if (w < 0 || j >= res - 1) return best;
  for (int n = (int)(far_ / cell) + 2; n--; i += s) { if (i < 0 || i >= res - 1) break; if ((s > 0 ? (i - u0) : (u0 - i - 1)) * cell > best) break; float c[4][3]; for (int k = 0; k < 4; k++) { int p = k >> 1, q = k == 1 || k == 2, gx = (alongX ? i : j) + p, gz = (alongX ? j : i) + q; c[k][0] = hillAt[0] + gx * hillScale[0]; c[k][1] = hillAt[1] + hills[gz * res + gx] * (hillScale[1] * (1 / 32766.f)); c[k][2] = hillAt[2] + gz * hillScale[2]; }
    if (c[0][1] < py && c[1][1] < py && c[2][1] < py && c[3][1] < py) continue; float t[9]; memcpy(t, c[0], 36); best = rayTri(o, u, t, best); memcpy(t + 3, c[2], 12); memcpy(t + 6, c[3], 12); best = rayTri(o, u, t, best); }
  (void)last; return best;
}
static float distTri(P3 p, const float* t) {      // squared distance to a triangle
  P3 a = get(t), b = get(t + 3), c = get(t + 6), ab = sub(b, a), ac = sub(c, a), ap = sub(p, a); auto to = [&](P3 q) { P3 w = sub(p, q); return dt3(w, w); }; float d1 = dt3(ab, ap), d2 = dt3(ac, ap); if (d1 <= 0 && d2 <= 0) return to(a); P3 bp = sub(p, b); float d3 = dt3(ab, bp), d4 = dt3(ac, bp); if (d3 >= 0 && d4 <= d3) return to(b);
  float vc = d1 * d4 - d3 * d2; if (vc <= 0 && d1 >= 0 && d3 <= 0) return to(mad(a, ab, d1 / (d1 - d3))); P3 cp = sub(p, c); float d5 = dt3(ab, cp), d6 = dt3(ac, cp); if (d6 >= 0 && d5 <= d6) return to(c); float vb = d5 * d2 - d1 * d6; if (vb <= 0 && d2 >= 0 && d6 <= 0) return to(mad(a, ac, d2 / (d2 - d6)));
  float va = d3 * d6 - d5 * d4; if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return to(mad(b, sub(c, b), (d4 - d3) / (d4 - d3 + d5 - d6))); float s = 1 / (va + vb + vc); return to(mad(mad(a, ab, vb * s), ac, vc * s));
}
static float distBox(P3 p, const float* mid, const float* axis, const float* half) { P3 w = sub(p, get(mid)); float s = 0; for (int k = 0; k < 3; k++) { float e = fabsf(dt3(w, get(axis + k * 3))) - half[k]; if (e > 0) s += e * e; } return s; }
bool Dive::touches(float px, float py, float pz, float r) const {
  P3 p{px, py, pz}; float r2 = r * r; auto S = d->at<Solid>(d->solid); for (int i = 0; i < d->nSolid; i++) { const float* f = S[i].f; if (S[i].kind == 0) { if (distBox(p, f, f + 3, f + 12) < r2) return true; } else if (S[i].kind == 2) { if (distTri(p, f) < r2) return true; } else { P3 a = get(f), ab = sub(get(f + 3), a); float l = dt3(ab, ab), k = l > 0 ? dt3(ab, sub(p, a)) / l : 0; k = k < 0 ? 0 : k > 1 ? 1 : k; P3 w = sub(p, mad(a, ab, k)); float q = r + f[6]; if (dt3(w, w) < q * q) return true; } }
  if (ground(px, pz) > py) return true; const float up = hillScale[1] * (1 / 32766.f); int i0 = (int)((px - r - hillAt[0]) / hillScale[0]), i1 = (int)((px + r - hillAt[0]) / hillScale[0]), j0 = (int)((pz - r - hillAt[2]) / hillScale[2]), j1 = (int)((pz + r - hillAt[2]) / hillScale[2]);
  for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) { if (i < 0 || j < 0 || i >= res - 1 || j >= res - 1) continue; const int16_t* h = hills + j * res + i; float a = hillAt[1] + h[0] * up, b = hillAt[1] + h[res] * up, c = hillAt[1] + h[res + 1] * up, e = hillAt[1] + h[1] * up; if (most(most(a, b), most(c, e)) < py - r) continue;
      float X = hillAt[0] + i * hillScale[0], Z = hillAt[2] + j * hillScale[2], X1 = X + hillScale[0], Z1 = Z + hillScale[2]; const float t[9] = {X, a, Z, X, b, Z1, X1, c, Z1}, q[9] = {X, a, Z, X1, c, Z1, X1, e, Z}; if (distTri(p, t) < r2 || distTri(p, q) < r2) return true; }
  return false;
}
int Dive::lookAt() const {
  float s, c, sp, cp; turnOf(me.yaw, s, c); turnOf(me.pitch, sp, cp); P3 o{me.x, me.y + .775f, me.z}, u{s * cp, -sp, c * cp}; float best = d->reach; int hit = 0; auto T = d->at<float>(d->ray); auto G = d->at<uint8_t>(d->tag);
  for (int i = 0; i < d->nRay; i++) { float k = rayTri(o, u, T + i * 9, best); if (k < best) { best = k; hit = G[i]; } } return hit;
}

// ---- steps
static void glide(const DiveFile& d, float& x, float& z, float& yaw, float& vx, float& vz, float& turn) { const float dt = DT; x += dt * vx; z += dt * vz; yaw += turn * dt * 360; if (yaw >= 360) yaw -= 360; if (yaw < 0) yaw += 360; float m = len(vx, vz), n = least(d.slow * dt, m); if (m > 0) { vx = vx / m * (m - n); vz = vz / m * (m - n); } n = least(d.turnSlow * dt, fabsf(turn)); turn = turn > 0 ? turn - n : turn + n; }
void Dive::drift(int ticks, float& px, float& pz, float& pyaw) const { px = x; pz = z; pyaw = yaw; float a = vx, b = vz, c = turn; while (ticks--) glide(*d, px, pz, pyaw, a, b, c); }
void Dive::push(float v, float r, float dt) {      // SubController.AddVelocity
  photoShown = false; events |= E_BLACK; float s, c; turnOf(yaw, s, c); vx += v * d->accel * dt * s; vz += v * d->accel * dt * c; float m = len(vx, vz); if (m > d->maxSpeed) { vx = vx / m * d->maxSpeed; vz = vz / m * d->maxSpeed; }
  turn += r * dt * d->turnAccel; if (turn > d->maxTurn) turn = d->maxTurn; if (turn < -d->maxTurn) turn = -d->maxTurn;
}
void Dive::toggleMap(int s) { map = s < 0 ? !map : s > 0; if (map) toggleBriefing(0); }
void Dive::toggleBriefing(int s) { briefing = s < 0 ? !briefing : s > 0; if (briefing) toggleMap(0); }
static float stick(int v) { float a = (v - 128) * (1 / 127.f), m = fabsf(a); if (m < .22f) return 0; m = (m - .22f) * (1 / .78f); m = m < 1 ? m * m * .6f + m * .4f : 1; return a < 0 ? -m : m; }
void Dive::look(const Pad& p, float dt) {
  float k = (aim && taste.help ? .5f : 1.f) * (zoom ? .5f : 1.f) * taste.speed;      // slower over something usable, so small buttons are easy to hit with the stick
  me.yaw += stick(p.x) * 130 * k * dt; me.pitch += stick(p.y) * (taste.invert ? -100 : 100) * k * dt; if (me.yaw >= 360) me.yaw -= 360; if (me.yaw < 0) me.yaw += 360; me.pitch = me.pitch > 90 ? 90 : me.pitch < -90 ? -90 : me.pitch;
}
void Dive::die() { if (dead) return; dead = true; paper = terminal = false; events |= E_CRASH; }      // SubController.DoDeath
void Dive::burning(float dt) {      // FireManagerScript, FireScript, FireDamagerScript, PlayerHealthScript, RisingWaterScript
  if (growing) { fireGrow += dt * s->grow; if (fireGrow >= 1) { fireGrow = 0; if (fireAt < 10) fire[fireAt] = 1; fireAt++; } if (fireAt < 10) fire[fireAt] = fireGrow; } for (float& b : burn) b = least(b + dt, s->burnTick); red = most(red - dt * s->hurtFade, 0);
  if (rising) { water += s->waterSpeed * dt; if (water >= s->waterGoal[0]) { water = s->waterGoal[0]; rising = false; } }
}
void Dive::spray() {      // InteractScript.ShootFireExtinguisher: a ball of 25 cm flies along the look; the nearest fire loses strength
  float a, b, sp, cp; turnOf(me.yaw, a, b); turnOf(me.pitch, sp, cp); P3 o{me.x, me.y + .775f, me.z}, u{a * cp, -sp, b * cp}; float best = 50; int hit = -1; for (int i = 0; i < 10; i++) { float k = fire[i]; if (k <= 0) continue; float box[15] = {s->fire[i][0] + s->fireMid[0] * k, s->fire[i][1] + s->fireMid[1] * k, s->fire[i][2] + s->fireMid[2] * k, 1, 0, 0, 0, 1, 0, 0, 0, 1, s->fireHalf[0] * k, s->fireHalf[1] * k, s->fireHalf[2] * k}; if (distBox(o, box, box + 3, box + 12) < .0625f) continue; for (int j = 12; j < 15; j++) box[j] += .25f; float d = rayBox(o, u, box, best); if (d < best) { best = d; hit = i; } }
  if (hit >= 0) { fire[hit] -= s->putOut; if (fire[hit] < 0) { fire[hit] = 0; growing = false; } }
}
void Dive::ending(float dt) {      // MonsterModelTriggerScript, MonsterModelScript, then FinalCanvasScript
  if (!over) { if (breach) { monster += dt * s->monsterSpeed; finalLeft -= dt; if (finalLeft <= 0) { over = true; breach = false; events |= E_FINAL; return; } } if (finale && me.yaw > 240 && me.yaw < 300) attack = true; if (attack) { attackLeft -= dt; if (attackLeft <= 0 && !breach) { breach = true; rumble = 7; events |= E_BREACH; } } return; }
  if (credit > 5) return; float &a = creditShown[credit], T = s->credits[credit], f = s->creditFade[credit]; if (a >= 1) creditTime += dt; else if (creditTime < T) a = least(a + dt * f, 1); if (creditTime < T) return; creditTime = T; a -= dt * f; if (a <= 0) { a = 0; credit++; creditTime = 0; if (credit > 5) events |= E_LEAVE; }
}
void Dive::physics() {      // after every fixed step: collisions and triggers
  if (!dead && touches(x, y, z, d->radius)) die();
  for (int i = 0; i < 10; i++) if (fire[i] > .3f && burn[i] >= s->burnTick && !dead) { float k = fire[i], bx = s->fire[i][0], by = s->fire[i][1] + s->burnUp * k, bz = s->fire[i][2], h = by - me.y, r = .5f + s->burnRadius * k; h = h < -.5f ? -.5f : h > .5f ? .5f : h; bx -= me.x; by -= me.y + h; bz -= me.z; if (bx * bx + by * by + bz * bz < r * r) { health -= s->burnHurt; red = 1; burn[i] = 0; events |= E_HURT; if (health <= 0) die(); } }      // the player is a capsule of 1 m across and 2 m high
  auto Z = d->at<Zone3>(d->zone); P3 p{x, y, z}; for (int i = 0; i < d->nZone; i++) { auto& q = Z[i]; uint32_t bit = 1u << i; bool in = (q.after < 0 || places >> q.after & 1) && distBox(p, q.mid, q.axis, q.half) < d->radius * d->radius; bool entered = in && !(inside & bit); inside = in ? inside | bit : inside & ~bit; if (!entered || zones & bit) continue;
    if (q.kind == CHECKPOINT) { if (saveDelay > 0) continue; zones |= bit; lastX = q.mid[0]; lastZ = q.mid[2]; note = 1; noteWait = 0; events |= E_SAVE; continue; }
    zones |= bit; fired |= bit; events |= E_FIRED; if (q.kind == TELEPORT) { x = q.arg[0]; z = q.arg[1]; rumble = 10; events |= E_TELEPORT; } else if (q.kind == OXYGEN) { if (oxygen > 0) oxygen--; events |= E_OXYGEN; } else if (q.kind == STEAM) steam |= 1 << (int)q.arg[0]; else if (q.kind == PASSING) { passing |= 1 << (int)q.arg[0]; passLeft = q.arg[1]; } else if (q.kind == FIRE) growing = true; else if (q.kind == FLOOD) rising = true; else if (q.kind == EYE) eye = true; }
}
void Dive::fixed(const Pad& p) {
  float r = 0, f = 0; if (!pause && !map && !prompt && !terminal) { r = (p.keys & K_RIGHT ? 1.f : 0) - (p.keys & K_LEFT ? 1.f : 0); f = (p.keys & K_UP ? 1.f : 0) - (p.keys & K_DOWN ? 1.f : 0); } walkStep(me, r, f);
  shownX = x; shownZ = z; shownYaw = yaw; static const float way[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
  for (int i = 0; i < 4; i++) { near_[i] = dead ? d->sense : ray(x, y, z, way[i][0], 0, way[i][1], passing >> i & 1 ? s->passSide : eye && i == 1 ? s->eyeSide : d->sense); if (near_[i] < d->sense) { if (!sensing[i]) { sensing[i] = true; lit[i] = true; events |= E_BLINK; } blinkEvery[i] = near_[i] / d->sense * .5f; } else sensing[i] = false; }
  eyeShown = eye && yaw > 0 && yaw < 180; if (spraying) spray(); aim = lookAt(); for (int& b : pressed) if (b < 5) b++;
  if (rumble > 0 && !map && !prompt && !pause) { me.yaw += (rnd() * 2 - 1) * rumble; me.pitch += (rnd() * 2 - 1) * rumble; me.yaw = me.yaw >= 360 ? me.yaw - 360 : me.yaw < 0 ? me.yaw + 360 : me.yaw; me.pitch = me.pitch > 90 ? 90 : me.pitch < -90 ? -90 : me.pitch; }
  physics();
}
void Dive::tick(Pad p) {
  const float dt = DT; events = 0; fired = 0; if (over) { ending(dt); tickNo++; return; } const uint32_t was = old, hit = p.keys & ~old, down = p.keys; old = p.keys; auto P = d->at<Place>(d->place); tickNo++; for (due += 50; due >= 60; due -= 60) fixed(p);
  // looking and walking
  // MonsterBlocker: in the ending the player is kept away from the front
  zoom = down & K_L && !briefing && !prompt && !pause && !paper && !terminal; if (!pause && !prompt && !map && !terminal) look(p, dt); walkMove(me, *room, dt); if (finale && me.x >= s->wallX) walled = true; if (walled && me.x < s->wallX) me.x = s->wallX, me.vx = 0; rumble = most(rumble - d->calm * dt, 0);
  // InteractScript.Update
  if (prompt) { if (hit & (K_O | K_START)) prompt = false; else if (hit & K_X) { prompt = false; events |= E_LEAVE; } }
  else if (hit & K_START && (pause || black > 0)) { if (pause) pauseLeft = 0, depth = 1; black = 0; }      // not in the PC version: skips the slow descent at the start
  else if (terminal) { if (hit & (K_O | K_START) || attack) terminal = false; }
  else if (paper && (hit & (K_X | K_R | K_O | K_START) || p.keys & (K_UP | K_DOWN | K_LEFT | K_RIGHT))) paper = false;      // MyCharacterControllerScript: walking puts it away
  else if (hit & K_START && !map && !briefing) prompt = true;
  else if (hit & (K_O | K_START) && (map || briefing)) { toggleMap(0); toggleBriefing(0); }
  else if (!pause) {
    if (hit & K_SQUARE) { toggleMap(-1); pressedMap = true; paper = false; } if (hit & K_TRIANGLE) { toggleBriefing(-1); pressedBriefing = true; paper = false; } if (attack) { toggleMap(0); toggleBriefing(0); }
    if (map) {      // the stick moves the cross, the D-pad jumps to the nearest place that way
      curX = most(0, least(1000, curX + stick(p.x) * (zoom ? 150 : 260) * dt)); curZ = most(0, least(1000, curZ - stick(p.y) * (zoom ? 150 : 260) * dt)); float jx = (hit & K_RIGHT ? 1.f : 0) - (hit & K_LEFT ? 1.f : 0), jz = (hit & K_UP ? 1.f : 0) - (hit & K_DOWN ? 1.f : 0);
      if (jx != 0 || jz != 0) { int b = -1; float bd = 1e9f; for (int i = 0; i < d->nPlace; i++) { if (places >> i & 1) continue; float ex = P[i].x - curX, ez = P[i].z - curZ, a = ex * jx + ez * jz, s = fabsf(ex * jz) + fabsf(ez * jx); if (a < 6) continue; float q = a + s * 2; if (q < bd) { bd = q; b = i; } } if (b >= 0) { curX = P[b].x; curZ = P[b].z; } }
      curPlace = -1; float bd = 18; for (int i = 0; i < d->nPlace; i++) { if (places >> i & 1) continue; float e = most(fabsf(P[i].x - curX), fabsf(P[i].z - curZ)); if (e < bd) { bd = e; curPlace = i; } }
    } else if (!briefing) { const uint32_t USE = K_X | K_R; const bool push_ = hit & USE, on = down & USE, let = !on && was & USE; const int a = on ? lookAt() : 0;
      auto touch = [&] { if (a == U_PHOTO) { events |= E_PUSH; if (!shooting) { shooting = true; shotTime = 0; pushed = 0; photoShown = false; events |= E_SHUTTER | E_BLACK; } } else if (a == U_NOTE) { paper = true; events |= E_PAGE; } else if (a == U_TERMINAL) { terminal = true; events |= E_TERMINAL; } else if (a == U_EXTINGUISHER) { held = !held; events |= E_GRAB; } };
      if (!held) { raised = false; if (push_) touch(); else if (on && a >= U_FORWARD && a <= U_RIGHT) { push(a == U_FORWARD ? 1.f : a == U_BACKWARD ? -1.f : 0.f, a == U_RIGHT ? 1.f : a == U_LEFT ? -1.f : 0.f, dt); if (pressed[a - 1] >= 5) events |= E_BUTTON; pressed[a - 1] = 0; } }
      else if (push_ && a) touch();      // both hands are full: buttons can be pressed once, but not held
      else if (push_ && raised) { spraying = true; events |= E_SPRAY; } else if (let) raised = true;
    }
  }
  if (spraying && (!held || !(down & (K_X | K_R)))) { spraying = false; events |= E_SPRAYED; }
  // SubController.Update
  if (dead) { deadLeft -= dt; if (deadLeft <= 0) events |= E_LEAVE; }
  glide(*d, x, z, yaw, vx, vz, turn);
  for (int i = 0; i < 4; i++) { blink[i] += dt; if (blink[i] >= blinkEvery[i]) { lit[i] = !lit[i]; blink[i] = 0; if (lit[i] && sensing[i]) events |= E_BLINK; } if (!sensing[i]) lit[i] = false; }
  // MainComputerController.Update: the photo shows what the camera sees at the end of the wait
  if (shooting) { shotTime += dt; if (shotTime >= d->photoDelay) { shooting = false; shotTime = 0; shotX = x; shotZ = z; shotYaw = yaw; photoShown = true; photos++; events |= E_PHOTO; shotEye = eyeShown; for (int i = 0; i < d->nPlace; i++) if (len(P[i].x - x, P[i].z - z) <= d->nearPlace && fabsf(P[i].angle - yaw) <= d->nearAngle) { if (!(places >> i & 1)) events |= E_PLACE; places |= 1u << i; break; } if (eye && yaw > 0 && yaw < 180) { eye = false; coming = true; comingLeft = 2.3f; events |= E_SCREAM; } } }
  if (coming) { comingLeft -= dt; if (comingLeft <= 0) { coming = false; dark = true; photoShown = false; rumble = 20; events |= E_ATTACK | E_BLACK; } } if (passLeft > 0) { passLeft -= dt; if (passLeft <= 0) passing = 0; } burning(dt); ending(dt);
  if (pushed < 1) pushed += dt;
  { int left = 0, last = 0; for (int i = 0; i < d->nPlace; i++) if (!(places >> i & 1)) left++, last = i; if (left <= 1 && len(P[last].x - x, P[last].z - z) <= d->nearPlace) finale = true; }
  // the rest: outside colour and hatch, checkpoints, first minute, fades
  outside += dt * d->outsideSpeed; if (outside >= 1) { outside = 1; if (hatch == 0) { events |= E_HATCH; hatch = .01f; } hatch = least(hatch + dt * d->hatchSpeed, 1); } saveDelay = most(saveDelay - dt, 0);
  if (pause) depth = least(depth + dt * d->depthSpeed, 1); pauseLeft -= dt * d->pauseSpeed; if (pauseLeft <= 0) { pauseLeft = 0; pause = false; tutorial = true; } if (pressedMap && pressedBriefing) tutorial = false;
  if (blackWait < d->blackWait) blackWait += dt; else if (black > 0) black = most(black - dt * d->blackSpeed, 0); if (note > 0) { if (noteWait < d->noteWait) noteWait += dt; else note = most(note - dt * d->noteSpeed, 0); }
}
uint32_t Dive::hash() const { uint32_t h = 2166136261u; auto add = [&](const void* q, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t*)q)[i]) * 16777619u; }; const float f[] = {x, z, yaw, vx, vz, turn, near_[0], near_[1], near_[2], near_[3], shotTime, shotX, shotZ, shotYaw, depth, outside, hatch, pauseLeft, rumble, me.x, me.y, me.z, me.yaw, me.pitch, me.vx, me.vz, me.vy, lastX, lastZ}; add(f, sizeof f); const uint32_t i[] = {places, zones, inside, seed, (uint32_t)aim, (uint32_t)oxygen, (uint32_t)photos, (uint32_t)(dead | shooting << 1 | map << 2 | briefing << 3 | finale << 4 | growing << 5 | held << 6 | raised << 7 | spraying << 8 | rising << 9 | eye << 10 | coming << 11 | dark << 12 | walled << 13 | attack << 14 | breach << 15 | over << 16 | paper << 17 | terminal << 18), (uint32_t)steam, (uint32_t)passing, (uint32_t)fireAt, (uint32_t)credit}; add(i, sizeof i); add(fire, sizeof fire); add(burn, sizeof burn); const float g[] = {fireGrow, health, red, water, passLeft, comingLeft, attackLeft, finalLeft, monster, creditTime}; add(g, sizeof g); return h; }
