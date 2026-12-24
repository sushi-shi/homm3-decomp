#include "Platform/Instance.h"

namespace platform {

Instance PLATFORM_CALL claimInstance(const char* name, bool* alreadyRunning)
{
    const HANDLE event = CreateEventA(NULL, 0, 0, name);
    *alreadyRunning = GetLastError() == ERROR_ALREADY_EXISTS;
    return event;
}

void PLATFORM_CALL releaseInstance(Instance instance)
{
    CloseHandle(instance);
}

}
