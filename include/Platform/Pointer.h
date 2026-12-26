#ifndef HOMM3_PLATFORM_POINTER_H
#define HOMM3_PLATFORM_POINTER_H

#include <cstdint>

#include "fixed_ints.h"

// What the game has under the pointer, for a host that moves the pointer
// with a stick (src/Platform/Hosted/Controls.h). No part of Windows' input,
// so only the builds with HOMM3_CONSOLE_INPUT have it, in C++17.
namespace platform {

struct PointerSpot {
    // Names the small thing that a click would act on: a button, a slot, an
    // enemy. 0 for none. The same thing keeps its number.
    std::uintptr_t target = 0;
    // A click here would do nothing new: a message box waits for its answer, or
    // the thing is chosen already. The button for a click then gives the
    // answer's key.
    bool confirms = false;
    const char* answer = "Return";
};

// x and y count as in a mouse message. The game sets it when its windows
// can be asked, and takes it back before they go.
inline PointerSpot (*pointerSpot)(i32 x, i32 y) = nullptr;

// The focus: the one thing of a window that the cross has reached. The game's
// mouse goes to it, so that a click acts on it, while the drawn pointer stays
// where the player left it (Platform/Gestures.h):
//
//     cross ------------> the focus leads
//     stick, mouse, touch -> the pointer leads
//
// The game sets the functions when its windows can be asked, and takes them
// back before they go. Coordinates count as in a mouse message.
inline bool focusLeads = false;

struct FocusStep {
    // False where a window has no focus: the cross stays the arrow keys.
    bool taken = false;
    // The mouse's new place is to be clicked, which chooses what is there.
    bool click = false;
    // The arrow key is meant for the focused thing, a list.
    bool key = false;
    // The drawn pointer goes along: on the battlefield its picture tells what
    // a click would do.
    bool pointer = false;
    i32 x = 0;
    i32 y = 0;
};

// One of dx and dy is 1 or -1, the other 0. x and y are the pointer's, from
// which it starts when the pointer led before.
inline FocusStep (*focusStep)(i32 x, i32 y, i32 dx, i32 dy) = nullptr;
// To be asked often while the focus leads: gives a window that opened a
// focus, or another in place of one that went. Taken when the mouse is to
// follow.
inline FocusStep (*keepFocus)(i32 x, i32 y) = nullptr;

// The game's screens where a gamepad's buttons have a meaning of their own.
// While a text field has the keys, it is Other; but the lists of saved games
// are Saves with the field for a name, too.
enum class Screen { Other, Map, WorldView, Battle, Town, Spellbook, Overview, Options, Hero, Saves };
inline Screen (*screenShown)() = nullptr;

// What the player has chosen on the adventure map.
enum class Selected { None, Hero, Town };
inline Selected (*selected)() = nullptr;

struct Aim {
    // False where there is nothing to choose a side of.
    bool taken = false;
    // The pointer's place for that side.
    i32 x = 0;
    i32 y = 0;
};
// The pointer is at x and y on an enemy that can be attacked, and a stick
// points to the side to attack from. Its way has any length but 0.
inline Aim (*aimAttack)(i32 x, i32 y, float dx, float dy) = nullptr;

struct FocusFrame {
    // False where a window has no focus, so that the mouse belongs to the
    // drawn pointer.
    bool exists = false;
    // The game does not mark the focused thing itself.
    bool shown = false;
    i32 x = 0;
    i32 y = 0;
    i32 width = 0;
    i32 height = 0;
    bool operator==(const FocusFrame& other) const
    {
        return shown == other.shown && x == other.x && y == other.y && width == other.width
            && height == other.height;
    }
};
inline FocusFrame (*focusFrame)() = nullptr;
// The game sets it when a window closes: the frame shown last is not to stay
// until the host asks for the next one. The host clears it then.
inline bool focusEnded = false;

// A gamepad, and what the player moved the pointer with last. The host sets it.
//
//     None --connected--> Rests --button or stick--> Leads
//      ^                    ^                          |
//      |                    +-----mouse----------------+
//      +--gone------------- either
//
// A console has nothing else, so there it always leads.
enum class Gamepad { None, Rests, Leads };
inline Gamepad gamepad = Gamepad::None;

// While a gamepad leads:
// - the game looks where the pointer is and draws it there more often.
//   Complete did it 30 times a second; a stick's pointer is to move with every
//   frame of a 60 Hz screen, so the game looks twice in each.
// - a menu that opens under the pointer is told where it is, as that rests
//   while the player chooses with the cross. Complete lights the button under
//   the pointer only once the mouse moves.
// - the chosen row of a list stays in view, as a stick scrolls the list and the
//   cross goes through it. Complete lets it scroll away.
// While there is one at all, the windows that only Return closes take Escape
// too. They are asked as they open, before the player has used anything.
const i32 kMousePeriod = 33;    // milliseconds
const i32 kGamepadPeriod = 8;
}

#endif
