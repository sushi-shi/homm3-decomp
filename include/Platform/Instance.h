#ifndef HOMM3_PLATFORM_INSTANCE_H
#define HOMM3_PLATFORM_INSTANCE_H

#include "PlatformTypes.h"

// The game runs once at a time. On Windows it holds a named event, whose
// existence a second copy notices. Elsewhere a second copy is not refused.
namespace platform {

typedef void* Instance;

// Null if the name could not be claimed.
Instance PLATFORM_CALL claimInstance(const char* name, bool* alreadyRunning);
void PLATFORM_CALL releaseInstance(Instance instance);

}

#endif
