// Small files that must survive anything: a power cut in the middle of writing, a full card, a card that does not answer, a file that goes bad later. The same code on the PSP and in tests/keep.cpp, which breaks it in every way it can.
// NAME.new is being written, NAME.bin is the one that counts, NAME.old the one before. At every moment at least one of them is whole, and the first whole one in this order is the newest.
#pragma once
#include <cstdio>
#include <cstring>
enum { WHOLE = 1, DAMAGED = 0, NONE_THERE = -1, NO_ANSWER = -2 };
// D, the card: int read(name, to, max): bytes, or NONE_THERE or NO_ANSWER; bool write(name, from, n); bool remove(name); bool rename(from, to); void flush(); void step(k): a place where a test may cut the power
template <class D> struct Shelf {
  static const int MAX = 2048; D& d; const char* name; int size; bool (*good)(const void*); bool history = true; char f[3][24];      // good: is this whole? size: every file has the same one
  Shelf(D& d, const char* name, int size, bool (*good)(const void*), bool history = true) : d(d), name(name), size(size), good(good), history(history) { static const char* const E[3] = {"new", "bin", "old"}; for (int i = 0; i < 3; i++) snprintf(f[i], sizeof f[i], "%s.%s", name, E[i]); }
  int look(int i, char* to) { int n = size <= MAX - 1 ? d.read(f[i], to, size + 1) : NO_ANSWER; return n < 0 ? n : n == size && good(to) ? WHOLE : DAMAGED; }
  // newest whole one, copied to `to`. Gives which (0 new, 1 bin, 2 old), or -1 - what: none there, all damaged, or the card did not answer
  int get(void* to) { char b[MAX]; int worst = NONE_THERE; for (int i = 0; i < 3; i++) { int s = look(i, b); if (s == WHOLE) { memcpy(to, b, size); return i; } if (s == NO_ANSWER) worst = NO_ANSWER; else if (s == DAMAGED && worst != NO_ANSWER) worst = DAMAGED; } return worst == NO_ANSWER ? -3 : worst == DAMAGED ? -1 : -2; }
  // a whole .new takes its place. stubborn: a .bin that cannot be read at all is given up. False: a whole .new may still lie there, so it must not be written over
  bool settle(bool stubborn) {
    char b[MAX]; int n = look(0, b), s = look(1, b); if (n == NO_ANSWER) return stubborn && s == WHOLE; if (n != WHOLE) return true; if (s == NO_ANSWER && !stubborn) return false;
    if (s == WHOLE && history) { d.remove(f[2]); d.step(3); if (!d.rename(f[1], f[2])) return false; d.flush(); } else if (s != NONE_THERE) d.remove(f[1]); d.step(4); bool ok = d.rename(f[0], f[1]); d.flush(); return ok;
  }
  // true: it is on the card, read back and compared. false: what was there before is still there; try again
  bool put(const void* from, bool stubborn = false) {
    if (size >= MAX || !settle(stubborn)) return false; if (!d.write(f[0], from, size)) { d.remove(f[0]); d.flush(); return false; } d.flush(); d.step(2); char b[MAX]; if (look(0, b) != WHOLE || memcmp(b, from, size)) return false; return settle(stubborn);
  }
  void drop() { for (auto& n : f) d.remove(n); d.flush(); }
};
