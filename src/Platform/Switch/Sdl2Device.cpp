#include "../Sdl2/Device.h"

#include <switch.h>

namespace platform::sdl2 {

// SDL2's driver says 1920 x 1080 in the hand too, until the console has been
// in its dock.
bool displaySize(i32& width, i32& height)
{
    const bool docked = appletGetOperationMode() == AppletOperationMode_Console;
    width = docked ? 1920 : 1280;
    height = docked ? 1080 : 720;
    return true;
}

// Motion is uneven without.
const bool kWaitsForDisplay = true;

// SDL2 asks for a time-critical thread, and its Switch code answers with
// the lowest priority (0x3b); the game's main thread has 0x2c and shares
// the core, so a busy game would leave the device without samples. This
// puts the thread on a core of its own, ahead of the game's.
void placeSoundThread()
{
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 1u << 1);
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2b);
}

}
