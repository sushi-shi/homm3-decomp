#include "Platform/Surface.h"

#include <ddraw.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "FocusGlow.h"
#include "Handles.h"
#include "Platform/Notice.h"
#include "SurfaceState.h"

namespace platform {

HOMM3_SAME_NUMBER(surfaceLost, DDERR_SURFACELOST);

namespace {

const DWORD kBitsPerPixel = 16;

ScreenSetup s_setup;
IDirectDraw* s_directDraw;
// In a window the display is clipped to it, so that copies cannot draw over
// other programs.
IDirectDrawClipper* s_clipper;
Surface s_display;
// In the order they were made, the display first.
std::vector<Surface> s_surfaces;

void check(HRESULT result, i32 line)
{
    if (result != DD_OK)
        s_setup.failed(result, __FILE__, line);
}

Surface keep(IDirectDrawSurface* directDraw)
{
    Surface surface = new SurfaceState;
    surface->directDraw = directDraw;
    s_surfaces.push_back(surface);
    return surface;
}

IDirectDrawSurface* createDisplay()
{
    // The display mode determines the size.
    DDSURFACEDESC description;
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags = DDSD_CAPS;
    description.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    IDirectDrawSurface* display = NULL;
    check(s_directDraw->CreateSurface(&description, &display, NULL), __LINE__);
    return display;
}

void takeWholeDisplay()
{
    check(s_directDraw->SetCooperativeLevel(native(s_setup.window),
              DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT), __LINE__);
    check(s_directDraw->SetDisplayMode(s_setup.width, s_setup.height, kBitsPerPixel), __LINE__);
}

// The display's mode changed, and its surface belongs to the old one. A
// full screen asks for the game's mode again. A window gets a new surface
// under the old clipper if the desktop still has 16-bit pixels. Otherwise
// it becomes a full screen, and onDisplay moves with the picture from the
// window's place to the corner of the display.
void adoptNewMode(RECT* onDisplay)
{
    if (s_setup.fullScreen) {
        takeWholeDisplay();
        check(s_display->directDraw->Restore(), __LINE__);
        return;
    }

    DesktopMode desktop;
    const bool usable = readDesktopMode(&desktop)
        && desktop.bitsPerPixel == static_cast<i32>(kBitsPerPixel);
    check(s_display->directDraw->SetClipper(NULL), __LINE__);
    s_display->directDraw->Release();
    s_display->directDraw = NULL;

    if (usable) {
        s_display->directDraw = createDisplay();
        check(s_display->directDraw->SetClipper(s_clipper), __LINE__);
        return;
    }

    const ScreenPoint origin = windowOrigin(s_setup.window);
    offsetRect(onDisplay, -origin.x, -origin.y);
    s_clipper->Release();
    s_clipper = NULL;
    s_setup.fullScreen = true;
    styleWindow(s_setup.window, true);
    s_setup.becameFullScreen();
    takeWholeDisplay();
    s_display->directDraw = createDisplay();
}

void regainDisplay(RECT* onDisplay)
{
    if (s_display->directDraw->IsLost() != DDERR_SURFACELOST)
        return;
    const HRESULT result = s_display->directDraw->Restore();
    if (result == DDERR_WRONGMODE)
        adoptNewMode(onDisplay);
    else
        check(result, __LINE__);
}

void regainAll()
{
    for (std::vector<Surface>::iterator it = s_surfaces.begin(); it != s_surfaces.end(); ++it)
        if ((*it)->directDraw->IsLost() == DDERR_SURFACELOST)
            check((*it)->directDraw->Restore(), __LINE__);
}

}

IDirectDrawSurface* displaySurface()
{
    return s_display ? s_display->directDraw : NULL;
}

WindowHandle displayWindow()
{
    return s_setup.window;
}

Surface PLATFORM_CALL openScreen(const ScreenSetup& setup, ColorMasks* masks)
{
    s_setup = setup;
    check(DirectDrawCreate(NULL, &s_directDraw, NULL), __LINE__);
    if (setup.fullScreen)
        takeWholeDisplay();
    else
        check(s_directDraw->SetCooperativeLevel(native(setup.window), DDSCL_NORMAL), __LINE__);

    s_display = keep(createDisplay());
    DDPIXELFORMAT format = { sizeof(DDPIXELFORMAT), DDPF_RGB };
    s_display->directDraw->GetPixelFormat(&format);
    masks->red = format.dwRBitMask;
    masks->green = format.dwGBitMask;
    masks->blue = format.dwBBitMask;

    if (!setup.fullScreen) {
        check(s_directDraw->CreateClipper(0, &s_clipper, NULL), __LINE__);
        check(s_clipper->SetHWnd(0, native(setup.window)), __LINE__);
        check(s_display->directDraw->SetClipper(s_clipper), __LINE__);
    }
    return s_display;
}

Surface PLATFORM_CALL createSurface(i32 width, i32 height)
{
    DDSURFACEDESC description;
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    description.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    description.dwHeight = height;
    description.dwWidth = width;
    IDirectDrawSurface* surface = NULL;
    check(s_directDraw->CreateSurface(&description, &surface, NULL), __LINE__);
    return keep(surface);
}

void PLATFORM_CALL releaseSurface(Surface surface)
{
    if (surface == s_display) {
        closeFocusGlow();
        s_directDraw->RestoreDisplayMode();
        if (s_clipper) {
            if (surface->directDraw)
                check(surface->directDraw->SetClipper(NULL), __LINE__);
            s_clipper->Release();
            s_clipper = NULL;
        }
        s_display = NULL;
    }
    if (surface->directDraw)
        surface->directDraw->Release();
    s_surfaces.erase(std::find(s_surfaces.begin(), s_surfaces.end(), surface));
    delete surface;
}

void PLATFORM_CALL closeScreen()
{
    check(s_directDraw->SetCooperativeLevel(native(s_setup.window), DDSCL_NORMAL), __LINE__);
    s_directDraw->Release();
    s_directDraw = NULL;
}

void PLATFORM_CALL setTransparentColor(Surface surface, u32 color)
{
    DDCOLORKEY key;
    key.dwColorSpaceLowValue = color;
    key.dwColorSpaceHighValue = color;
    surface->directDraw->SetColorKey(DDCKEY_SRCBLT, &key);
}

i32 PLATFORM_CALL lockSurface(Surface surface, SurfacePixels* pixels)
{
    DDSURFACEDESC description;
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    const HRESULT result = surface->directDraw->Lock(NULL, &description, DDLOCK_WAIT, NULL);
    pixels->width = description.dwWidth;
    pixels->height = description.dwHeight;
    pixels->pitch = description.lPitch;
    pixels->pixels = static_cast<u16*>(description.lpSurface);
    return result;
}

i32 PLATFORM_CALL unlockSurface(Surface surface)
{
    return surface->directDraw->Unlock(NULL);
}

i32 PLATFORM_CALL blitSurface(Surface to, const RECT& toRect, Surface from,
                              const RECT& fromRect, u32 flags)
{
    const DWORD options = (flags & blitWait ? DDBLT_WAIT : 0)
        | (flags & blitKeyed ? DDBLT_KEYSRC : 0);
    GlowGuard glow(to == s_display || from == s_display);
    const HRESULT result = to->directDraw->Blt(const_cast<RECT*>(&toRect), from->directDraw,
        const_cast<RECT*>(&fromRect), options, NULL);
    if (result == DD_OK && to == s_display)
        glow.wrote(toRect, from->directDraw, fromRect, options);
    else if (result == DD_OK && from == s_display)
        glow.read(to->directDraw, toRect, fromRect);
    return result;
}

void PLATFORM_CALL regainSurfaces(Surface to, RECT* toRect, Surface from, RECT* fromRect)
{
#ifdef _DEBUG
    debugOutput("regainSurfaces: DDERR_SURFACELOST\n");
#endif
    if (to == s_display || from == s_display)
        forgetFocusGlow();
    if (to == s_display) {
        regainDisplay(toRect);
        if (from->directDraw->IsLost() == DDERR_SURFACELOST)
            regainAll();
    } else if (from == s_display) {
        regainDisplay(fromRect);
        if (to->directDraw->IsLost() == DDERR_SURFACELOST)
            regainAll();
    } else {
        regainAll();
    }
}

void PLATFORM_CALL fillSurface(Surface surface, u32 color)
{
    DDBLTFX effects;
    memset(&effects, 0, sizeof(effects));
    effects.dwSize = sizeof(effects);
    effects.dwFillColor = color;
    surface->directDraw->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &effects);
}

void PLATFORM_CALL surfaceSize(Surface surface, i32* width, i32* height)
{
    DDSURFACEDESC description;
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    surface->directDraw->GetSurfaceDesc(&description);
    *width = description.dwWidth;
    *height = description.dwHeight;
}

void PLATFORM_CALL restoreDesktopMode()
{
    // An error can come before DirectDraw is there.
    if (s_directDraw)
        s_directDraw->RestoreDisplayMode();
}

}
