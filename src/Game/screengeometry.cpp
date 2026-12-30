#include "platform.h"

#include "screengeometry.h"

#include "hdoptions.h"
#include "hdwindow.h"

TScreenGeometry gScreen;

// The screen sizes the high-resolution layout accepts.
static const i32 MIN_SCREEN_WIDTH = LAYOUT_WIDTH;
static const i32 MAX_SCREEN_WIDTH = 4000;
static const i32 MIN_SCREEN_HEIGHT = LAYOUT_HEIGHT;
static const i32 MAX_SCREEN_HEIGHT = 4000;

// A size chosen from the monitor is this high and as wide as the
// monitor's proportions allow.
static const i32 AUTOMATIC_SCREEN_HEIGHT = 664;

// From this height on the battle window also shows its status line, so
// it is 22 pixels taller and drawn 11 pixels higher than centred.
static const i32 BATTLE_STATUS_SCREEN_HEIGHT = 664;
static const i32 BATTLE_STATUS_LINE_HEIGHT = 22;

// The taller right-hand panel's extra height.
static const i32 TALL_PANEL_EXTRA_HEIGHT = 64;

// HD has room for the lobby's button on every screen this wide, and on a
// narrower one with the taller panel.
static const i32 LOBBY_BUTTON_WIDTH = 912;
static const i32 LOBBY_BUTTON_TALL_WIDTH = 830;
static const i32 LOBBY_BUTTON_TALL_HEIGHT = 664;

// A popup screen keeps room for its frame at the screen's edges.
static const i32 POPUP_EDGE_MARGIN = 4;

// The 800 x 600 adventure screen: cells of 32 pixels, the map 19 x 17
// cells drawn from the left screen edge and from the 8-pixel top frame,
// its view clipped at x 600 and y 552. The rest is the panel and the
// bottom bar.
static const i32 MAP_CELL_SIZE = 32;
static const i32 ORIGINAL_MAP_WIDTH = 19 * MAP_CELL_SIZE;
static const i32 ORIGINAL_MAP_HEIGHT = 17 * MAP_CELL_SIZE;
static const i32 ORIGINAL_MAP_VIEW_RIGHT = 600;
static const i32 ORIGINAL_MAP_VIEW_BOTTOM = 552;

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
    if (highResolution && height >= BATTLE_STATUS_SCREEN_HEIGHT) {
        battleHeight += BATTLE_STATUS_LINE_HEIGHT;
        battleY -= BATTLE_STATUS_LINE_HEIGHT / 2;
    }
    popupX = max(originX - width / 32, min(originX, POPUP_EDGE_MARGIN));
    popupY = max(originY - height / 32, min(originY, POPUP_EDGE_MARGIN));

    mapViewRight = stretchX + ORIGINAL_MAP_VIEW_RIGHT;
    mapViewBottom = stretchY + ORIGINAL_MAP_VIEW_BOTTOM;
    // Count the partly visible column and row too.
    const i32 mapWidth = stretchX + ORIGINAL_MAP_WIDTH;
    const i32 mapHeight = stretchY + ORIGINAL_MAP_HEIGHT;
    const i32 wholeRows = mapHeight / MAP_CELL_SIZE;
    mapColumns = (mapWidth + MAP_CELL_SIZE - 1) / MAP_CELL_SIZE;
    mapRows = (mapHeight + MAP_CELL_SIZE - 1) / MAP_CELL_SIZE;
    // The hero stands in the middle column, and in the middle of the
    // whole rows.
    heroColumn = (mapColumns + 1) / 2 - 1;
    heroRow = (wholeRows + 1) / 2 - 1;
    mapRowsCounted = highResolution ? mapRows + 1 : mapRows;
    panelExtraHeight = 0;
    if (highResolution && (HDAdventureScreenExtensions(height) & 2))
        panelExtraHeight = TALL_PANEL_EXTRA_HEIGHT;
    roomForLobbyButton = highResolution
        && (width >= LOBBY_BUTTON_WIDTH
            || (width >= LOBBY_BUTTON_TALL_WIDTH
                && height >= LOBBY_BUTTON_TALL_HEIGHT));

    highResolutionLayout = highResolution;
}

void InitScreenGeometry()
{
    if (!gHDOptions.hiRezCore) {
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
        const SIZE room = OpeningMonitorRoom(gHDOptions.maximizedMode);
        screenHeight = AUTOMATIC_SCREEN_HEIGHT;
        screenWidth = MIN_SCREEN_WIDTH;
        if (room.cy > 0)
            screenWidth = room.cx * AUTOMATIC_SCREEN_HEIGHT / room.cy;
        // A tall desktop would give a screen narrower than the canvas.
        if (screenWidth < MIN_SCREEN_WIDTH)
            screenWidth = MIN_SCREEN_WIDTH;
        if (screenWidth > MAX_SCREEN_WIDTH)
            screenWidth = MAX_SCREEN_WIDTH;
    }
    gScreen.Compute(screenWidth, screenHeight, true);
}
