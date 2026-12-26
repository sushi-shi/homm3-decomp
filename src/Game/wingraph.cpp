#include "prefs.h"

#include "platform.h"
#include <string.h>
#include <stdio.h>

#include "wingraph.h"

#include "bitmap16.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcemanager.h"
#include "screen.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "winmgr.h"
#include "messages.h"
#include "Platform/Clock.h"
#include "Platform/Notice.h"
#include "Platform/Sound.h"

// The display supplies all three color masks when it is created.
platform::ColorMasks PixelFormat = { 0, 0, 0 };
// GetDesktopInfo replaces these defaults with the desktop settings.
static i32 giMainVideoModeColorDepth = SCREEN_BITS_PER_PIXEL;
static i32 giMainVideoModeWidth = SCREEN_WIDTH;
static i32 giMainVideoModeHeight = SCREEN_HEIGHT;

// Drawing and video playback share the front and back buffers.
static i32 g_switchingDisplayMode = 0;
platform::Surface lpFrontBuffer = NULL;
platform::Surface lpBackBuffer = NULL;
platform::Surface MouseSurface = NULL;
platform::Surface SaveMouseSurface = NULL;
platform::Surface MouseWorkSurface = NULL;

// InitWin and the window manager's screen bitmap both refer to the
// locked back buffer. Refresh both addresses whenever it is locked again.
Bitmap16Bit InitWin(0, 0);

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

static void DDSD(i32 iDDErr, const char* cFile, i32 iLine);
static void DDCleanUpWinGraphics();

static void MakeBackBuffer()
{
    // Lock the back buffer so both bitmaps can draw into its memory.
    lpBackBuffer = platform::createSurface(canvasWidth(), SCREEN_HEIGHT);
    platform::SurfacePixels surface;
    const i32 result = platform::lockSurface(lpBackBuffer, &surface);
    if (result != 0)
        DDSD(result,
                 __FILE__, __LINE__);
    if (gpWindowManager->screenBitmap)
        gpWindowManager->screenBitmap->referenceScreen(surface.width, surface.height,
                                                       surface.pitch, surface.pixels,
                                                       screenMargin());
    InitWin.referenceScreen(surface.width, surface.height, surface.pitch, surface.pixels,
                            screenMargin());
}

// The screen changed its width.
void FitBackBuffer()
{
    platform::unlockSurface(lpBackBuffer);
    platform::releaseSurface(lpBackBuffer);
    MakeBackBuffer();
}

static void DDInitGraphics();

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
void RobAppBlit(tagRECT* comb_rect)
{
    i32 result;
    RECT rcDest;
    platform::ScreenPoint window_origin;
    RECT pointerRect;
    RECT sourceRect;

    if (platform::isMinimized(hwndApp))
        return;

    if (!lpBackBuffer)
        return;
    if (comb_rect->right <= comb_rect->left
        || comb_rect->bottom <= comb_rect->top)
        return;

    result = platform::unlockSurface(lpBackBuffer);
    if (result != 0)
        DDSD(result,
                 __FILE__, __LINE__);

    rcDest = *comb_rect;
    // The back buffer starts with the left margin.
    RECT backRect = *comb_rect;
    platform::offsetRect(&backRect, screenMargin(), 0);
    window_origin = platform::windowOrigin(hwndApp);
    platform::offsetRect(&rcDest, window_origin.x, window_origin.y);

    if (gpMouseManager->LastDraw.right <= comb_rect->left
        || comb_rect->right <= gpMouseManager->LastDraw.left
        || gpMouseManager->LastDraw.bottom <= comb_rect->top
        || comb_rect->bottom <= gpMouseManager->LastDraw.top) {
        DDBlit(lpFrontBuffer, rcDest, lpBackBuffer, backRect, platform::blitWait);
    } else {
        if (gpMouseManager) {
            while (gpMouseManager->isBusy())
                ;
            platform::intersectRect(&pointerRect, comb_rect,
                          &gpMouseManager->LastDraw);
            sourceRect = pointerRect;
            platform::offsetRect(&sourceRect, -gpMouseManager->LastDraw.left,
                       -gpMouseManager->LastDraw.top);
            RECT backPointerRect = pointerRect;
            platform::offsetRect(&backPointerRect, screenMargin(), 0);
            DDBlit(SaveMouseSurface, sourceRect, lpBackBuffer, backPointerRect,
                   platform::blitWait);
            if (gpMouseManager->IsVis() && gpMouseManager->Sprite
                && gpMouseManager->GetFrame() >= 0) {
                platform::SurfacePixels surface;
                result = platform::lockSurface(lpBackBuffer, &surface);
                if (result != 0)
                    DDSD(result,
                             __FILE__, __LINE__);
                gpMouseManager->Sprite->Draw(0, gpMouseManager->GetFrame(),
                    pointerRect.left - gpMouseManager->ImageX,
                    pointerRect.top - gpMouseManager->ImageY,
                    pointerRect.right - pointerRect.left, pointerRect.bottom - pointerRect.top,
                    surface.pixels,
                    backPointerRect.left, pointerRect.top, surface.width,
                    surface.height, surface.pitch, false, true);
                result = platform::unlockSurface(lpBackBuffer);
                if (result != 0)
                    DDSD(result,
                             __FILE__, __LINE__);
            }
        }

        DDBlit(lpFrontBuffer, rcDest, lpBackBuffer, backRect, platform::blitWait);

        if (gpMouseManager && gpMouseManager->IsVis()
            && gpMouseManager->Sprite && gpMouseManager->GetFrame() >= 0) {
            platform::offsetRect(&pointerRect, screenMargin(), 0);
            DDBlit(lpBackBuffer, pointerRect, SaveMouseSurface, sourceRect,
                   platform::blitWait);
        }
    }

    platform::SurfacePixels surface;
    result = platform::lockSurface(lpBackBuffer, &surface);
    if (result != 0)
        DDSD(result,
                 __FILE__, __LINE__);

    if (gpWindowManager->screenBitmap) {
        gpWindowManager->screenBitmap->referenceScreen(
            surface.width, surface.height, surface.pitch,
            surface.pixels, screenMargin());
    }
    InitWin.referenceScreen(
        surface.width, surface.height, surface.pitch,
        surface.pixels, screenMargin());
    if (result != 0)
        DDSD(result,
                 __FILE__, __LINE__);
}

static void PLATFORM_CALL ReportScreenError(i32 error, const char* file, i32 line)
{
    DDSD(error, file, line);
}

static void PLATFORM_CALL SaveForcedFullScreen()
{
    gConfig.wc.bFullScreen = 1;
    KBChangeMenu(NULL);
    WritePrefs();
}

static void DDInitGraphics()
{
    if (g_switchingDisplayMode)
        return;

    platform::ScreenSetup setup;
    setup.window = hwndApp;
    setup.fullScreen = gConfig.wc.bFullScreen != 0;
    setup.width = SCREEN_WIDTH;
    setup.height = SCREEN_HEIGHT;
    setup.failed = ReportScreenError;
    setup.becameFullScreen = SaveForcedFullScreen;
    lpFrontBuffer = platform::openScreen(setup, &PixelFormat);
    ResourceManager::SetPixelFormat(PixelFormat.red, PixelFormat.green, PixelFormat.blue);
    SmackManager::SetPixelFormat(PixelFormat.red, PixelFormat.green, PixelFormat.blue);

    MakeBackBuffer();

    // The pointer image, drawn with cyan as its transparent colour.
    MouseSurface = platform::createSurface(64, 64);
    platform::setTransparentColor(MouseSurface, RGBto16(0, 255, 255));
    // The screen under the pointer, saved while it is drawn.
    SaveMouseSurface = platform::createSurface(64, 64);
    // The work surface fits the old and new cursor rectangles together
    // when they overlap.
    MouseWorkSurface = platform::createSurface(128, 128);
}

// Copy again after the system took the display away. Getting it back may
// move the rectangle on the display.
void DDBlit(platform::Surface dst_surface, const tagRECT& udst_rect,
            platform::Surface src_surface, const tagRECT& usrc_rect,
            u32 flags)
{
    if (platform::isRectEmpty(&usrc_rect))
        return;

    RECT dst_rect = udst_rect;
    RECT src_rect = usrc_rect;
    while (platform::blitSurface(dst_surface, dst_rect, src_surface, src_rect, flags)
           == platform::surfaceLost)
        platform::regainSurfaces(dst_surface, &dst_rect, src_surface, &src_rect);
}

static void DDCleanUpWinGraphics()
{
    if (!lpFrontBuffer)
        return;
    platform::releaseSurface(lpFrontBuffer);
    platform::releaseSurface(lpBackBuffer);
    platform::releaseSurface(MouseSurface);
    platform::releaseSurface(SaveMouseSurface);
    platform::releaseSurface(MouseWorkSurface);
    lpFrontBuffer = lpBackBuffer = NULL;
    MouseSurface = SaveMouseSurface = MouseWorkSurface = NULL;
    platform::closeScreen();
}

// Restore the desktop before reporting a fatal error of the display. Ignore
// any further errors raised during shutdown.
static void DDSD(i32 iDDErr, const char* cFile, i32 iLine)
{
    static bool __inside__ = false;

    if (__inside__)
        return;

    __inside__ = true;
    platform::restoreDesktopMode();
    const char* name = platform::surfaceErrorName(iDDErr);
    if (!name)
        name = language::Tr("directdraw.error.unknown");

    platform::beep();
    sprintf(gText,
              language::Tr("directdraw.error.message"),
              iDDErr & 0xffff,
              name,
              cFile,
              iLine);
    ShutDown(gText);
    __inside__ = false;
}

// Size the window around an 800x600 client area with a menu. Keep the
// position saved in the preferences.
void ResizeWindow(i32 windowX, i32 windowY)
{
    if (!gConfig.wc.bFullScreen) {
        platform::placeWindow(hwndApp, windowX, windowY, SCREEN_WIDTH, SCREEN_HEIGHT);
        WritePrefs();
    }
}

// Pause playback and preserve the screen across the mode change. A
// desktop other than 16-bit forces full screen. Even at 16 bits the
// RGB masks can change, so convert the saved pixels and cached artwork
// if the new masks differ.
static bool DDSetFullScreenStatus(i32 iNewStatus)
{
    Bitmap16Bit saved_bitmap(canvasWidth(), SCREEN_HEIGHT);

    if (gConfig.wc.bFullScreen == iNewStatus)
        return true;
    if (g_switchingDisplayMode)
        return false;

    bool result = true;
    g_switchingDisplayMode = 1;
    if (MP3stream)
        platform::pauseMusic(MP3stream, true);
    VideoPause();
    platform::sleep(100);

    u32 savedRed = 0;
    u32 savedGreen = 0;
    u32 savedBlue = 0;
    if (!gbClosingApp) {
        saved_bitmap.Grab(gpWindowManager->screenBitmap->GetMap() - screenMargin(),
                          0, 0, canvasWidth(), SCREEN_HEIGHT,
                          gpWindowManager->screenBitmap->GetPitch());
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

    platform::styleWindow(hwndApp, gConfig.wc.bFullScreen != 0);

    DDInitGraphics();
    g_switchingDisplayMode = 1;

    if (!gbClosingApp) {
        if (savedRed != Bitmap16Bit::red_mask || savedGreen != Bitmap16Bit::green_mask
            || savedBlue != Bitmap16Bit::blue_mask) {
            // Six green bits distinguish RGB565 from RGB555.
            saved_bitmap.Remap(savedGreen == 0x7e0
                                  ? BITMAP_GREEN_BITS_565
                                  : BITMAP_GREEN_BITS_1555);
            ResourceManager::RemapGraphics();
        }
        saved_bitmap.Draw(0, 0, canvasWidth(), SCREEN_HEIGHT,
                          gpWindowManager->screenBitmap->GetMap() - screenMargin(),
                          0, 0, canvasWidth(), SCREEN_HEIGHT,
                          gpWindowManager->screenBitmap->GetPitch(), false);
    }

    gpMouseManager->Reset();
    gpMouseManager->ReloadFrame();

    ResizeWindow(gConfig.wc.winX, gConfig.wc.winY);

    KBChangeMenu(NULL);
    VideoRealignBuffers();
    if (MP3stream)
        platform::pauseMusic(MP3stream, false);
    VideoResume();
    platform::sleep(100);
    g_switchingDisplayMode = 0;
    return result;
}

bool GetDesktopInfo()
{
    platform::DesktopMode mode;
    if (platform::readDesktopMode(&mode)) {
        giMainVideoModeColorDepth = mode.bitsPerPixel;
        giMainVideoModeWidth = mode.width;
        giMainVideoModeHeight = mode.height;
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
    DDInitGraphics();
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
    gpWindowManager->UpdateScreen();
    if (bFullScreenOn)
        gpMouseManager->Update(true);
    WritePrefs();
    return changed;
}
