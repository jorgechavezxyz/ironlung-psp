// Looks at the exported world. viewer <data folder> : window. viewer <data folder> --shots <list> <out folder> : pictures, no window (tests).
// A line of the list: name place x y z yaw pitch fov light width height [zones] [bright]    place: room, outside, photo (black and white, 512 x 512 in the game). light: normal, emergency, fires
#include "../runtime/raster.h"
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <fstream>
static World w; static const Cam *eye, *sub;
static const char* HIDDEN[] = {"FakeBlocker", "MonsterModel", "MonsterEye", "FireExtinguisherViewmodel"};      // the game's own scripts switch these off in the first moment
static void lights(Options& o, const std::string& s) { o.power.clear(); for (auto& l : w.light) { bool fire = !l.name.compare(0, 4, "Fire"), main = l.name.find("MainLight") != std::string::npos, em = l.name.find("EmergencyLight") != std::string::npos; o.power.push_back(fire ? s == "fires" : main ? s != "emergency" : em ? s == "emergency" : l.on); } }
static Options start() { Options o; for (auto& d : w.draw) for (auto n : HIDDEN) if (d.name == n) o.hide.push_back(d.id); lights(o, "normal"); return o; }
static void lamp(World& w, V3 pos, const View& v) { for (auto& l : w.light) if (!l.name.compare(0, 10, "SubCamera/")) { l.pos = pos + v.up * -.625f; l.dir = v.fwd; l.up = v.up; } }      // the sub's lamp hangs under the camera
static void aim(View& v, const Cam& c) { v.mask = c.mask; v.near_ = c.near_; v.far_ = c.far_; }
int main(int n, char** a) {
  if (n < 2) { printf("viewer <data folder> [--scene Menu] [--shots list folder]\n"); return 2; } std::string dir = a[1], scene = "MainScene", list, to; for (int i = 2; i < n; i++) { if (!strcmp(a[i], "--scene") && i + 1 < n) scene = a[++i]; if (!strcmp(a[i], "--shots") && i + 2 < n) { list = a[++i]; to = a[++i]; } }
  if (!w.load((dir + "/" + scene + ".ilw").c_str())) { printf("cannot read %s/%s.ilw\n", dir.c_str(), scene.c_str()); return 1; } for (auto& c : w.cam) { if (c.name == "PlayerCamera" || c.name == "Main Camera") eye = &c; if (c.name == "SubCamera") sub = &c; } if (!eye) { printf("no camera\n"); return 1; } if (!sub) sub = eye;
  Options o = start();
  if (!list.empty()) {
    std::ifstream f(list); std::string ln; int bad = 0; while (std::getline(f, ln)) { if (ln.empty() || ln[0] == '#') continue; std::istringstream s(ln); std::string name, where, light, x; V3 p; float yaw, pitch, fov; int W, H; if (!(s >> name >> where >> p.x >> p.y >> p.z >> yaw >> pitch >> fov >> light >> W >> H)) { printf("bad line: %s\n", ln.c_str()); bad++; continue; }
      Options q = o; lights(q, light); while (s >> x) { if (x == "zones") q.zones = true; if (x == "bright") q.bright = true; } View v = look(p, yaw, pitch); v.fov = fov; bool room = where == "room"; aim(v, room ? *eye : *sub); q.ground = !room; if (where == "far") v.far_ = 1500; if (!room) lamp(w, p, v); Picture pic(W, H); auto t = std::chrono::steady_clock::now(); Stat st = render(w, v, q, pic); double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); if (where == "photo") greyscale(pic); if (room) { darkEdges(pic, .442f, .108f); grade(pic, 1.09f, .87f); }
      int lit = 0; double sum = 0; for (auto c : pic.px) { int k = (c & 255) + (c >> 8 & 255) + (c >> 16 & 255); lit += k > 12; sum += k / 3.; } bool ok = savePng(pic, (to + "/" + name + ".png").c_str()); bad += !ok; printf("%-22s objects %3d trees %4d triangles %6d drawn %5d | seen %5.1f%% mean %5.1f | %6.1f ms%s\n", name.c_str(), st.objects, st.trees, st.tris, st.drawn, 100. * lit / pic.px.size(), sum / pic.px.size(), ms, ok ? "" : "  NOT SAVED"); }
    return bad ? 1 : 0;
  }
  SDL_Init(SDL_INIT_VIDEO); SDL_Window* win = SDL_CreateWindow("Iron Lung data viewer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 544, SDL_WINDOW_RESIZABLE); SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC); if (!win || !r) { printf("no window: %s\n", SDL_GetError()); return 1; } SDL_RenderSetLogicalSize(r, 480, 272); SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, 480, 272);
  bool room = true, photo = false, far_ = false, edges = true, run = true; int state = 0; const char* states[] = {"normal", "emergency", "fires"}; V3 pos[2] = {eye->m.col(3), sub->m.col(3)}; auto yawOf = [](const Cam& c) { return atan2f(c.m.m[2], c.m.m[10]) * 57.29578f; }; float yaw[2] = {yawOf(*eye), yawOf(*sub)}, pitch[2] = {0, 0}; SDL_SetRelativeMouseMode(SDL_TRUE); Uint32 last = SDL_GetTicks(), shown = 0;
  printf("mouse look, WASD move, Q/E down/up, SHIFT fast\nTAB room/outside, L light, B bright, Z triggers, V dark edges, P photo, F see far, ESC quit\n");
  while (run) {
    int k = room ? 0 : 1; SDL_Event e; while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) run = false; if (e.type == SDL_MOUSEMOTION) { yaw[k] += e.motion.xrel * .15f; pitch[k] = std::clamp(pitch[k] + e.motion.yrel * .15f, -89.f, 89.f); }
      if (e.type == SDL_KEYDOWN && !e.key.repeat) switch (e.key.keysym.sym) { case SDLK_ESCAPE: run = false; break; case SDLK_TAB: room = !room; break; case SDLK_l: state = (state + 1) % 3; lights(o, states[state]); break; case SDLK_b: o.bright = !o.bright; break; case SDLK_z: o.zones = !o.zones; break; case SDLK_v: edges = !edges; break; case SDLK_p: photo = !photo; break; case SDLK_f: far_ = !far_; break; } }
    Uint32 now = SDL_GetTicks(); float dt = std::min(.1f, (now - last) / 1000.f); last = now; k = room ? 0 : 1; View v = look(pos[k], yaw[k], pitch[k]); const Uint8* K = SDL_GetKeyboardState(nullptr); float s = dt * (room ? 1.5f : 8) * (K[SDL_SCANCODE_LSHIFT] ? 5 : 1); auto go = [&](int key, V3 d, float f) { if (K[key]) pos[k] = pos[k] + d * (f * s); };
    go(SDL_SCANCODE_W, v.fwd, 1); go(SDL_SCANCODE_S, v.fwd, -1); go(SDL_SCANCODE_D, v.right, 1); go(SDL_SCANCODE_A, v.right, -1); go(SDL_SCANCODE_E, {0, 1, 0}, 1); go(SDL_SCANCODE_Q, {0, 1, 0}, -1); v.pos = pos[k]; aim(v, room ? *eye : *sub); v.fov = room ? 65 : 60; o.ground = !room; if (!room && far_) v.far_ = 1500; if (!room) lamp(w, v.pos, v);
    static Picture pic(480, 272); Stat st = render(w, v, o, pic); if (room && edges) { darkEdges(pic, .442f, .108f); grade(pic, 1.09f, .87f); } if (!room && photo) greyscale(pic); SDL_UpdateTexture(t, nullptr, pic.px.data(), 480 * 4); SDL_RenderClear(r); SDL_RenderCopy(r, t, nullptr, nullptr); SDL_RenderPresent(r);
    if (now - shown > 250) { shown = now; char b[200]; snprintf(b, sizeof b, "%s %.1f %.1f %.1f  yaw %.0f  %s  %d triangles  %.0f ms", room ? "room" : "outside", v.pos.x, v.pos.y, v.pos.z, yaw[k], states[state], st.tris, (double)(SDL_GetTicks() - now)); SDL_SetWindowTitle(win, b); }
  }
  SDL_Quit(); return 0;
}
