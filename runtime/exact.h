// Sine and cosine that give the same bits on every machine (the libraries' own differ): only + - x on floats. Files that include this are built without -ffast-math.
#pragma once
inline void turnOf(float degrees, float& s, float& c) {
  float q = degrees * (1 / 90.f); int k = (int)(q < 0 ? q - .5f : q + .5f); float x = (degrees - k * 90.f) * 0.017453292519943295f, x2 = x * x;      // within 45 degrees of a quarter turn
  float a = x * (1 + x2 * (-1.6666654611e-1f + x2 * (8.3321608736e-3f + x2 * -1.9515295891e-4f))), b = 1 + x2 * (-.5f + x2 * (4.166664568298827e-2f + x2 * (-1.388731625493765e-3f + x2 * 2.443315711809948e-5f)));
  switch (k & 3) { case 0: s = a; c = b; break; case 1: s = b; c = -a; break; case 2: s = -a; c = -b; break; default: s = -b; c = a; }
}
