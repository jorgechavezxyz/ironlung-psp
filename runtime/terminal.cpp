#include "terminal.h"
#include <cstring>
static void snprintfless(char* o, const char* a, const char* b) { auto put = [&](const char* s) { for (; *s; s++) if (*s > 2) *o++ = *s; }; put(a); *o++ = ' '; put(b); *o = 0; }      // two lines as one, without the colours: a word pair can lie across the break
float Terminal::wide(const char* s) const { auto G = f->at<Glyph>(f->glyph); float w = 0; for (; *s; s++) if ((unsigned char)*s >= 32) w += G[*s >= 'A' && *s <= 'Z' ? *s + 32 : *s & 127].step; return w; }
void Terminal::open(const ScreenFile& s) { f = &s; count = up = 0; typed[0] = 0; hint = -1; known = 0; red = false; print(s.label(X_HELLO)); }
void Terminal::print(const char* s) {      // breaks at words; a colour goes on in the next line
  auto fresh = [&] { if (count == LINES) { memmove(line, line + 1, sizeof line - WIDE); count--; } line[count][0] = red ? 1 : 0; line[count][1] = 0; count++; }; if (!count) fresh(); up = 0;
  while (*s) { char w[WIDE]; int n = 0; if (*s == '\n') { fresh(); s++; continue; } if (*s == ' ') w[n++] = *s++; while (*s && *s != ' ' && *s != '\n' && n < WIDE - 2) { char c = *s++; if (c == 1) red = true; if (c == 2) red = false; w[n++] = c >= 'A' && c <= 'Z' ? c + 32 : c; } w[n] = 0; char* l = line[count - 1]; if ((int)strlen(l) + n >= WIDE - 1 || wide(l) + wide(w) > width) { fresh(); l = line[count - 1]; if (w[0] == ' ') memmove(w, w + 1, n); } strcat(l, w); }
  auto Q = f->at<uint32_t>(f->query); static char all[WIDE * 2 + 2]; for (int q = 0; q < f->nQuery && q < 64; q++) { if (known >> q & 1) continue; const char* word = f->say(Q[q]); int k = (int)strlen(word); if (k < 2) continue; for (int i = 0; i < count && !(known >> q & 1); i++) { snprintfless(all, line[i], i + 1 < count ? line[i + 1] : ""); for (const char* p = all; (p = strstr(p, word)); p++) { bool a = p == all || !((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= '0' && p[-1] <= '9')), b = !((p[k] >= 'a' && p[k] <= 'z') || (p[k] >= '0' && p[k] <= '9')); if (a && b) { known |= 1ull << q; break; } } } }
}
void Terminal::letter(char c) { int n = (int)strlen(typed); if (n < 44) { typed[n] = c; typed[n + 1] = 0; } hint = -1; }
void Terminal::erase() { int n = (int)strlen(typed); if (n) typed[n - 1] = 0; hint = -1; }
void Terminal::suggest(int way) { if (hint < 0) strcpy(stem, typed); const size_t k = strlen(stem); auto fits = [&](int q) { return q < 64 && known >> q & 1 && !strncmp(f->say(f->at<uint32_t>(f->query)[q]), stem, k); }; int q = hint < 0 ? -1 : hint, i = 0; do q = (q + way + f->nQuery) % f->nQuery; while (!fits(q) && ++i <= f->nQuery); if (!fits(q)) return; hint = q;      // only words that begin with what was typed
  strncpy(typed, f->say(f->at<uint32_t>(f->query)[q]), 44); typed[44] = 0; }
int Terminal::enter() {      // TerminalScript.CheckQuery
  int found = -1; auto E = f->at<uint32_t>(f->entry); auto Q = f->at<uint32_t>(f->query); auto C = f->at<uint32_t>(f->cheat); for (int i = 0; i < f->nEntry && found < 0; i++) for (uint32_t j = 0; j < E[i * 3 + 2]; j++) if (!strcmp(typed, f->say(Q[E[i * 3 + 1] + j]))) { found = i; break; }
  if (found >= 0) { print("\n"); print(f->say(E[found * 3])); print("\n\n"); } else { for (int i = 0; i < f->nCheat; i++) if (!strcmp(typed, f->say(C[i * 2]))) found = 100 + i; print(found >= 100 ? f->say(C[(found - 100) * 2 + 1]) : f->label(X_UNKNOWN)); } typed[0] = 0; hint = -1; return found;
}
