// Sound: every AudioSource of the game is one fixed voice here. Ears decides (when to play, how loud, how high, from where), sndMix adds up the samples.
// The game side writes a voice's numbers, the sound thread reads them: each number is one word, a new start is a counter. Nothing here changes the rules of the dive.
#pragma once
#include "dive.h"
#define SOURCES(X) /* name here, scene it is in (M: the dive, U: the menu, R: a sound out in the sea, P: the menu's music), its name there; tools/pack_sound.py reads this list */ \
  X(AMBIENCE, M, "UnderwaterSound") X(WATER_F, M, "WaterForwardSound") X(WATER_L, M, "WaterLeftSound") X(WATER_R, M, "WaterRightSound") X(MOTOR_F, M, "MotorForwardSound") X(MOTOR_L, M, "MotorLeftSound") X(MOTOR_R, M, "MotorRightSound") \
  X(BUTTON, M, "ButtonSound") X(BUTTON2, M, "ButtonSound2") X(SHUTTER, M, "TakePictureSound") X(BLINK, M, "ProxBlinkerSound") X(OXYGEN_, M, "OxygenIndicatorSound") X(HATCH, M, "HatchCloseSound") X(TELEPORT_, M, "TeleportSound") X(PAGE, M, "NoteSound") \
  X(RADIO, M, "RadioChatter") X(MUSIC0, M, "MusicTrack0") X(MUSIC1, M, "Music1Track") X(MUSIC3, M, "Music3Track") X(MUSIC2, M, "MusicTrack2") X(FINAL, M, "FinalMusic") X(ROAR, M, "FarOffMonsterRoar") X(SIDE, M, "ThingHitSide") X(SCRATCH, M, "Scratching1") \
  X(STEAM0, M, "Steam") X(STEAM1, M, "Steam (1)") X(STEAM2, M, "Steam (2)") X(BURST0, M, "BurstSound") X(BURST1, M, "BurstSound (1)") X(BURST2, M, "BurstSound (2)") X(FIRE_, M, "FireSound") X(BURNT, M, "FireDamageSound") X(GRAB, M, "ExtinguisherGrabSound") X(SPRAY, M, "ExtinguisherSound") \
  X(ATTACK, M, "MonsterAttack") X(IMPACT, M, "MonsterImpact") X(BREACH, M, "MonsterBreachSound") X(GASP, M, "MonsterGaspSound") X(DIE, M, "SubDieSound") \
  X(CREAK0, M, "InteriorSoundscape") X(CREAK1, M, "InteriorSoundscape (1)") X(CREAK2, M, "InteriorSoundscape (2)") X(CREAK3, M, "InteriorSoundscape (3)") X(CREAK4, M, "InteriorSoundscape (4)") X(CREAK5, M, "InteriorSoundscape (5)") X(CREAK6, M, "InteriorSoundscape (6)") X(CREAK7, M, "InteriorSoundscape (7)") X(CREAK8, M, "InteriorSoundscape (8)") X(CREAK9, M, "InteriorSoundscape (9)") \
  X(DRIP0, M, "InteriorSoundscapeDrip") X(DRIP1, M, "InteriorSoundscapeDrip (1)") X(DRIP2, M, "InteriorSoundscapeDrip (2)") X(DRIP3, M, "InteriorSoundscapeDrip (3)") X(WHALE1, M, "WhaleCall1") X(WHALE2, M, "WhaleCall2") X(WHALE3, M, "WhaleCall3") \
  X(PASS1, R, "MonsterPass1") X(PASS2, R, "MonsterPass2") X(FAR0, R, "FakeAudio") X(FAR1, R, "FakeAudio (1)") X(FAR3, R, "FakeAudio (3)") X(FAR4, R, "FakeAudio (4)") \
  X(CLICK, U, "ClickSound") X(CLICK2, U, "SettingsOpenSound") X(MENU_AIR, U, "Ambience") X(MENU_MUSIC, P, "Music")
enum Source {
#define X(a, s, n) S_##a,
  SOURCES(X)
#undef X
  SOURCE_COUNT
};
enum { G_ENVIRONMENT, G_MUSIC, G_FINAL };                                                // the game's mixer groups
struct SoundClip { uint32_t at, n; int32_t step; int16_t first, index; };                // at: its nibbles in the file. step: 65536 = 44100 samples a second. first, index: how the decoder starts
struct SoundSource { int16_t clip, song; uint8_t loop, group, roll, flat; float vol, pitch, pos[3], least, most, narrow, wait[2], ends[4]; };      // song: a file on the card instead of a clip (-1: none). flat: same on both sides. narrow: 0..1, how little it leans to a side. wait: InteriorSoundscape's pauses. ends: lowest and highest pitch and volume of the engine sounds
struct SoundFile { char id[4]; uint32_t bytes; int nClip, nSource, nSong; uint32_t clip, source, data; float gain[3], centre[3];
  template <class T> const T* at(uint32_t o) const { return (const T*)((const char*)this + o); } bool ok(uint32_t n) const { return n >= 64 && id[0] == 'I' && id[1] == 'L' && id[2] == 'A' && id[3] == '1' && bytes == n && nSource == SOURCE_COUNT; } };
struct Voice { volatile unsigned plays, stops; volatile int left, right, step; volatile bool on; };      // left, right: 4096 = as recorded. step: 65536 = as recorded. on: written by the sound thread
extern Voice voices[SOURCE_COUNT];
// ---- songs: read and decoded somewhere else, into rings
constexpr int SONGS = 4, RING = 16384, BLOCK = 512;                                      // at most four at once; a ring holds 0.37 s
struct Song { volatile int source, song; volatile unsigned want, served; volatile bool done; volatile bool loop; volatile uint32_t put, got; int16_t* ring; int tries; };      // the decoder's side: when want differs from served, it opens the song of `source` (-1: closes) and sets served. done: the song is over
extern Song songs[SONGS];
extern const char* const SONG_FILES[];                                                  // in the order of the packer
bool songOpen(const char* folder); bool songWork(); void songWoke();                    // the reader (music.cpp): songWork fills the rings a little, false when nothing is to do. songWoke: the files were lost while the PSP slept
enum { CHIP_NONE, CHIP_TRIAL, CHIP_ON, CHIP_FAILED, CHIP_MEMORY = 8192 + 4608 }; struct Codec; bool songChip(const Codec* c, uint8_t* memory); extern volatile int chipState; extern volatile unsigned chipFrames; extern float chipApart, chipLoud;      // the PSP's own mp3 decoder (chip.h); memory: SONGS * CHIP_MEMORY bytes that start on a cache line. Before the first song. chipApart: mean difference to the software in the comparison (-1: none yet), chipLoud: how loud that piece was
extern volatile unsigned songFails; extern volatile bool songSleeps;      // songSleeps: the PSP is about to sleep, no more tries now
struct SoundStat { int most, limited, late, clipped; }; extern SoundStat soundStat;
bool sndOpen(const SoundFile& f, int16_t* rings); void sndMix(int16_t* out, int n);     // n stereo samples, at most BLOCK. Whole numbers only: on the PSP new threads stop on odd float values
struct Ears {
  const SoundFile* f = nullptr; float master = 1; float wait[SOURCE_COUNT], left_[SOURCE_COUNT]; uint32_t seed = 1; float menuFade = 1; bool fading = false, dive = false; bool ended = false;
  void open(const SoundFile& file); void volume(float v);                               // v as in the game's settings, 0.001 to 1
  void menu(bool from); void leaveMenu(); void begin(const Dive& g, bool first); void quiet();      // begin: the dive starts (first: from the very start, with the radio). quiet: everything stops
  void tick(const Dive& g, float dt); void menuTick(float dt);                          // once for each step of the rules
  void play(int s); void stop(int s); void finale();
private: void set(int s, float vol, float pitch, const float* pos, const Walker* ear); float rnd(); void next(int s);
};
