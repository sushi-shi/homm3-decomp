#ifndef HOMM3_PLATFORM_TIME_H
#define HOMM3_PLATFORM_TIME_H

#include <time.h>

// The time of day in seconds, as the C runtime's time gives it, in the
// game's 32-bit long. The random map generator seeds itself with it.
// Under an input replay (docs/porting.md) it is a fixed moment plus the
// game's clock, so that a replay makes the same map every time. On
// Windows it is the runtime's own call.
namespace platform {

#ifdef _WIN32

inline long currentTime(long* result)
{
    return time(result);
}

#else

long currentTime(long* result);

#endif

}

#endif
