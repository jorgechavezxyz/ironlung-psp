// What the player has set, and what they have reached: settings.bin on the card.
#pragma once
#include <stddef.h>
enum { MENU, PLAY, SETTINGS, INTRO, EXTRAS };
struct Settings { char id[4]; float speed, volume, bright; int fov; uint8_t invert, help, preset, pad; uint32_t won, sum; }; static Settings set_ = {{'I', 'L', 'S', 'T'}, 1, 1, 1.15f, 65, 0, 1, 0, 0, 0, 0}, wasSet;      // won: a bit for each achievement
static uint32_t sumOf(const Settings& s) { uint32_t h = 2166136261u; for (unsigned i = 0; i < offsetof(Settings, sum); i++) h = (h ^ ((const uint8_t*)&s)[i]) * 16777619u; return h; }
static volatile bool keepSet = false;
