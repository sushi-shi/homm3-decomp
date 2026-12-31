#ifndef HOMM3_HDWINDOW_H
#define HOMM3_HDWINDOW_H

#include "fixed_ints.h"
#include "Platform/Input.h"

// The HD edition's rules for the game window. Called for every event before
// the game handles it: Shift+Esc leaves a full screen, the pointer is kept
// in the window or let go, and Ctrl with + or - of the number pad changes the
// picture's filter. True when the event is used up.
bool HandleWindowRules(const platform::InputEvent& event);

// Keep the pointer in the window, or let it go, by the rules of
// UI.ClipCursor. Call it when the window changes between full screen and
// not.
void UpdatePointerConfinement();

#endif
