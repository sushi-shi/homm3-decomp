#ifndef HOMM3_WINDOWS_GAMEPADINPUT_H
#define HOMM3_WINDOWS_GAMEPADINPUT_H

#include <windows.h>

// A gamepad beside Windows' own mouse and keyboard, in builds that set
// HOMM3_WINDOW_FOCUS (Visual Studio's). In the others, and without an SDL3.dll
// beside the game, nothing here does anything.
//
//     gamepad --> Controls --> Hosted/Focus --> giveGame (FocusInput.h)
//
// It moves the focus' mouse and leaves Windows' where it is.
namespace platform {

#if HOMM3_WINDOW_FOCUS

void startGamepads(HWND window);
void stopGamepads();
// Windows has no message: what the gamepads did goes to the game.
void readGamepads();

#else

inline void startGamepads(HWND) {}
inline void stopGamepads() {}
inline void readGamepads() {}

#endif

}

#endif
