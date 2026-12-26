// SDL2 knows all of this on Linux.
#include "../Sdl2/Device.h"

namespace platform::sdl2 {

bool displaySize(i32&, i32&) { return false; }
const bool kWaitsForDisplay = false;
void placeSoundThread() {}

}
