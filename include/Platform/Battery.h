#ifndef HOMM3_PLATFORM_BATTERY_H
#define HOMM3_PLATFORM_BATTERY_H

#include "PlatformTypes.h"

namespace platform {

// The charge of the computer's battery in percent, or -1 for a computer
// without one and under a replay, which must not depend on it.
i32 PLATFORM_CALL batteryCharge();

}

#endif
