#ifndef HOMM3_WINDOWS_SURFACESTATE_H
#define HOMM3_WINDOWS_SURFACESTATE_H

#include <ddraw.h>

namespace platform {

// The game's handle of a surface. It stays while DirectDraw makes the
// display's surface anew, and has none if that failed.
struct SurfaceState {
    IDirectDrawSurface* directDraw;
};

}

#endif
