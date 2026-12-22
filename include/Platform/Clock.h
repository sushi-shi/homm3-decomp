#ifndef HOMM3_PLATFORM_CLOCK_H
#define HOMM3_PLATFORM_CLOCK_H

// The game's clock and its waits. milliseconds counts as timeGetTime does
// and wraps after 49 days; sleep waits at least that many milliseconds, a
// sleep of 0 only lets the game's other threads run. The game asks for the
// clock's finest resolution at start and gives it back at the end. On
// Windows these are the original winmm and kernel32 calls, inline here.
// Elsewhere the host's clock answers (docs/porting.md): under an input
// replay it is virtual and moves only when the game waits.
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

namespace platform {

#ifdef _WIN32

inline unsigned long milliseconds()
{
    return timeGetTime();
}

inline void sleep(unsigned long milliseconds)
{
    Sleep(milliseconds);
}

inline void beginFineClock()
{
    timeBeginPeriod(1);
}

inline void endFineClock()
{
    timeEndPeriod(1);
}

#else

unsigned long milliseconds();
void sleep(unsigned long milliseconds);

// The host's clock is always as fine as the game needs.
inline void beginFineClock()
{
}

inline void endFineClock()
{
}

#endif

}

#endif
