#include "prefs.h"
#include "va.h"

#include "platform.h"
#include <ddraw.h>
#include <string.h>
// Dead in retail (debug build only; SoD 3.1, unconfirmed in Complete): the
// header of AppPaint's trace.
#ifdef _DEBUG
#include <stdio.h>
#endif

#include "wingraph.h"

#include "bitmap16.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcemanager.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "winmgr.h"

// DC's PixelFormat, one complete SDK object. GetPixelFormat writes all
// 32 bytes; its masks are members, not separate mousemgr-owned globals.
DATA(0x0068c850) DDPIXELFORMAT PixelFormat = {
    sizeof(DDPIXELFORMAT), DDPF_RGB
};
// Private desktop metrics, written as one consecutive triple by
// GetDesktopInfo's three GetDeviceCaps calls (BITSPIXEL, HORZRES, VERTRES)
// and read back by the two six-byte accessors below. Descriptive names from
// those API queries; the original storage names are not recovered.
DATA(0x0068c870)
static int g_desktopBitsPerPixel = 16;
DATA(0x0068c874)
static int g_desktopWidth = 800;
DATA(0x0068c878)
static int g_desktopHeight = 600;

// DirectDraw's lifecycle cells. The primary/back surfaces are public because
// the blitters consume them; the DirectDraw and clipper interfaces remain
// private to this compiland.
// Defined with zeros, in this order: retail lays them out behind
// wingraph's walk-ordered .bss in definition order (docs/vc6/data-layout.md),
// and Dreamcast's wingraph.cpp keeps lpDD .. MouseWorkSurface in its .data
// in the same order.
DATA(0x006aacb4) static int g_switchingDisplayMode = 0;
DATA(0x006aacb8) static IDirectDraw* lpDD = NULL;
DATA(0x006aacbc) IDirectDrawSurface* lpFrontBuffer = NULL;
DATA(0x006aacc0) IDirectDrawSurface* lpBackBuffer = NULL;
// mousemgr's LoadFrame targets, wingraph.obj's in Dreamcast and in retail.
// DC's MouseSurface family uses Surface4/DDSURFACEDESC2. Complete instead
// creates all three through IDirectDraw::CreateSurface in DDInitGraphics
// (0x6014f0 +0x21d/+0x2bd/+0x310), without QueryInterface. They are v1
// surfaces, matching LoadFrame's retail 108-byte DDSURFACEDESC. A v4 cast
// was an incorrect cross-platform type bridge, not an SDK size exception.
DATA(0x006aacc4) IDirectDrawSurface* MouseSurface = NULL;
DATA(0x006aacc8) IDirectDrawSurface* SaveMouseSurface = NULL;
DATA(0x006aaccc) IDirectDrawSurface* MouseWorkSurface = NULL;
DATA(0x006aacd0) static IDirectDrawClipper* g_ddClipper = NULL;

// Dreamcast winmgr.cpp:112. This shared bitmap references
// the locked DirectDraw back surface. heroWindowManager::Open reads its
// Width/Height/Pitch/map at +0x24/+0x28/+0x2c/+0x30; those interior addresses
// are not independent globals. DirectDraw surface creation/recovery updates
// the same object's reference.
DATA(0x006aac70) Bitmap16Bit InitWin(0, 0);

// Players.pal and game.pal results stored by oldmain, before any dialogs:
// wingraph.obj's in Dreamcast and in retail's .bss.
DATA(0x006aaca8) TPalette16* gPlayerPalette;
DATA(0x006aacac) TPalette24* gPlayerPalette24;
DATA(0x006aacb0) TPalette16* gGamePalette;

// The two player-colour painters, the first rows of wingraph.obj. Both copy
// the LAST 32 palette entries - the player-colour range - out of the
// Players.pal resource oldmain loaded, indexed by player: 32 RGB555 words
// for the 16-bit target, 32 RGB triples for the 24-bit one. The +0x1c
// source bias is the resource head both TPalette16 and TPalette24 carry,
// and the destination offsets (0x1c0 and 0x2bc) fix entry 224 as the
// range's first colour in each layout. DC proves unsigned short* and
// TPalette24& parameters.
VA(0x005ffe20, 0x1E)
DC_ADDRESS(0x198af4, 0x26)
MAC_ADDRESS(0x20c684, 0x44)  // anchor-caller(bitmapBorder/button::SetPlayerPaletteColors) + dc-order-map
OD_ADDRESS(0x72bd20, 0x34)
DC_LOC(72, 9)
void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer)
{
    memcpy(pPalette + 224, &gPlayerPalette->Palette[whichPlayer * 32],
           32 * sizeof(unsigned short));
}

VA(0x005ffe40, 0x22)
DC_ADDRESS(0x198b1c, 0x2a)
MAC_ADDRESS(0x20c6c8, 0x44)  // anchor-caller(bitmapBorder::SetPlayerPaletteColors) + dc-order-map
OD_ADDRESS(0x72bd70, 0x37)
DC_LOC(83, 7)
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer)
{
    memcpy(pal.Palette + 224 * 3, gPlayerPalette24->Palette + whichPlayer * 32 * 3,
           32 * 3);
}

// DC DDSD and DDCleanUpWinGraphics are (static) procedures of this file.
// SoD 3.1 /Od calls DDCreateSurface (0x72cbb0) and DDInitGraphics
// (0x72e6f0) without incremental-link jumps, so they are file-local as
// well. mousemgr.h declares the static DDSetFullScreenStatus its
// mouseManager friendship names.
//
// Every DDSD call passes __FILE__ and __LINE__, so each function that
// makes one starts with a #line giving the line of its opening brace in
// the original WINGRAPH.CPP. Evidence: SoD 3.1's /ZI build passes
// __LINE__ as a per-function line variable (0x8181a4..0x8181cc, holding
// the brace's line) plus an offset, and Complete's literals are the same
// sums, so both builds had the same line numbers. They also give the
// source order Dreamcast's line table shows: DDCreatePrimary 100,
// DDSetupClipper 120, DDInitGraphics 145, RobAppBlit 204,
// DDRestoreFrontBuffer 336, DDBlitFromFront 466, DDBlit 526,
// DDCreateSurface 585, DDCreateMouseSurfaces 635, DDCleanUpWinGraphics 874.
static void DDSD(int iDDErr, char* cFile, int iLine);
static void DDCleanUpWinGraphics();
static IDirectDrawSurface* DDCreateSurface(unsigned long width,
                                           unsigned long height,
                                           int bPrimary);
static void DDInitGraphics();
static void DDCreateMouseSurfaces();

// DDCreatePrimary and DDSetupClipper are ordinary source-static helpers.
// DC DDInitGraphics calls them at 231/247, on opposite sides of the pixel
// format publication; inlined in DDInitGraphics, with v1 interfaces in place
// of the port's Surface4 API. The WinCE DDSetupClipper body is empty, while
// the PC clipper calls are live.
DC_ADDRESS(0x198b48, 0x1e)
DC_LOC(109, 18)
#line 99
static void DDCreatePrimary()
{
    HRESULT result;

    lpFrontBuffer = DDCreateSurface(800, 600, 1);

    // A clipper left over from windowed mode comes off the new primary.
    if (g_ddClipper) {
        result = lpFrontBuffer->SetClipper(NULL);
        if (result != DD_OK && result != DDERR_NOCLIPPERATTACHED)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        g_ddClipper->Release();
        g_ddClipper = NULL;
    }
}

DC_ADDRESS(0x198b68, 0x64)
DC_LOC(130, 23)
#line 119
static void DDSetupClipper()
{
    HRESULT result;

    if (!gConfig.wc.bFullScreen) {
        // In a window the primary is clipped to the game window, so
        // blits cannot draw over other applications.
        result = lpDD->CreateClipper(0, &g_ddClipper, NULL);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

        result = g_ddClipper->SetHWnd(0, hwndApp);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

        result = lpFrontBuffer->SetClipper(g_ddClipper);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    }
}

VA(0x006014f0, 0x32F)  // wrapper tail-jump + DirectDrawCreate lifecycle
#line 144
static void DDInitGraphics()
{
    HRESULT result;

    if (g_switchingDisplayMode)
        return;

    result = DirectDrawCreate(NULL, &lpDD, NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    if (gConfig.wc.bFullScreen) {
        result = lpDD->SetCooperativeLevel(hwndApp,
            DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        result = lpDD->SetDisplayMode(800, 600, 16);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    } else {
        result = lpDD->SetCooperativeLevel(hwndApp,
                                           DDSCL_NORMAL);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    }

    DDCreatePrimary();
    lpFrontBuffer->GetPixelFormat(&PixelFormat);

    ResourceManager::SetPixelFormat(
        PixelFormat.dwRBitMask, PixelFormat.dwGBitMask, PixelFormat.dwBBitMask);
    SmackManager::SetPixelFormat(
        PixelFormat.dwRBitMask, PixelFormat.dwGBitMask, PixelFormat.dwBBitMask);

    DDSetupClipper();

    lpBackBuffer = DDCreateSurface(800, 600, 0);

    DDCreateMouseSurfaces();
}

// The screen blit: unlock the back buffer, put the damaged rectangle up on
// the primary, and lock the back buffer again with both Bitmap16Bit views
// re-referenced to wherever it landed. When the damaged rectangle overlaps
// the saved mouse rectangle the pointer has to be composited into the back
// buffer first and lifted out again afterwards, which is the whole middle of
// the body; the empty spin on the mouse manager's busy test is the game's.
//
// Evidence: SoD 3.1 /Od 0x72bdc0 declares result, the screen rectangle, the
// origin, the pointer and source rectangles (frame -4..-0x3c) ahead of the
// two surface descriptions, tests the no-overlap case first, waits on the
// private mouseManager::isBusy and copies the pointer area with DDBlit and
// DDBLT_WAIT. The Mac port has its own opaque blit for those two copies
// (0x20ca9c); Windows calls DDBlit.
VA(0x005ffe70, 0x35C)
DC_ADDRESS(0x198d5c, 0x2d0)
MAC_ADDRESS(0x20c80c, 0x290)  // anchor-caller(AppPaint, winmgr's five UpdateScreen/fade sites) + wingraph statics
DC_LOC(260, 107)
#line 203
void RobAppBlit(tagRECT* comb_rect)
{
    HRESULT result;
    RECT screenRect;
    POINT window_origin;
    RECT pointerRect;
    RECT sourceRect;

    if (IsIconic(hwndApp))
        return;

    if (!lpDD)
        return;
    if (comb_rect->right <= comb_rect->left
        || comb_rect->bottom <= comb_rect->top)
        return;

    result = lpBackBuffer->Unlock(NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

    screenRect = *comb_rect;
    window_origin.x = 0;
    window_origin.y = 0;
    ClientToScreen(hwndApp, &window_origin);
    OffsetRect(&screenRect, window_origin.x, window_origin.y);

    if (gpMouseManager->LastDraw.right <= comb_rect->left
        || comb_rect->right <= gpMouseManager->LastDraw.left
        || gpMouseManager->LastDraw.bottom <= comb_rect->top
        || comb_rect->bottom <= gpMouseManager->LastDraw.top) {
        DDBlit(lpFrontBuffer, screenRect, lpBackBuffer, *comb_rect, DDBLT_WAIT);
    } else {
        if (gpMouseManager) {
            while (gpMouseManager->isBusy())
                ;
            IntersectRect(&pointerRect, comb_rect,
                          &gpMouseManager->LastDraw);
            sourceRect = pointerRect;
            OffsetRect(&sourceRect, -gpMouseManager->LastDraw.left,
                       -gpMouseManager->LastDraw.top);
            DDBlit(SaveMouseSurface, sourceRect, lpBackBuffer, pointerRect,
                   DDBLT_WAIT);
            if (gpMouseManager->IsVis() && gpMouseManager->Sprite
                && gpMouseManager->GetFrame() >= 0) {
                DDSURFACEDESC surfaceDesc;
                memset(&surfaceDesc, 0, sizeof(surfaceDesc));
                surfaceDesc.dwSize = sizeof(surfaceDesc);
#line 278
                result = lpBackBuffer->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
                if (result != DD_OK)
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
                gpMouseManager->Sprite->Draw(0, gpMouseManager->GetFrame(),
                    pointerRect.left - gpMouseManager->ImageX,
                    pointerRect.top - gpMouseManager->ImageY,
                    pointerRect.right - pointerRect.left, pointerRect.bottom - pointerRect.top,
                    static_cast<unsigned short*>(surfaceDesc.lpSurface),
                    pointerRect.left, pointerRect.top, surfaceDesc.dwWidth,
                    surfaceDesc.dwHeight, surfaceDesc.lPitch, false, true);
                result = lpBackBuffer->Unlock(NULL);
                if (result != DD_OK)
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
            }
        }

        DDBlit(lpFrontBuffer, screenRect, lpBackBuffer, *comb_rect, DDBLT_WAIT);

        if (gpMouseManager && gpMouseManager->IsVis()
            && gpMouseManager->Sprite && gpMouseManager->GetFrame() >= 0) {
            DDBlit(lpBackBuffer, pointerRect, SaveMouseSurface, sourceRect,
                   DDBLT_WAIT);
        }
    }

    DDSURFACEDESC surfaceDesc;
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
#line 315
    result = lpBackBuffer->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

    if (gpWindowManager->screenBitmap) {
        gpWindowManager->screenBitmap->reference(
            surfaceDesc.dwWidth, surfaceDesc.dwHeight, surfaceDesc.lPitch,
            static_cast<unsigned short*>(surfaceDesc.lpSurface));
    }
    InitWin.reference(
        surfaceDesc.dwWidth, surfaceDesc.dwHeight, surfaceDesc.lPitch,
        static_cast<unsigned short*>(surfaceDesc.lpSurface));
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
}

// The DDERR_WRONGMODE recovery DDBlit's two primary-surface loops call when
// Restore reports the display mode changed underneath the game. If we were
// already fullscreen the mode is simply re-asserted and the primary
// restored; otherwise the primary and its clipper are dropped, the desktop
// caps re-read, and - unless the desktop is itself 16-bit - the window is
// pushed into fullscreen (popup style, topmost, no menu) with the blit's own
// rectangle re-origined against the moved client area, which is why the
// caller hands its working copy in. The windowed recovery rebuilds the
// primary and writes preferences when it switches into fullscreen.
//
// DC DDRestoreFrontBuffer:725/729/733 calls SetCooperativeLevel,
// SetDisplayMode and primary Restore in that order; :775 creates a primary
// surface. Complete has the same recovery sequence plus the PC
// windowed-mode/clipper path WinCE elides. DC's mutable tagRECT& parameter
// fits the OffsetRect use. GetDesktopInfo is an ordinary same-TU call,
// inlined.
VA(0x006003c0, 0x22D)  // recovery sequence + first-caller static emission
DC_ADDRESS(0x1990e4, 0x86)
DC_LOC(719, 74)
#line 335
static void DDRestoreFrontBuffer(tagRECT& dst_rect)
{
    HRESULT result;
    if (gConfig.wc.bFullScreen) {
        result = lpDD->SetCooperativeLevel(hwndApp,
            DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        result = lpDD->SetDisplayMode(800, 600, 16);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        result = lpFrontBuffer->Restore();
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        return;
    }

    bool desktopIsHighColor = GetDesktopInfo();

    result = lpFrontBuffer->SetClipper(NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    lpFrontBuffer->Release();
    lpFrontBuffer = NULL;

    if (!desktopIsHighColor) {
        POINT origin;
        origin.x = 0;
        origin.y = 0;
        ScreenToClient(hwndApp, &origin);
        OffsetRect(&dst_rect, origin.x, origin.y);

        g_ddClipper->Release();
        g_ddClipper = NULL;

        gConfig.wc.bFullScreen = 1;
        SetWindowLongA(hwndApp, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowLongA(hwndApp, GWL_EXSTYLE, WS_EX_TOPMOST);
        KBChangeMenu(NULL);
        result = lpDD->SetCooperativeLevel(hwndApp,
            DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        result = lpDD->SetDisplayMode(800, 600, 16);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    }

    lpFrontBuffer = DDCreateSurface(800, 600, 1);

    // Still windowed: the clipper goes back on; a switch is saved.
    if (!gConfig.wc.bFullScreen) {
        result = lpFrontBuffer->SetClipper(g_ddClipper);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    } else {
        WritePrefs();
    }
}

// The copy onto the primary surface. Its rectangle arrives by value
// because the DDERR_WRONGMODE recovery re-origins it in place, and the
// primary is re-read at each use. Complete expands it into DDBlit.
//
// Evidence: SoD 3.1 /Od 0x72c510, called from DDBlit 0x72c3b1. Complete's
// DDBlit passes 436 and 443 to DDSD, lines of this function (its line
// variable 0x8181ac holds 407), not of DDBlit (526).
// Dead in retail (debug build only; SoD 3.1 /Od 0x72c510, unconfirmed in
// Complete): OutputDebugString traces of the lost surface and the mode
// change.
// Chinese SoD 3.1 (not in Complete or English SoD 3.0/3.1): the loop runs
// while Blt fails, traces DDERR_SURFACEBUSY and returns, and passes any
// other error to DDSD; see docs/versions/sod-3.1-chs.md.
#line 405
static void DDBlitToFront(tagRECT dst_rect, IDirectDrawSurface* src_surface,
                          const tagRECT& src_rect, unsigned long flags)
{
    HRESULT hr;
    DWORD time = GameTime::Get();
    HRESULT result;

    do {
        hr = lpFrontBuffer->Blt(&dst_rect, src_surface,
                                const_cast<RECT*>(&src_rect), flags, NULL);
        if (hr == DDERR_SURFACELOST) {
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
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
            }

            if (src_surface->IsLost() == DDERR_SURFACELOST) {
                result = DDRestoreSurfaces();
                if (result != DD_OK)
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
            }
        } else if (hr == DDERR_SURFACEBUSY) {
#ifdef _DEBUG
            OutputDebugString("DDBlitToFront: DDERR_SURFACEBUSY\n");
#endif
            return;
        } else if (hr != DD_OK)
#line 455
            DDSD(hr, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    } while (hr != DD_OK);
}

// The copy out of the primary surface. DC keeps it as a source-static
// stub, DDBlitFromFront(IDirectDrawSurface4*, const tagRECT&, tagRECT,
// unsigned long) at wingraph.cpp:861, called from DDBlit:971 when the
// source is the primary; WinCE cannot read the front buffer, so its body is
// empty there. The source rectangle arrives by value because the
// DDERR_WRONGMODE recovery re-origins it in place, and the primary is the
// implied source, re-read at each use.
// Dead in retail (debug build only; SoD 3.1 /Od 0x72ca10, unconfirmed in
// Complete): OutputDebugString traces of the lost surface and the mode
// change.
// Chinese SoD 3.1 (not in Complete or English SoD 3.0/3.1): the loop runs
// while Blt fails, traces DDERR_SURFACEBUSY and returns, and passes any
// other error to DDSD; see docs/versions/sod-3.1-chs.md.
DC_ADDRESS(0x19916c, 0x4)
DC_LOC(861, 2)  // DC stub
#line 463
static void DDBlitFromFront(IDirectDrawSurface* dstSurface,
                            const tagRECT& dstRect, tagRECT srcRect,
                            unsigned long flags)
{
    HRESULT hr;
    DWORD time = GameTime::Get();
    HRESULT result;

    do {
        hr = dstSurface->Blt(const_cast<RECT*>(&dstRect), lpFrontBuffer,
                             &srcRect, flags, NULL);
        if (hr == DDERR_SURFACELOST) {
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
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
            }

            if (dstSurface->IsLost() == DDERR_SURFACELOST) {
                result = DDRestoreSurfaces();
                if (result != DD_OK)
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
            }
        } else if (hr == DDERR_SURFACEBUSY) {
#ifdef _DEBUG
            OutputDebugString("DDBlitFromFront: DDERR_SURFACEBUSY\n");
#endif
            return;
        } else if (hr != DD_OK)
#line 514
            DDSD(hr, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    } while (hr != DD_OK);
}

// Every surface-to-surface copy in the game goes through here: a copy onto
// or out of the primary goes to its own helper, and any other copy is one
// retry loop: blit, and while DirectDraw answers DDERR_SURFACELOST, restore
// the surfaces and blit again. The discarded GameTime::Get() before the
// loop is the game's.
//
// DC's interface is IDirectDrawSurface4; Complete's DirectDrawCreate returns
// IDirectDraw v1 and every surface comes from its v1 CreateSurface, so
// DDBlit keeps its source interface and retry scopes with the Windows
// surface type. DC's signature also proves both rectangles are const
// references (udst_rect/usrc_rect), not nullable pointers.
// Dead in retail (debug build only; SoD 3.1 /Od 0x72c360, unconfirmed in
// Complete): an OutputDebugString trace of a lost surface.
// Chinese SoD 3.1 (not in Complete or English SoD 3.0/3.1): the loop runs
// while Blt fails, traces DDERR_SURFACEBUSY and returns, and passes any
// other error to DDSD; see docs/versions/sod-3.1-chs.md.
VA(0x006001d0, 0x1E1)
DC_ADDRESS(0x199170, 0x140)
MAC_ADDRESS(0x217e10, 0x1d0)  // anchor-caller(mousemgr, six sites) + header identification
DC_LOC(931, 80)
#line 523
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& dstRect,
            IDirectDrawSurface* src_surface, const tagRECT& srcRect,
            unsigned long flags)
{
    HRESULT hr;
    DWORD time;
    HRESULT result;

    if (IsRectEmpty(&srcRect))
        return;

    if (dst_surface == lpFrontBuffer) {
        DDBlitToFront(dstRect, src_surface, srcRect, flags);
        return;
    }

    if (src_surface == lpFrontBuffer) {
        DDBlitFromFront(dst_surface, dstRect, srcRect, flags);
        return;
    }

    time = GameTime::Get();
    do {
        hr = dst_surface->Blt(const_cast<RECT*>(&dstRect), src_surface,
                              const_cast<RECT*>(&srcRect), flags, NULL);
        if (hr == DDERR_SURFACELOST) {
#ifdef _DEBUG
            OutputDebugString("DDBlit: DDERR_SURFACELOST\n");
#endif
#line 560
            result = DDRestoreSurfaces();
            if (result != DD_OK)
                DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                         "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        } else if (hr == DDERR_SURFACEBUSY) {
#ifdef _DEBUG
            OutputDebugString("DDBlit: DDERR_SURFACEBUSY\n");
#endif
            return;
        } else if (hr != DD_OK)
#line 575
            DDSD(hr, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
    } while (hr != DD_OK);
}

VA(0x006005f0, 0xE4)
DC_ADDRESS(0x1992b0, 0x1e0)
DC_LOC(1013, 91)
#line 582
static IDirectDrawSurface* DDCreateSurface(unsigned long width,
                                           unsigned long height,
                                           int bPrimary)
{
    DDSURFACEDESC surfaceDesc;
    HRESULT result;
    IDirectDrawSurface* surface;

    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);

    if (bPrimary) {
        // The primary is the display itself and has no size of its own.
        surfaceDesc.dwFlags = DDSD_CAPS;
        surfaceDesc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    } else {
        // Every other surface is an off-screen buffer in system memory.
        surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
        surfaceDesc.ddsCaps.dwCaps =
            DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        surfaceDesc.dwHeight = height;
        surfaceDesc.dwWidth = width;
    }

    result = lpDD->CreateSurface(&surfaceDesc, &surface, NULL);
    if (result != DD_OK)
        DDSD(result,
             DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                          "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"),
             __LINE__);

    if (!bPrimary) {
        // Lock it once: both 16-bit bitmaps draw straight into its memory.
        result = surface->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

        if (gpWindowManager->screenBitmap) {
            gpWindowManager->screenBitmap->reference(
                surfaceDesc.dwWidth, surfaceDesc.dwHeight, surfaceDesc.lPitch,
                static_cast<unsigned short*>(surfaceDesc.lpSurface));
        }
        InitWin.reference(
            surfaceDesc.dwWidth, surfaceDesc.dwHeight, surfaceDesc.lPitch,
            static_cast<unsigned short*>(surfaceDesc.lpSurface));
    }

    return surface;
}

// DC DDInitGraphics:248 and DDCleanUpWinGraphics:1524 retain these ordinary
// source-static calls; inlined in DDInitGraphics/DDCleanUpWinGraphics.
// DDSURFACEDESC (108 bytes) is the v1 API replacement for DC's
// DDSURFACEDESC2. Original names: DDCreateMouseSurfaces,
// DDReleaseMouseSurfaces; locals ddsd and color_key. DC:1256 calls RGBto16
// separately for both key endpoints.
DC_ADDRESS(0x199598, 0x134)
DC_LOC(1238, 49)
#line 634
static void DDCreateMouseSurfaces()
{
    DDSURFACEDESC surfaceDesc;
    HRESULT result;

    // The pointer image, drawn with cyan as its transparent colour.

    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);

    surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    surfaceDesc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    surfaceDesc.dwHeight = 64;
    surfaceDesc.dwWidth = 64;
    result = lpDD->CreateSurface(&surfaceDesc, &MouseSurface, NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

    DDCOLORKEY color_key;
    color_key.dwColorSpaceLowValue = RGBto16(0, 255, 255);
    color_key.dwColorSpaceHighValue = RGBto16(0, 255, 255);
    MouseSurface->SetColorKey(DDCKEY_SRCBLT, &color_key);
    // The screen under the pointer, saved while it is drawn.
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);

    surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    surfaceDesc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    surfaceDesc.dwHeight = 64;
    surfaceDesc.dwWidth = 64;
    result = lpDD->CreateSurface(&surfaceDesc, &SaveMouseSurface, NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);

    // The surface the pointer is composited in, twice the image size
    // each way.
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);

    surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    surfaceDesc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    surfaceDesc.dwHeight = 128;
    surfaceDesc.dwWidth = 128;
    result = lpDD->CreateSurface(&surfaceDesc, &MouseWorkSurface, NULL);
    if (result != DD_OK)
        DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
}

// Dead in retail (never read; SoD 3.1 /Od 0x72efb0, unconfirmed in
// Complete): each Release result kept in result.
DC_ADDRESS(0x1996cc, 0x58)
DC_LOC(1289, 21)
static void DDReleaseMouseSurfaces()
{
    HRESULT result;

    if (MouseSurface) {
        result = MouseSurface->Release();
        MouseSurface = NULL;
    }
    if (SaveMouseSurface) {
        result = SaveMouseSurface->Release();
        SaveMouseSurface = NULL;
    }
    if (MouseWorkSurface) {
        result = MouseWorkSurface->Release();
        MouseWorkSurface = NULL;
    }
}

// The Dreamcast line table groups the re-entry test, RestoreDisplayMode,
// error-name switch, formatter and shutdown into the same source
// statements: a 200-byte cTemp, every HRESULT case, one MessageBeep, the
// low-word error code passed to wsprintfA, and the final guard reset. The
// shared HoMM2 DDSD body supplies the source lineage.
// Dead in retail (never read; SoD 3.1 /Od 0x72cd20, unconfirmed in
// Complete): RestoreDisplayMode's result kept in a local, and a zero after
// it; its meaning is unknown.
VA(0x006006E0, 0xCBF)  // DC DDSD identity + retail literals/CFG + HoMM2 lineage
DC_ADDRESS(0x199724, 0x978)
DC_LOC(1313, 160)
static void DDSD(int iDDErr, char* cFile, int iLine)
{
    // The re-entry latch: Dreamcast's local static.
    DATA(0x006aacd4) static bool __inside__ = false;
    char cTemp[200];
    HRESULT ddrval;
    int iUnused;

    if (__inside__)
        return;

    __inside__ = true;
    if (lpDD)
        ddrval = lpDD->RestoreDisplayMode();
    iUnused = 0;

    switch (iDDErr) {
    case DD_OK:
        return;
    case DDERR_ALREADYINITIALIZED:
        strcpy(cTemp, DATA_COMPGEN(0x0068D1D8,
                                   ddsd_DDERR_ALREADYINITIALIZED,
                                   "DDERR_ALREADYINITIALIZED"));
        break;
    case DDERR_CANNOTATTACHSURFACE:
        strcpy(cTemp, DATA_COMPGEN(0x0068D1F4,
                                   ddsd_DDERR_CANNOTATTACHSURFACE,
                                   "DDERR_CANNOTATTACHSURFACE"));
        break;
    case DDERR_CANNOTDETACHSURFACE:
        strcpy(cTemp, DATA_COMPGEN(0x0068D1BC,
                                   ddsd_DDERR_CANNOTDETACHSURFACE,
                                   "DDERR_CANNOTDETACHSURFACE"));
        break;
    case DDERR_CURRENTLYNOTAVAIL:
        strcpy(cTemp, DATA_COMPGEN(0x0068D1A4,
                                   ddsd_DDERR_CURRENTLYNOTAVAIL,
                                   "DDERR_CURRENTLYNOTAVAIL"));
        break;
    case DDERR_EXCEPTION:
        strcpy(cTemp, DATA_COMPGEN(0x0068D194, ddsd_DDERR_EXCEPTION,
                                   "DDERR_EXCEPTION"));
        break;
    case DDERR_GENERIC:
        strcpy(cTemp, DATA_COMPGEN(0x0068D238, ddsd_DDERR_GENERIC,
                                   "DDERR_GENERIC"));
        break;
    case DDERR_HEIGHTALIGN:
        strcpy(cTemp, DATA_COMPGEN(0x0068D180, ddsd_DDERR_HEIGHTALIGN,
                                   "DDERR_HEIGHTALIGN"));
        break;
    case DDERR_INCOMPATIBLEPRIMARY:
        strcpy(cTemp, DATA_COMPGEN(0x0068D164,
                                   ddsd_DDERR_INCOMPATIBLEPRIMARY,
                                   "DDERR_INCOMPATIBLEPRIMARY"));
        break;
    case DDERR_INVALIDCAPS:
        strcpy(cTemp, DATA_COMPGEN(0x0068D150, ddsd_DDERR_INVALIDCAPS,
                                   "DDERR_INVALIDCAPS"));
        break;
    case DDERR_INVALIDCLIPLIST:
        strcpy(cTemp, DATA_COMPGEN(0x0068D138,
                                   ddsd_DDERR_INVALIDCLIPLIST,
                                   "DDERR_INVALIDCLIPLIST"));
        break;
    case DDERR_INVALIDMODE:
        strcpy(cTemp, DATA_COMPGEN(0x0068D124, ddsd_DDERR_INVALIDMODE,
                                   "DDERR_INVALIDMODE"));
        break;
    case DDERR_INVALIDOBJECT:
        strcpy(cTemp, DATA_COMPGEN(0x0068D110,
                                   ddsd_DDERR_INVALIDOBJECT,
                                   "DDERR_INVALIDOBJECT"));
        break;
    case DDERR_INVALIDPARAMS:
        strcpy(cTemp, DATA_COMPGEN(0x0068D210, ddsd_DDERR_INVALIDPARAMS,
                                   "DDERR_INVALIDPARAMS"));
        break;
    case DDERR_INVALIDPIXELFORMAT:
        strcpy(cTemp, DATA_COMPGEN(0x0068D0F4,
                                   ddsd_DDERR_INVALIDPIXELFORMAT,
                                   "DDERR_INVALIDPIXELFORMAT"));
        break;
    case DDERR_INVALIDRECT:
        strcpy(cTemp, DATA_COMPGEN(0x0068D0E0, ddsd_DDERR_INVALIDRECT,
                                   "DDERR_INVALIDRECT"));
        break;
    case DDERR_LOCKEDSURFACES:
        strcpy(cTemp, DATA_COMPGEN(0x0068D0C8,
                                   ddsd_DDERR_LOCKEDSURFACES,
                                   "DDERR_LOCKEDSURFACES"));
        break;
    case DDERR_NO3D:
        strcpy(cTemp, DATA_COMPGEN(0x0068D0BC, ddsd_DDERR_NO3D,
                                   "DDERR_NO3D"));
        break;
    case DDERR_NOALPHAHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068D0AC, ddsd_DDERR_NOALPHAHW,
                                   "DDERR_NOALPHAHW"));
        break;
    case DDERR_NOCLIPLIST:
        strcpy(cTemp, DATA_COMPGEN(0x0068D098, ddsd_DDERR_NOCLIPLIST,
                                   "DDERR_NOCLIPLIST"));
        break;
    case DDERR_NOCOLORCONVHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068D084,
                                   ddsd_DDERR_NOCOLORCONVHW,
                                   "DDERR_NOCOLORCONVHW"));
        break;
    case DDERR_NOCOOPERATIVELEVELSET:
        strcpy(cTemp, DATA_COMPGEN(0x0068D068,
                                   ddsd_DDERR_NOCOOPERATIVELEVELSET,
                                   "DDERR_NOCOOPERATIVELEVELSET"));
        break;
    case DDERR_NOCOLORKEY:
        strcpy(cTemp, DATA_COMPGEN(0x0068D054, ddsd_DDERR_NOCOLORKEY,
                                   "DDERR_NOCOLORKEY"));
        break;
    case DDERR_NOCOLORKEYHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068D040,
                                   ddsd_DDERR_NOCOLORKEYHW,
                                   "DDERR_NOCOLORKEYHW"));
        break;
    case DDERR_NODIRECTDRAWSUPPORT:
        strcpy(cTemp, DATA_COMPGEN(0x0068D024,
                                   ddsd_DDERR_NODIRECTDRAWSUPPORT,
                                   "DDERR_NODIRECTDRAWSUPPORT"));
        break;
    case DDERR_NOEXCLUSIVEMODE:
        strcpy(cTemp, DATA_COMPGEN(0x0068D00C,
                                   ddsd_DDERR_NOEXCLUSIVEMODE,
                                   "DDERR_NOEXCLUSIVEMODE"));
        break;
    case DDERR_NOFLIPHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CFFC, ddsd_DDERR_NOFLIPHW,
                                   "DDERR_NOFLIPHW"));
        break;
    case DDERR_NOGDI:
        strcpy(cTemp, DATA_COMPGEN(0x0068CFF0, ddsd_DDERR_NOGDI,
                                   "DDERR_NOGDI"));
        break;
    case DDERR_NOMIRRORHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CFDC, ddsd_DDERR_NOMIRRORHW,
                                   "DDERR_NOMIRRORHW"));
        break;
    case DDERR_NOTFOUND:
        strcpy(cTemp, DATA_COMPGEN(0x0068CFCC, ddsd_DDERR_NOTFOUND,
                                   "DDERR_NOTFOUND"));
        break;
    case DDERR_NOOVERLAYHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CFB8, ddsd_DDERR_NOOVERLAYHW,
                                   "DDERR_NOOVERLAYHW"));
        break;
    case DDERR_OVERLAPPINGRECTS:
        strcpy(cTemp, DATA_COMPGEN(0x0068CFA0,
                                   ddsd_DDERR_OVERLAPPINGRECTS,
                                   "DDERR_OVERLAPPINGRECTS"));
        break;
    case DDERR_NORASTEROPHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF8C,
                                   ddsd_DDERR_NORASTEROPHW,
                                   "DDERR_NORASTEROPHW"));
        break;
    case DDERR_NOROTATIONHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF78,
                                   ddsd_DDERR_NOROTATIONHW,
                                   "DDERR_NOROTATIONHW"));
        break;
    case DDERR_NOSTRETCHHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF64,
                                   ddsd_DDERR_NOSTRETCHHW,
                                   "DDERR_NOSTRETCHHW"));
        break;
    case DDERR_NOT4BITCOLOR:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF50,
                                   ddsd_DDERR_NOT4BITCOLOR,
                                   "DDERR_NOT4BITCOLOR"));
        break;
    case DDERR_NOT4BITCOLORINDEX:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF38,
                                   ddsd_DDERR_NOT4BITCOLORINDEX,
                                   "DDERR_NOT4BITCOLORINDEX"));
        break;
    case DDERR_NOT8BITCOLOR:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF24,
                                   ddsd_DDERR_NOT8BITCOLOR,
                                   "DDERR_NOT8BITCOLOR"));
        break;
    case DDERR_NOTEXTUREHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF10,
                                   ddsd_DDERR_NOTEXTUREHW,
                                   "DDERR_NOTEXTUREHW"));
        break;
    case DDERR_NOVSYNCHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CF00, ddsd_DDERR_NOVSYNCHW,
                                   "DDERR_NOVSYNCHW"));
        break;
    case DDERR_NOZBUFFERHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CEEC,
                                   ddsd_DDERR_NOZBUFFERHW,
                                   "DDERR_NOZBUFFERHW"));
        break;
    case DDERR_NOZOVERLAYHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CED8,
                                   ddsd_DDERR_NOZOVERLAYHW,
                                   "DDERR_NOZOVERLAYHW"));
        break;
    case DDERR_OUTOFCAPS:
        strcpy(cTemp, DATA_COMPGEN(0x0068CEC8, ddsd_DDERR_OUTOFCAPS,
                                   "DDERR_OUTOFCAPS"));
        break;
    case DDERR_OUTOFMEMORY:
        strcpy(cTemp, DATA_COMPGEN(0x0068D248, ddsd_DDERR_OUTOFMEMORY,
                                   "DDERR_OUTOFMEMORY"));
        break;
    case DDERR_OUTOFVIDEOMEMORY:
        strcpy(cTemp, DATA_COMPGEN(0x0068CEB0,
                                   ddsd_DDERR_OUTOFVIDEOMEMORY,
                                   "DDERR_OUTOFVIDEOMEMORY"));
        break;
    case DDERR_OVERLAYCANTCLIP:
        strcpy(cTemp, DATA_COMPGEN(0x0068CE98,
                                   ddsd_DDERR_OVERLAYCANTCLIP,
                                   "DDERR_OVERLAYCANTCLIP"));
        break;
    case DDERR_OVERLAYCOLORKEYONLYONEACTIVE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CE74,
                                   ddsd_DDERR_OVERLAYCOLORKEYONLYONEACTIVE,
                                   "DDERR_OVERLAYCOLORKEYONLYONEACTIVE"));
        break;
    case DDERR_PALETTEBUSY:
        strcpy(cTemp, DATA_COMPGEN(0x0068CE60, ddsd_DDERR_PALETTEBUSY,
                                   "DDERR_PALETTEBUSY"));
        break;
    case DDERR_COLORKEYNOTSET:
        strcpy(cTemp, DATA_COMPGEN(0x0068CE48,
                                   ddsd_DDERR_COLORKEYNOTSET,
                                   "DDERR_COLORKEYNOTSET"));
        break;
    case DDERR_SURFACEALREADYATTACHED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CE28,
                                   ddsd_DDERR_SURFACEALREADYATTACHED,
                                   "DDERR_SURFACEALREADYATTACHED"));
        break;
    case DDERR_SURFACEALREADYDEPENDENT:
        strcpy(cTemp, DATA_COMPGEN(0x0068CE08,
                                   ddsd_DDERR_SURFACEALREADYDEPENDENT,
                                   "DDERR_SURFACEALREADYDEPENDENT"));
        break;
    case DDERR_SURFACEBUSY:
        strcpy(cTemp, DATA_COMPGEN(0x0068CDF4, ddsd_DDERR_SURFACEBUSY,
                                   "DDERR_SURFACEBUSY"));
        break;
    case DDERR_CANTLOCKSURFACE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CDDC,
                                   ddsd_DDERR_CANTLOCKSURFACE,
                                   "DDERR_CANTLOCKSURFACE"));
        break;
    case DDERR_SURFACEISOBSCURED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CDC4,
                                   ddsd_DDERR_SURFACEISOBSCURED,
                                   "DDERR_SURFACEISOBSCURED"));
        break;
    case DDERR_SURFACELOST:
        strcpy(cTemp, DATA_COMPGEN(0x0068CDB0, ddsd_DDERR_SURFACELOST,
                                   "DDERR_SURFACELOST"));
        break;
    case DDERR_SURFACENOTATTACHED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD94,
                                   ddsd_DDERR_SURFACENOTATTACHED,
                                   "DDERR_SURFACENOTATTACHED"));
        break;
    case DDERR_TOOBIGHEIGHT:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD80,
                                   ddsd_DDERR_TOOBIGHEIGHT,
                                   "DDERR_TOOBIGHEIGHT"));
        break;
    case DDERR_TOOBIGSIZE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD6C, ddsd_DDERR_TOOBIGSIZE,
                                   "DDERR_TOOBIGSIZE"));
        break;
    case DDERR_TOOBIGWIDTH:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD58,
                                   ddsd_DDERR_TOOBIGWIDTH,
                                   "DDERR_TOOBIGWIDTH"));
        break;
    case DDERR_UNSUPPORTED:
        strcpy(cTemp, DATA_COMPGEN(0x0068D224, ddsd_DDERR_UNSUPPORTED,
                                   "DDERR_UNSUPPORTED"));
        break;
    case DDERR_UNSUPPORTEDFORMAT:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD40,
                                   ddsd_DDERR_UNSUPPORTEDFORMAT,
                                   "DDERR_UNSUPPORTEDFORMAT"));
        break;
    case DDERR_UNSUPPORTEDMASK:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD28,
                                   ddsd_DDERR_UNSUPPORTEDMASK,
                                   "DDERR_UNSUPPORTEDMASK"));
        break;
    case DDERR_INVALIDSTREAM:
        strcpy(cTemp, DATA_COMPGEN(0x0068CD14,
                                   ddsd_DDERR_INVALIDSTREAM,
                                   "DDERR_INVALIDSTREAM"));
        break;
    case DDERR_VERTICALBLANKINPROGRESS:
        strcpy(cTemp, DATA_COMPGEN(0x0068CCF4,
                                   ddsd_DDERR_VERTICALBLANKINPROGRESS,
                                   "DDERR_VERTICALBLANKINPROGRESS"));
        break;
    case DDERR_WASSTILLDRAWING:
        strcpy(cTemp, DATA_COMPGEN(0x0068CCDC,
                                   ddsd_DDERR_WASSTILLDRAWING,
                                   "DDERR_WASSTILLDRAWING"));
        break;
    case DDERR_XALIGN:
        strcpy(cTemp, DATA_COMPGEN(0x0068CCCC, ddsd_DDERR_XALIGN,
                                   "DDERR_XALIGN"));
        break;
    case DDERR_INVALIDDIRECTDRAWGUID:
        strcpy(cTemp, DATA_COMPGEN(0x0068CCB0,
                                   ddsd_DDERR_INVALIDDIRECTDRAWGUID,
                                   "DDERR_INVALIDDIRECTDRAWGUID"));
        break;
    case DDERR_DIRECTDRAWALREADYCREATED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CC90,
                                   ddsd_DDERR_DIRECTDRAWALREADYCREATED,
                                   "DDERR_DIRECTDRAWALREADYCREATED"));
        break;
    case DDERR_NODIRECTDRAWHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CC78,
                                   ddsd_DDERR_NODIRECTDRAWHW,
                                   "DDERR_NODIRECTDRAWHW"));
        break;
    case DDERR_PRIMARYSURFACEALREADYEXISTS:
        strcpy(cTemp, DATA_COMPGEN(0x0068CC54,
                                   ddsd_DDERR_PRIMARYSURFACEALREADYEXISTS,
                                   "DDERR_PRIMARYSURFACEALREADYEXISTS"));
        break;
    case DDERR_NOEMULATION:
        strcpy(cTemp, DATA_COMPGEN(0x0068CC40, ddsd_DDERR_NOEMULATION,
                                   "DDERR_NOEMULATION"));
        break;
    case DDERR_REGIONTOOSMALL:
        strcpy(cTemp, DATA_COMPGEN(0x0068CC28,
                                   ddsd_DDERR_REGIONTOOSMALL,
                                   "DDERR_REGIONTOOSMALL"));
        break;
    case DDERR_CLIPPERISUSINGHWND:
        strcpy(cTemp, DATA_COMPGEN(0x0068CC0C,
                                   ddsd_DDERR_CLIPPERISUSINGHWND,
                                   "DDERR_CLIPPERISUSINGHWND"));
        break;
    case DDERR_NOCLIPPERATTACHED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CBF4,
                                   ddsd_DDERR_NOCLIPPERATTACHED,
                                   "DDERR_NOCLIPPERATTACHED"));
        break;
    case DDERR_NOHWND:
        strcpy(cTemp, DATA_COMPGEN(0x0068CBE4, ddsd_DDERR_NOHWND,
                                   "DDERR_NOHWND"));
        break;
    case DDERR_HWNDSUBCLASSED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CBCC,
                                   ddsd_DDERR_HWNDSUBCLASSED,
                                   "DDERR_HWNDSUBCLASSED"));
        break;
    case DDERR_HWNDALREADYSET:
        strcpy(cTemp, DATA_COMPGEN(0x0068CBB4,
                                   ddsd_DDERR_HWNDALREADYSET,
                                   "DDERR_HWNDALREADYSET"));
        break;
    case DDERR_NOPALETTEATTACHED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB9C,
                                   ddsd_DDERR_NOPALETTEATTACHED,
                                   "DDERR_NOPALETTEATTACHED"));
        break;
    case DDERR_NOPALETTEHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB88,
                                   ddsd_DDERR_NOPALETTEHW,
                                   "DDERR_NOPALETTEHW"));
        break;
    case DDERR_BLTFASTCANTCLIP:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB70,
                                   ddsd_DDERR_BLTFASTCANTCLIP,
                                   "DDERR_BLTFASTCANTCLIP"));
        break;
    case DDERR_NOBLTHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB60, ddsd_DDERR_NOBLTHW,
                                   "DDERR_NOBLTHW"));
        break;
    case DDERR_NODDROPSHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB4C,
                                   ddsd_DDERR_NODDROPSHW,
                                   "DDERR_NODDROPSHW"));
        break;
    case DDERR_OVERLAYNOTVISIBLE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB34,
                                   ddsd_DDERR_OVERLAYNOTVISIBLE,
                                   "DDERR_OVERLAYNOTVISIBLE"));
        break;
    case DDERR_NOOVERLAYDEST:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB20,
                                   ddsd_DDERR_NOOVERLAYDEST,
                                   "DDERR_NOOVERLAYDEST"));
        break;
    case DDERR_INVALIDPOSITION:
        strcpy(cTemp, DATA_COMPGEN(0x0068CB08,
                                   ddsd_DDERR_INVALIDPOSITION,
                                   "DDERR_INVALIDPOSITION"));
        break;
    case DDERR_NOTAOVERLAYSURFACE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CAEC,
                                   ddsd_DDERR_NOTAOVERLAYSURFACE,
                                   "DDERR_NOTAOVERLAYSURFACE"));
        break;
    case DDERR_EXCLUSIVEMODEALREADYSET:
        strcpy(cTemp, DATA_COMPGEN(0x0068CACC,
                                   ddsd_DDERR_EXCLUSIVEMODEALREADYSET,
                                   "DDERR_EXCLUSIVEMODEALREADYSET"));
        break;
    case DDERR_NOTFLIPPABLE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CAB8,
                                   ddsd_DDERR_NOTFLIPPABLE,
                                   "DDERR_NOTFLIPPABLE"));
        break;
    case DDERR_CANTDUPLICATE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CAA4,
                                   ddsd_DDERR_CANTDUPLICATE,
                                   "DDERR_CANTDUPLICATE"));
        break;
    case DDERR_NOTLOCKED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA94, ddsd_DDERR_NOTLOCKED,
                                   "DDERR_NOTLOCKED"));
        break;
    case DDERR_CANTCREATEDC:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA80,
                                   ddsd_DDERR_CANTCREATEDC,
                                   "DDERR_CANTCREATEDC"));
        break;
    case DDERR_NODC:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA74, ddsd_DDERR_NODC,
                                   "DDERR_NODC"));
        break;
    case DDERR_WRONGMODE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA64, ddsd_DDERR_WRONGMODE,
                                   "DDERR_WRONGMODE"));
        break;
    case DDERR_IMPLICITLYCREATED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA4C,
                                   ddsd_DDERR_IMPLICITLYCREATED,
                                   "DDERR_IMPLICITLYCREATED"));
        break;
    case DDERR_NOTPALETTIZED:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA38,
                                   ddsd_DDERR_NOTPALETTIZED,
                                   "DDERR_NOTPALETTIZED"));
        break;
    case DDERR_UNSUPPORTEDMODE:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA20,
                                   ddsd_DDERR_UNSUPPORTEDMODE,
                                   "DDERR_UNSUPPORTEDMODE"));
        break;
    case DDERR_NOMIPMAPHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068CA0C,
                                   ddsd_DDERR_NOMIPMAPHW,
                                   "DDERR_NOMIPMAPHW"));
        break;
    case DDERR_INVALIDSURFACETYPE:
        strcpy(cTemp, DATA_COMPGEN(0x0068C9F0,
                                   ddsd_DDERR_INVALIDSURFACETYPE,
                                   "DDERR_INVALIDSURFACETYPE"));
        break;
    case DDERR_NOOPTIMIZEHW:
        strcpy(cTemp, DATA_COMPGEN(0x0068C9DC,
                                   ddsd_DDERR_NOOPTIMIZEHW,
                                   "DDERR_NOOPTIMIZEHW"));
        break;
    case DDERR_NOTLOADED:
        strcpy(cTemp, DATA_COMPGEN(0x0068C9CC, ddsd_DDERR_NOTLOADED,
                                   "DDERR_NOTLOADED"));
        break;
    case DDERR_NOFOCUSWINDOW:
        strcpy(cTemp, DATA_COMPGEN(0x0068C9B8,
                                   ddsd_DDERR_NOFOCUSWINDOW,
                                   "DDERR_NOFOCUSWINDOW"));
        break;
    case DDERR_DCALREADYCREATED:
        strcpy(cTemp, DATA_COMPGEN(0x0068C9A0,
                                   ddsd_DDERR_DCALREADYCREATED,
                                   "DDERR_DCALREADYCREATED"));
        break;
    case DDERR_NONONLOCALVIDMEM:
        strcpy(cTemp, DATA_COMPGEN(0x0068C988,
                                   ddsd_DDERR_NONONLOCALVIDMEM,
                                   "DDERR_NONONLOCALVIDMEM"));
        break;
    case DDERR_CANTPAGELOCK:
        strcpy(cTemp, DATA_COMPGEN(0x0068C974,
                                   ddsd_DDERR_CANTPAGELOCK,
                                   "DDERR_CANTPAGELOCK"));
        break;
    case DDERR_CANTPAGEUNLOCK:
        strcpy(cTemp, DATA_COMPGEN(0x0068C95C,
                                   ddsd_DDERR_CANTPAGEUNLOCK,
                                   "DDERR_CANTPAGEUNLOCK"));
        break;
    case DDERR_NOTPAGELOCKED:
        strcpy(cTemp, DATA_COMPGEN(0x0068C948,
                                   ddsd_DDERR_NOTPAGELOCKED,
                                   "DDERR_NOTPAGELOCKED"));
        break;
    case DDERR_MOREDATA:
        strcpy(cTemp, DATA_COMPGEN(0x0068C938, ddsd_DDERR_MOREDATA,
                                   "DDERR_MOREDATA"));
        break;
    case DDERR_EXPIRED:
        strcpy(cTemp, DATA_COMPGEN(0x0068C928, ddsd_DDERR_EXPIRED,
                                   "DDERR_EXPIRED"));
        break;
    case DDERR_VIDEONOTACTIVE:
        strcpy(cTemp, DATA_COMPGEN(0x0068C8DC,
                                   ddsd_DDERR_VIDEONOTACTIVE,
                                   "DDERR_VIDEONOTACTIVE"));
        break;
    case DDERR_DEVICEDOESNTOWNSURFACE:
        strcpy(cTemp, DATA_COMPGEN(0x0068C8F4,
                                   ddsd_DDERR_DEVICEDOESNTOWNSURFACE,
                                   "DDERR_DEVICEDOESNTOWNSURFACE"));
        break;
    default:
        strcpy(cTemp, DATA_COMPGEN(0x0068C914, ddsdUnknownError,
                                   "Error type unknown"));
        break;
    }

    MessageBeep(0);
    wsprintfA(gText,
              DATA_COMPGEN(
                  0x0068C8A4,
                  ddsdErrorFormat,
                  "DirectDraw Error (%d):\n\n  '%s'\n\n  File: '%s'\n  Line: %d"),
              HRESULT_CODE(iDDErr),
              cTemp,
              cFile,
              iLine);
    ShutDown(gText);
    __inside__ = false;
}

VA(0x006018a0, 0x100)  // wrapper tail-jump + DirectDraw release chain
DC_ADDRESS(0x19a09c, 0x76)
DC_LOC(1476, 59)
#line 873
static void DDCleanUpWinGraphics()
{
    HRESULT result;

    if (lpDD) {
        // The desktop gets its display mode back before anything is
        // released.
        result = lpDD->RestoreDisplayMode();

        if (g_ddClipper) {
            if (lpFrontBuffer) {
                result = lpFrontBuffer->SetClipper(NULL);
                if (result != DD_OK
                    && result != DDERR_NOCLIPPERATTACHED)
                    DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
            }
            result = g_ddClipper->Release();
            g_ddClipper = NULL;
        }

        if (lpFrontBuffer) {
            result = lpFrontBuffer->Release();
            lpFrontBuffer = NULL;
        }
        if (lpBackBuffer) {
            result = lpBackBuffer->Release();
            lpBackBuffer = NULL;
        }
        DDReleaseMouseSurfaces();

#line 915
        result = lpDD->SetCooperativeLevel(hwndApp, DDSCL_NORMAL);
        if (result != DD_OK)
            DDSD(result, DATA_COMPGEN(0x0068c87c, wingraphSourceFile,
                     "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP"), __LINE__);
        result = lpDD->Release();
        lpDD = NULL;
    }
}

// Dead in retail (debug build only; SoD 3.1 /Od 0x72e370, unconfirmed in
// Complete): the trace naming each lost surface before it is restored.
VA(0x006013a0, 0xC0)
DC_ADDRESS(0x19a114, 0xf6)
OD_ADDRESS(0x72e370, 0x192)
DC_LOC(1627, 54)
long DDRestoreSurfaces()
{
    long result;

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

// The decorated DC signature is void(int, int), and DDSetFullScreenStatus
// line 1791 passes the saved window coordinates. The WinCE body is empty;
// Complete inlines the windowed AdjustWindowRectEx/MoveWindow/WritePrefs
// sequence into DDSetFullScreenStatus and the linker drops this body.
// Its place is Dreamcast's, behind DDRestoreSurfaces (0x19a114) and ahead
// of DDSetFullScreenStatus (0x19a234) and GetDesktopInfo (0x19a418): retail
// pulled USER32's MoveWindow and AdjustWindowRectEx ahead of EndPaint,
// GetClientRect and BeginPaint (the order of the names in the import table),
// so the object listed this body's externals ahead of AppPaint's (0x601820);
// see docs/vc6/external-order.md.
DC_ADDRESS(0x19a20c, 0x28)
DC_LOC(1691, 17)
void ResizeWindow(int windowX, int windowY)
{
    if (!gConfig.wc.bFullScreen) {
        RECT windowRect = {0, 0, 800, 600};
        AdjustWindowRectEx(&windowRect, WINDOWED_WINDOW_STYLE, 1, 0);
        MoveWindow(hwndApp, windowX, windowY,
                   windowRect.right - windowRect.left,
                   windowRect.bottom - windowRect.top, 1);
        WritePrefs();
    }
}

// the mode change itself, one linear
// sequence: grab the screen into an 800x600 scratch, tear DirectDraw down,
// re-query the desktop, restyle the window, bring DirectDraw back up, remap
// and blit the scratch back, then reset the pointer and re-place the window
// (ResizeWindow acts only in windowed mode).
//
// GetDesktopInfo is inlined here (as in DDRestoreFrontBuffer), and the
// colour-mask triple is saved BEFORE the teardown and compared AFTER the
// rebuild, so the remap only runs when DirectDraw came back in a different
// pixel format. GetDesktopInfo's result is a named local.
VA(0x00601a00, 0x31C)  // anchor-caller (SetFullScreenStatus) + dc order
DC_ADDRESS(0x19a234, 0x1ac)
OD_ADDRESS(0x72f0f0, 0x2af)
DC_LOC(1712, 97)
static bool DDSetFullScreenStatus(int iNewStatus)
{
    Bitmap16Bit saved_bitmap(800, 600);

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

    unsigned long savedRed = 0;
    unsigned long savedGreen = 0;
    unsigned long savedBlue = 0;
    if (!gbClosingApp) {
        saved_bitmap.Grab(gpWindowManager->screenBitmap, 0, 0);
        savedRed = Bitmap16Bit::red_mask;
        savedGreen = Bitmap16Bit::green_mask;
        savedBlue = Bitmap16Bit::blue_mask;
    }

    DDCleanUpWinGraphics();
    g_switchingDisplayMode = 0;

    bool desktopOk = GetDesktopInfo();
    if (iNewStatus == 0 && !desktopOk) {
        iNewStatus = 1;
        result = false;
    }
    gConfig.wc.bFullScreen = iNewStatus;

    if (gConfig.wc.bFullScreen) {
        SetWindowLong(hwndApp, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowLong(hwndApp, GWL_EXSTYLE, WS_EX_TOPMOST);
    } else {
        SetWindowLong(hwndApp, GWL_STYLE, WINDOWED_WINDOW_STYLE);
        SetWindowLong(hwndApp, GWL_EXSTYLE, 0);
    }

    DDInitGraphics();
    g_switchingDisplayMode = 1;

    if (!gbClosingApp) {
        if (savedRed != Bitmap16Bit::red_mask || savedGreen != Bitmap16Bit::green_mask
            || savedBlue != Bitmap16Bit::blue_mask) {
            saved_bitmap.Remap(savedGreen == GREEN_MASK_565
                                  ? BITMAP_GREEN_BITS_565
                                  : BITMAP_GREEN_BITS_1555);
            ResourceManager::RemapGraphics();
        }
        saved_bitmap.Draw(0, 0, 800, 600, gpWindowManager->screenBitmap, 0, 0, false);
    }

    gpMouseManager->Reset();
    gpMouseManager->LoadFrame(gpMouseManager->GetFrame());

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

VA(0x00601460, 0x52)
DC_ADDRESS(0x19a418, 0x4)
OD_ADDRESS(0x72e600, 0x70)
DC_LOC(1833, 13)  // DC stub
bool GetDesktopInfo()
{
    HDC desktopDC = GetDC(NULL);
    if (desktopDC) {
        g_desktopBitsPerPixel = GetDeviceCaps(desktopDC, BITSPIXEL);
        g_desktopWidth = GetDeviceCaps(desktopDC, HORZRES);
        g_desktopHeight = GetDeviceCaps(desktopDC, VERTRES);
        ReleaseDC(NULL, desktopDC);
        return g_desktopBitsPerPixel == DESKTOP_REQUIRED_BITS_PER_PIXEL;
    }
    return false;
}

VA(0x006014c0, 0x6)
DC_ADDRESS(0x19a41c, 0x6)
OD_ADDRESS(0x72e690, 0x15)
DC_LOC(1857, 2)
int GetDesktopWidth()
{
    return g_desktopWidth;
}

VA(0x006014d0, 0x6)
DC_ADDRESS(0x19a424, 0x6)
OD_ADDRESS(0x72e6b0, 0x15)
DC_LOC(1870, 2)
int GetDesktopHeight()
{
    return g_desktopHeight;
}

VA(0x006014e0, 0x5)
DC_ADDRESS(0x19a42c, 0x14)
DC_LOC(1876, 3)
void InitGraphics()
{
    DDInitGraphics();
}

// Dead in retail (never read; SoD 3.1 /Od 0x72ecf0, unconfirmed in
// Complete): BeginPaint's device context kept in the hdc parameter.
// Dead in retail (debug build only; SoD 3.1 /Od 0x72ecf0, unconfirmed in
// Complete): an OutputDebugString trace of the paint rectangle.
VA(0x00601820, 0x70)
DC_ADDRESS(0x19a440, 0x4)
OD_ADDRESS(0x72ecf0, 0xba)
DC_LOC(1882, 30)  // DC stub
int AppPaint(void* hwnd, void* hdc)
{
    PAINTSTRUCT ps;
    RECT clientRect;

    hdc = BeginPaint(static_cast<HWND>(hwnd), &ps);
    if (!ps.rcPaint.right || !ps.rcPaint.bottom) {
        GetClientRect(static_cast<HWND>(hwnd), &clientRect);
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
        RobAppBlit(&ps.rcPaint);
    }
    EndPaint(static_cast<HWND>(hwnd), &ps);
    return 1;
}

VA(0x00601890, 0x5)
DC_ADDRESS(0x19a444, 0x10)
OD_ADDRESS(0x72ede0, 0x15)
DC_LOC(1916, 4)
void CleanUpWinGraphics()
{
    DDCleanUpWinGraphics();
}

VA(0x006019a0, 0x5a)
DC_ADDRESS(0x19a454, 0xd8)
OD_ADDRESS(0x72f060, 0x6f)
DC_LOC(1922, 24)
bool SetFullScreenStatus(int bFullScreenOn)
{
    if (gbInSmackMgr)
        return false;
    if (bFullScreenOn == gConfig.wc.bFullScreen)
        return true;

    bool changed = DDSetFullScreenStatus(bFullScreenOn);
    gpWindowManager->UpdateScreen();
    if (bFullScreenOn)
        gpMouseManager->Update(true);
    WritePrefs();
    return changed;
}
