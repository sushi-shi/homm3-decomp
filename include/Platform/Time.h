#ifndef HOMM3_PLATFORM_TIME_H
#define HOMM3_PLATFORM_TIME_H

#include <time.h>

#include "fixed_ints.h"

// The time of day in seconds, as the C runtime's time gives it, in 32
// bits. The random map generator seeds itself with it.
// Under an input replay (docs/porting.md) it is a fixed moment plus the
// game's clock, so that a replay makes the same map every time. On
// Windows it is the runtime's own call.
namespace platform {

#ifdef _WIN32

inline i32 currentTime() { return static_cast<i32>(time(NULL)); }

#else

i32 currentTime();

#endif

}

#endif
