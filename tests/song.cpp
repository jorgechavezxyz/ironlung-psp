// one failed open (card not ready yet) when a song is asked for: does the song ever come?
#include "../runtime/sound.h"
#include <cstdio>
#include <string>
#include <unistd.h>
static int16_t rings[SONGS * RING * 2];
int main(int argc, char** a) {
  std::string dir = a[1], away = std::string(a[2]) + "/notyet"; songOpen(away.c_str()); songs[0].source = 1; songs[0].song = 5; songs[0].loop = true; songs[0].ring = rings; for (int i = 1; i < SONGS; i++) songs[i].source = -1; songs[0].want = 1;
  songWork(); printf("after the request with the card not ready: done %d, fails %u\n", (int)songs[0].done, songFails);
  symlink(dir.c_str(), away.c_str()); for (int i = 0; i < 100; i++) songWork(); printf("card back, 100 more calls: done %d, decoded %u samples\n", (int)songs[0].done, songs[0].put); unlink(away.c_str());
}
