#ifndef HOMM3_PLATFORM_SURFACE_H
#define HOMM3_PLATFORM_SURFACE_H

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Rect.h"

// The game's drawing surfaces in memory. Their pixels are the screen's
// (ScreenFormat in Window.h), 16 or 32 bits each. The game draws into the
// back buffer and copies what changed to the front buffer, which is the
// window's screen; the pointer has three small surfaces of its own
// (mousemgr.cpp).
//
//     back buffer ----> front buffer <----> pointer's surfaces
namespace platform {

// Rows are pitch bytes apart.
struct SurfacePixels {
    i32 width;
    i32 height;
    i32 pitch;
    void* pixels;
};

// Where a pixel keeps its color.
struct ColorMasks {
    u32 red;
    u32 green;
    u32 blue;
};

struct SurfaceState;
typedef SurfaceState* Surface;

// The window's screen, and a surface of the game's own. Give each back with
// releaseSurface.
Surface PLATFORM_CALL openScreen(ColorMasks* masks);
Surface PLATFORM_CALL createSurface(i32 width, i32 height);
void PLATFORM_CALL releaseSurface(Surface surface);

// Where the pixels are, for as long as there is the surface.
SurfacePixels PLATFORM_CALL surfacePixels(Surface surface);

void PLATFORM_CALL setTransparentColor(Surface surface, u32 color);
void PLATFORM_CALL fillSurface(Surface surface, u32 color);
// keyed leaves out the source's pixels of its transparent color.
void PLATFORM_CALL blitSurface(Surface to, const RECT& toRect, Surface from,
                               const RECT& fromRect, bool keyed = false);

}

#endif
