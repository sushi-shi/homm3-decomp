// The focus that leads through the game's windows in place of the mouse
// (Platform/Focus.h): what the player's input does to it. C++17, platform only.
//
//     mouse --> Move, clicks ---> leave ---+
//     keyboard --> KeyDown, KeyUp --> key -+--> the game's mouse and keys
//
// A gamepad's cross gives the arrow keys and its button Return (Controls.h),
// so that they do what the keyboard does.
//
// It takes the input as it goes to the game, so that a recording holds the
// player's own keys, and its replay moves the same focus. The host's main task
// only: the game's windows are asked.
#ifndef HOMM3_PLATFORM_HOSTED_FOCUS_H
#define HOMM3_PLATFORM_HOSTED_FOCUS_H

#include <cstdint>
#include <functional>

#include "fixed_ints.h"

namespace platform {
struct ReplayAction;
}

namespace platform::focus {

// Takes what the focus makes of the input: moves, clicks and keys.
using Give = std::function<void(const ReplayAction&)>;

// One action of the player on its way to the game. The focus takes its keys
// out; another place or a click of the mouse ends it. asks is false on the
// tasks that may not ask the game's windows.
void take(const ReplayAction& action, bool asks, const Give& toGame);

// The focus begins to lead, where the window has one or is the battlefield.
// True if it leads then.
bool start(const Give& give);
// To the next thing: in a direction, one of dx and dy being 1 or -1, or in
// reading order, 1 on or -1 back. False where there is no focus to move.
bool step(i32 dx, i32 dy, const Give& give);
bool stepInOrder(i32 way, const Give& give);
// Clicks or confirms the focused thing. False where there is none.
bool press(const Give& give);
void release(const Give& give);
// The mouse leads again.
void leave();

// A key-down or key-up on its way to the game. True when the focus took it.
bool key(const ReplayAction& action, const Give& give);
// To be called often: the focus goes along into windows that open.
void keep(const Give& give);

// The frame around the focus. The first two see whether the game has another
// one or none now, and are true when it changed.
bool followFrame();
bool dropOldFrame();
bool hasFrame();
// The part of the screen that the frame lights.
struct Area {
    i32 left, top, right, bottom;
};
Area frameArea();
// Draws the frame on a copy of an area of the screen in 5:6:5 pixels, with
// pitch pixels from row to row.
void drawFrame(std::uint16_t* pixels, i32 pitch, const Area& area);

}

#endif
