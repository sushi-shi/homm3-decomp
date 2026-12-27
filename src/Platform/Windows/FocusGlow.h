#ifndef HOMM3_WINDOWS_FOCUSGLOW_H
#define HOMM3_WINDOWS_FOCUSGLOW_H

#include <ddraw.h>

#include "Platform/Surface.h"

// The light around the focus (Hosted/Focus.h) on DirectDraw's display. The game
// draws on that display and also reads it, to save what the pointer covers, and
// must not find the light there:
//
//     game's copy to the display ----> display ---> light drawn on it again
//                           \-------> s_under
//     game's copy from the display <-- display, but s_under where the light is
//
// s_under holds what the game believes to be there. Only in builds that set
// HOMM3_WINDOW_FOCUS.
namespace platform {

#if HOMM3_WINDOW_FOCUS

// Shows the light where the focus is now, or takes it away. changed is false
// when the focus is where it was.
void showFocusGlow(bool changed);
// The display is lost, or goes away for good.
void forgetFocusGlow();
void closeFocusGlow();

// Around one copy that concerns the display. The pointer has a thread of its
// own in the set-up screen, and no other copy may come between.
class GlowGuard {
public:
    explicit GlowGuard(bool concerned);
    ~GlowGuard();
    // The copy went to the display, or came from there.
    void wrote(const RECT& onDisplay, IDirectDrawSurface* from, const RECT& fromRect, DWORD options);
    void read(IDirectDrawSurface* to, const RECT& toRect, const RECT& onDisplay);

private:
    bool m_concerned;
};

#else

inline void forgetFocusGlow() {}
inline void closeFocusGlow() {}
class GlowGuard {
public:
    explicit GlowGuard(bool) {}
    void wrote(const RECT&, IDirectDrawSurface*, const RECT&, DWORD) {}
    void read(IDirectDrawSurface*, const RECT&, const RECT&) {}
};

#endif

}

#endif
