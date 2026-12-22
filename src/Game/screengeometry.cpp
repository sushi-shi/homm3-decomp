#include "platform.h"

#include "screengeometry.h"

#include "hdoptions.h"

TScreenGeometry gScreen;

// The screen sizes the high-resolution layout accepts.
static const int MIN_SCREEN_WIDTH = LAYOUT_WIDTH;
static const int MAX_SCREEN_WIDTH = 4000;
static const int MIN_SCREEN_HEIGHT = LAYOUT_HEIGHT;
static const int MAX_SCREEN_HEIGHT = 4000;

// A size chosen from the desktop is this high and as wide as the
// desktop's proportions allow.
static const int AUTOMATIC_SCREEN_HEIGHT = 664;

// From this height on the battle window also shows its status line, so
// it is 22 pixels taller and drawn 11 pixels higher than centred.
static const int BATTLE_STATUS_SCREEN_HEIGHT = 664;
static const int BATTLE_STATUS_LINE_HEIGHT = 22;

// The taller right-hand panel's extra height.
static const int TALL_PANEL_EXTRA_HEIGHT = 64;

// A popup screen keeps room for its frame at the screen's edges.
static const int POPUP_EDGE_MARGIN = 4;

// The 800 x 600 adventure screen: cells of 32 pixels, the map 19 x 17
// cells drawn from the left screen edge and from the 8-pixel top frame,
// its view clipped at x 600 and y 552. The rest is the panel and the
// bottom bar.
static const int MAP_CELL_SIZE = 32;
static const int ORIGINAL_MAP_WIDTH = 19 * MAP_CELL_SIZE;
static const int ORIGINAL_MAP_HEIGHT = 17 * MAP_CELL_SIZE;
static const int ORIGINAL_MAP_VIEW_RIGHT = 600;
static const int ORIGINAL_MAP_VIEW_BOTTOM = 552;

TScreenGeometry::TScreenGeometry()
{
    Compute(LAYOUT_WIDTH, LAYOUT_HEIGHT, false);
}

void TScreenGeometry::Compute(int screenWidth, int screenHeight,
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
    const int mapWidth = stretchX + ORIGINAL_MAP_WIDTH;
    const int mapHeight = stretchY + ORIGINAL_MAP_HEIGHT;
    const int wholeRows = mapHeight / MAP_CELL_SIZE;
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

    highResolutionLayout = highResolution;
}

void InitScreenGeometry()
{
    if (!gHDOptions.hiRezCore) {
        gScreen.Compute(LAYOUT_WIDTH, LAYOUT_HEIGHT, false);
        return;
    }

    int screenWidth = gHDOptions.resolutionX;
    int screenHeight = gHDOptions.resolutionY;
    if (screenWidth < MIN_SCREEN_WIDTH || screenWidth > MAX_SCREEN_WIDTH
        || screenHeight < MIN_SCREEN_HEIGHT
        || screenHeight > MAX_SCREEN_HEIGHT) {
        const int desktopWidth = GetSystemMetrics(SM_CXSCREEN);
        const int desktopHeight = GetSystemMetrics(SM_CYSCREEN);
        screenHeight = AUTOMATIC_SCREEN_HEIGHT;
        screenWidth = MIN_SCREEN_WIDTH;
        if (desktopHeight > 0)
            screenWidth = desktopWidth * AUTOMATIC_SCREEN_HEIGHT / desktopHeight;
        // A tall desktop would give a screen narrower than the canvas.
        if (screenWidth < MIN_SCREEN_WIDTH)
            screenWidth = MIN_SCREEN_WIDTH;
        if (screenWidth > MAX_SCREEN_WIDTH)
            screenWidth = MAX_SCREEN_WIDTH;
    }
    gScreen.Compute(screenWidth, screenHeight, true);
}
