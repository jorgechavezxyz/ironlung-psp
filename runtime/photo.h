// Takes a photo: draws what the submarine's camera sees, on the CPU, a slice at a time, then runs it through the game's TV effect.
// The game draws 512 x 512, scales that to a sixth of the screen (320 x 180 on a 1920 x 1080 screen) and sends it through a simulated aerial. We draw 320 x 180 straight away.
#pragma once
#include "packed.h"
struct Photo {
  static const int W = 320, H = 180; const PhotoFile* f = nullptr; float* z = nullptr;      // 1 / distance; the distance itself once the corners are shaded
  uint8_t* grey = nullptr; uint32_t* out = nullptr; int stride = W; uint8_t after[256];      // out: RGBA, top row first. after: last correction of every colour, for the screen it is shown on
  bool open(const void* data, uint32_t bytes);                                        // false: damaged, or no memory
  void start(float x, float y, float zz, float yaw, float pitch, bool gone = false, bool eye = false);      // eye: with what waits in front of the camera. gone: without the thing that leaves after one of the photos. The camera; the lamp hangs 0.625 m below it
  bool step(uint32_t (*clock)(), uint32_t limit);                                     // works until clock() has advanced by limit; true when finished
  void again() { if (stage == 4 || stage == 5) stage = 4, at = 0; }                   // `after` has changed: the finished picture goes through the TV once more
  bool marks = false;                                                                 // the cheat: some textures are exchanged
  float cloud[3] = {0, 0, -999};                                                      // where the particles are that only this camera sees
  int tris = 0, trees = 0, stage = 9; uint32_t longest = 0; int longestStage = 0;      // the longest piece of work so far, in clock units
private:
  struct C { float x, y, z, nx, ny, nz, u, v; }; float cam[3], eyeYaw = 0, R[9], fx, fy, lampScale; bool hide = false, eyes = false; int at = 0, sub = 0, x0, x1, z0, z1; C* buf = nullptr; int nBuf = 0; struct Big { C a, b, c; const GreyTex* t; float base; int row; } big[48]; int nBig = 0; float *line = nullptr, wave[2][6], luma[21], chroma[21]; const uint8_t* noise = nullptr; uint8_t contrast[1025];
  float depth(float px, float py, float pz) const; bool outside(const float* mid, float r) const; void put(C& c, const float* p, const float* n) const;
  void triangle(const C& a, const C& b, const C& c, const GreyTex* t, float base); void raster(const C& a, const C& b, const C& c, const GreyTex* t, float base, int row = -1); void ground(int row); bool mesh(const GreyMesh& m, const float* M, const GreyTex* t, float base, const float* st, int first, int count); void tv(int row); bool mist(); int other(int tex) const; bool corners(); void shadeUp(int k, int y); int part = 0, row = 0; struct Size { int w, h; float *d, *a; } size[4]; float *soft = nullptr; float dim[257]; int fog = 0, fogRow = 0;      // fog: the streak of the cloud that is being drawn

};
