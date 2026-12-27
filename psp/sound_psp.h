#pragma once
#include "../runtime/sound.h"
const SoundFile* soundStart(void* file, uint32_t n, const char* folder, int tapeSeconds, bool soft = false);      // nullptr: no sound, the game goes on without. tapeSeconds: keep that much of what is played, for tests. soft: leave the mp3 chip alone
void soundSleep(bool on); void soundReport(char* to, int n); bool soundTape(const char* path);      // soundSleep(true) returns when no file is in use any more
void soundHold(bool on);      // silence, and everything stays where it is, while the dive waits for a button after sleep
