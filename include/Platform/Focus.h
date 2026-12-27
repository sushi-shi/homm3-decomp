#ifndef HOMM3_PLATFORM_FOCUS_H
#define HOMM3_PLATFORM_FOCUS_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The focus: the one thing of a window that the player has reached without a
// mouse. The game knows what its windows hold; the host knows the keys
// (src/Platform/Hosted/Focus.h):
//
//     host                          game (src/Game/focus.cpp)
//     arrow, Tab --- focusStep ---> what lies there, and where
//     moves the mouse to it, draws a frame around it
//     Enter -------- focusPress --> click it, or give a key
//
// The game's mouse goes to the focused thing, so that hints and clicks are
// those of a mouse. The drawn pointer stays where the player left it.
//
// The game sets the functions when its windows can be asked, and takes them
// back before they go. Coordinates count as in a mouse message. Only the
// builds with HOMM3_WINDOW_FOCUS have it, in C++17.
namespace platform {

// The focus leads, and not the mouse. The host sets it.
inline bool focusLeads = false;

struct FocusStep {
    // False where no window has a focus: the key is the game's own.
    bool taken = false;
    // The mouse's new place is to be clicked, which chooses what is there.
    bool click = false;
    // The arrow key is meant for the focused thing, a list.
    bool key = false;
    // The pointer is drawn there too: on the battlefield it tells what a click
    // would do.
    bool pointer = false;
    i32 x = 0;
    i32 y = 0;
};

// The next thing in a direction. One of dx and dy is 1 or -1, the other 0.
inline FocusStep (PLATFORM_CALL* focusStep)(i32 dx, i32 dy) = nullptr;
// The next thing in reading order, way 1, or the one before it, -1.
inline FocusStep (PLATFORM_CALL* focusNext)(i32 way) = nullptr;
// To be asked often while the focus leads: gives a window that opened a
// focus, or another in place of one that went. x and y are the mouse's. Taken
// when the mouse is to follow.
inline FocusStep (PLATFORM_CALL* keepFocus)(i32 x, i32 y) = nullptr;

struct FocusPress {
    // False where no window has a focus.
    bool taken = false;
    // The key that answers for the focused thing: a row that is chosen already
    // only wants an OK. Null for a click.
    const char* key = nullptr;
};
inline FocusPress (PLATFORM_CALL* focusPress)() = nullptr;

// A text field wants the key for itself: Tab goes on to the next field in some
// windows, and Text stands for the keys that type or move the caret.
enum class FieldKey { Tab, Text };
inline bool (PLATFORM_CALL* fieldTakes)(FieldKey key) = nullptr;

// The window has a choice that its own keys do not make: an arrow gives it the
// focus, as Tab does, and makes the choice at once.
inline bool (PLATFORM_CALL* arrowsLead)() = nullptr;

// The battlefield: it has no focus, but the arrows point at its hexes and
// buttons, and Return clicks there. Its other keys stay its own.
inline bool (PLATFORM_CALL* arrowsPoint)() = nullptr;

struct FocusFrame {
    // False where no window has a focus, so that the mouse belongs to the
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
inline FocusFrame (PLATFORM_CALL* focusFrame)() = nullptr;
// The game sets it when a window closes: the frame shown last is not to stay
// until the host asks for the next one. The host clears it then.
inline bool focusEnded = false;

// While held is set the pointer is drawn at x and y, wherever the mouse is.
struct DrawnPointer {
    bool held = false;
    i32 x = 0;
    i32 y = 0;
};
inline DrawnPointer drawnPointer;

}

#endif
