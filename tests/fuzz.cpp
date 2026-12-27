#include "photo.h"
#include "effects.h"
#include "sound.h"
#include "terminal.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <initializer_list>
static void* load(const char* n, uint32_t& size) { char p[600]; snprintf(p, sizeof p, "%s/data/psp/%s", getenv("WORK"), n); FILE* f = fopen(p, "rb"); if (!f) exit(2); fseek(f,0,SEEK_END); size = ftell(f); fseek(f,0,SEEK_SET); void* b = malloc(size); if (fread(b,1,size,f)!=size) exit(2); fclose(f); return b; }
static uint32_t clk_() { static uint32_t t; return t += 100; }
int main(int argc, char** argv) {
  uint32_t rs, ps, ds, ss, sn; auto room=(const RoomFile*)load("room.bin",rs); void* pf=load("photo.bin",ps); auto dive=(const DiveFile*)load("dive.bin",ds); auto scr=(const ScreenFile*)load("screens.bin",ss); void* snd=load("sound.bin",sn);
  Photo photo; if (!photo.open(pf,ps)) return 3; static uint32_t out[320*180]; photo.out = out; memcpy(photo.cloud, dive->at<Story>(dive->story)->voidAt, 12);
  static int16_t rings[SONGS*RING*2]; sndOpen(*(SoundFile*)snd, rings); Ears ears; ears.open(*(SoundFile*)snd); ears.volume(1);
  static Dive g; static Effects fx; static Terminal term; static Sprite sp[1200]; RoomLook look; look.set(room->gain, 1.15f); RoomVtx* v = (RoomVtx*)malloc(room->nVert*sizeof(RoomVtx)); memcpy(v, room->at<RoomVtx>(room->vert), room->nVert*sizeof(RoomVtx));
  unsigned s = argc > 1 ? atoi(argv[1]) : 1; auto rnd = [&](int n) { s = s*1664525u+1013904223u; return (int)((s>>8)%n); };
  int16_t mix[1024]; long photos=0, ticks=0; int maxFx=0;
  for (int run = 0; run < 40; run++) {
    g.begin(*dive,*room,*photo.f); ears.begin(g, run&1); fx.clear(); term.open(*scr); Pad p{0,128,128};
    for (int t = 0; t < 8000; t++, ticks++) {
      if (rnd(20)==0) { p.keys = rnd(4096) & ~(K_START); if (rnd(3)) p.keys &= ~(K_O); p.x = rnd(3)==0 ? rnd(256) : 128; p.y = rnd(3)==0 ? rnd(256) : 128; }
      Pad q = p; if (g.prompt) q.keys = K_O * (t&1);
      if (rnd(600)==0) { auto Z = dive->at<Zone3>(dive->zone); int i = rnd(dive->nZone); g.x = Z[i].mid[0]; g.z = Z[i].mid[2]; }
      if (rnd(900)==0) { auto P = dive->at<Place>(dive->place); int i = rnd(dive->nPlace); g.x = P[i].x; g.z = P[i].z; g.yaw = P[i].angle; g.places |= (uint32_t)((1u<<rnd(11))-1); }
      if (rnd(1500)==0) g.eye = true; if (rnd(1500)==0) { g.growing = true; } if (rnd(1500)==0) g.rising = true; if (rnd(2000)==0) { g.finale = true; g.me.yaw = 270; } if (rnd(500)==0) g.health = 100;
      if (rnd(200)==0 && g.dead) { g.dead=false; }
      g.tick(q); ears.tick(g, 1/60.f); float N[6] = {g.me.x, g.me.y+.7f, g.me.z, 1, 0, 0}; if (rnd(1000)==0) g.spraying = true; fx.step(g, 1/60.f, N); int n = fx.sprites(g, look.tone, sp, 1200); if (fx.alive > maxFx) maxFx = fx.alive; (void)n;
      if (t % 3 == 0) sndMix(mix, 512);
      if (t % 97 == 0) lightRoom(*room, 1.1f + rnd(100)/100.f, look, v, g.fire);
      if (rnd(1500)==0) { photo.start(rnd(1000), -2.55f, rnd(1000), rnd(360), 5, rnd(2), rnd(2)); if (rnd(3)) { while(!photo.step(clk_, 100000000)) {} photos++; } else photo.step(clk_, rnd(2000)); }
      if (rnd(30)==0) { int k = rnd(40); if (k < 30) term.letter("abcdefghijklmnopqrstuvwxyz0123456789 .-"[rnd(39)]); else if (k<33) term.erase(); else if (k<36) term.suggest(1); else if (k<38) term.enter(); else { uint32_t q_ = scr->at<uint32_t>(scr->query)[rnd(scr->nQuery)]; strncpy(term.typed, scr->say(q_), 44); term.typed[44]=0; term.enter(); } }
      if (g.events & E_LEAVE) break;
    }
  }
  // photos at the edges of the world
  for (float x : {-200.f, 0.f, 999.f, 1200.f}) for (float z : {-200.f, 0.f, 999.f, 1200.f}) { photo.start(x, -2.55f, z, 45, 5); while(!photo.step(clk_, 100000000)) {} }
  printf("ok: %ld ticks, %ld photos, most particles %d\n", ticks, photos, maxFx);
}
