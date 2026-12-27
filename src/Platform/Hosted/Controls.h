// A gamepad as the mouse and keyboard the game was written for. C++17,
// platform only, and the same on every system that has one. The buttons, as
// the game uses them:
//
//                       Xbox       PlayStation       Nintendo
//     Use               A          Cross             A
//     Back              B          Circle            B
//     Top               Y          Triangle          X
//     Side              X          Square            Y
//     L, R              LB, RB     L1, R1            L, R
//     ZL, ZR            LT, RT     L2, R2            ZL, ZR
//     Start             Menu       Options           Plus
//     Select            View       Create or Share   Minus
//     Click             -          the touchpad      -
//
// They follow the makers' own rules: the button that chooses and the one that
// goes back, the menu's button, and L and R from one screen to the next.
//
// What each does:
//
//     left stick        the pointer, which brakes at things to click
//     right stick       on an enemy in battle, the side to attack from; else
//                       scrolls the map, a list or a text, and turns the pages
//                       of the spell book
//     cross             moves the focus of a window (Focus.h). In battle it
//                       goes from hex to hex, and it moves the world view.
//                       Else the arrow keys
//     Use               presses what has the focus. Else the left button;
//                       answers a message like Return when the pointer is on
//                       none of its buttons
//     ZR                on the adventure map M, the hero goes on. Else the
//                       left button at the drawn pointer
//     ZL                right button on the same thing that Use would press:
//                       hold it for the description
//     Top               on the adventure map K, the kingdom overview; held, E:
//                       ends the turn. In the lists of saved games Delete, for
//                       the chosen one
//     Back              Escape, which closes or cancels every window. Nothing
//                       on the adventure map
//     Start             O, the options, on the map and in battle, and closes
//                       them again. P, the puzzle map, in the world view. Else
//                       Return
//     Side              C, the spell book. In the world view underground and
//                       back
//     L, R              H and T, the next hero and the next town; held, they
//                       open the one that is chosen. In a town the one before
//                       and the next one, and so in a hero's window. In battle
//                       W and D, wait and defend. In the world view the scale
//     press left stick  on the adventure map Space: the hero visits the place
//                       it stands on once more. Else Backspace
//     press right stick Tab, for the chat line and its codes
//     Select            V, the world view, on the map, and back
//     touchpad          as a laptop's: one finger moves the pointer, a press
//                       clicks there, two scroll or change the map's scale
#ifndef HOMM3_PLATFORM_CONTROLS_H
#define HOMM3_PLATFORM_CONTROLS_H

#include "fixed_ints.h"
#include "InputReplay.h"

#include <cstdint>
#include <functional>

namespace platform::controls {

enum : u32 {
    buttonUse = 1 << 0,
    buttonBack = 1 << 1,
    buttonTop = 1 << 2,
    buttonSide = 1 << 3,
    buttonL = 1 << 4,
    buttonR = 1 << 5,
    buttonZL = 1 << 6,
    buttonZR = 1 << 7,
    buttonStart = 1 << 8,
    buttonSelect = 1 << 9,
    buttonStickL = 1 << 10,
    buttonStickR = 1 << 11,
    buttonLeft = 1 << 12,
    buttonUp = 1 << 13,
    buttonRight = 1 << 14,
    buttonDown = 1 << 15,
    buttonClick = 1 << 16,
};

// -1 to 1, to the right and down.
struct Stick {
    float x = 0;
    float y = 0;
};

struct Point {
    float x = 0;
    float y = 0;
};

struct Devices {
    std::uint64_t time = 0;  // nanoseconds, of a clock that never goes back
    // All gamepads together; 0 when there is none.
    i32 gamepads = 0;
    u32 buttons = 0;
    Stick left;
    Stick right;
    // The fingers on a touchpad; more than two count as two. Both x and y count
    // in the touchpad's width.
    i32 fingers = 0;
    Point finger[2];
};

// Gamepad.cpp: the gamepads as they are now. startDevices is false where there
// can be none.
bool startDevices();
Devices readDevices();

// Takes what the gamepad means as the player's input, on its way to a
// recording and to the focus.
using Give = std::function<void(const ReplayAction&)>;

void start();
// To be called often: reads the gamepads and gives what changed. mouse is true
// when the player used the mouse since the last call.
void poll(bool mouse, const Give& give);

}

#endif
