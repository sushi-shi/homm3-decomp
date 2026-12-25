#ifndef HOMM3_POINTERSPOT_H
#define HOMM3_POINTERSPOT_H

#include "fixed_ints.h"

class heroWindow;
struct message;

// Playing with the sticks and the cross of a gamepad, in builds that set
// HOMM3_CONSOLE_INPUT, as those for hosts other than Windows do. In the others
// nothing happens here, and the keys and the mouse are Complete's.
#if HOMM3_CONSOLE_INPUT

// Lets the host ask what the pointer is over and what has the focus of the
// cross (Platform/Pointer.h), or no longer.
void OfferPointerSpots(bool offer);

// For a window that opens or closes: another may get its address.
void ForgetFocus(const heroWindow* window);

// While a film or a story covers the windows, none of them has a focus.
class NoFocus {
public:
    NoFocus() { ++s_depth; }
    ~NoFocus() { --s_depth; }
    static bool any() { return s_depth > 0; }

private:
    inline static i32 s_depth = 0;
};

// A menu lights the line under the pointer when the pointer moves. It keeps
// the last one from the time before, and the moves made while it opened are
// flushed. So its dialog starts with two moves: away, and to where the pointer
// is. told counts them from 0; false when msg is not one of them.
bool TellMenuPointer(const heroWindow* window, i32& told, message& msg);

// The cross leads, not the pointer (Platform/Pointer.h).
bool FocusLeads();
// How often the pointer is looked at and drawn, in milliseconds.
i32 PointerPeriod();
// Escape closes the windows too that only Return closes.
bool EscapeCloses();
// The row to choose when a list was scrolled by the player: the chosen one, or
// with a gamepad the nearest that is still in view. -1 stays: none is chosen.
i32 RowInView(const heroWindow& window, i32 chosen, i32 first, i32 visible);
// The key for a town's window: H and T, on the map the next hero and the next
// town, are up and down there.
i32 TownKey(i32 key);
// Which hero of the list a key asks for in a hero's window: -1 the one before,
// 1 the next one, 0 none.
i32 HeroStep(i32 key);
// The key for the world view's buttons that go underground and back, which
// the original gives to those of the adventure map only. 0 for none.
i32 WorldLevelKey();
// The key that asks for the whole text of a field in the host's own keyboard.
bool AsksForWholeText(const message& msg);
// The key deletes the chosen saved game, though a field for a name has the
// focus: Complete wants Ctrl with it there.
bool DeletesFile(const message& msg);
// The Escape is a gamepad's button to go back, which never asks to leave the
// game. Pressed while a town closes, it reaches the map after it.
bool GoesBackOnly(const message& msg);

#else

inline void OfferPointerSpots(bool) {}
inline void ForgetFocus(const heroWindow*) {}
class NoFocus {
public:
    NoFocus() {}
};
inline bool TellMenuPointer(const heroWindow*, i32&, message&) { return false; }
inline bool FocusLeads() { return false; }
inline i32 PointerPeriod() { return 33; }
inline bool EscapeCloses() { return false; }
inline i32 RowInView(const heroWindow&, i32 chosen, i32, i32) { return chosen; }
inline i32 TownKey(i32 key) { return key; }
inline i32 HeroStep(i32) { return 0; }
inline i32 WorldLevelKey() { return 0; }
inline bool AsksForWholeText(const message&) { return false; }
inline bool DeletesFile(const message&) { return false; }
inline bool GoesBackOnly(const message&) { return false; }

#endif

#endif
