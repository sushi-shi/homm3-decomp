#ifndef HOMM3_PLATFORM_CLOCK_H
#define HOMM3_PLATFORM_CLOCK_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's clock and its waits. milliseconds counts as Windows'
// timeGetTime does and wraps after 49 days; sleep waits at least that many
// milliseconds, a sleep of 0 only lets the game's other threads run. The
// game asks for the clock's finest resolution at start and gives it back
// at the end. On Linux, a Mac and the web the clock is virtual under an
// input replay and moves only when the game waits (docs/porting.md).
namespace platform {

u32 PLATFORM_CALL milliseconds();
void PLATFORM_CALL sleep(u32 milliseconds);
void PLATFORM_CALL beginFineClock();
void PLATFORM_CALL endFineClock();

}

#endif
