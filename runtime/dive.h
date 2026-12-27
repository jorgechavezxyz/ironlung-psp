// The dive: the rules of SubController, InteractScript, MainComputerController, NodeManagerScript, MapMarkerScript, the triggers and the checkpoints, translated from the game's C#.
// tick() is one picture (1/60 s); inside it Unity's fixed steps (1/50 s) run as they fall due. No drawing, no sound, no files here: the program looks at the state and at `events`.
#pragma once
#include "packed.h"
#include "room.h"
enum Key { K_UP = 1, K_DOWN = 2, K_LEFT = 4, K_RIGHT = 8, K_X = 16, K_O = 32, K_SQUARE = 64, K_TRIANGLE = 128, K_L = 256, K_R = 512, K_START = 1024, K_SELECT = 2048 };
struct Pad { uint16_t keys; uint8_t x, y; };                                             // the buttons held and the stick, 128 = middle
enum Event { E_BUTTON = 1, E_SHUTTER = 2, E_PHOTO = 4, E_BLACK = 8, E_BLINK = 16, E_CRASH = 32, E_SAVE = 64, E_TELEPORT = 128, E_PLACE = 256, E_HATCH = 512, E_LEAVE = 1024, E_OXYGEN = 2048, E_FIRED = 4096, E_GRAB = 8192, E_SPRAY = 1 << 14, E_SPRAYED = 1 << 15, E_HURT = 1 << 16, E_SCREAM = 1 << 17, E_ATTACK = 1 << 18, E_BREACH = 1 << 19, E_FINAL = 1 << 20, E_PAGE = 1 << 21, E_TERMINAL = 1 << 22, E_PUSH = 1 << 23 };      // E_FIRED: a trigger went off, see `fired`. E_SPRAYED: the extinguisher stops
enum Use { U_NONE, U_FORWARD, U_BACKWARD, U_LEFT, U_RIGHT, U_PHOTO, U_TERMINAL, U_NOTE, U_EXTINGUISHER };
struct Saved { char id[4]; float x, z, yaw, depth, outside, hatch; uint32_t places, zones; int32_t oxygen; uint8_t pause, map, briefing, dark; uint32_t sum; };      // what the game's own save holds: all triggers except the checkpoints. Fire, water, steam and the eye itself are not in it, so they do not come back after loading
struct Taste { float speed = 1; bool invert = false, help = true; };                    // the player's settings that change the rules. help: the look slows down over something usable
struct Dive {
  const DiveFile* d; const RoomFile* room; const int16_t* hills; int res; float hillAt[3], hillScale[3];
  // the submarine
  float x, y, z, yaw, vx, vz, turn; float near_[4]; bool dead; float deadLeft; float lastX, lastZ; bool finale;      // near_: distance north, east, south, west. finale: at the last place with nine photos done
  // the console
  float shownX, shownZ, shownYaw; bool lit[4], sensing[4]; float blink[4], blinkEvery[4]; int pressed[4]; float pushed; int oxygen; float depth, outside, hatch;
  bool shooting; float shotTime; float shotX, shotZ, shotYaw; bool photoShown; int photos;
  uint32_t places, zones, inside; float saveDelay;
  // the story
  const Story* s; uint32_t fired; int steam; float fire[10], fireGrow, burn[10], health, red; bool growing; int fireAt; bool held, raised, spraying; float water; bool rising; float passLeft; int passing;      // steam: a bit for each leak. held: the extinguisher. passing: a bit for each sensor that something touches
  bool eye, eyeShown, shotEye, coming, dark; float comingLeft; bool walled, attack, breach, over; float attackLeft, finalLeft, monster; int credit; float creditTime, creditShown[6];      // eye: it waits outside. coming: 2.3 s until the blow. dark: emergency light. walled .. monster: the ending. credit..: FinalCanvasScript
  bool paper, terminal; Taste taste;
  // the player
  Walker me; float rumble; int aim; bool pause, map, briefing, prompt, pressedMap, pressedBriefing, tutorial, zoom; float pauseLeft, black, blackWait, note, noteWait; float curX, curZ; int curPlace;
  uint32_t old, events, tickNo; int due; uint32_t seed;
  void begin(const DiveFile& f, const RoomFile& r, const PhotoFile& p); void load(const Saved& s); Saved save() const; static uint32_t sum(const Saved& s);
  void drift(int ticks, float& px, float& pz, float& pyaw) const;      // where the submarine will be if nobody touches it
  void tick(Pad p); uint32_t hash() const; float ray(float px, float py, float pz, float dx, float dy, float dz, float far_) const; bool touches(float px, float py, float pz, float r) const; float ground(float px, float pz) const;
private:
  void fixed(const Pad& p); void look(const Pad& p, float dt); void push(float v, float r, float dt); void physics(); int lookAt() const; void toggleMap(int s); void toggleBriefing(int s); float rnd(); void burning(float dt); void spray(); void ending(float dt); void die();
};
