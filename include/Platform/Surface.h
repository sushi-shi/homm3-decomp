#ifndef HOMM3_PLATFORM_SURFACE_H
#define HOMM3_PLATFORM_SURFACE_H

// The game's drawing surfaces, 16-bit pixels each. The game draws into the
// back buffer, which stays locked, and copies what changed to the front
// buffer, which is the display; the pointer has three small surfaces of
// its own (mousemgr.cpp).
//
//     back buffer ----> front buffer <----> pointer's surfaces
//      (locked)          (the display)
//
// On Windows these are DirectDraw surfaces, and each function is the
// original call, inline here; creating them, the display mode and lost
// surfaces are DirectDraw's own matters and stay in wingraph.cpp's Windows
// part. Elsewhere they are memory, the front buffer is the window's screen
// (src/Platform/Surface.cpp), and nothing loses them.
#include "Platform/Rect.h"

#ifdef _WIN32
#include <ddraw.h>
#include <string.h>
#endif

namespace platform {

// Rows are pitch bytes apart.
struct SurfacePixels {
    long width;
    long height;
    long pitch;
    unsigned short* pixels;
};

// Where a pixel keeps its color.
struct ColorMasks {
    unsigned long red;
    unsigned long green;
    unsigned long blue;
};

#ifdef _WIN32

typedef IDirectDrawSurface* Surface;

// blitKeyed leaves out the source's pixels of its transparent color.
enum { blitWait = DDBLT_WAIT, blitKeyed = DDBLT_KEYSRC };

// These three return 0 or DirectDraw's error.
inline long lockSurface(Surface surface, SurfacePixels* pixels)
{
    DDSURFACEDESC description;
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    HRESULT result = surface->Lock(NULL, &description, DDLOCK_WAIT, NULL);
    pixels->width = description.dwWidth;
    pixels->height = description.dwHeight;
    pixels->pitch = description.lPitch;
    pixels->pixels = static_cast<unsigned short*>(description.lpSurface);
    return result;
}

inline long unlockSurface(Surface surface) { return surface->Unlock(NULL); }

inline long blitSurface(Surface to, const RECT& toRect, Surface from, const RECT& fromRect,
                        unsigned long flags)
{
    return to->Blt(const_cast<RECT*>(&toRect), from, const_cast<RECT*>(&fromRect), flags, NULL);
}

inline void fillSurface(Surface surface, unsigned color)
{
    DDBLTFX effects;
    memset(&effects, 0, sizeof(effects));
    effects.dwSize = sizeof(effects);
    effects.dwFillColor = color;
    surface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &effects);
}

// The front buffer covers the whole display, so in a window it is larger
// than the game's screen.
inline void surfaceSize(Surface surface, long* width, long* height)
{
    DDSURFACEDESC description;
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    surface->GetSurfaceDesc(&description);
    *width = description.dwWidth;
    *height = description.dwHeight;
}

#else

struct SurfaceState;
typedef SurfaceState* Surface;

enum { blitWait = 1, blitKeyed = 2 };

// The window's screen, and a surface in memory. Give each back with
// releaseSurface.
Surface openScreen(bool fullScreen, ColorMasks* masks);
Surface createSurface(int width, int height);
void releaseSurface(Surface surface);
// Leaves full screen.
void closeScreen();
void setTransparentColor(Surface surface, unsigned color);

long lockSurface(Surface surface, SurfacePixels* pixels);
long unlockSurface(Surface surface);
long blitSurface(Surface to, const RECT& toRect, Surface from, const RECT& fromRect,
                 unsigned long flags);
void fillSurface(Surface surface, unsigned color);
void surfaceSize(Surface surface, long* width, long* height);

#endif

}

#endif
