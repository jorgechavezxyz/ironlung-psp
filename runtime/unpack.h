// The card's packed files (tools/squeeze.py): one deflate stream that unfolds to the whole file, after which a few pieces are turned back from "difference to what was expected" into what they were. Nothing is lost: the result is the packer's file, byte for byte.
#pragma once
#include <cstdint>
struct PackHead { char id[4]; uint32_t bytes, nPiece, sum; };                            // sum: adler32 of the list of pieces; the stream has its own
struct PackPiece { uint8_t kind, step; uint16_t w; uint32_t at, n, from; };              // kind: see unpack.cpp. from: the picture twice as large (HALF)
enum { STEP = 1, PLANES, PICTURE, BLOCKS, HALF };                                        // difference to `step` bytes before; the same, sorted by byte of the record; to the neighbours in a picture w wide; the same, picture in blocks of 16 x 8; to the mean of four of the larger picture
typedef int (*PackRead)(void* who, const uint8_t** at);                                  // the next part of the file: its length, 0 at the end, less than 0 when it failed
void* unpack(PackRead read, void* who, uint32_t& size, void* (*get)(uint32_t), void (*drop)(void*));      // nullptr: damaged, not readable or no memory
