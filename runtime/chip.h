// The PSP's second processor decodes mp3 by itself (sceAudiocodec), which leaves the first one to the game. It knows only single frames: finding them, the silence the encoder put around a song, and starting over is done here.
// The rest (runtime/music.cpp) plays by software until the chip has shown on a real piece of the song that it gives the same sound; whenever it fails, the software goes on at the same place.
#pragma once
#include <cstdint>
#include <cstring>
enum { FRAME = 1152, CHIP_IN = 8192, FRAME_MOST = 1441 };
struct Codec { bool (*start)(int i); int (*frame)(int i, uint8_t* in, int bytes, int16_t* out); void (*stop)(int i); };      // for song i: make ready (also again), decode one frame to 1152 stereo samples (below 0: failed), give back
struct Chip {      // one song. get: reads on in the file (0: its end, below 0: the card failed). seek: to a place in the file
  const Codec* codec; int id; void* user; long (*get)(void*, void*, size_t); bool (*seek)(void*, long); uint8_t* in; int16_t* out; int have, at; long from; bool on = false; uint32_t frames, frame, pos, begin, end; int left; long past[16], first;
  // the size of the frame that starts at h, 0: none, or none this way can play (only MPEG 1 layer 3, 44.1 kHz, two channels)
  static int size(const uint8_t* h) { static const short K[15] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}; if (h[0] != 0xff || (h[1] & 0xfe) != 0xfa || (h[2] >> 4) == 15 || !(h[2] >> 4) || (h[2] >> 2 & 3) || h[3] >> 6 == 3) return 0; return 144000 * K[h[2] >> 4] / 44100 + (h[2] >> 1 & 1); }
  int fill(int n) { if (have - at >= n) return 1; memmove(in, in + at, have - at); have -= at; from += at; at = 0; while (have < n) { const long g = get(user, in + have, CHIP_IN - have); if (g < 0) return -2; if (!g) return 0; have += (int)g; } return 1; }
  bool go(long place) { have = at = 0; from = place; return seek(user, place); }
  bool open() {      // the file stands at its start. false: not a song for the chip
    on = false; have = at = left = 0; from = 0; if (fill(4) != 1) return false; if (!memcmp(in, "ID3", 3)) { if (fill(10) != 1) return false; if (!go(10 + ((in[6] & 127) << 21 | (in[7] & 127) << 14 | (in[8] & 127) << 7 | (in[9] & 127)))) return false; } if (fill(4) != 1) return false; const int n = size(in + at); if (!n || fill(n) != 1) return false; const uint8_t *h = in + at, *x = h + 36, *e = x + 8; if (n < 200 || (memcmp(x, "Xing", 4) && memcmp(x, "Info", 4)) || !(x[7] & 1)) return false;
    frames = e[0] << 24 | e[1] << 16 | e[2] << 8 | e[3]; e += 4 + (x[7] & 2 ? 4 : 0) + (x[7] & 4 ? 100 : 0) + (x[7] & 8 ? 4 : 0); if (e + 24 > h + n || !e[0] || frames < 4 || frames > 3000000) return false; const uint32_t before = e[21] << 4 | e[22] >> 4, after = (e[22] & 15) << 8 | e[23]; begin = before + 529; end = frames * FRAME - (after > 529 ? after - 529 : 0); if (begin >= end) return false;      // 529: every decoder is that late
    at += n; first = from + at; frame = pos = 0; return on = codec->start(id); }
  bool rewind() { frame = pos = 0; left = 0; return go(first); }
  int next() { int r = fill(4); if (r != 1) return r ? r : -1; const int n = size(in + at); if (!n) return -1; r = fill(n); if (r != 1) return r ? r : -1; past[frame & 15] = from + at; const int k = codec->frame(id, in + at, n, out); at += n; frame++; left = FRAME; return k < 0 ? -1 : 1; }
  // after sleep the chip has forgotten everything. A frame may lean on as many as nine before it, so those are decoded again
  bool woke() { if (!codec->start(id)) return false; const uint32_t to = frame, back = to < 10 ? to : 10; const int keep = left; if (back) { if (!go(past[(to - back) & 15])) return false; frame = to - back; while (frame < to) { const uint32_t f = frame; if (next() == -2 || frame == f) return false; } } left = keep; return true; }
  int pull(int16_t* to, int n) {      // up to n samples of the song, 0: its end, -1: the chip failed, -2: the card failed
    while (pos < begin || !left) { if (pos >= end) return 0; if (!left) { if (frame >= frames) return 0; const int r = next(); if (r != 1) return r; } if (pos < begin) { const int k = begin - pos < (uint32_t)left ? begin - pos : left; pos += k; left -= k; } }
    if (pos >= end) return 0; int k = n < left ? n : left; if (k > (int)(end - pos)) k = end - pos; memcpy(to, out + (FRAME - left) * 2, k * 4); pos += k; left -= k; return k; }
  void shut() { if (on) codec->stop(id); on = false; }
};
