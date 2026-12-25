// The Joy-Cons, the touch screen and the software keyboard, read through
// libnx. Hosted/Controls.h has what they do in the game.
//
// SDL's own drivers of this console are not used for input: its touch
// driver never reports a finger that goes down.
#ifndef HOMM3_PLATFORM_SWITCH_CONTROLS_H
#define HOMM3_PLATFORM_SWITCH_CONTROLS_H

#include "fixed_ints.h"
#include "../Hosted/InputReplay.h"

#include <functional>
#include <string>

namespace platform::console {

using GiveInput = std::function<void(const ReplayAction&)>;

void startControls();
// Reads the devices and gives what changed since the last call.
// pointerX and pointerY are where the game has its pointer now.
void pollControls(i32 pointerX, i32 pointerY, const GiveInput& give);
// The system's keyboard on the screen (Platform/ScreenKeyboard.h).
bool editText(std::u32string& text, i32 longest);

}

#endif
