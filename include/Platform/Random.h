#ifndef HOMM3_PLATFORM_RANDOM_H
#define HOMM3_PLATFORM_RANDOM_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The random sequence of the Microsoft C runtime the game was linked
// with. Gameplay draws, map generation and saved replays depend on it, so
// every platform has this one, and the game calls these instead of rand
// and srand.
//
//     state = state * 214013 + 2531011       (32 bits, wrapping)
//     value = (state >> 16) & 0x7fff
//
// The game links the multithreaded runtime (/MT), which keeps one state
// per thread. A thread starts with seed 1 until it calls msvcSrand.
namespace platform {

enum { MSVC_RAND_MAX = 0x7fff };

void PLATFORM_CALL msvcSrand(u32 seed);
i32 PLATFORM_CALL msvcRand();

}

#endif
