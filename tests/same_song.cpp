// Two mp3 files must decode to the same samples, also after jumping back to the start (tools/mp3_squeeze.py takes out only padding)
#include <mpg123.h>
#include <cstdio>
#include <vector>
int main(int, char** a) { mpg123_init(); std::vector<char> o[2]; for (int k = 0; k < 2; k++) { auto h = mpg123_new("generic", nullptr); mpg123_param(h, MPG123_ADD_FLAGS, MPG123_QUIET | MPG123_FORCE_STEREO | MPG123_GAPLESS, 0); mpg123_format_none(h); mpg123_format(h, 44100, 2, MPG123_ENC_SIGNED_16); mpg123_open(h, a[k + 1]); char b[4608]; for (int pass = 0; pass < 2; pass++) { size_t g; int e; while ((e = mpg123_read(h, (unsigned char*)b, 4608, &g)) == MPG123_OK || e == MPG123_NEW_FORMAT || g) o[k].insert(o[k].end(), b, b + g); mpg123_seek(h, 0, SEEK_SET); } } bool same = o[0] == o[1] && o[0].size() > 1000000; printf("%s %zu samples\n", same ? "ok  " : "FAIL", o[0].size() / 4); return !same; }
