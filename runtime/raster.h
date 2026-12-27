// Draws the world in software, with light worked out for every point, the way Unity's forward renderer does. Used by the viewer as the picture to compare with, and meant for the photos on the PSP.
#pragma once
#include "world.h"
struct View { V3 pos, right, up, fwd; float fov = 65, near_ = .3f, far_ = 30; int mask = -1; };     // fov: from top to bottom, degrees
struct Options { bool ground = false, bright = false, zones = false, haze = true; std::vector<float> power; std::vector<int> hide, show; };      // power: one factor per light (empty: as in the scene); hide, show: ids of objects
struct Picture { int w, h; std::vector<uint32_t> px; std::vector<float> z; Picture(int w, int h) : w(w), h(h), px(w * h), z(w * h) {} };      // R lowest; z: 1 / distance
struct Stat { int tris = 0, drawn = 0, objects = 0, trees = 0; };
View look(V3 pos, float yaw, float pitch); View viewOf(const Cam& c);
Stat render(const World& w, const View& v, const Options& o, Picture& out);
void darkEdges(Picture& p, float intensity, float smoothness); void greyscale(Picture& p); void grade(Picture& p, float contrast, float colour); bool savePng(const Picture& p, const char* path);
