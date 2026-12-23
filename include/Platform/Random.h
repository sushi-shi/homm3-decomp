#ifndef HOMM3_PLATFORM_RANDOM_H
#define HOMM3_PLATFORM_RANDOM_H

#include <stdlib.h>

#include "fixed_ints.h"

// The random sequence of the Microsoft C runtime the game was linked
// with, for hosts whose own rand differs. Gameplay draws, map generation
// and saved replays depend on it, so every port uses this one, and the
// game calls these instead of rand and srand.
//
//     state = state * 214013 + 2531011       (32 bits, wrapping)
//     value = (state >> 16) & 0x7fff
//
// The game links the multithreaded runtime (/MT), which keeps one state
// per thread. A thread starts with seed 1 until it calls msvcSrand. On
// Windows both are the runtime's own calls, inline here.
namespace platform {

enum { MSVC_RAND_MAX = 0x7fff };

#ifdef _WIN32

inline void msvcSrand(u32 seed)
{
    srand(seed);
}

inline i32 msvcRand()
{
    return rand();
}

#else

void msvcSrand(u32 seed);
i32 msvcRand();

#endif

}

#endif
