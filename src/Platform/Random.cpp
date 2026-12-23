#include "Platform/Random.h"

#include "Trace.h"

#include <stdint.h>

namespace {

// The runtime's per-thread data starts the state at 1.
thread_local uint32_t g_state = 1;

}

void platform::msvcSrand(unsigned int seed)
{
    g_state = seed;
    trace::random("seed", seed);
}

int platform::msvcRand()
{
    g_state = g_state * 214013u + 2531011u;
    trace::random("random", g_state);
    return static_cast<int>((g_state >> 16) & MSVC_RAND_MAX);
}
