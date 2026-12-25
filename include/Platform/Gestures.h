#ifndef HOMM3_PLATFORM_GESTURES_H
#define HOMM3_PLATFORM_GESTURES_H

#include "fixed_ints.h"

// The gestures of a touch screen, which Windows' messages of that time do
// not know (src/Platform/Hosted/Controls.h). The host tells one gesture from
// another; the game knows what lies under the finger, and carries a gesture
// out between two messages, never in the middle of a move or a spell.
//
//     host                             game (src/Game/gestures.cpp)
//     finger moves ---- scrollsAt ---> is there something to scroll?
//         no:  drags with the left button, as before
//         yes: startScroll, then scroll for every way the finger went, and
//              endScroll when it is up and the way has run out
//     two fingers ----- zoom --------> steps, > 0 for closer
//     a button -------- scale -------> the same within the world view, which
//                                      it neither opens nor leaves
//
// Coordinates count as in a mouse message, ways in the same pixels. The game
// sets them when its windows can be asked, and takes them back before
// they go. Only the builds with HOMM3_CONSOLE_INPUT have it, in C++17.
namespace platform {

inline bool (*scrollsAt)(i32 x, i32 y) = nullptr;
// A place in the window's list or long text, for a stick, which points at
// nothing. False when the window has none to scroll.
inline bool (*listPlace)(i32& x, i32& y) = nullptr;
inline void (*startScroll)(i32 x, i32 y) = nullptr;
inline void (*scroll)(i32 dx, i32 dy) = nullptr;
inline void (*endScroll)() = nullptr;
inline void (*zoom)(i32 x, i32 y, i32 steps) = nullptr;
inline void (*scale)(i32 x, i32 y, i32 steps) = nullptr;

// The pointer is where a finger was put last, not where a stick or a mouse
// holds it. The map does not scroll on because it was touched at its edge.
inline bool pointerIsFinger = false;

// A finger points without taking the drawn pointer along. While held is set
// the pointer is drawn at x and y, wherever the mouse messages come from.
struct DrawnPointer {
    bool held = false;
    i32 x = 0;
    i32 y = 0;
};
inline DrawnPointer drawnPointer;

}

#endif
