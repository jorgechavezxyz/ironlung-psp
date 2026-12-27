// Sound on the PSP: one thread mixes and plays, one keeps the music's rings full. Both must reset the calculator's alarms first: a new thread starts with them on, and an odd number would stop it.
#include "../runtime/sound.h"
#include "../runtime/chip.h"
#include "sound_psp.h"
#include <cstdio>
#include <cstring>
#include <malloc.h>
#include <pspaudio.h>
#include <pspaudiocodec.h>
#include <psputility.h>
#include <pspkernel.h>
static volatile bool held = false, asleep = false, resting = false; static volatile unsigned mixTime, mixCount, mixWorst, gaps, readTime; static int16_t* tape; static int tapeMax; static volatile int tapeLen; static SoundFile* data_; static bool up = false;
static void calm() { asm volatile("cfc1 $t0,$31\n li $t1,0xfffff07f\n and $t0,$t0,$t1\n ctc1 $t0,$31" ::: "$8", "$9"); }
// ---- the mp3 decoder of the second processor: one block of orders and some of its own memory for each song
static unsigned long __attribute__((aligned(64))) orders[SONGS][80]; static bool lent[SONGS]; static int chipError = 0;
static void chipStop(int i) { if (lent[i]) sceAudiocodecReleaseEDRAM(orders[i]); lent[i] = false; }
static bool chipStart(int i) { chipStop(i); auto o = orders[i]; memset(o, 0, sizeof orders[i]); int e = sceAudiocodecCheckNeedMem(o, PSP_CODEC_MP3); if (e >= 0) e = sceAudiocodecGetEDRAM(o, PSP_CODEC_MP3); if (e < 0) { chipError = e; return false; } lent[i] = true; e = sceAudiocodecInit(o, PSP_CODEC_MP3); if (e < 0) { chipError = e; chipStop(i); return false; } return true; }
static int chipFrame(int i, uint8_t* in, int n, int16_t* out) {      // the second processor sees the memory, not the first one's cache
  static uint8_t __attribute__((aligned(64))) one[SONGS][FRAME_MOST + 95 & ~63]; memcpy(one[i], in, n); memset(one[i] + n, 0, sizeof one[i] - n); sceKernelDcacheWritebackRange(one[i], sizeof one[i]); sceKernelDcacheWritebackInvalidateRange(out, FRAME * 4); auto o = orders[i]; o[6] = (unsigned long)one[i]; o[8] = (unsigned long)out; o[7] = o[10] = n; o[9] = FRAME * 4; const int e = sceAudiocodecDecode(o, PSP_CODEC_MP3); sceKernelDcacheInvalidateRange(out, FRAME * 4); if (e < 0) chipError = e; return e; }
static const Codec CODEC = {chipStart, chipFrame, chipStop}; static uint8_t __attribute__((aligned(64))) chipMemory[SONGS * CHIP_MEMORY];
static int player(SceSize, void*) {
  calm(); static int16_t buf[2][BLOCK * 2] __attribute__((aligned(64))); int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BLOCK, PSP_AUDIO_FORMAT_STEREO), wrong = 0; if (ch < 0) return 0;
  for (int k = 0;; k ^= 1) { if (asleep || held) memset(buf[k], 0, sizeof buf[k]); else { unsigned t = sceKernelGetSystemTimeLow(); sndMix(buf[k], BLOCK); t = sceKernelGetSystemTimeLow() - t; mixTime += t; mixCount++; if (t > mixWorst) mixWorst = t; if (tape && tapeLen + BLOCK <= tapeMax) { memcpy(tape + tapeLen * 2, buf[k], BLOCK * 4); tapeLen += BLOCK; } }
    if (mixCount > 4 && sceAudioGetChannelRestLength(ch) == 0) gaps++; if (sceAudioOutputBlocking(ch, PSP_AUDIO_VOLUME_MAX, buf[k]) < 0) { sceKernelDelayThread(10000); if (++wrong % 50 == 0) { sceAudioChRelease(ch); int c = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BLOCK, PSP_AUDIO_FORMAT_STEREO); if (c >= 0) ch = c; } } else wrong = 0; }      // an error returns at once: without the pause nothing else would run
}
static int reader(SceSize, void*) { calm(); for (;;) { if (asleep) { resting = true; sceKernelDelayThread(20000); continue; } resting = false; unsigned t = sceKernelGetSystemTimeLow(); bool more = songWork(); readTime += sceKernelGetSystemTimeLow() - t; if (!more) sceKernelDelayThread(6000); } }
const SoundFile* soundStart(void* file, uint32_t n, const char* folder, int tapeSeconds, bool soft) {
  data_ = (SoundFile*)file; if (!data_ || !data_->ok(n)) return nullptr; auto rings = (int16_t*)memalign(64, SONGS * RING * 4); if (!rings || !sndOpen(*data_, rings)) return nullptr; if (!songOpen(folder)) return nullptr; if (tapeSeconds) { tapeMax = tapeSeconds * 44100; tape = (int16_t*)malloc(tapeMax * 4); if (!tape) tapeMax = 0; }
  int a = sceKernelCreateThread("sound", player, 0x12, 0x2000, PSP_THREAD_ATTR_USER, nullptr), b = sceKernelCreateThread("music", reader, 0x1c, 0x10000, PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU, nullptr); if (a < 0 || b < 0) return nullptr; if (!soft) { const int e = sceUtilityLoadModule(PSP_MODULE_AV_AVCODEC); if (e >= 0) songChip(&CODEC, chipMemory); else chipError = e; } sceKernelStartThread(b, 0, nullptr); sceKernelStartThread(a, 0, nullptr); up = true; return data_;
}
void soundSleep(bool on) { if (!up) return; if (on) { asleep = true; songSleeps = true; for (int i = 0; i < 500 && !resting; i++) sceKernelDelayThread(10000); } else { songSleeps = false; songWoke(); resting = false; asleep = false; } }
void soundHold(bool on) { held = on; }
void soundReport(char* to, int n) { unsigned c = mixCount ? mixCount : 1; snprintf(to, n, "sound: mixing %.2f ms a block of 11.6, worst %.2f; music %.1f%% of the time; %d sounds at once, %d late, %d cut, %u gaps, %u read errors; mp3 chip %s, %u pieces, code %x, apart by %.2f of %.0f", mixTime / 1000.f / c, mixWorst / 1000.f, readTime / (c * 116.1f), soundStat.most, soundStat.late, soundStat.clipped, gaps, songFails, chipState == CHIP_ON ? "on" : chipState == CHIP_TRIAL ? "not yet compared" : chipState == CHIP_FAILED ? "FAILED, software" : "not used", chipFrames, chipError, chipApart, chipLoud); }
bool soundTape(const char* path) { if (!tape) return false; FILE* f = fopen(path, "wb"); if (!f) return false; bool ok = fwrite(tape, 4, tapeLen, f) == (size_t)tapeLen; return !fclose(f) && ok; }
