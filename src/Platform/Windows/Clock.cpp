#include "PlatformTypes.h"
#include <mmsystem.h>

#include "Platform/Clock.h"

namespace platform {

u32 PLATFORM_CALL milliseconds()
{
    return timeGetTime();
}

void PLATFORM_CALL sleep(u32 milliseconds)
{
    Sleep(milliseconds);
}

void PLATFORM_CALL beginFineClock()
{
    timeBeginPeriod(1);
}

void PLATFORM_CALL endFineClock()
{
    timeEndPeriod(1);
}

}
