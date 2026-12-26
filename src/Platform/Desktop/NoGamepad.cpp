// For a build whose SDL has no gamepads. A mouse and a keyboard come to
// Hosted/Sdl3/Window.cpp.
#include "../Hosted/System.h"

namespace platform::system {

void startControls() {}
void pollControls(i32, i32, const GiveInput&) {}

}
