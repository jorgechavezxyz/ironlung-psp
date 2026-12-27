// Steam, fire, dust, drops, bubbles, blood and foam: small pictures that always face the camera. Only for the eye; the rules know nothing of them. The numbers are those of the game's particle systems, named at each line in effects.cpp.
#pragma once
#include "dive.h"
struct Speck { float p[3], v[3], age, life, size, turn, spin, tone; uint8_t kind, from; };      // kind 255: free. next (below): the first place that may be free; everything before it is taken until the next step
struct Sprite { float p[3], size, turn; uint32_t col; uint8_t tex, add; float along[3]; };   // tex: 0 smoke, 1 flame, 2 drop, 3 bubble, 4 speck. add: the colour is added to the picture's. along: drops are drawn upright (not 0)
struct Effects {
  static const int MAX = 1500; Speck s[MAX]; int top = 0, next = 0; uint32_t seed = 5; float due[40] = {}; int alive = 0; bool foam = false; float time = 0;
  void clear(); void step(const Dive& g, float dt, const float* nozzle); int sprites(const Dive& g, const uint8_t* tone, Sprite* out, int max) const;      // nozzle: place and direction of the extinguisher's. tone: 256 steps, corrects brightness
private: float rnd(); Speck* add(int kind, int from, const float* p, const float* v, float life, float size); void cone(const float* axis, float deg, float* v);
};
