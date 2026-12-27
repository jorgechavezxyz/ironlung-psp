// terminal <data/psp>: every word and every cheat of the terminal is typed once
#include "../runtime/terminal.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
int main(int, char** a) {
  FILE* f = fopen((std::string(a[1]) + "/screens.bin").c_str(), "rb"); if (!f) return 2; fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char* b = (char*)aligned_alloc(64, (n + 63) / 64 * 64); if (fread(b, 1, n, f) != (size_t)n) return 2; auto& s = *(ScreenFile*)b; if (!s.ok((uint32_t)n)) { puts("FAILED screens.bin is damaged"); return 1; } static Terminal t; t.open(s); int bad = 0, words = 0; auto Q = s.at<uint32_t>(s.query); auto E = s.at<uint32_t>(s.entry); auto C = s.at<uint32_t>(s.cheat);
  auto type = [&](const char* w) { for (; *w; w++) t.letter(*w); return t.enter(); }; for (int i = 0; i < s.nEntry; i++) for (uint32_t j = 0; j < E[i * 3 + 2]; j++) { int r = type(s.say(Q[E[i * 3 + 1] + j])); words++; if (r < 0 || r > i) bad++; } int cheats = 0; for (int i = 0; i < s.nCheat; i++) cheats += type(s.say(C[i * 2])) == 100 + i; bool no = type("zzz") == -1; float w = 0; int longest = 0; for (int i = 0; i < t.count; i++) { float q = t.wide(t.line[i]); if (q > w) w = q; longest = longest > (int)strlen(t.line[i]) ? longest : (int)strlen(t.line[i]); }
  t.open(s); int from = __builtin_popcountll(t.known); t.suggest(1); if (from) t.enter(); printf("%s terminal: %d words and %d of %d cheats answered, %d wrong, widest line %.0f of %d (%d letters), words offered at first: %d\n", !bad && cheats == s.nCheat && no && w <= t.width ? "ok    " : "FAILED", words, cheats, s.nCheat, bad, w, t.width, longest, from); return bad || cheats != s.nCheat || !no || w > t.width;
}
