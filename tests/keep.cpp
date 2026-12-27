// keep: the files of runtime/keep.h on a pretend card that loses power at every possible moment, fills up, stops answering and spoils files. What was reported as saved must still be there.
#include "../runtime/keep.h"
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
struct Rec { char id[4]; uint32_t no, fill[20], sum; }; static uint32_t sumOf(const Rec& r) { uint32_t h = 2166136261u; for (size_t i = 0; i < offsetof(Rec, sum); i++) h = (h ^ ((const uint8_t*)&r)[i]) * 16777619u; return h; }
static bool good(const void* p) { Rec r; memcpy(&r, p, sizeof r); return !memcmp(r.id, "TEST", 4) && r.sum == sumOf(r); } static Rec make(uint32_t no) { Rec r{}; memcpy(r.id, "TEST", 4); r.no = no; for (auto& f : r.fill) f = no * 77 + 5; r.sum = sumOf(r); return r; }
struct Off {}; static int rnd(int n) { return rand() % n; }
struct Card { std::map<std::string, std::string> f; int left = 1 << 30, room = 1 << 30, deaf = 0;      // left: so many more actions, then the power goes. room: free bytes. deaf: 1 in so many actions fails
  void act() { if (left-- <= 0) throw Off(); } bool fails() { return deaf && !rnd(deaf); }
  int read(const char* n, void* to, int max) { act(); auto i = f.find(n); if (i == f.end()) return NONE_THERE; if (fails()) return NO_ANSWER; int k = (int)i->second.size() < max ? (int)i->second.size() : max; memcpy(to, i->second.data(), k); return k; }
  bool write(const char* n, const void* from, int k) { act(); if (fails()) return false; f[n] = ""; int can = k < room ? k : room; if (left <= 0) { f[n] = std::string((const char*)from, rnd(can + 1)); throw Off(); } if (fails()) can = rnd(k); f[n] = std::string((const char*)from, can); return can == k; }
  bool remove(const char* n) { act(); if (fails()) return false; return f.erase(n); } bool rename(const char* a, const char* b) { act(); if (fails() || !f.count(a) || f.count(b)) return false; f[b] = f[a]; f.erase(a); return true; } void flush() { act(); } void step(int) {} };
static long bad = 0, runs = 0; static void want(bool ok, const char* what, int a = 0, int b = 0) { if (!ok && bad++ < 10) printf("FAILED %s (%d, %d)\n", what, a, b); }
static int newest(Card& c) { c.left = 1 << 30; c.deaf = 0; Rec r; Shelf<Card> s(c, "x", sizeof r, good); return s.get(&r) >= 0 ? (int)r.no : -1; }
int main(int argc, char** argv) {      // part of parts: only that share, so that several can run side by side
  const int part = argc > 2 ? atoi(argv[1]) : 0, parts = argc > 2 ? atoi(argv[2]) : 1;
  for (int cut = part; cut < 60; cut += parts) for (int first = 0; first < 4; first++) for (int again = 0; again < 40; again++) {      // the power goes at action `cut`, then, after starting again, at another one
    Card c; Shelf<Card> s(c, "x", sizeof(Rec), good); int sure = -1, tried = -1; for (int i = 0; i < first; i++) { Rec r = make(++tried); want(s.put(&r), "plain saving"); sure = tried; }
    for (int at : {cut, again, 1 << 30}) { c.left = at; try { for (int i = 0; i < 3; i++) { Rec r = make(++tried); if (s.put(&r)) sure = tried; } } catch (Off&) {} int n = newest(c); runs++; want(n >= sure && n <= tried, "power cut", n, sure); } }
  for (int t = part; t < 200000; t += parts) {      // everything at once, in any order
    srand(t); Card c; Shelf<Card> s(c, "x", sizeof(Rec), good); int sure = -1, tried = -1, fails = 0; for (int e = 0; e < 12; e++) { c.deaf = rnd(3) ? 0 : 2 + rnd(8); c.room = rnd(6) ? 1 << 30 : rnd(120); c.left = rnd(3) ? 1 << 30 : rnd(30); Rec r = make(++tried); try { if (s.put(&r, fails > 3)) sure = tried, fails = 0; else fails++; } catch (Off&) { fails = 0; } int n = newest(c); runs++; want(n >= sure && n <= tried, "a bad card", n, sure); if (bad) return 1; }
    if (sure > 0) { c.left = c.room = 1 << 30; c.deaf = 0; Rec r = make(++tried); want(s.put(&r), "saving after trouble"); r = make(++tried); want(s.put(&r), "saving after trouble"); auto& b = c.f["x.bin"]; want(b.size() == sizeof(Rec), "in its place"); if (rnd(2)) b[rnd((int)b.size())] ^= 1 << rnd(8); else b.resize(rnd((int)b.size())); want(newest(c) == tried - 1, "one before a spoiled file", newest(c), tried - 1); r = make(++tried); want(s.put(&r) && newest(c) == tried, "saving over a spoiled file"); } }
  Card c; Shelf<Card> s(c, "x", sizeof(Rec), good); Rec r; want(s.get(&r) == -2, "nothing there"); c.f["x.bin"] = "rubbish"; want(s.get(&r) == -1, "only rubbish"); r = make(5); want(s.put(&r) && newest(c) == 5 && !c.f.count("x.old"), "rubbish is not kept"); s.drop(); want(c.f.empty(), "dropped");
  Shelf<Card> one(c, "y", sizeof(Rec), good, false); r = make(1); one.put(&r); r = make(2); want(one.put(&r) && c.f.size() == 1, "without history");
  printf("saving: %ld situations, %ld wrong\n", runs, bad); return bad > 0;
}
