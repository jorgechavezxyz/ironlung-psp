// The long pieces of music: mp3 files on the card, decoded a little at a time into the rings of sound.h. The same code on the Mac and on the PSP; it runs in a thread of its own.
#include "sound.h"
#include "chip.h"
#include <cstdio>
#include <cstring>
#include <mpg123.h>
#include <sys/types.h>
#ifdef __PSP__
#include <pspiofilemgr.h>
#include <pspthreadman.h>
typedef SceUID File; static File openFile(const char* p) { return sceIoOpen(p, PSP_O_RDONLY, 0777); } static bool good(File f) { return f >= 0; } static int readFile(File f, void* to, int n) { return sceIoRead(f, to, n); } static long seekFile(File f, long o, int w) { return sceIoLseek32(f, (int)o, w); } static void closeFile(File f) { sceIoClose(f); } static const File NONE = -1; static void pauseMs(int ms) { sceKernelDelayThread(ms * 1000); }
#else
typedef FILE* File; static File openFile(const char* p) { return fopen(p, "rb"); } static bool good(File f) { return f; } static int readFile(File f, void* to, int n) { return (int)fread(to, 1, n, f); } static long seekFile(File f, long o, int w) { return fseek(f, o, w) ? -1 : ftell(f); } static void closeFile(File f) { fclose(f); } static const File NONE = nullptr; static void pauseMs(int) {}
#endif
struct Reader { mpg123_handle* h; File f; long at; int song; unsigned woke; }; static Reader R[SONGS]; static char dir[256]; static volatile unsigned wokeNo; volatile unsigned songFails; volatile bool songSleeps = false;
static bool again(Reader& r) { char p[320]; snprintf(p, sizeof p, "%s/%s.mp3", dir, SONG_FILES[r.song]); r.f = openFile(p); return good(r.f) && seekFile(r.f, r.at, SEEK_SET) >= 0; }
static ssize_t rd(void* u, void* to, size_t n) {      // after sleep or a failed read the file is opened again at the same place, for three seconds at most
  Reader& r = *(Reader*)u; for (int k = 0; k < 30 && !songSleeps; k++) { if (r.woke != wokeNo) { r.woke = wokeNo; if (good(r.f)) closeFile(r.f); r.f = NONE; } if (good(r.f) || again(r)) { int g = readFile(r.f, to, (int)n); if (g >= 0) { r.at += g; return g; } } songFails = songFails + 1; if (good(r.f)) closeFile(r.f); r.f = NONE; pauseMs(100); } return -1;
}
static off_t sk(void* u, off_t o, int w) { Reader& r = *(Reader*)u; if (!good(r.f) && !again(r)) return -1; long p = seekFile(r.f, w == SEEK_CUR ? r.at + (long)o : (long)o, w == SEEK_END ? SEEK_END : SEEK_SET); if (p < 0) return -1; r.at = p; return p; }
static void shutFile(Reader& r) { if (good(r.f)) closeFile(r.f); r.f = NONE; }
// ---- the chip. TRIAL: the song comes from the software, the chip decodes the same beside it and is compared; ON: the songs come from the chip
static Reader CR[SONGS]; static Chip chip[SONGS]; static const Codec* codec; static uint32_t given[SONGS]; static bool byChip[SONGS]; static unsigned chipWoke[SONGS]; static uint64_t off_, loud; static uint32_t compared; volatile int chipState = CHIP_NONE; volatile unsigned chipFrames; float chipApart = -1, chipLoud = 0;
#ifndef CHIP_SECONDS
#define CHIP_SECONDS 2
#endif
static long chipGet(void* u, void* to, size_t n) { return (long)rd(u, to, n); } static bool chipSeek(void* u, long o) { Reader& r = *(Reader*)u; if (good(r.f)) { if (seekFile(r.f, o, SEEK_SET) >= 0) { r.at = o; return true; } shutFile(r); } r.at = o; return again(r); }
bool songChip(const Codec* c, uint8_t* memory) { for (int i = 0; i < SONGS; i++) { CR[i].f = NONE; chip[i].codec = c; chip[i].id = i; chip[i].user = &CR[i]; chip[i].get = chipGet; chip[i].seek = chipSeek; chip[i].in = memory + i * CHIP_MEMORY; chip[i].out = (int16_t*)(memory + i * CHIP_MEMORY + CHIP_IN); } codec = c; chipState = c ? CHIP_TRIAL : CHIP_NONE; return c; }
static void chipShut(int i) { if (!codec) return; chip[i].shut(); shutFile(CR[i]); byChip[i] = false; }
static void chipLost() { chipState = CHIP_FAILED; for (int i = 0; i < SONGS; i++) if (!byChip[i]) chipShut(i); }      // songs that come from it now change over one by one, below
static bool chipOpen(int i, int song) { Reader& r = CR[i]; r.song = song; r.at = 0; r.woke = wokeNo; chipWoke[i] = wokeNo; if (!again(r) || !chip[i].open()) { chipShut(i); return false; } return true; }
static bool chipAwake(int i) { if (chipWoke[i] == wokeNo) return true; chipWoke[i] = wokeNo; return chip[i].woke(); }
static void compare(int i, const int16_t* s, int n, bool last) {      // s: what the software just made of this song
  static int16_t mine[FRAME * 2]; bool ok = chipAwake(i); for (int k = 0; ok && k < n;) { const int g = chip[i].pull(mine, n - k); if (g <= 0) { ok = false; break; } for (int j = 0; j < g * 2; j++) { const int a = s[k * 2 + j], d = a - mine[j]; off_ += d < 0 ? -d : d; loud += a < 0 ? -a : a; } k += g; compared += g; } if (!ok) { if (!songSleeps) chipLost(); else chipShut(i); return; }
  if (last || compared < 44100 * CHIP_SECONDS || loud < (uint64_t)compared * 2 * 40) return; chipApart = off_ / (compared * 2.f); chipLoud = loud / (compared * 2.f); if (off_ * 200 <= loud + (uint64_t)compared * 2 * 200) { chipState = CHIP_ON; byChip[i] = true; given[i] = chip[i].pos - chip[i].begin; mpg123_close(R[i].h); shutFile(R[i]); } else chipLost(); }      // at least CHIP_SECONDS that are not silent; apart by at most 1 and half a percent
static void shut(int i) { Reader& r = R[i]; chipShut(i); if (r.h) mpg123_close(r.h); shutFile(r); }
bool songOpen(const char* folder) {
  snprintf(dir, sizeof dir, "%s", folder); if (mpg123_init() != MPG123_OK) return false; for (auto& r : R) { r.f = NONE; r.h = mpg123_new(nullptr, nullptr); if (!r.h) return false; mpg123_param(r.h, MPG123_ADD_FLAGS, MPG123_QUIET | MPG123_FORCE_STEREO | MPG123_GAPLESS, 0); mpg123_param(r.h, MPG123_PREFRAMES, 10, 0); mpg123_format_none(r.h); mpg123_format(r.h, 44100, MPG123_STEREO, MPG123_ENC_SIGNED_16); mpg123_replace_reader_handle(r.h, rd, sk, nullptr); } return true;
}
void songWoke() { wokeNo = wokeNo + 1; }
bool songWork() {
  int best = -1; uint32_t least = RING - 1152;
  for (int i = 0; i < SONGS; i++) { auto& s = songs[i]; auto& r = R[i]; if (s.want != s.served) { unsigned w = s.want; asm volatile("" ::: "memory"); int src = s.source; shut(i); s.put = s.got; s.done = src < 0; if (src >= 0) { if (chipState == CHIP_ON && chipOpen(i, s.song)) { byChip[i] = true; given[i] = 0; } else r.song = s.song, r.at = 0, r.woke = wokeNo; if (!byChip[i] && (!again(r) || mpg123_open_handle(r.h, &r) != MPG123_OK)) { songFails = songFails + 1; shut(i); if (++s.tries < 500) continue; s.done = true; } s.tries = 0; if (chipState == CHIP_TRIAL && !s.done) { bool busy = false; for (auto& c : chip) busy |= c.on; if (!busy) { compared = 0; off_ = loud = 0; chipOpen(i, s.song); } } } asm volatile("" ::: "memory"); s.served = w; return true; } if (s.source < 0 || s.done) continue; uint32_t have = s.put - s.got; if ((int32_t)have < 0) have = 0; if (have < least) least = have, best = i; }
  if (best < 0) return false; auto& s = songs[best]; auto& r = R[best]; uint32_t w = s.put & (RING - 1), n = RING - w; if (n > 1152) n = 1152; size_t got = 0;
  if (byChip[best]) { Chip& c = chip[best]; int g = chipAwake(best) ? c.pull(s.ring + w * 2, n) : -1; if (songSleeps && g < 0) { s.want = s.want + 1; return false; } if (g > 0) { given[best] += g; chipFrames = chipFrames + 1; asm volatile("" ::: "memory"); s.put = s.put + g; return true; } if (!g) { if (s.loop && c.rewind()) { given[best] = 0; return true; } s.done = true; return true; }
    songFails = songFails + 1; chipShut(best); if (g == -1) chipLost(); r.song = s.song; r.at = 0; r.woke = wokeNo; if (!again(r) || mpg123_open_handle(r.h, &r) != MPG123_OK || mpg123_seek(r.h, given[best], SEEK_SET) < 0) { if (s.loop) s.want = s.want + 1; else s.done = true; } return true; }      // the software goes on at the same place
   int e = mpg123_read(r.h, (unsigned char*)(s.ring + w * 2), n * 4, &got); asm volatile("" ::: "memory"); s.put = s.put + (uint32_t)(got / 4); if (chip[best].on && got) compare(best, s.ring + w * 2, (int)(got / 4), e != MPG123_OK && e != MPG123_NEW_FORMAT);
  if (e == MPG123_DONE || (e != MPG123_OK && e != MPG123_NEW_FORMAT && !got)) { if (e != MPG123_DONE) { songFails = songFails + 1; if (s.loop || songSleeps) { s.want = s.want + 1; return false; } } if (s.loop && e == MPG123_DONE && mpg123_seek(r.h, 0, SEEK_SET) >= 0) { if (chip[best].on && !byChip[best]) chip[best].rewind(); return true; } s.done = true; } return true;
}
