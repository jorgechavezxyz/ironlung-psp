// adpcm: 16 bit mono samples -> 4 bits each; index: where the decoder's step starts, below: how many dB the noise lies below the sound. Keeps the best 24 ways of coding at every step instead of only the nearest, which lowers the noise.
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <vector>
static const short SIZES[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int MOVE[8] = {-1, -1, -1, -1, 2, 4, 6, 8}; struct Way { int p, i; double e; int from; uint8_t c; };
extern "C" void adpcm(const int16_t* in, int n, uint8_t* out, int* index, double* below) {
  std::vector<int16_t> x(in, in + n); const int K = 24; int big = 0; for (size_t k = 1; k < x.size() && k < 24; k++) big = std::max(big, abs(x[k] - x[k - 1])); int i0 = 0; while (i0 < 88 && SIZES[i0] < big) i0++;
  std::vector<uint8_t> code(x.size() * K); std::vector<uint8_t> from(x.size() * K); std::vector<Way> a{{x[0], i0, 0, 0, 0}}, b;
  for (size_t k = 0; k < x.size(); k++) { b.clear(); for (int w = 0; w < (int)a.size(); w++) { int s = SIZES[a[w].i], d = x[k] - a[w].p, sign = d < 0 ? 8 : 0, m = std::min(7, abs(d) * 4 / s); for (int c = std::max(0, m - 1); c <= std::min(7, m + 1); c++) for (int f = 0; f < (m == 0 && c == 0 ? 2 : 1); f++) { int g = f ? sign ^ 8 : sign, q = (s >> 3) + (c & 4 ? s : 0) + (c & 2 ? s >> 1 : 0) + (c & 1 ? s >> 2 : 0), p = std::clamp(a[w].p + (g ? -q : q), -32768, 32767); double e = x[k] - p; b.push_back({p, std::clamp(a[w].i + MOVE[c], 0, 88), a[w].e + e * e, w, (uint8_t)(c | g)}); } }
    std::sort(b.begin(), b.end(), [](const Way& u, const Way& v) { return u.e < v.e; }); a.clear(); for (auto& w : b) { bool same = false; for (auto& u : a) same |= u.p == w.p && u.i == w.i; if (!same) { code[k * K + a.size()] = w.c; from[k * K + a.size()] = w.from; a.push_back(w); if ((int)a.size() == K) break; } } }
  std::vector<uint8_t> c(x.size() + 1); int w = 0; for (size_t k = x.size(); k--;) { c[k] = code[k * K + w]; w = from[k * K + w]; } *index = i0; for (size_t k = 0; k < x.size(); k += 2) *out++ = c[k] | c[k + 1] << 4; double e = a[0].e / x.size(), l = 0; for (int v : x) l += (double)v * v; *below = l > 0 && e > 0 ? 10 * log10(l / x.size() / e) : 99;
}
