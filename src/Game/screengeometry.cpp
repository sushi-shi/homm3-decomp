#include "platform.h"

#include "screengeometry.h"

#include "advmgr.h"
#include "era.h"
#include "era_display.h"
#include "includes.h"
#include "hdoptions.h"
#include "Platform/Program.h"
#include "Platform/Window.h"

TScreenGeometry gScreen;

// The screen sizes the high-resolution layout accepts.
static const i32 MIN_SCREEN_WIDTH = LAYOUT_WIDTH;
static const i32 MAX_SCREEN_WIDTH = 4000;
static const i32 MIN_SCREEN_HEIGHT = LAYOUT_HEIGHT;
static const i32 MAX_SCREEN_HEIGHT = 4000;

// A size chosen from the monitor is this high, room for every extension,
// and as wide as the monitor's proportions allow.
static const i32 AUTOMATIC_SCREEN_HEIGHT = kHDFullExtensionsHeight;

// With room for its status line the battle window is this much taller and
// drawn half as much higher than centred.
static const i32 BATTLE_STATUS_LINE_HEIGHT = 22;

// Framed popups open this part of the screen up and to the left of the
// canvas.
static const i32 POPUP_SHIFT_DIVISOR = 32;

// The taller right-hand panel's extra height.
static const i32 TALL_PANEL_EXTRA_HEIGHT = 64;

// HD has room for the lobby's button on every screen this wide, and on a
// narrower one with the taller panel.
static const i32 LOBBY_BUTTON_WIDTH = 912;
static const i32 LOBBY_BUTTON_TALL_WIDTH = 830;


TScreenGeometry::TScreenGeometry()
{
    Compute(LAYOUT_WIDTH, LAYOUT_HEIGHT, false);
}

void TScreenGeometry::Compute(i32 screenWidth, i32 screenHeight,
                              bool highResolution)
{
    width = screenWidth;
    height = screenHeight;
    stretchX = width - LAYOUT_WIDTH;
    stretchY = height - LAYOUT_HEIGHT;
    originX = stretchX / 2;
    originY = stretchY / 2;
    battleX = originX;
    battleY = originY;
    battleHeight = LAYOUT_HEIGHT;
    if (highResolution && height >= kHDFullExtensionsHeight) {
        battleHeight += BATTLE_STATUS_LINE_HEIGHT;
        battleY -= BATTLE_STATUS_LINE_HEIGHT / 2;
    }
    const i32 popupFrame = SCREEN_FRAME_WIDTH;
    popupX = max(originX - width / POPUP_SHIFT_DIVISOR, min(originX, popupFrame));
    popupY = max(originY - height / POPUP_SHIFT_DIVISOR, min(originY, popupFrame));

    // The 800 x 600 screen's map view and its cells grow by the difference;
    // the panel and the bottom bar beside them keep their size.
    mapViewRight = stretchX + ADVENTURE_VIEW_RIGHT;
    mapViewBottom = stretchY + ADVENTURE_VIEW_BOTTOM;
    // Count the partly visible column and row too.
    const i32 mapWidth = stretchX + ADV_TILE_COLUMNS * ADV_TILE_SIZE;
    const i32 mapHeight = stretchY + ADV_TILE_ROWS * ADV_TILE_SIZE;
    const i32 wholeRows = mapHeight / ADV_TILE_SIZE;
    mapColumns = (mapWidth + ADV_TILE_SIZE - 1) / ADV_TILE_SIZE;
    mapRows = (mapHeight + ADV_TILE_SIZE - 1) / ADV_TILE_SIZE;
    // The hero stands in the middle column, and in the middle of the
    // whole rows.
    heroColumn = (mapColumns + 1) / 2 - 1;
    heroRow = (wholeRows + 1) / 2 - 1;
    mapRowsCounted = highResolution ? mapRows + 1 : mapRows;
    panelExtraHeight = 0;
    // The buttons of the taller panel are pictures of the HD mod.
    if (highResolution && gHDOptions.active
        && (HDAdventureScreenExtensions(height) & HD_ADVENTURE_TALL_PANEL))
        panelExtraHeight = TALL_PANEL_EXTRA_HEIGHT;
    roomForLobbyButton = highResolution
        && (width >= LOBBY_BUTTON_WIDTH
            || (width >= LOBBY_BUTTON_TALL_WIDTH
                && height >= kHDFullExtensionsHeight));

    highResolutionLayout = highResolution;
}

// The mods' wide panels need a desktop with room for their screen. A
// replay's screen must not depend on the desktop.
static bool OpensWideBattles()
{
    if (!Era::wideBattles())
        return false;
    const platform::DisplayRoom room = platform::openingDisplayRoom(false);
    if (room.width > 0 && (room.width < Era::WideWidth || room.height < Era::WideHeight)
        && platform::environment("HOMM3_INPUT_REPLAY").empty()) {
        Era::report("The desktop is too small for 1280 x 720. Using the normal game window.");
        return false;
    }
    return true;
}

void InitScreenGeometry()
{
    if (!gHDOptions.hiRezCore) {
        if (OpensWideBattles())
            gScreen.Compute(Era::WideWidth, Era::WideHeight, true);
        else
            gScreen.Compute(LAYOUT_WIDTH, LAYOUT_HEIGHT, false);
        return;
    }

    i32 screenWidth = gHDOptions.resolutionX;
    i32 screenHeight = gHDOptions.resolutionY;
    if (screenWidth < MIN_SCREEN_WIDTH || screenWidth > MAX_SCREEN_WIDTH
        || screenHeight < MIN_SCREEN_HEIGHT
        || screenHeight > MAX_SCREEN_HEIGHT) {
        // With a window that starts maximised the picture takes the shape
        // of its inside instead of the monitor's.
        const platform::DisplayRoom room = platform::openingDisplayRoom(gHDOptions.maximizedMode);
        screenHeight = AUTOMATIC_SCREEN_HEIGHT;
        screenWidth = MIN_SCREEN_WIDTH;
        if (room.height > 0)
            screenWidth = room.width * AUTOMATIC_SCREEN_HEIGHT / room.height;
        // A tall desktop would give a screen narrower than the canvas.
        if (screenWidth < MIN_SCREEN_WIDTH)
            screenWidth = MIN_SCREEN_WIDTH;
        if (screenWidth > MAX_SCREEN_WIDTH)
            screenWidth = MAX_SCREEN_WIDTH;
    }
    gScreen.Compute(screenWidth, screenHeight, true);
}
