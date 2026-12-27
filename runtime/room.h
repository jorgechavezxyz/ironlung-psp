// The submarine: adding up its light, and walking in it. The same code on the Mac and the PSP.
#pragma once
#include "packed.h"
static const float NOIR = 1.473f / 1.09f, NOIR_LIFT = 1.819f;      // NoirPost.asset: contrast 47.3 in place of 9, exposure +0.7. As a power of the normal picture, and the light that goes with it (2^(.7 * 1.473) * .18^(1 - NOIR), as a value for the screen)
struct RoomLook {      // grey: a picture without colour. tint: the bulb's colour, for the cheats
  uint8_t curve[2][4097], tone[256]; bool grey = false; float tint[3] = {1, 1, 1}; void set(float gain, float brightness); };        // curve[1]: at half strength, for DOUBLE. brightness 1 = as the PC version; more lifts the dark parts (a power curve, like the contrast)
void lightRoom(const RoomFile& r, float bulb, const RoomLook& look, RoomVtx* out, const float* fires = nullptr, int from = 0, int to = 1 << 30);       // out: r.nVert corners, already filled except for the colour. fires: strength of the ten fires, 0 to 1. from, to: only these batches
struct VeilVtx { uint32_t col; float x, y, z; };
struct Glass { static const int MOST = 21 * 15; float z[16][MOST], eye[16][3]; bool done[16] = {}; int next = 0, after = 0; };      // what each lamp adds, from where the player was when it was worked out
bool veil(const RoomFile& r, int i, const float* eye, float bulb, const RoomLook& look, const float* fires, Glass& g, VeilVtx* out);      // out: (w + 1) * (h + 1) points, to be added to the picture. false: seen from behind
void brightenPalette(const uint32_t* in, uint32_t* out, float brightness);
struct Walker { float x = 70.71f, y = -10.383f, z = -123.53f, yaw = 90, pitch = 0; float vx = 0, vz = 0, vy = 0; bool ground = false; };     // the game's start; angles in degrees, pitch down is positive
void walkStep(Walker& w, float right, float forward);                                    // every 1/50 s: MyCharacterControllerScript.FixedUpdate
void walkMove(Walker& w, const RoomFile& r, float dt);                                   // every frame: moves and slides along the walls
struct Flicker { float left = 0, power = 1.5f; uint32_t seed = 1; bool step(float dt); };  // FlickerLightScript of the emergency light; true when it changed
