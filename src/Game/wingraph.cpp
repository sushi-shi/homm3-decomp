#include "prefs.h"

#include "platform.h"
#include <ddraw.h>
#include <string.h>
// Debug only. Format AppPaint's trace of the invalid rectangle.
#ifdef _DEBUG
#include <stdio.h>
#endif

#include "wingraph.h"

#include "bitmap16.h"
#include "era.h"
#include "era_display.h"
#include "era_battle_bars.h"
#include "era_profile.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "modpicture.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcemanager.h"
#include "screen.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "winmgr.h"

// DirectDraw supplies all three color masks when it creates the display.
DDPIXELFORMAT PixelFormat = {
    sizeof(DDPIXELFORMAT), DDPF_RGB
};
// GetDesktopInfo replaces these defaults with the desktop settings.
static i32 giMainVideoModeColorDepth = SCREEN_BITS_PER_PIXEL;
static i32 giMainVideoModeWidth = SCREEN_WIDTH;
static i32 giMainVideoModeHeight = SCREEN_HEIGHT;

// Drawing and video playback share the front and back buffers.
static i32 g_switchingDisplayMode = 0;
static IDirectDraw* lpDD = NULL;
IDirectDrawSurface* lpFrontBuffer = NULL;
IDirectDrawSurface* lpBackBuffer = NULL;
IDirectDrawSurface* MouseSurface = NULL;
IDirectDrawSurface* SaveMouseSurface = NULL;
IDirectDrawSurface* MouseWorkSurface = NULL;
static IDirectDrawClipper* lpClipper = NULL;

// InitWin and the window manager's screen bitmap both refer to the
// locked back buffer. Refresh both addresses whenever it is locked again.
Bitmap16Bit InitWin(0, 0);

namespace Era {
static bool s_wide;
static Bitmap16Bit s_display(0, 0);
// Some game effects address pixels as y * 800 + x. Keep that stride even on a wider
// surface and copy only the rectangle that the game presents.
static Bitmap16Bit* s_field;

i32 fieldLeft() { return s_wide ? (WideWidth - SCREEN_WIDTH) / 2 : 0; }
i32 fieldTop() { return s_wide ? (WideHeight - SCREEN_HEIGHT) / 2 : 0; }
Bitmap16Bit* battleDisplay() { return s_wide && lpBackBuffer ? &s_display : NULL; }

void chooseDisplay()
{
    char requested[2], folder[MAX_PATH], config[MAX_PATH];
    if (GetEnvironmentVariableA("H3ERA_WIDE_BATTLES", requested, sizeof(requested)) != 1
        || requested[0] != '1' || !findProfile(folder, config))
        return;
    if (!gConfig.wc.bFullScreen &&
        (GetSystemMetrics(SM_CXSCREEN) < WideWidth || GetSystemMetrics(SM_CYSCREEN) < WideHeight)) {
        report("The desktop is too small for 1280 x 720. Using the normal game window.");
        return;
    }
    s_wide = true;
}

// Window positions saved at 800 x 600 can put the queue off the desktop.
// On an exactly-sized desktop the non-client border may extend past the edge.
void fitWindow(i32& x, i32& y, i32 width, i32 height)
{
    if (!s_wide)
        return;
    const i32 right = gConfig.wc.bFullScreen ? 0 : GetSystemMetrics(SM_CXSCREEN) - width;
    const i32 bottom = gConfig.wc.bFullScreen ? 0 : GetSystemMetrics(SM_CYSCREEN) - height;
    if (x > right)
        x = right;
    if (y > bottom)
        y = bottom;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
}

void updateMargin(i32 x, i32 y, i32 width, i32 height)
{
    if (!battleDisplay())
        return;
    RECT rect = { x, y, x + width, y + height };
    gpMouseManager->Disable();
    RobAppBlit(&rect);
    gpMouseManager->Enable();
}

static void attachDisplay(const DDSURFACEDESC& surface)
{
    u16* data = static_cast<u16*>(surface.lpSurface);
    i32 pitch = surface.lPitch;
    if (s_wide) {
        s_display.reference(surface.dwWidth, surface.dwHeight, pitch, data);
        if (!s_field) {
            s_field = new Bitmap16Bit(SCREEN_WIDTH, SCREEN_HEIGHT);
            s_field->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
            s_display.FillRect(0, 0, surface.dwWidth, surface.dwHeight, 0);
        }
        data = s_field->GetMap();
        pitch = s_field->GetPitch();
    }
    if (gpWindowManager->screenBitmap)
        gpWindowManager->screenBitmap->reference(SCREEN_WIDTH, SCREEN_HEIGHT, pitch, data);
    InitWin.reference(SCREEN_WIDTH, SCREEN_HEIGHT, pitch, data);
}
}

// The player and game palettes are loaded before the first dialog.
TPalette16* gPlayerPalette;
TPalette24* gPlayerPalette24;
TPalette16* gGamePalette;

// Players.pal holds one block of 32 colors for each player. Both
// overloads replace the last 32 entries in the destination palette.
//
//      0                         224        255
//      +-------------------------+------------+
//      |      unchanged          |   player   |
//      +-------------------------+------------+
void SetPlayerPaletteColors(u16* pPalette, i32 whichPlayer)
{
    memcpy(pPalette + 224, &gPlayerPalette->Palette[whichPlayer * 32],
           32 * sizeof(u16));
}

void SetPlayerPaletteColors(TPalette24& pal, i32 whichPlayer)
{
    memcpy(pal.Palette + 224 * 3, gPlayerPalette24->Palette + whichPlayer * 32 * 3,
           32 * 3);
}

void SetPlayerPaletteColors(const char* picture, i32 whichPlayer)
{
    ResourceManager::ColorModPicture(picture, gPlayerPalette24->Palette + 32 * 3,
                                     &gPlayerPalette->Palette[whichPlayer * 32]);
}

static void DDSD(i32 iDDErr, const char* cFile, i32 iLine);
static void DDCleanUpWinGraphics();
static IDirectDrawSurface* DDCreateSurface(u32 width,
                                           u32 height,
                                           i32 bPrimary);
static void DDInitGraphics(bool windowAvailable);
static void DDCreateMouseSurfaces();

#line 99
static void DDCreatePrimary()
{
    HRESULT result;

    lpFrontBuffer = DDCreateSurface(SCREEN_WIDTH, SCREEN_HEIGHT, 1);

    // Release the clipper from a previous windowed session.
    if (lpClipper) {
        result = lpFrontBuffer->SetClipper(NULL);
        if (result != DD_OK && result != DDERR_NOCLIPPERATTACHED)
            DDSD(result,
                     __FILE__, __LINE__);
        lpClipper->Release();
        lpClipper = NULL;
    }
}

#line 119
static void DDSetupClipper()
{
    HRESULT result;

    if (!gConfig.wc.bFullScreen) {
        // In a window the primary is clipped to the game window, so
        // blits cannot draw over other applications.
        result = lpDD->CreateClipper(0, &lpClipper, NULL);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);

        result = lpClipper->SetHWnd(0, hwndApp);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);

        result = lpFrontBuffer->SetClipper(lpClipper);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
    }
}

static void setDisplayStyle(i32 fullScreen)
{
    gConfig.wc.bFullScreen = fullScreen;
    SetWindowLong(hwndApp, GWL_STYLE, fullScreen ? WS_POPUP | WS_VISIBLE : WINDOWED_WINDOW_STYLE);
    SetWindowLong(hwndApp, GWL_EXSTYLE, fullScreen ? WS_EX_TOPMOST : 0);
}

#line 144
static void DDInitGraphics(bool windowAvailable)
{
    HRESULT result;

    if (g_switchingDisplayMode)
        return;

    result = DirectDrawCreate(NULL, &lpDD, NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);
    if (gConfig.wc.bFullScreen) {
        result = lpDD->SetCooperativeLevel(hwndApp,
            DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
        result = lpDD->SetDisplayMode(Era::displayWidth(), Era::displayHeight(), SCREEN_BITS_PER_PIXEL);
        if (result != DD_OK && Era::s_wide && windowAvailable) {
            // F4 can fail even on a large desktop. Keep the existing size
            // so an open battle pane or spell picker stays on the screen.
            Era::report("Cannot set 1280 x 720 in 16-bit color. Keeping the game in a window.");
            result = lpDD->SetCooperativeLevel(hwndApp, DDSCL_NORMAL);
            setDisplayStyle(false);
        } else if (result != DD_OK && Era::s_wide) {
            Era::report("Cannot set 1280 x 720 in 16-bit color. Using 800 x 600.");
            Era::s_wide = false;
            result = lpDD->SetDisplayMode(SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_BITS_PER_PIXEL);
        }
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
    } else {
        result = lpDD->SetCooperativeLevel(hwndApp,
                                           DDSCL_NORMAL);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
    }

    DDCreatePrimary();
    lpFrontBuffer->GetPixelFormat(&PixelFormat);

    ResourceManager::SetPixelFormat(
        PixelFormat.dwRBitMask, PixelFormat.dwGBitMask, PixelFormat.dwBBitMask);
    SmackManager::SetPixelFormat(
        PixelFormat.dwRBitMask, PixelFormat.dwGBitMask, PixelFormat.dwBBitMask);

    DDSetupClipper();

    lpBackBuffer = DDCreateSurface(Era::displayWidth(), Era::displayHeight(), false);

    DDCreateMouseSurfaces();
}

// Copy the changed part of the back buffer to the display. If the pointer
// overlaps it, save the pixels underneath, draw the pointer for the copy,
// then put the original pixels back.
//
//       comb_rect              SaveMouseSurface
//     +--------------+          +--------+
//     |        +-----+--+       |#####   |
//     |        |#####|  |       |#####   |
//     +--------+-----+  |       |        |
//              +--------+       +--------+
//               LastDraw        # overlap
#line 203
void RobAppBlit(tagRECT* comb_rect)
{
    HRESULT result;
    RECT rcDest;
    POINT window_origin;
    RECT pointerRect;
    RECT sourceRect;

    if (IsIconic(hwndApp))
        return;

    if (!lpDD || !lpBackBuffer)
        return;
    if (comb_rect->right <= comb_rect->left
        || comb_rect->bottom <= comb_rect->top)
        return;

    const i32 left = Era::fieldLeft(), top = Era::fieldTop();
    RECT source = *comb_rect;
    RECT pointer = gpMouseManager->LastDraw;
    if (Era::s_wide) {
        RECT bounds = { -left, -top, SCREEN_WIDTH + left, SCREEN_HEIGHT + top };
        if (!IntersectRect(&source, comb_rect, &bounds))
            return;
        RECT field = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
        RECT changed;
        if (IntersectRect(&changed, comb_rect, &field))
            Era::s_field->Draw(changed.left, changed.top, changed.right - changed.left,
                               changed.bottom - changed.top, &Era::s_display,
                               changed.left + left, changed.top + top, false);
        OffsetRect(&source, left, top);
        OffsetRect(&pointer, left, top);
    }
    result = lpBackBuffer->Unlock(NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);

    rcDest = source;
    window_origin.x = 0;
    window_origin.y = 0;
    ClientToScreen(hwndApp, &window_origin);
    OffsetRect(&rcDest, window_origin.x, window_origin.y);

    if (pointer.right <= source.left || source.right <= pointer.left
        || pointer.bottom <= source.top || source.bottom <= pointer.top) {
        DDBlit(lpFrontBuffer, rcDest, lpBackBuffer, source, DDBLT_WAIT);
    } else {
        if (gpMouseManager) {
            while (gpMouseManager->isBusy())
                ;
            IntersectRect(&pointerRect, &source, &pointer);
            sourceRect = pointerRect;
            OffsetRect(&sourceRect, -pointer.left, -pointer.top);
            DDBlit(SaveMouseSurface, sourceRect, lpBackBuffer, pointerRect,
                   DDBLT_WAIT);
            if (gpMouseManager->IsVis() && gpMouseManager->Sprite
                && gpMouseManager->GetFrame() >= 0) {
                DDSURFACEDESC ddsd;
                memset(&ddsd, 0, sizeof(ddsd));
                ddsd.dwSize = sizeof(ddsd);
#line 278
                result = lpBackBuffer->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
                if (result != DD_OK)
                    DDSD(result,
                             __FILE__, __LINE__);
                gpMouseManager->Sprite->Draw(0, gpMouseManager->GetFrame(),
                    pointerRect.left - left - gpMouseManager->ImageX,
                    pointerRect.top - top - gpMouseManager->ImageY,
                    pointerRect.right - pointerRect.left, pointerRect.bottom - pointerRect.top,
                    static_cast<u16*>(ddsd.lpSurface),
                    pointerRect.left, pointerRect.top, ddsd.dwWidth,
                    ddsd.dwHeight, ddsd.lPitch, false, true);
                result = lpBackBuffer->Unlock(NULL);
                if (result != DD_OK)
                    DDSD(result,
                             __FILE__, __LINE__);
            }
        }

        DDBlit(lpFrontBuffer, rcDest, lpBackBuffer, source, DDBLT_WAIT);

        if (gpMouseManager && gpMouseManager->IsVis()
            && gpMouseManager->Sprite && gpMouseManager->GetFrame() >= 0) {
            DDBlit(lpBackBuffer, pointerRect, SaveMouseSurface, sourceRect,
                   DDBLT_WAIT);
        }
    }

    DDSURFACEDESC ddsd;
    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
#line 315
    result = lpBackBuffer->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);

    Era::attachDisplay(ddsd);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);
}

// A display mode change can invalidate the primary surface. In full
// screen, request the old mode again. In a window, recreate the primary
// and keep the clipper if the desktop is still 16-bit. Otherwise switch
// to full screen and move the caller's rectangle into client coordinates.
#line 335
static void DDRestoreFrontBuffer(tagRECT& dst_rect)
{
    HRESULT result;
    if (gConfig.wc.bFullScreen) {
        result = lpDD->SetCooperativeLevel(hwndApp,
            DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
        result = lpDD->SetDisplayMode(Era::displayWidth(), Era::displayHeight(), SCREEN_BITS_PER_PIXEL);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
        result = lpFrontBuffer->Restore();
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
        return;
    }

    bool desktopIsHighColor = GetDesktopInfo();

    result = lpFrontBuffer->SetClipper(NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);
    lpFrontBuffer->Release();
    lpFrontBuffer = NULL;

    if (!desktopIsHighColor) {
        POINT origin;
        origin.x = 0;
        origin.y = 0;
        ScreenToClient(hwndApp, &origin);
        OffsetRect(&dst_rect, origin.x, origin.y);

        lpClipper->Release();
        lpClipper = NULL;

        setDisplayStyle(true);
        KBChangeMenu(NULL);
        result = lpDD->SetCooperativeLevel(hwndApp,
            DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
        result = lpDD->SetDisplayMode(Era::displayWidth(), Era::displayHeight(), SCREEN_BITS_PER_PIXEL);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
    }

    lpFrontBuffer = DDCreateSurface(SCREEN_WIDTH, SCREEN_HEIGHT, 1);

    // Reattach the clipper in a window or save the new full-screen setting.
    if (!gConfig.wc.bFullScreen) {
        result = lpFrontBuffer->SetClipper(lpClipper);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
    } else {
        WritePrefs();
    }
}

// Copy to the display. Restoring it may move the destination rectangle,
// so keep a local copy for retries.
//
// Debug only. Trace a lost surface and a changed display mode.
#line 405
static void DDBlitToFront(tagRECT dst_rect, IDirectDrawSurface* src_surface,
                          const tagRECT& src_rect, u32 flags)
{
    HRESULT hr;
    HRESULT result;

    while (1) {
        hr = lpFrontBuffer->Blt(&dst_rect, src_surface,
                                const_cast<RECT*>(&src_rect), flags, NULL);
        if (hr != DDERR_SURFACELOST)
            return;
#ifdef _DEBUG
        OutputDebugString("DDBlitToFront: DDERR_SURFACELOST\n");
#endif
#line 427
        if (lpFrontBuffer->IsLost() == DDERR_SURFACELOST) {
            result = lpFrontBuffer->Restore();
            if (result == DDERR_WRONGMODE) {
#ifdef _DEBUG
                OutputDebugString("DDBlitToFront: DDERR_WRONGMODE\n");
#endif
                DDRestoreFrontBuffer(dst_rect);
            } else if (result != DD_OK)
                DDSD(result,
                         __FILE__, __LINE__);
        }

        if (src_surface->IsLost() == DDERR_SURFACELOST) {
            result = DDRestoreSurfaces();
            if (result != DD_OK)
                DDSD(result,
                         __FILE__, __LINE__);
        }
    }
}

// Copy from the display. This time the source rectangle may move.
//
// Debug only. Trace a lost surface and a changed display mode.
#line 463
static void DDBlitFromFront(IDirectDrawSurface* dstSurface,
                            const tagRECT& dstRect, tagRECT srcRect,
                            u32 flags)
{
    HRESULT hr;
    HRESULT result;

    while (1) {
        hr = dstSurface->Blt(const_cast<RECT*>(&dstRect), lpFrontBuffer,
                             &srcRect, flags, NULL);
        if (hr != DDERR_SURFACELOST)
            return;
#ifdef _DEBUG
        OutputDebugString("DDBlitFromFront: DDERR_SURFACELOST\n");
#endif
#line 486
        if (lpFrontBuffer->IsLost() == DDERR_SURFACELOST) {
            result = lpFrontBuffer->Restore();
            if (result == DDERR_WRONGMODE) {
#ifdef _DEBUG
                OutputDebugString("DDBlitFromFront: DDERR_WRONGMODE\n");
#endif
                DDRestoreFrontBuffer(srcRect);
            } else if (result != DD_OK)
                DDSD(result,
                         __FILE__, __LINE__);
        }

        if (dstSurface->IsLost() == DDERR_SURFACELOST) {
            result = DDRestoreSurfaces();
            if (result != DD_OK)
                DDSD(result,
                         __FILE__, __LINE__);
        }
    }
}

// Use a separate helper for each direction when the display is involved.
// For other surfaces, restore lost buffers and retry the copy.
//
// Debug only. Trace a lost surface.
#line 523
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& udst_rect,
            IDirectDrawSurface* src_surface, const tagRECT& usrc_rect,
            u32 flags)
{
    HRESULT hr;
    HRESULT result;

    if (IsRectEmpty(&usrc_rect))
        return;

    if (dst_surface == lpFrontBuffer) {
        DDBlitToFront(udst_rect, src_surface, usrc_rect, flags);
        return;
    }

    if (src_surface == lpFrontBuffer) {
        DDBlitFromFront(dst_surface, udst_rect, usrc_rect, flags);
        return;
    }

    while (1) {
        hr = dst_surface->Blt(const_cast<RECT*>(&udst_rect), src_surface,
                              const_cast<RECT*>(&usrc_rect), flags, NULL);
        if (hr != DDERR_SURFACELOST)
            return;
#ifdef _DEBUG
        OutputDebugString("DDBlit: DDERR_SURFACELOST\n");
#endif
#line 560
        result = DDRestoreSurfaces();
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
    }
}

#line 582
static IDirectDrawSurface* DDCreateSurface(u32 width,
                                           u32 height,
                                           i32 bPrimary)
{
    DDSURFACEDESC ddsd;
    HRESULT result;
    IDirectDrawSurface* psurf;

    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);

    if (bPrimary) {
        // The display mode determines the primary surface size.
        ddsd.dwFlags = DDSD_CAPS;
        ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    } else {
        // Every other surface is an off-screen buffer in system memory.
        ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
        ddsd.ddsCaps.dwCaps =
            DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        ddsd.dwHeight = height;
        ddsd.dwWidth = width;
    }

    result = lpDD->CreateSurface(&ddsd, &psurf, NULL);
    if (result != DD_OK)
        DDSD(
            result,
            __FILE__,
            __LINE__);

    if (!bPrimary) {
        // Lock the back buffer so both bitmaps can draw into its memory.
        result = psurf->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);

        Era::attachDisplay(ddsd);
    }

    return psurf;
}

#line 634
static void DDCreateMouseSurfaces()
{
    DDSURFACEDESC ddsd;
    HRESULT result;

    // The pointer image, drawn with cyan as its transparent colour.

    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);

    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwHeight = 64;
    ddsd.dwWidth = 64;
    result = lpDD->CreateSurface(&ddsd, &MouseSurface, NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);

    DDCOLORKEY color_key;
    color_key.dwColorSpaceLowValue = RGBto16(0, 255, 255);
    color_key.dwColorSpaceHighValue = RGBto16(0, 255, 255);
    MouseSurface->SetColorKey(DDCKEY_SRCBLT, &color_key);
    // The screen under the pointer, saved while it is drawn.
    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);

    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwHeight = 64;
    ddsd.dwWidth = 64;
    result = lpDD->CreateSurface(&ddsd, &SaveMouseSurface, NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);

    // The work surface fits the old and new cursor rectangles together
    // when they overlap.
    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);

    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwHeight = 128;
    ddsd.dwWidth = 128;
    result = lpDD->CreateSurface(&ddsd, &MouseWorkSurface, NULL);
    if (result != DD_OK)
        DDSD(result,
                 __FILE__, __LINE__);
}

static void DDReleaseMouseSurfaces()
{
    if (MouseSurface) {
        MouseSurface->Release();
        MouseSurface = NULL;
    }
    if (SaveMouseSurface) {
        SaveMouseSurface->Release();
        SaveMouseSurface = NULL;
    }
    if (MouseWorkSurface) {
        MouseWorkSurface->Release();
        MouseWorkSurface = NULL;
    }
}

// Restore the desktop before reporting a fatal DirectDraw error. Ignore
// any further errors raised during shutdown.
static void DDSD(i32 iDDErr, const char* cFile, i32 iLine)
{
    static bool __inside__ = false;
    char cTemp[200];

    if (__inside__)
        return;

    __inside__ = true;
    if (lpDD)
        lpDD->RestoreDisplayMode();

    switch (iDDErr) {
    case DD_OK:
        return;
    case DDERR_ALREADYINITIALIZED:
        strcpy(cTemp, "DDERR_ALREADYINITIALIZED");
        break;
    case DDERR_CANNOTATTACHSURFACE:
        strcpy(cTemp, "DDERR_CANNOTATTACHSURFACE");
        break;
    case DDERR_CANNOTDETACHSURFACE:
        strcpy(cTemp, "DDERR_CANNOTDETACHSURFACE");
        break;
    case DDERR_CURRENTLYNOTAVAIL:
        strcpy(cTemp, "DDERR_CURRENTLYNOTAVAIL");
        break;
    case DDERR_EXCEPTION:
        strcpy(cTemp, "DDERR_EXCEPTION");
        break;
    case DDERR_GENERIC:
        strcpy(cTemp, "DDERR_GENERIC");
        break;
    case DDERR_HEIGHTALIGN:
        strcpy(cTemp, "DDERR_HEIGHTALIGN");
        break;
    case DDERR_INCOMPATIBLEPRIMARY:
        strcpy(cTemp, "DDERR_INCOMPATIBLEPRIMARY");
        break;
    case DDERR_INVALIDCAPS:
        strcpy(cTemp, "DDERR_INVALIDCAPS");
        break;
    case DDERR_INVALIDCLIPLIST:
        strcpy(cTemp, "DDERR_INVALIDCLIPLIST");
        break;
    case DDERR_INVALIDMODE:
        strcpy(cTemp, "DDERR_INVALIDMODE");
        break;
    case DDERR_INVALIDOBJECT:
        strcpy(cTemp, "DDERR_INVALIDOBJECT");
        break;
    case DDERR_INVALIDPARAMS:
        strcpy(cTemp, "DDERR_INVALIDPARAMS");
        break;
    case DDERR_INVALIDPIXELFORMAT:
        strcpy(cTemp, "DDERR_INVALIDPIXELFORMAT");
        break;
    case DDERR_INVALIDRECT:
        strcpy(cTemp, "DDERR_INVALIDRECT");
        break;
    case DDERR_LOCKEDSURFACES:
        strcpy(cTemp, "DDERR_LOCKEDSURFACES");
        break;
    case DDERR_NO3D:
        strcpy(cTemp, "DDERR_NO3D");
        break;
    case DDERR_NOALPHAHW:
        strcpy(cTemp, "DDERR_NOALPHAHW");
        break;
    case DDERR_NOCLIPLIST:
        strcpy(cTemp, "DDERR_NOCLIPLIST");
        break;
    case DDERR_NOCOLORCONVHW:
        strcpy(cTemp, "DDERR_NOCOLORCONVHW");
        break;
    case DDERR_NOCOOPERATIVELEVELSET:
        strcpy(cTemp, "DDERR_NOCOOPERATIVELEVELSET");
        break;
    case DDERR_NOCOLORKEY:
        strcpy(cTemp, "DDERR_NOCOLORKEY");
        break;
    case DDERR_NOCOLORKEYHW:
        strcpy(cTemp, "DDERR_NOCOLORKEYHW");
        break;
    case DDERR_NODIRECTDRAWSUPPORT:
        strcpy(cTemp, "DDERR_NODIRECTDRAWSUPPORT");
        break;
    case DDERR_NOEXCLUSIVEMODE:
        strcpy(cTemp, "DDERR_NOEXCLUSIVEMODE");
        break;
    case DDERR_NOFLIPHW:
        strcpy(cTemp, "DDERR_NOFLIPHW");
        break;
    case DDERR_NOGDI:
        strcpy(cTemp, "DDERR_NOGDI");
        break;
    case DDERR_NOMIRRORHW:
        strcpy(cTemp, "DDERR_NOMIRRORHW");
        break;
    case DDERR_NOTFOUND:
        strcpy(cTemp, "DDERR_NOTFOUND");
        break;
    case DDERR_NOOVERLAYHW:
        strcpy(cTemp, "DDERR_NOOVERLAYHW");
        break;
    case DDERR_OVERLAPPINGRECTS:
        strcpy(cTemp, "DDERR_OVERLAPPINGRECTS");
        break;
    case DDERR_NORASTEROPHW:
        strcpy(cTemp, "DDERR_NORASTEROPHW");
        break;
    case DDERR_NOROTATIONHW:
        strcpy(cTemp, "DDERR_NOROTATIONHW");
        break;
    case DDERR_NOSTRETCHHW:
        strcpy(cTemp, "DDERR_NOSTRETCHHW");
        break;
    case DDERR_NOT4BITCOLOR:
        strcpy(cTemp, "DDERR_NOT4BITCOLOR");
        break;
    case DDERR_NOT4BITCOLORINDEX:
        strcpy(cTemp, "DDERR_NOT4BITCOLORINDEX");
        break;
    case DDERR_NOT8BITCOLOR:
        strcpy(cTemp, "DDERR_NOT8BITCOLOR");
        break;
    case DDERR_NOTEXTUREHW:
        strcpy(cTemp, "DDERR_NOTEXTUREHW");
        break;
    case DDERR_NOVSYNCHW:
        strcpy(cTemp, "DDERR_NOVSYNCHW");
        break;
    case DDERR_NOZBUFFERHW:
        strcpy(cTemp, "DDERR_NOZBUFFERHW");
        break;
    case DDERR_NOZOVERLAYHW:
        strcpy(cTemp, "DDERR_NOZOVERLAYHW");
        break;
    case DDERR_OUTOFCAPS:
        strcpy(cTemp, "DDERR_OUTOFCAPS");
        break;
    case DDERR_OUTOFMEMORY:
        strcpy(cTemp, "DDERR_OUTOFMEMORY");
        break;
    case DDERR_OUTOFVIDEOMEMORY:
        strcpy(cTemp, "DDERR_OUTOFVIDEOMEMORY");
        break;
    case DDERR_OVERLAYCANTCLIP:
        strcpy(cTemp, "DDERR_OVERLAYCANTCLIP");
        break;
    case DDERR_OVERLAYCOLORKEYONLYONEACTIVE:
        strcpy(cTemp, "DDERR_OVERLAYCOLORKEYONLYONEACTIVE");
        break;
    case DDERR_PALETTEBUSY:
        strcpy(cTemp, "DDERR_PALETTEBUSY");
        break;
    case DDERR_COLORKEYNOTSET:
        strcpy(cTemp, "DDERR_COLORKEYNOTSET");
        break;
    case DDERR_SURFACEALREADYATTACHED:
        strcpy(cTemp, "DDERR_SURFACEALREADYATTACHED");
        break;
    case DDERR_SURFACEALREADYDEPENDENT:
        strcpy(cTemp, "DDERR_SURFACEALREADYDEPENDENT");
        break;
    case DDERR_SURFACEBUSY:
        strcpy(cTemp, "DDERR_SURFACEBUSY");
        break;
    case DDERR_CANTLOCKSURFACE:
        strcpy(cTemp, "DDERR_CANTLOCKSURFACE");
        break;
    case DDERR_SURFACEISOBSCURED:
        strcpy(cTemp, "DDERR_SURFACEISOBSCURED");
        break;
    case DDERR_SURFACELOST:
        strcpy(cTemp, "DDERR_SURFACELOST");
        break;
    case DDERR_SURFACENOTATTACHED:
        strcpy(cTemp, "DDERR_SURFACENOTATTACHED");
        break;
    case DDERR_TOOBIGHEIGHT:
        strcpy(cTemp, "DDERR_TOOBIGHEIGHT");
        break;
    case DDERR_TOOBIGSIZE:
        strcpy(cTemp, "DDERR_TOOBIGSIZE");
        break;
    case DDERR_TOOBIGWIDTH:
        strcpy(cTemp, "DDERR_TOOBIGWIDTH");
        break;
    case DDERR_UNSUPPORTED:
        strcpy(cTemp, "DDERR_UNSUPPORTED");
        break;
    case DDERR_UNSUPPORTEDFORMAT:
        strcpy(cTemp, "DDERR_UNSUPPORTEDFORMAT");
        break;
    case DDERR_UNSUPPORTEDMASK:
        strcpy(cTemp, "DDERR_UNSUPPORTEDMASK");
        break;
    case DDERR_INVALIDSTREAM:
        strcpy(cTemp, "DDERR_INVALIDSTREAM");
        break;
    case DDERR_VERTICALBLANKINPROGRESS:
        strcpy(cTemp, "DDERR_VERTICALBLANKINPROGRESS");
        break;
    case DDERR_WASSTILLDRAWING:
        strcpy(cTemp, "DDERR_WASSTILLDRAWING");
        break;
    case DDERR_XALIGN:
        strcpy(cTemp, "DDERR_XALIGN");
        break;
    case DDERR_INVALIDDIRECTDRAWGUID:
        strcpy(cTemp, "DDERR_INVALIDDIRECTDRAWGUID");
        break;
    case DDERR_DIRECTDRAWALREADYCREATED:
        strcpy(cTemp, "DDERR_DIRECTDRAWALREADYCREATED");
        break;
    case DDERR_NODIRECTDRAWHW:
        strcpy(cTemp, "DDERR_NODIRECTDRAWHW");
        break;
    case DDERR_PRIMARYSURFACEALREADYEXISTS:
        strcpy(cTemp, "DDERR_PRIMARYSURFACEALREADYEXISTS");
        break;
    case DDERR_NOEMULATION:
        strcpy(cTemp, "DDERR_NOEMULATION");
        break;
    case DDERR_REGIONTOOSMALL:
        strcpy(cTemp, "DDERR_REGIONTOOSMALL");
        break;
    case DDERR_CLIPPERISUSINGHWND:
        strcpy(cTemp, "DDERR_CLIPPERISUSINGHWND");
        break;
    case DDERR_NOCLIPPERATTACHED:
        strcpy(cTemp, "DDERR_NOCLIPPERATTACHED");
        break;
    case DDERR_NOHWND:
        strcpy(cTemp, "DDERR_NOHWND");
        break;
    case DDERR_HWNDSUBCLASSED:
        strcpy(cTemp, "DDERR_HWNDSUBCLASSED");
        break;
    case DDERR_HWNDALREADYSET:
        strcpy(cTemp, "DDERR_HWNDALREADYSET");
        break;
    case DDERR_NOPALETTEATTACHED:
        strcpy(cTemp, "DDERR_NOPALETTEATTACHED");
        break;
    case DDERR_NOPALETTEHW:
        strcpy(cTemp, "DDERR_NOPALETTEHW");
        break;
    case DDERR_BLTFASTCANTCLIP:
        strcpy(cTemp, "DDERR_BLTFASTCANTCLIP");
        break;
    case DDERR_NOBLTHW:
        strcpy(cTemp, "DDERR_NOBLTHW");
        break;
    case DDERR_NODDROPSHW:
        strcpy(cTemp, "DDERR_NODDROPSHW");
        break;
    case DDERR_OVERLAYNOTVISIBLE:
        strcpy(cTemp, "DDERR_OVERLAYNOTVISIBLE");
        break;
    case DDERR_NOOVERLAYDEST:
        strcpy(cTemp, "DDERR_NOOVERLAYDEST");
        break;
    case DDERR_INVALIDPOSITION:
        strcpy(cTemp, "DDERR_INVALIDPOSITION");
        break;
    case DDERR_NOTAOVERLAYSURFACE:
        strcpy(cTemp, "DDERR_NOTAOVERLAYSURFACE");
        break;
    case DDERR_EXCLUSIVEMODEALREADYSET:
        strcpy(cTemp, "DDERR_EXCLUSIVEMODEALREADYSET");
        break;
    case DDERR_NOTFLIPPABLE:
        strcpy(cTemp, "DDERR_NOTFLIPPABLE");
        break;
    case DDERR_CANTDUPLICATE:
        strcpy(cTemp, "DDERR_CANTDUPLICATE");
        break;
    case DDERR_NOTLOCKED:
        strcpy(cTemp, "DDERR_NOTLOCKED");
        break;
    case DDERR_CANTCREATEDC:
        strcpy(cTemp, "DDERR_CANTCREATEDC");
        break;
    case DDERR_NODC:
        strcpy(cTemp, "DDERR_NODC");
        break;
    case DDERR_WRONGMODE:
        strcpy(cTemp, "DDERR_WRONGMODE");
        break;
    case DDERR_IMPLICITLYCREATED:
        strcpy(cTemp, "DDERR_IMPLICITLYCREATED");
        break;
    case DDERR_NOTPALETTIZED:
        strcpy(cTemp, "DDERR_NOTPALETTIZED");
        break;
    case DDERR_UNSUPPORTEDMODE:
        strcpy(cTemp, "DDERR_UNSUPPORTEDMODE");
        break;
    case DDERR_NOMIPMAPHW:
        strcpy(cTemp, "DDERR_NOMIPMAPHW");
        break;
    case DDERR_INVALIDSURFACETYPE:
        strcpy(cTemp, "DDERR_INVALIDSURFACETYPE");
        break;
    case DDERR_NOOPTIMIZEHW:
        strcpy(cTemp, "DDERR_NOOPTIMIZEHW");
        break;
    case DDERR_NOTLOADED:
        strcpy(cTemp, "DDERR_NOTLOADED");
        break;
    case DDERR_NOFOCUSWINDOW:
        strcpy(cTemp, "DDERR_NOFOCUSWINDOW");
        break;
    case DDERR_DCALREADYCREATED:
        strcpy(cTemp, "DDERR_DCALREADYCREATED");
        break;
    case DDERR_NONONLOCALVIDMEM:
        strcpy(cTemp, "DDERR_NONONLOCALVIDMEM");
        break;
    case DDERR_CANTPAGELOCK:
        strcpy(cTemp, "DDERR_CANTPAGELOCK");
        break;
    case DDERR_CANTPAGEUNLOCK:
        strcpy(cTemp, "DDERR_CANTPAGEUNLOCK");
        break;
    case DDERR_NOTPAGELOCKED:
        strcpy(cTemp, "DDERR_NOTPAGELOCKED");
        break;
    case DDERR_MOREDATA:
        strcpy(cTemp, "DDERR_MOREDATA");
        break;
    case DDERR_EXPIRED:
        strcpy(cTemp, "DDERR_EXPIRED");
        break;
    case DDERR_VIDEONOTACTIVE:
        strcpy(cTemp, "DDERR_VIDEONOTACTIVE");
        break;
    case DDERR_DEVICEDOESNTOWNSURFACE:
        strcpy(cTemp, "DDERR_DEVICEDOESNTOWNSURFACE");
        break;
    default:
        strcpy(cTemp, "Error type unknown");
        break;
    }

    MessageBeep(0);
    wsprintfA(gText,
              "DirectDraw Error (%d):\n\n  '%s'\n\n  File: '%s'\n  Line: %d",
              HRESULT_CODE(iDDErr),
              cTemp,
              cFile,
              iLine);
    ShutDown(gText);
    __inside__ = false;
}

#line 873
static void DDCleanUpWinGraphics()
{
    HRESULT result;

    if (lpDD) {
        // The desktop gets its display mode back before anything is
        // released.
        result = lpDD->RestoreDisplayMode();

        if (lpClipper) {
            if (lpFrontBuffer) {
                result = lpFrontBuffer->SetClipper(NULL);
                if (result != DD_OK
                    && result != DDERR_NOCLIPPERATTACHED)
                    DDSD(result,
                             __FILE__, __LINE__);
            }
            result = lpClipper->Release();
            lpClipper = NULL;
        }

        if (lpFrontBuffer) {
            result = lpFrontBuffer->Release();
            lpFrontBuffer = NULL;
        }
        if (lpBackBuffer) {
            result = lpBackBuffer->Release();
            lpBackBuffer = NULL;
            delete Era::s_field;
            Era::s_field = NULL;
        }
        DDReleaseMouseSurfaces();

#line 915
        result = lpDD->SetCooperativeLevel(hwndApp, DDSCL_NORMAL);
        if (result != DD_OK)
            DDSD(result,
                     __FILE__, __LINE__);
        result = lpDD->Release();
        lpDD = NULL;
    }
}

// Debug only. The trace naming each lost surface before it is restored.
i32 DDRestoreSurfaces()
{
    i32 result;

    if (lpFrontBuffer && lpFrontBuffer->IsLost() == DDERR_SURFACELOST) {
#ifdef _DEBUG
        OutputDebugString("DDRestoreSurfaces: lpFrontBuffer\n");
#endif
        result = lpFrontBuffer->Restore();
        if (result)
            return result;
    }
    if (lpBackBuffer && lpBackBuffer->IsLost() == DDERR_SURFACELOST) {
#ifdef _DEBUG
        OutputDebugString("DDRestoreSurfaces: lpBackBuffer\n");
#endif
        result = lpBackBuffer->Restore();
        if (result)
            return result;
    }
    if (MouseSurface
        && MouseSurface->IsLost() == DDERR_SURFACELOST) {
#ifdef _DEBUG
        OutputDebugString("DDRestoreSurfaces: MouseSurface\n");
#endif
        result = MouseSurface->Restore();
        if (result)
            return result;
    }
    if (SaveMouseSurface
        && SaveMouseSurface->IsLost() == DDERR_SURFACELOST) {
#ifdef _DEBUG
        OutputDebugString("DDRestoreSurfaces: SaveMouseSurface\n");
#endif
        result = SaveMouseSurface->Restore();
        if (result)
            return result;
    }
    if (MouseWorkSurface
        && MouseWorkSurface->IsLost() == DDERR_SURFACELOST) {
#ifdef _DEBUG
        OutputDebugString("DDRestoreSurfaces: MouseWorkSurface\n");
#endif
        result = MouseWorkSurface->Restore();
        if (result)
            return result;
    }
    return 0;
}

// Size the window around the client area with a menu. Keep the
// position saved in the preferences.
void ResizeWindow(i32 windowX, i32 windowY)
{
    if (!gConfig.wc.bFullScreen) {
        RECT windowRect = {0, 0, Era::displayWidth(), Era::displayHeight()};
        AdjustWindowRectEx(&windowRect, WINDOWED_WINDOW_STYLE, 1, 0);
        Era::fitWindow(windowX, windowY, windowRect.right - windowRect.left,
                       windowRect.bottom - windowRect.top);
        MoveWindow(hwndApp, windowX, windowY,
                   windowRect.right - windowRect.left,
                   windowRect.bottom - windowRect.top, 1);
        WritePrefs();
    }
}

// Pause playback and preserve the screen across the mode change. A
// desktop other than 16-bit forces full screen. Even at 16 bits the
// RGB masks can change, so convert the saved pixels and cached artwork
// if the new masks differ.
static bool DDSetFullScreenStatus(i32 iNewStatus)
{
    const i32 left = Era::fieldLeft(), top = Era::fieldTop();
    Bitmap16Bit saved_bitmap(Era::displayWidth(), Era::displayHeight());

    if (gConfig.wc.bFullScreen == iNewStatus)
        return true;
    if (g_switchingDisplayMode)
        return false;

    bool result = true;
    g_switchingDisplayMode = 1;
    if (MP3stream)
        AIL_pause_stream(MP3stream, 1);
    VideoPause();
    Sleep(100);

    u32 savedRed = 0;
    u32 savedGreen = 0;
    u32 savedBlue = 0;
    if (!gbClosingApp) {
        if (Bitmap16Bit* display = Era::battleDisplay()) {
            // A picker can straddle the field. Keep both halves, including
            // any changes to the field made since the last presentation.
            saved_bitmap.Grab(display, 0, 0);
            gpWindowManager->screenBitmap->Draw(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                                                &saved_bitmap, left, top, false);
        } else
            saved_bitmap.Grab(gpWindowManager->screenBitmap, 0, 0);
        savedRed = Bitmap16Bit::red_mask;
        savedGreen = Bitmap16Bit::green_mask;
        savedBlue = Bitmap16Bit::blue_mask;
    }

    DDCleanUpWinGraphics();
    g_switchingDisplayMode = 0;

    bool desktopOk = GetDesktopInfo();
    if (Era::s_wide && (GetDesktopWidth() < Era::WideWidth || GetDesktopHeight() < Era::WideHeight))
        desktopOk = false;
    if (iNewStatus == 0 && !desktopOk) {
        iNewStatus = 1;
        result = false;
    }
    setDisplayStyle(iNewStatus);
    DDInitGraphics(desktopOk);
    if (gConfig.wc.bFullScreen != iNewStatus)
        result = false;
    g_switchingDisplayMode = 1;

    if (!gbClosingApp) {
        if (savedRed != Bitmap16Bit::red_mask || savedGreen != Bitmap16Bit::green_mask
            || savedBlue != Bitmap16Bit::blue_mask) {
            // Six green bits distinguish RGB565 from RGB555.
            enum { GREEN_MASK_565 = 0x7e0 };
            const i32 oldGreenBits = savedGreen == GREEN_MASK_565 ? BITMAP_GREEN_BITS_565 : BITMAP_GREEN_BITS_1555;
            saved_bitmap.Remap(oldGreenBits);
            Era::remapBattleBars(oldGreenBits);
            ResourceManager::RemapGraphics();
        }
        if (Bitmap16Bit* display = Era::battleDisplay())
            saved_bitmap.Draw(0, 0, Era::displayWidth(), Era::displayHeight(), display, 0, 0, false);
        else if (left)
            Era::closeBattleBars(); // The new display supports only 800 x 600.
        saved_bitmap.Draw(left, top, SCREEN_WIDTH, SCREEN_HEIGHT,
                          gpWindowManager->screenBitmap, 0, 0, false);
    }

    gpMouseManager->Reset();
    gpMouseManager->ReloadFrame();

    ResizeWindow(gConfig.wc.winX, gConfig.wc.winY);

    KBChangeMenu(NULL);
    VideoRealignBuffers();
    if (MP3stream)
        AIL_pause_stream(MP3stream, 0);
    VideoResume();
    Sleep(100);
    g_switchingDisplayMode = 0;
    return result;
}

bool GetDesktopInfo()
{
    HDC desktopDC = GetDC(NULL);
    if (desktopDC) {
        giMainVideoModeColorDepth = GetDeviceCaps(desktopDC, BITSPIXEL);
        giMainVideoModeWidth = GetDeviceCaps(desktopDC, HORZRES);
        giMainVideoModeHeight = GetDeviceCaps(desktopDC, VERTRES);
        ReleaseDC(NULL, desktopDC);
        return giMainVideoModeColorDepth == SCREEN_BITS_PER_PIXEL;
    }
    return false;
}

i32 GetDesktopWidth()
{
    return giMainVideoModeWidth;
}

i32 GetDesktopHeight()
{
    return giMainVideoModeHeight;
}

void InitGraphics()
{
    DDInitGraphics(false);
}

// Never read. BeginPaint's device context kept in the hdc parameter.
// Debug only. An OutputDebugString trace of the paint rectangle.
i32 AppPaint(HWND hwnd, HDC hdc)
{
    PAINTSTRUCT ps;
    RECT clientRect;

    hdc = BeginPaint(hwnd, &ps);
    if (!ps.rcPaint.right || !ps.rcPaint.bottom) {
        GetClientRect(hwnd, &clientRect);
        ps.rcPaint = clientRect;
    }
    if (ps.rcPaint.right - ps.rcPaint.left > 0
        && ps.rcPaint.bottom - ps.rcPaint.top > 0) {
#ifdef _DEBUG
        char cTemp[200];
        sprintf(cTemp,
                "AppPaint: ps.rcPaint - left = %d, top = %d, right = %d, bottom = %d.\n",
                ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right,
                ps.rcPaint.bottom);
        OutputDebugString(cTemp);
#endif
        OffsetRect(&ps.rcPaint, -Era::fieldLeft(), -Era::fieldTop());
        RobAppBlit(&ps.rcPaint);
    }
    EndPaint(hwnd, &ps);
    return 1;
}

void CleanUpWinGraphics()
{
    DDCleanUpWinGraphics();
}

bool SetFullScreenStatus(i32 bFullScreenOn)
{
    if (gbInSmackMgr)
        return false;
    if (bFullScreenOn == gConfig.wc.bFullScreen)
        return true;

    bool changed = DDSetFullScreenStatus(bFullScreenOn);
    if (Era::battleDisplay())
        Era::updateMargin(-Era::fieldLeft(), -Era::fieldTop(), Era::displayWidth(), Era::displayHeight());
    else
        gpWindowManager->UpdateScreen();
    if (bFullScreenOn && gConfig.wc.bFullScreen)
        gpMouseManager->Update(true);
    WritePrefs();
    return changed;
}
