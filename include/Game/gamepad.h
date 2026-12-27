#ifndef HOMM3_GAMEPAD_H
#define HOMM3_GAMEPAD_H

#include "fixed_ints.h"
#include "button.h"

struct message;

// What a gamepad needs to know of the game (Platform/Gamepad.h), in builds that
// set HOMM3_WINDOW_FOCUS. In the others nothing happens here, and the keys and
// the mouse are Complete's.
#if HOMM3_WINDOW_FOCUS

// Lets the host ask, or no longer.
void OfferGamepad(bool offer);

// Carries out what a stick scrolled. For the loops that take messages, where
// the game is between two of them.
void CarryOutScroll();
// A stick scrolls the map, and the pointer at its edge does not.
bool ScrollsByStick();

// How often the pointer is looked at and drawn, in milliseconds.
i32 PointerPeriod();
// A button that closes its window and has only Return for a key. While there is
// a gamepad it gets Escape too, for the button that goes back.
void LetEscapeClose(button* close);
// The row to choose when a list was scrolled: the chosen one, or with a gamepad
// the nearest that is still in view. -1 stays: none is chosen.
i32 RowInView(i32 chosen, i32 first, i32 visible);
// Which hero of the list a key asks for in a hero's window: -1 the one before,
// 1 the next one, 0 none.
i32 HeroStep(i32 key);
// A key for the world view's buttons that go underground and back, which have
// none in Complete.
void SetWorldLevelKey(button* toLevel);
// The key deletes the chosen saved game, though a field for a name has the
// keys: Complete wants Ctrl with it there.
bool DeletesFile(const message& msg);
// The Escape is a gamepad's, which never asks to leave the game. Pressed while
// a town closes, it reaches the map after it.
bool GoesBackOnly(const message& msg);

#else

inline void OfferGamepad(bool) {}
inline void CarryOutScroll() {}
inline bool ScrollsByStick() { return false; }
inline i32 PointerPeriod() { return 33; }
inline void LetEscapeClose(button*) {}
inline i32 RowInView(i32 chosen, i32, i32) { return chosen; }
inline i32 HeroStep(i32) { return 0; }
inline void SetWorldLevelKey(button*) {}
inline bool DeletesFile(const message&) { return false; }
inline bool GoesBackOnly(const message&) { return false; }

#endif

#endif
