#ifndef HOMM3_PLATFORM_SURFACE_H
#define HOMM3_PLATFORM_SURFACE_H

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Rect.h"
#include "Platform/Window.h"

// The game's drawing surfaces, 16-bit pixels each. The game draws into the
// back buffer, which stays locked, and copies what changed to the front
// buffer, which is the display; the pointer has three small surfaces of
// its own (mousemgr.cpp).
//
//     back buffer ----> front buffer <----> pointer's surfaces
//      (locked)          (the display)
//
// On Windows these are DirectDraw surfaces, and the system can take the
// display away from the game. Elsewhere they are memory, the front buffer
// is the window's screen, and nothing loses them.
namespace platform {

// Rows are pitch bytes apart.
struct SurfacePixels {
    i32 width;
    i32 height;
    i32 pitch;
    u16* pixels;
};

// Where a pixel keeps its color.
struct ColorMasks {
    u32 red;
    u32 green;
    u32 blue;
};

struct SurfaceState;
typedef SurfaceState* Surface;

struct ScreenSetup {
    WindowHandle window;
    bool fullScreen;
    i32 width;
    i32 height;
    // An error that leaves no screen to play on, with its place in the
    // library's sources. The game reports it and ends.
    void (PLATFORM_CALL* failed)(i32 error, const char* file, i32 line);
    // The desktop lost its 16-bit pixels, so the window had to become a
    // full screen.
    void (PLATFORM_CALL* becameFullScreen)();
};

// The display, and a surface in memory. Give each back with releaseSurface,
// the display first: that also gives the desktop its own mode back.
Surface PLATFORM_CALL openScreen(const ScreenSetup& setup, ColorMasks* masks);
Surface PLATFORM_CALL createSurface(i32 width, i32 height);
void PLATFORM_CALL releaseSurface(Surface surface);
// After the last surface: the window is an ordinary one again.
void PLATFORM_CALL closeScreen();

void PLATFORM_CALL setTransparentColor(Surface surface, u32 color);

// The next three return 0 or DirectDraw's error.
i32 PLATFORM_CALL lockSurface(Surface surface, SurfacePixels* pixels);
i32 PLATFORM_CALL unlockSurface(Surface surface);
// blitKeyed leaves out the source's pixels of its transparent color.
enum { blitWait = 1, blitKeyed = 2 };
i32 PLATFORM_CALL blitSurface(Surface to, const RECT& toRect, Surface from,
                              const RECT& fromRect, u32 flags);

// The error of a copy after the system took the display away. Then
// regainSurfaces gets it back, and the copy can be tried again. A rectangle
// on the display moves with the game's picture when the window has to
// become a full screen.
const i32 surfaceLost = static_cast<i32>(0x887601c2);
void PLATFORM_CALL regainSurfaces(Surface to, RECT* toRect, Surface from, RECT* fromRect);

void PLATFORM_CALL fillSurface(Surface surface, u32 color);

// On Windows the front buffer covers the whole display, so in a window it
// is larger than the game's screen.
void PLATFORM_CALL surfaceSize(Surface surface, i32* width, i32* height);

// DirectDraw's name for an error; null if it has none.
const char* PLATFORM_CALL surfaceErrorName(i32 error);
// Gives the desktop its own mode back while the surfaces stay, so that a
// notice about an error can be read.
void PLATFORM_CALL restoreDesktopMode();

}

#endif
