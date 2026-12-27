#ifndef HOMM3_WINDOWS_FOCUSINPUT_H
#define HOMM3_WINDOWS_FOCUSINPUT_H

#include "Platform/Window.h"

namespace platform {
struct ReplayAction;
}

// The focus (Hosted/Focus.h) between Windows' messages and the game, in
// builds that set HOMM3_WINDOW_FOCUS (Visual Studio's). In the others
// nothing here does anything.
//
//     Windows' keys ---> takesKey ---> window procedure
//                           |                ^
//                         focus --> s_messages: moves, clicks and keys
//                           ^
//     gamepads -------------+     (GamepadInput.h)
//
// The focus moves a mouse of its own and leaves Windows' where it is. While
// the focus leads the game sees that one, until the player moves Windows'.
namespace platform {

#if HOMM3_WINDOW_FOCUS

void startFocus(HWND window, WindowProcedure procedure);
// Gives the game the next message that the focus made; false when there is none.
bool handleFocusMessage();
// What the focus or a gamepad made for the game, which gets it as a message.
void giveGame(const ReplayAction& action);
// The player used Windows' mouse since the last call.
bool takeMouseUse();
// Windows has no message: the focus goes along into a window that opened.
void keepFocusShown();
// The focus takes the key of this message, and the game does not get it.
bool takesKey(UINT message, WPARAM wParam, LPARAM lParam);
// The releases of keys that are down now go to another program.
void releaseFocusKeys();
// Windows' mouse rests while the focus leads: the message is not the player's.
bool mouseRests(UINT message);
// The focus' mouse on the desktop. False while Windows' leads.
bool focusPointer(POINT* position);

#else

inline void startFocus(HWND, WindowProcedure) {}
inline bool handleFocusMessage() { return false; }
inline void keepFocusShown() {}
inline bool takesKey(UINT, WPARAM, LPARAM) { return false; }
inline void releaseFocusKeys() {}
inline bool mouseRests(UINT) { return false; }
inline bool focusPointer(POINT*) { return false; }

#endif

}

#endif
