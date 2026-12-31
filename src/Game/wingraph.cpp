#include "prefs.h"

#include "platform.h"
#include <stdlib.h>
#include <string.h>

#include "wingraph.h"

#include "bitmap16.h"
#include "era.h"
#include "era_display.h"
#include "era_profile.h"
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
#include "Platform/Clock.h"
#include "Platform/Program.h"
#include "Platform/Sound.h"
#include "Platform/Window.h"

// The display supplies all three color masks when it is created.
platform::ColorMasks PixelFormat = { 0, 0, 0 };

// Drawing and video playback share the front and back buffers.
platform::Surface lpFrontBuffer = NULL;
platform::Surface lpBackBuffer = NULL;
platform::Surface MouseSurface = NULL;
platform::Surface SaveMouseSurface = NULL;
platform::Surface MouseWorkSurface = NULL;

// InitWin and the window manager's screen bitmap both refer to the back
// buffer, or on ERA's wide display to its field.
Bitmap16Bit InitWin(0, 0);

namespace Era {
static bool s_wide;
// The back buffer of the wide display.
static Bitmap16Bit s_display(0, 0);
// Some effects of the game address pixels as y * 800 + x. The field keeps
// that stride, and what the game shows of it is copied to the display.
static Bitmap16Bit* s_field;

i32 fieldLeft() { return s_wide ? (WideWidth - SCREEN_WIDTH) / 2 : 0; }
i32 fieldTop() { return s_wide ? (WideHeight - SCREEN_HEIGHT) / 2 : 0; }
Bitmap16Bit* battleDisplay() { return s_wide && lpBackBuffer ? &s_display : NULL; }

void chooseDisplay()
{
    if (platform::environment("H3ERA_WIDE_BATTLES") != "1" || !moddedProfile())
        return;
    const platform::DisplayRoom room = platform::openingDisplayRoom(false);
    if (!gConfig.wc.bFullScreen && room.width > 0
        && (room.width < WideWidth || room.height < WideHeight)) {
        report("The desktop is too small for 1280 x 720. Using the normal game window.");
        return;
    }
    s_wide = true;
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
//
// On ERA's wide display the changed part may lie beside the field. Both
// rectangles are the field's, and move by left and top to the display's.
void RobAppBlit(tagRECT* comb_rect)
{
    RECT pointerRect;
    RECT sourceRect;
    RECT changed;
    RECT pointer;

    if (platform::isMinimized())
        return;

    if (!lpBackBuffer)
        return;
    if (comb_rect->right <= comb_rect->left
        || comb_rect->bottom <= comb_rect->top)
        return;

    changed = *comb_rect;
    pointer = gpMouseManager->LastDraw;
    const i32 left = Era::fieldLeft();
    const i32 top = Era::fieldTop();
    Bitmap16Bit& buffer = Era::s_wide ? Era::s_display : InitWin;
    if (Era::s_wide) {
        const RECT bounds = { -left, -top, SCREEN_WIDTH + left, SCREEN_HEIGHT + top };
        platform::intersectRect(&changed, comb_rect, &bounds);
        if (platform::isRectEmpty(&changed))
            return;
        const RECT field = { 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT };
        RECT inField;
        platform::intersectRect(&inField, comb_rect, &field);
        if (!platform::isRectEmpty(&inField))
            Era::s_field->Draw(inField.left, inField.top, inField.right - inField.left,
                               inField.bottom - inField.top, &buffer,
                               inField.left + left, inField.top + top, false);
        platform::offsetRect(&changed, left, top);
        platform::offsetRect(&pointer, left, top);
    }

    if (pointer.right <= changed.left || changed.right <= pointer.left
        || pointer.bottom <= changed.top || changed.bottom <= pointer.top) {
        platform::blitSurface(lpFrontBuffer, changed, lpBackBuffer, changed);
    } else {
        while (gpMouseManager->isBusy())
            ;
        platform::intersectRect(&pointerRect, &changed, &pointer);
        sourceRect = pointerRect;
        platform::offsetRect(&sourceRect, -pointer.left, -pointer.top);
        platform::blitSurface(SaveMouseSurface, sourceRect, lpBackBuffer, pointerRect);
        const bool showsPointer = gpMouseManager->IsVis() && gpMouseManager->Sprite
            && gpMouseManager->GetFrame() >= 0;
        if (showsPointer)
            gpMouseManager->Sprite->Draw(0, gpMouseManager->GetFrame(),
                pointerRect.left - left - gpMouseManager->ImageX,
                pointerRect.top - top - gpMouseManager->ImageY,
                pointerRect.right - pointerRect.left, pointerRect.bottom - pointerRect.top,
                buffer.GetMap(),
                pointerRect.left, pointerRect.top, buffer.GetWidth(),
                buffer.GetHeight(), buffer.GetPitch(), false, true);

        platform::blitSurface(lpFrontBuffer, changed, lpBackBuffer, changed);

        if (showsPointer)
            platform::blitSurface(lpBackBuffer, pointerRect, SaveMouseSurface, sourceRect);
    }
}

// Create the display and the surfaces, before the first dialog.
void InitGraphics()
{
    lpFrontBuffer = platform::openScreen(&PixelFormat);
    ResourceManager::SetPixelFormat(PixelFormat.red, PixelFormat.green, PixelFormat.blue);

    lpBackBuffer = platform::createSurface(Era::displayWidth(), Era::displayHeight());
    const platform::SurfacePixels surface = platform::surfacePixels(lpBackBuffer);
    if (Era::s_wide) {
        Era::s_display.reference(surface.width, surface.height, surface.pitch, surface.pixels);
        Era::s_display.FillRect(0, 0, surface.width, surface.height, 0);
        Era::s_field = new Bitmap16Bit(SCREEN_WIDTH, SCREEN_HEIGHT);
        Era::s_field->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
        InitWin.reference(SCREEN_WIDTH, SCREEN_HEIGHT, Era::s_field->GetPitch(),
                          Era::s_field->GetMap());
    } else {
        InitWin.reference(surface.width, surface.height, surface.pitch, surface.pixels);
    }

    // The pointer image, drawn with cyan as its transparent colour.
    MouseSurface = platform::createSurface(64, 64);
    platform::setTransparentColor(MouseSurface, RGBto16(0, 255, 255));
    // The screen under the pointer, saved while it is drawn.
    SaveMouseSurface = platform::createSurface(64, 64);
    // The work surface fits the old and new cursor rectangles together
    // when they overlap.
    MouseWorkSurface = platform::createSurface(128, 128);
}

void CleanUpWinGraphics()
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
    delete Era::s_field;
    Era::s_field = NULL;
    platform::setFullScreen(false);
}

// Music and movies wait while the window changes.
void SetFullScreenStatus(i32 bFullScreenOn)
{
    if (bFullScreenOn == gConfig.wc.bFullScreen)
        return;

    if (MP3stream)
        platform::pauseMusic(MP3stream, true);
    VideoPause();
    platform::sleep(100);

    gConfig.wc.bFullScreen = bFullScreenOn;
    platform::setFullScreen(bFullScreenOn != 0);
    KBChangeMenu(NULL);

    if (MP3stream)
        platform::pauseMusic(MP3stream, false);
    VideoResume();
    platform::sleep(100);
    if (Era::battleDisplay())
        Era::updateMargin(-Era::fieldLeft(), -Era::fieldTop(), Era::displayWidth(),
                          Era::displayHeight());
    else
        gpWindowManager->UpdateScreen();
    WritePrefs();
}
