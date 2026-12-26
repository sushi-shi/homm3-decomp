// A gamepad and a touch screen as the mouse and keyboard the game was written
// for. C++17, platform only. A platform reads its devices; what they mean is
// the same everywhere. The buttons, as the game uses them:
//
//                       Switch     Xbox       PlayStation
//     Use               A          A          Cross
//     Back              B          B          Circle
//     Top               X          Y          Triangle
//     Side              Y          X          Square
//     L, R              L, R       LB, RB     L1, R1
//     ZL, ZR            ZL, ZR     LT, RT     L2, R2
//     Start             Plus       Menu       Options
//     Select            Minus      View       Create or Share
//     Click             -          -          press the touchpad
//
// They follow the makers' own rules: the button that chooses and the one that
// goes back, the menu's button, and L and R from one screen to the next.
//
// What each does:
//
//     left stick        the pointer, which brakes at things to click
//     right stick       on an enemy in battle, the side to attack from;
//                       moves the adventure map and the world view
//     Use               uses the focus while the cross leads. Else the left
//                       button; answers a message like Return when the
//                       pointer is on none of its buttons
//     ZR                on the adventure map M, the hero goes on. Else the
//                       left button at the drawn pointer
//     ZL                right button: hold it for the description of the
//                       same thing that Use would
//     Top               held on the adventure map, E: ends the turn. In the
//                       lists of saved games Delete, for the chosen one
//     Back              Escape, which closes or cancels every window. Nothing
//                       on the adventure map
//     Start             O, the options, on the map and in battle, and closes
//                       them again. Else Return
//     Side              C, the spell book
//     L, R              H and T, the next hero and the next town; in a
//                       town the one before and the next one, and Page Up
//                       and Page Down for a hero's window. In battle W
//                       and D, wait and defend. In the world view the scale,
//                       which stops at the smallest and the largest
//     cross             moves the focus of a window (Platform/Pointer.h);
//                       without one the arrow keys. The drawn pointer
//                       stays where it was
//     press left stick  Backspace. On the adventure map Space: the hero visits
//                       the place it stands on once more
//     press right stick Tab, for the chat line and its codes
//     Select            V, the world view, on the map, and back. Else edits
//                       the active text field in the keyboard on the
//                       screen, where the platform has one
//     touch             a tap is a left click, a finger that rests is the
//                       right button. A finger that moves scrolls the map,
//                       a list or a text, and elsewhere holds the left
//                       button; two fingers change the map's scale, and go from
//                       the map to the world view and back. The drawn
//                       pointer stays where it was
//     touchpad          of a gamepad, as a laptop's: one finger moves the
//                       pointer, two scroll what is there or change the
//                       map's scale. A press is the left button at the
//                       drawn pointer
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

// A place on the picture, counted from its left edge.
struct Point {
    float x = 0;
    float y = 0;
};

struct Devices {
    std::uint64_t time = 0;  // nanoseconds, of a clock that never goes back
    u32 buttons = 0;
    Stick left;
    Stick right;
    // Those on a touch screen; more than two count as two.
    i32 fingers = 0;
    Point finger[2];
    // Those on a touchpad, which has no place on the picture. Both x and y
    // count in the touchpad's width.
    i32 padFingers = 0;
    Point padFinger[2];
};

// The platform's own: the devices as they are now.
Devices readDevices();

using GiveInput = std::function<void(const ReplayAction&)>;

void start();
// Reads the devices and gives what changed since the last call.
// pointerX and pointerY are where the game has its pointer now. True when
// something else moved it since, such as a mouse.
bool poll(i32 pointerX, i32 pointerY, const GiveInput& give);
// Something else had the devices for a while, such as a keyboard on the
// screen. The buttons that ended it are not meant for the game.
void comeBackFromKeyboard();

}

#endif
