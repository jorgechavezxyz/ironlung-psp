// The game's corner shading (Unity's Multi Scale Volumetric Obscurance), worked out the way its compute shaders do it. Too slow for the PSP's room; it is baked into the room's light (tools/shade.cpp) and used as the picture to compare with.
#pragma once
#include <vector>
// z: 1 / distance, top row first, 0 where nothing is. wide: half the width of the picture at distance 1. strength: 0.45 in the submarine, 1.64 in photos. Gives a factor for every point's colour
std::vector<float> cornerShade(const std::vector<float>& z, int w, int h, float wide, float strength, float far_);
