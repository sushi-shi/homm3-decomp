#ifndef HOMM3_PLATFORM_INSTANCE_H
#define HOMM3_PLATFORM_INSTANCE_H

// The game runs once at a time. On Windows it holds a named event, whose
// existence a second copy notices; the calls are the original ones,
// inline here. Elsewhere a second copy is not refused.
#ifdef _WIN32
#include <windows.h>
#endif

namespace platform {

typedef void* Instance;

#ifdef _WIN32

// Null if the event could not be made.
inline Instance claimInstance(const char* name, bool* alreadyRunning)
{
    HANDLE event = CreateEventA(NULL, 0, 0, name);
    *alreadyRunning = GetLastError() == ERROR_ALREADY_EXISTS;
    return event;
}

inline void releaseInstance(Instance instance)
{
    CloseHandle(instance);
}

#else

inline Instance claimInstance(const char*, bool* alreadyRunning)
{
    static char claimed;
    *alreadyRunning = false;
    return &claimed;
}

inline void releaseInstance(Instance)
{
}

#endif

}

#endif
