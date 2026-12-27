#ifndef HOMM3_FOCUS_H
#define HOMM3_FOCUS_H

#include "fixed_ints.h"

class heroWindow;
struct message;

// Reaching the things of a window without a mouse (Platform/Focus.h), in
// builds that set HOMM3_WINDOW_FOCUS: Visual Studio's and those for hosts
// other than Windows. In the others nothing happens here, and the keys and the
// mouse are Complete's.
#if HOMM3_WINDOW_FOCUS

// Lets the host ask what has the focus, or no longer.
void OfferFocus(bool offer);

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

// The focus leads, not the mouse.
bool FocusLeads();

// A menu lights the line under the pointer when the pointer moves, and a town
// outlines the building. A menu keeps the last one from the time before, and
// the moves made while they opened are flushed. So their loop starts with two
// moves: away, and to where the mouse is. A town gets them after each press
// too. told counts them from 0, and msg holds the last message; false when no
// move is due.
bool TellMenuPointer(const heroWindow* window, i32& told, message& msg);

// Where the pointer is drawn while the mouse is at the focus; false when it is
// drawn at the mouse.
bool PointerDrawnApart(i32& x, i32& y);

#else

inline void OfferFocus(bool) {}
inline void ForgetFocus(const heroWindow*) {}
class NoFocus {
public:
    NoFocus() {}
};
inline bool FocusLeads() { return false; }
inline bool TellMenuPointer(const heroWindow*, i32&, message&) { return false; }
inline bool PointerDrawnApart(i32&, i32&) { return false; }

#endif

#endif
