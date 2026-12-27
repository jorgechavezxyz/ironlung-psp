// The information terminal: what is typed, what is found, and the lines on the glass. The same code on the Mac and the PSP; it draws nothing itself.
#pragma once
#include "packed.h"
struct Terminal {
  static const int LINES = 500, WIDE = 100; const ScreenFile* f = nullptr; char line[LINES][WIDE]; int count = 0, up = 0; char typed[48] = "", stem[48] = ""; int width = 430, hint = -1; bool red = false; uint64_t known = 0;      // lines: 1 switches to red, 2 back. up: lines scrolled back. known: the words that have been on the glass
  void open(const ScreenFile& s); void print(const char* s); void letter(char c); void erase(); int enter(); void suggest(int way);      // enter: number of the entry, 100 + number of the cheat, or -1: nothing found
  float wide(const char* s) const;
};
