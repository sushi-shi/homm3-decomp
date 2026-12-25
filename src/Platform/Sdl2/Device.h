// What the adapter over SDL2 has to ask the system for, because SDL2 does not
// know it or gets it wrong there. The platform that includes Sdl2.cmake
// names its answers in HOMM3_SDL2_DEVICE.
#ifndef HOMM3_PLATFORM_SDL2_DEVICE_H
#define HOMM3_PLATFORM_SDL2_DEVICE_H

#include "fixed_ints.h"

namespace platform::sdl2 {

// The display's size in pixels. False where SDL2's own answer is right.
bool displaySize(i32& width, i32& height);

// Whether frames keep step with the display.
extern const bool kWaitsForDisplay;

// Called by the thread that fills the sound device, before its first block.
void placeSoundThread();

}

#endif
