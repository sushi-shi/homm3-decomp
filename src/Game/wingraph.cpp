#include "prefs.h"

#include "platform.h"
#include <ddraw.h>
#include <string.h>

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

// GetPixelFormat writes all 32 bytes; its masks are members, not
// separate mousemgr-owned globals.
DDPIXELFORMAT PixelFormat = {
    sizeof(DDPIXELFORMAT), DDPF_RGB
};
// Private desktop metrics, written as one consecutive triple by
// GetDesktopInfo's three GetDeviceCaps calls (BITSPIXEL, HORZRES, VERTRES)
// and read back by the two six-byte accessors below. Descriptive names from
// those API queries.
static int g_desktopBitsPerPixel = 16;
static int g_desktopWidth = 800;
static int g_desktopHeight = 600;

// DirectDraw's lifecycle cells. The primary/back surfaces are public because
// the blitters consume them.
static IDirectDraw* lpDD;
IDirectDrawSurface* lpFrontBuffer;
IDirectDrawSurface* lpBackBuffer;
static IDirectDrawClipper* g_ddClipper;
static int g_switchingDisplayMode;

// This shared bitmap references the locked DirectDraw back surface.
Bitmap16Bit InitWin(0, 0);

void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer)
{
    memcpy(pPalette + 224, &gPlayerPalette->Palette[whichPlayer * 32],
           32 * sizeof(unsigned short));
}

void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer)
{
    memcpy(pal.Palette + 224 * 3, gPlayerPalette24->Palette + whichPlayer * 32 * 3,
           32 * 3);
}

static void DDSD(int iDDErr, char* cFile, int iLine);
static void DDCleanUpWinGraphics();

// DDCreatePrimary and DDSetupClipper are ordinary source-static helpers. The
// WinCE DDSetupClipper body is empty, while the PC clipper calls are live.
static void DDCreatePrimary()
{
    HRESULT result;
    lpFrontBuffer = DDCreateSurface(800, 600, 1);
    if (g_ddClipper) {
        result = lpFrontBuffer->SetClipper(NULL);
        if (result != DD_OK && result != DDERR_NOCLIPPERATTACHED)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0x6e);
        g_ddClipper->Release();
        g_ddClipper = NULL;
    }
}

static void DDSetupClipper()
{
    HRESULT result;
    if (!gConfig.wc.bFullScreen) {
        result = lpDD->CreateClipper(0, &g_ddClipper, NULL);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0x81);
        result = g_ddClipper->SetHWnd(0, hwndApp);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0x86);
        result = lpFrontBuffer->SetClipper(g_ddClipper);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0x8b);
    }
}

static void ddBlitOpaque(IDirectDrawSurface* dstSurface, const tagRECT& dstRect,
                        IDirectDrawSurface* srcSurface, const tagRECT& srcRect)
{
    DDBlit(dstSurface, dstRect, srcSurface, srcRect, DDBLT_WAIT);
}

// The screen blit: unlock the back buffer, put the damaged rectangle up on
// the primary, and lock the back buffer again with both Bitmap16Bit views
// re-referenced to wherever it landed. When the damaged rectangle overlaps
// the saved mouse rectangle the pointer has to be composited into the back
// buffer first and lifted out again afterwards, which is the whole middle of
// the body.
void RobAppBlit(tagRECT* comb_rect)
{
    if (IsIconic(hwndApp))
        return;
    if (!lpDD)
        return;
    if (comb_rect->right <= comb_rect->left)
        return;
    if (comb_rect->bottom <= comb_rect->top)
        return;

    HRESULT result = lpBackBuffer->Unlock(NULL);
    if (result != DD_OK)
        DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0xdf);

    POINT window_origin;
    window_origin.x = 0;
    window_origin.y = 0;
    RECT screenRect = *comb_rect;
    ClientToScreen(hwndApp, &window_origin);
    OffsetRect(&screenRect, window_origin.x, window_origin.y);

    if (gpMouseManager->LastDraw.right > comb_rect->left
        && comb_rect->right > gpMouseManager->LastDraw.left
        && gpMouseManager->LastDraw.bottom > comb_rect->top
        && comb_rect->bottom > gpMouseManager->LastDraw.top) {
        RECT pointerRect;
        RECT sourceRect;
        if (gpMouseManager) {
            while (gpMouseManager->Busy)
                ;
            IntersectRect(&pointerRect, comb_rect,
                          &gpMouseManager->LastDraw);
            sourceRect = pointerRect;
            OffsetRect(&sourceRect, -gpMouseManager->LastDraw.left,
                       -gpMouseManager->LastDraw.top);
            ddBlitOpaque(SaveMouseSurface, sourceRect, lpBackBuffer,
                         pointerRect);
            if (gpMouseManager->IsVis() && gpMouseManager->Sprite
                && gpMouseManager->GetFrame() >= 0) {
                DDSURFACEDESC surfaceDesc;
                memset(&surfaceDesc, 0, sizeof(surfaceDesc));
                surfaceDesc.dwSize = sizeof(surfaceDesc);
                result = lpBackBuffer->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
                if (result != DD_OK)
                    DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x119);
                gpMouseManager->Sprite->Draw(0, gpMouseManager->GetFrame(),
                    pointerRect.left - gpMouseManager->ImageX,
                    pointerRect.top - gpMouseManager->ImageY,
                    pointerRect.right - pointerRect.left,
                    pointerRect.bottom - pointerRect.top,
                    static_cast<unsigned short*>(surfaceDesc.lpSurface),
                    pointerRect.left, pointerRect.top,
                    surfaceDesc.dwWidth, surfaceDesc.dwHeight,
                    surfaceDesc.lPitch, false, true);
                result = lpBackBuffer->Unlock(NULL);
                if (result != DD_OK)
                    DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x124);
            }
        }

        DDBlit(lpFrontBuffer, screenRect, lpBackBuffer, *comb_rect, DDBLT_WAIT);

        if (gpMouseManager && gpMouseManager->IsVis()
            && gpMouseManager->Sprite && gpMouseManager->GetFrame() >= 0) {
            ddBlitOpaque(lpBackBuffer, pointerRect, SaveMouseSurface,
                         sourceRect);
        }
    } else {
        DDBlit(lpFrontBuffer, screenRect, lpBackBuffer, *comb_rect, DDBLT_WAIT);
    }

    DDSURFACEDESC surfaceDesc;
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    result = lpBackBuffer->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
    if (result != DD_OK)
        DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x13e);

    if (gpWindowManager->screenBitmap) {
        gpWindowManager->screenBitmap->reference(
            surfaceDesc.dwWidth, surfaceDesc.dwHeight, surfaceDesc.lPitch,
            static_cast<unsigned short*>(surfaceDesc.lpSurface));
    }
    InitWin.reference(
        surfaceDesc.dwWidth, surfaceDesc.dwHeight, surfaceDesc.lPitch,
        static_cast<unsigned short*>(surfaceDesc.lpSurface));

    if (result != DD_OK)
        DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x14a);
}

static void DDRestoreFrontBuffer(tagRECT& dst_rect);

// The copy out of the primary surface.
static void DDBlitFromFront(IDirectDrawSurface* dstSurface,
                            const tagRECT& dstRect, tagRECT srcRect,
                            unsigned long flags)
{
    GameTime::Get();
    while (1) {
        if (dstSurface->Blt(const_cast<RECT*>(&dstRect),
                lpFrontBuffer,
                &srcRect, flags, NULL)
            != DDERR_SURFACELOST) {
            return;
        }
        if (lpFrontBuffer->IsLost() == DDERR_SURFACELOST) {
            HRESULT result = lpFrontBuffer->Restore();
            if (result == DDERR_WRONGMODE)
                DDRestoreFrontBuffer(srcRect);
            else if (result != DD_OK)
                DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x1ef);
        }
        if (dstSurface->IsLost() == DDERR_SURFACELOST) {
            HRESULT result = DDRestoreSurfaces();
            if (result != DD_OK)
                DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x1f6);
        }
    }
}

// Every surface-to-surface copy in the game goes through here, and the whole
// body is three copies of one retry loop: blit, and while DirectDraw answers
// DDERR_SURFACELOST, restore whatever was lost and blit again. The three
// arms differ only in which surface is the primary - gpDDSPrimary is re-read
// at each of its six uses rather than named - and the two arms that touch
// the primary take a LOCAL COPY of the rectangle that belongs to it, because
// DDRestoreFrontBuffer re-origins that copy in place when the mode changed
// underneath.
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& dstRect,
            IDirectDrawSurface* src_surface, const tagRECT& srcRect,
            unsigned long flags)
{
    if (IsRectEmpty(&srcRect))
        return;

    if (dst_surface == lpFrontBuffer) {
        RECT region = dstRect;
        GameTime::Get();
        while (1) {
            if (lpFrontBuffer->Blt(&region,
                    src_surface,
                    const_cast<RECT*>(&srcRect), flags, NULL)
                != DDERR_SURFACELOST) {
                return;
            }
            if (lpFrontBuffer->IsLost() == DDERR_SURFACELOST) {
                HRESULT result = lpFrontBuffer->Restore();
                if (result == DDERR_WRONGMODE)
                    DDRestoreFrontBuffer(region);
                else if (result != DD_OK)
                    DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x1b4);
            }
            if (src_surface->IsLost() == DDERR_SURFACELOST) {
                HRESULT result = DDRestoreSurfaces();
                if (result != DD_OK)
                    DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x1bb);
            }
        }
    }

    if (src_surface == lpFrontBuffer) {
        DDBlitFromFront(dst_surface, dstRect, srcRect, flags);
        return;
    }

    GameTime::Get();
    while (1) {
        if (dst_surface->Blt(const_cast<RECT*>(&dstRect), src_surface,
                const_cast<RECT*>(&srcRect), flags, NULL)
            != DDERR_SURFACELOST) {
            return;
        }
        HRESULT result = DDRestoreSurfaces();
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x233);
    }
}

static void DDRestoreFrontBuffer(tagRECT& dst_rect)
{
    if (gConfig.wc.bFullScreen) {
        HRESULT result = lpDD->SetCooperativeLevel(
            hwndApp, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x157);
        result = lpDD->SetDisplayMode(800, 600, 16);
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x15b);
        result = lpFrontBuffer->Restore();
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x15f);
        return;
    }

    bool desktopIsHighColor = GetDesktopInfo();

    HRESULT result = lpFrontBuffer->SetClipper(NULL);
    if (result != DD_OK)
        DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x168);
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
        result = lpDD->SetCooperativeLevel(
            hwndApp, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x17e);
        result = lpDD->SetDisplayMode(800, 600, 16);
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x182);
    }

    lpFrontBuffer = DDCreateSurface(800, 600, 1);

    if (!gConfig.wc.bFullScreen) {
        result = lpFrontBuffer->SetClipper(g_ddClipper);
        if (result != DD_OK)
            DDSD(result, "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP", 0x18c);
    } else {
        WritePrefs();
    }
}

IDirectDrawSurface* DDCreateSurface(unsigned long width, unsigned long height,
                                    int bPrimary)
{
    DDSURFACEDESC surfaceDesc;
    IDirectDrawSurface* surface;

    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    if (bPrimary) {
        surfaceDesc.dwFlags = DDSD_CAPS;
        surfaceDesc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    } else {
        surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
        surfaceDesc.ddsCaps.dwCaps =
            DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        surfaceDesc.dwHeight = height;
        surfaceDesc.dwWidth = width;
    }

    HRESULT result = lpDD->CreateSurface(&surfaceDesc, &surface, NULL);
    if (result != DD_OK)
        DDSD(result,
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
             0x263);

    if (!bPrimary) {
        result = surface->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0x26a);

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

static void DDCreateMouseSurfaces()
{
    HRESULT result;
    DDSURFACEDESC surfaceDesc;
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    surfaceDesc.ddsCaps.dwCaps =
        DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    surfaceDesc.dwHeight = 64;
    surfaceDesc.dwWidth = 64;
    result = lpDD->CreateSurface(
        &surfaceDesc,
        &MouseSurface,
        NULL);
    if (result != DD_OK)
        DDSD(result,
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
             0x28b);

    DDCOLORKEY color_key;
    color_key.dwColorSpaceLowValue = RGBto16(0, 255, 255);
    color_key.dwColorSpaceHighValue = RGBto16(0, 255, 255);
    MouseSurface->SetColorKey(DDCKEY_SRCBLT, &color_key);

    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    surfaceDesc.ddsCaps.dwCaps =
        DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    surfaceDesc.dwHeight = 64;
    surfaceDesc.dwWidth = 64;
    result = lpDD->CreateSurface(
        &surfaceDesc,
        &SaveMouseSurface,
        NULL);
    if (result != DD_OK)
        DDSD(result,
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
             0x29c);

    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    surfaceDesc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    surfaceDesc.ddsCaps.dwCaps =
        DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    surfaceDesc.dwHeight = 128;
    surfaceDesc.dwWidth = 128;
    result = lpDD->CreateSurface(
        &surfaceDesc,
        &MouseWorkSurface,
        NULL);
    if (result != DD_OK)
        DDSD(result,
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
             0x2aa);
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

// The shared HoMM2 DDSD body supplies the source lineage.
static void DDSD(int iDDErr, char* cFile, int iLine)
{
    static bool __inside__;
    char cTemp[200];

    if (__inside__)
        return;

    __inside__ = true;
    if (lpDD)
        lpDD->RestoreDisplayMode();

    switch (iDDErr) {
    case DD_OK:
        return;
    case DDERR_OUTOFMEMORY:
        strcpy(cTemp, "DDERR_OUTOFMEMORY");
        break;
    case DDERR_GENERIC:
        strcpy(cTemp, "DDERR_GENERIC");
        break;
    case DDERR_UNSUPPORTED:
        strcpy(cTemp, "DDERR_UNSUPPORTED");
        break;
    case DDERR_INVALIDPARAMS:
        strcpy(cTemp, "DDERR_INVALIDPARAMS");
        break;
    case DDERR_CANNOTATTACHSURFACE:
        strcpy(cTemp, "DDERR_CANNOTATTACHSURFACE");
        break;
    case DDERR_ALREADYINITIALIZED:
        strcpy(cTemp, "DDERR_ALREADYINITIALIZED");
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
    case DDERR_DEVICEDOESNTOWNSURFACE:
        strcpy(cTemp, "DDERR_DEVICEDOESNTOWNSURFACE");
        break;
    case DDERR_VIDEONOTACTIVE:
        strcpy(cTemp, "DDERR_VIDEONOTACTIVE");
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

long DDRestoreSurfaces()
{
    long result;

    if (lpFrontBuffer && lpFrontBuffer->IsLost() == DDERR_SURFACELOST) {
        result = lpFrontBuffer->Restore();
        if (result)
            return result;
    }
    if (lpBackBuffer && lpBackBuffer->IsLost() == DDERR_SURFACELOST) {
        result = lpBackBuffer->Restore();
        if (result)
            return result;
    }
    if (MouseSurface
        && MouseSurface->IsLost() == DDERR_SURFACELOST) {
        result = MouseSurface->Restore();
        if (result)
            return result;
    }
    if (SaveMouseSurface
        && SaveMouseSurface->IsLost() == DDERR_SURFACELOST) {
        result = SaveMouseSurface->Restore();
        if (result)
            return result;
    }
    if (MouseWorkSurface
        && MouseWorkSurface->IsLost() == DDERR_SURFACELOST) {
        result = MouseWorkSurface->Restore();
        if (result)
            return result;
    }
    return 0;
}

// The WinCE body is empty.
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

int GetDesktopWidth()
{
    return g_desktopWidth;
}

int GetDesktopHeight()
{
    return g_desktopHeight;
}

void InitGraphics()
{
    DDInitGraphics();
}

void DDInitGraphics()
{
    if (g_switchingDisplayMode)
        return;

    HRESULT result = DirectDrawCreate(NULL, &lpDD, NULL);
    if (result != DD_OK)
        DDSD(result,
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
             0x9a);

    if (gConfig.wc.bFullScreen) {
        result = lpDD->SetCooperativeLevel(
            hwndApp, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0xa0);
        result = lpDD->SetDisplayMode(800, 600, 16);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0xa4);
    } else {
        result = lpDD->SetCooperativeLevel(hwndApp, DDSCL_NORMAL);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0xaa);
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

int AppPaint(void* hwnd, void* hdc)
{
    PAINTSTRUCT ps;
    RECT clientRect;
    HWND window = static_cast<HWND>(hwnd);

    BeginPaint(window, &ps);
    if (!ps.rcPaint.right || !ps.rcPaint.bottom) {
        GetClientRect(window, &clientRect);
        ps.rcPaint = clientRect;
    }
    if (ps.rcPaint.right - ps.rcPaint.left > 0
        && ps.rcPaint.bottom - ps.rcPaint.top > 0)
        RobAppBlit(&ps.rcPaint);
    EndPaint(window, &ps);
    return 1;
}

void CleanUpWinGraphics()
{
    DDCleanUpWinGraphics();
}

static void DDCleanUpWinGraphics()
{
    if (lpDD) {
        lpDD->RestoreDisplayMode();

        if (g_ddClipper) {
            if (lpFrontBuffer) {
                HRESULT result = lpFrontBuffer->SetClipper(NULL);
                if (result != DD_OK && result != DDERR_NOCLIPPERATTACHED)
                    DDSD(result,
                         "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                         0x378);
            }
            g_ddClipper->Release();
            g_ddClipper = NULL;
        }

        if (lpFrontBuffer) {
            lpFrontBuffer->Release();
            lpFrontBuffer = NULL;
        }
        if (lpBackBuffer) {
            lpBackBuffer->Release();
            lpBackBuffer = NULL;
        }
        DDReleaseMouseSurfaces();

        HRESULT result = lpDD->SetCooperativeLevel(
            hwndApp, DDSCL_NORMAL);
        if (result != DD_OK)
            DDSD(result,
                 "C:\\Dev\\Heroes 3 Exp 2\\Game\\WINGRAPH.CPP",
                 0x396);
        lpDD->Release();
        lpDD = NULL;
    }
}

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

// the mode change itself, one linear
// sequence: grab the screen into an 800x600 scratch, tear DirectDraw down,
// re-query the desktop, restyle the window, bring DirectDraw back up, remap
// and blit the scratch back, then reset the pointer and re-place the window
// (ResizeWindow acts only in windowed mode).
//
// GetDesktopInfo's result is a named local.
static bool DDSetFullScreenStatus(int iNewStatus)
{
    int status = iNewStatus;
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
    if (status == 0 && !desktopOk) {
        status = 1;
        result = false;
    }
    gConfig.wc.bFullScreen = status;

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
