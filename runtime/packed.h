// room.bin and photo.bin as tools/pack_psp.py writes them: read into memory in one piece, used in place. All offsets count from the start of the file.
#pragma once
#include <cstdint>
struct RoomTex { int w, h; uint32_t pal, pix; int point, clamp; };                       // 256 colours RGBA, picture rearranged in blocks of 16 x 8 for the PSP
struct RoomVtx { int16_t u, v; uint32_t col; int16_t x, y, z, pad; };                    // the PSP's own order
struct RoomLight { uint16_t bulb[3], fixed[3]; };                                        // light x material, 4096 = 1
enum Part { P_FORWARD = 1, P_BACKWARD, P_LEFT, P_RIGHT, P_CAMERA, P_HATCH, P_DEPTH, P_ARROW, P_NEAR, P_OXYGEN = 13, P_SKY = 17, P_TANK, P_HAND, P_CREATURE, P_SPEAKER, P_LIVE };      // P_NEAR: north, east, south, west. P_OXYGEN: from the last to the first
enum { SEE_THROUGH = 1, HOLES = 2, DOUBLE = 4, SCREEN = 8 };                             // DOUBLE: colours count twice (light brighter than 1)
struct RoomBatch { int tex, flags, vert, nVert, idx, nIdx; float uvScale, uvOff[2], alpha, mid[3], radius; int part; float glow[3]; int alt; };      // alt: the picture of the cheat that swaps pictures, or -1
//      // part: moves or changes colour, glow: its colour when it is lit
struct Lamp4 { float at[3], range, col[3]; };                                              // the bulb (its strength changes, so it is left out of col), the other steady lamps, then the ten fires
struct Veil { float at[3], along[3], up[3], n[3], gloss, mean; int w, h; uint32_t shade; };      // a black or shining screen: the light that its glass throws back is laid over it. w x h fields. mean: how bright it is without. shade: the corner shading of its (w + 1) x (h + 1) points, 255 = 1
struct RoomFile { char id[4]; int nTex, nVert, nIdx, nBatch, nWall; uint32_t tex, vert, light, idx, batch, wall; float mid[3], size, bulbPower, gain; uint32_t bytes; float arrow[12]; uint32_t fire; float warm; int partTex[5], waterTex; float water[3], waterAt[3], waterTile, wave[5], creature[3]; uint32_t veil, lamp; int nVeil, nLamp;      // fire: 14 bytes for each corner, how much of each of the ten fires' light arrives there (255 = warm) and the colour it has there (128 = 1). partTex: smoke, flame, drop, bubble, speck. waterAt: x, z, size. wave: WaterShader's speeds, scale, tiles. arrow: how the compass needle lies in the file (rotation, pivot)
  template <class T> const T* at(uint32_t o) const { return (const T*)((const char*)this + o); } bool ok(uint32_t n) const { return n >= 256 && id[0] == 'I' && id[1] == 'L' && id[2] == 'R' && id[3] == '2' && bytes == n; } };
struct GreyTex { int w, h, point, levels; uint32_t level[10]; };
struct GreyMesh { int nVert, nIdx; uint32_t vert, idx; float mid[3], radius; };          // corners: place, normal, u, v
struct GreyDraw { int mesh, tex, idx, nIdx; float base, st[4], m[12]; };          // base: below 0 for Unity's Standard material, which has highlights
struct PackedTree { uint16_t x, z; int16_t y; uint8_t w, h, turn, tone; };               // 1/64 m, 1/64 m, 1/128 m, 1/100, 1/100, 1/256 turn
struct PhotoFile { char id[4]; int nTex, nMesh, nDraw, res, groundTex, treeMesh, treeTex, nTree; uint32_t tex, mesh, draw, height, tree, cell, cookie, border, curve, noise; float gPos[3], gScale[3], gTile[2], treeBase, treeScale[3], lampPower, lampRange, lampAngle, treeFar; uint32_t bytes; int goneDraw, goneCount, eyeDraw, swap[4][2];      // gone: not there any more after one of the photos. eyeDraw: the last one, hangs on the camera
  template <class T> const T* at(uint32_t o) const { return (const T*)((const char*)this + o); } bool ok(uint32_t n) const { return n >= 192 && id[0] == 'I' && id[1] == 'L' && id[2] == 'P' && id[3] == '1' && bytes == n; } };
// dive.bin as tools/pack_dive.py writes it: the rules' numbers, places, triggers, buttons, letters and pictures
struct Place { float x, z, angle; };
enum ZoneKind { CHECKPOINT, TELEPORT, OXYGEN, STEAM, PASSING, SOUND, FIRE, FLOOD, EYE };
struct Zone3 { int kind, after; float mid[3], axis[9], half[3], arg[3]; };                // a trigger. after: exists once this place is photographed (-1: always). arg: where to (TELEPORT), which steam (STEAM), which sensor, seconds, sound (PASSING), which sound (SOUND)
struct Solid { int kind; float f[15]; };                                                  // 0 box: middle, axes, half size  1 capsule: two ends, radius  2 triangle
struct ConsoleLine { float at[3], along[3], up[3], centred; };                            // a number on the console: start of the base line, directions per font unit
struct Glyph { int16_t u, v, w, h, x, y; float step; };
struct Pic8 { int w, h; uint32_t pal, pix; };
struct Story { float fire[10][3], burnUp, burnRadius, fireMid[3], fireHalf[3], grow, putOut, burnTick, burnHurt, health, hurtFade, water, waterGoal[2], waterSpeed, eyeSide, passSide, attackWait, finalWait, monsterX, monsterSpeed, wallX, credits[6], creditFade[6], voidAt[3], voidRange, voidTurn; };      // fires, water, creature, ending: numbers of the scripts named in dive.cpp
struct DiveFile { char id[4]; uint32_t bytes; int nPlace, nZone, nSolid, nRay, nUse, hideAfter; uint32_t place, zone, solid, ray, tag, use, line, glyph, sheet, pic, digit, level[3]; float digitScale, digitAscent, digitSize;
  float startX, startY, startZ, startYaw, accel, maxSpeed, slow, turnAccel, maxTurn, turnSlow, sense, deadWait, radius, nearPlace, nearAngle, photoDelay, reach, pauseSpeed, depthSpeed, outsideSpeed, hatchSpeed, calm, blackWait, blackSpeed, noteWait, noteSpeed, pressed, hatchOpen, depthWay, sky[3]; uint32_t story;
  template <class T> const T* at(uint32_t o) const { return (const T*)((const char*)this + o); } bool ok(uint32_t n) const { return n >= 512 && id[0] == 'I' && id[1] == 'L' && id[2] == 'D' && id[3] == '1' && bytes == n; } };
// screens.bin: the screens around the dive (tools/pack_dive.py, last part)
enum { X_START, X_LOAD, X_SETTINGS, X_QUIT, X_SENS, X_INVERT, X_VOLUME, X_FOV, X_CONTINUE, X_TEXT1, X_TEXT2, X_SAVING, X_LEAVE, X_HELLO, X_UNKNOWN }; enum { V_TITLE, V_INTRO, V_NOTE, V_TERMINAL, V_LOGO, V_END };
struct ScreenFile { char id[4]; uint32_t bytes; int nPic, nText, nEntry, nQuery, nCheat; uint32_t pic, text, entry, query, cheat, words, glyph, sheet; float ink[3], introWait; int badge[2];      // badge: the places with an achievement, skeleton and anomaly. text: offsets in words. entry: words, first query, number of queries. cheat: what is typed, the answer
  template <class T> const T* at(uint32_t o) const { return (const T*)((const char*)this + o); } const char* say(uint32_t o) const { return (const char*)this + words + o; } const char* label(int i) const { return say(at<uint32_t>(text)[i]); } bool ok(uint32_t n) const { return n >= 128 && id[0] == 'I' && id[1] == 'L' && id[2] == 'T' && id[3] == '1' && bytes == n; } };
