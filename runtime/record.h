// A recorded dive: "ILR1", the number of rows, then rows of buttons, stick and how many ticks they were held; at the end the hash of the state that must come out.
#pragma once
#include "dive.h"
struct RecRow { uint16_t keys; uint8_t x, y; uint32_t ticks; };
struct RecFile { char id[4]; uint32_t rows; const RecRow* row() const { return (const RecRow*)(this + 1); } };
struct Replay { const RecFile* f; uint32_t at = 0, done = 0; bool next(Pad& p) { if (at >= f->rows) return false; auto& r = f->row()[at]; p = {r.keys, r.x, r.y}; if (++done >= r.ticks) { done = 0; at++; } return true; } };
