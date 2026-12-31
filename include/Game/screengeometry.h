#ifndef HOMM3_SCREENGEOMETRY_H
#define HOMM3_SCREENGEOMETRY_H

#include "fixed_ints.h"
#include "screen.h"

// The screen is measured once at start-up and keeps its size while the
// game runs. Screens and windows designed for the 800 x 600 canvas keep
// their layout and are drawn at the canvas origin, centred on the
// screen. The adventure map instead grows with the screen: its view
// fills everything left of the right-hand panel and above the bottom
// bar, and the panel and the bar are anchored to the right and bottom
// edges.
//
//     0       originX                              width
//   0 +---------------------------------------------+
//     |          :                         :        |
//     |  originY +-------------------------+        |
//     |          |    800 x 600 canvas     |        |
//     |          +-------------------------+        |
//     |          :                         :        |
//     +---------------------------------------------+ height
//     |<- stretchX / 2 ->|
//
// Adventure screen, with the 8-pixel frame around the map view:
//
//     8                       mapViewRight   width
//   8 +-----------------------------+--------+
//     | mapColumns x mapRows cells  | panel  |
//     |   hero at (heroColumn,      | 200 px |
//     |            heroRow)         |        |
//     +-----------------------------+        | mapViewBottom
//     |  bottom bar, 48 px                   |
//     +--------------------------------------+ height
//
// With the high-resolution layout off every value is the original
// 800 x 600 one, so the game looks and plays as it always did.
struct TScreenGeometry {
    enum { MAP_VIEW_FRAME = 8 };
    // The frame drawn round the canvas and round framed windows.
    enum { SCREEN_FRAME_WIDTH = 4 };

    // The real screen and its back buffer, in pixels.
    i32 width;
    i32 height;
    // How much larger than the canvas the screen is. Parts anchored to
    // the right or bottom edge move by this much.
    i32 stretchX;
    i32 stretchY;
    // Top-left corner of the centred 800 x 600 canvas.
    i32 originX;
    i32 originY;
    // Top-left corner and height of the battle window: the battlefield
    // and its control bar, 800 pixels wide. Screens at least 664 pixels
    // high also show a status line under the control bar, so the window
    // is 622 high and 11 pixels above centre there. A feature that makes
    // the window taller sets both values before the battle opens.
    i32 battleX;
    i32 battleY;
    i32 battleHeight;
    // Top-left corner of the screens that open as framed popups (the
    // thieves guild, the campaign brief): up and to the left of the
    // canvas by a 32nd of the screen, but with room for their frame at its
    // edges.
    i32 popupX;
    i32 popupY;

    // The adventure map view: right and bottom edges in screen pixels
    // (left and top stay at 8), the number of visible columns and rows,
    // partly visible ones included, and the view cell that holds the
    // selected hero.
    i32 mapViewRight;
    i32 mapViewBottom;
    i32 mapColumns;
    i32 mapRows;
    i32 heroColumn;
    i32 heroRow;
    // The view's height in cells as the boat spells measure it. The
    // high-resolution layout counts the spare row below the last visible
    // one, whose boats reach up into the view.
    i32 mapRowsCounted;
    // On screens at least 664 pixels high the right-hand panel is this
    // much taller (64 pixels): its hero and town lists and its button
    // block have more room, and the views below them, from the hero or
    // town summary down, move down by as much. 0 on smaller screens.
    i32 panelExtraHeight;

    // The right end of the adventure map's resource bar is free for the
    // button of HD's online lobby, so the date stands left of it, without
    // its box.
    bool roomForLobbyButton;

    // Some windows are placed and decorated for the larger screen even
    // when it is only 800 x 600.
    bool highResolutionLayout;

    TScreenGeometry();
    void Compute(i32 screenWidth, i32 screenHeight, bool highResolution);

    // The map view's size inside the 8-pixel frame, and the width redrawn
    // with it, from the screen's left edge.
    i32 MapViewWidth() const { return mapViewRight - MAP_VIEW_FRAME; }
    i32 MapViewHeight() const { return mapViewBottom - MAP_VIEW_FRAME; }
    i32 MapUpdateWidth() const { return mapViewRight + MAP_VIEW_FRAME; }

    // Room for a frame round an 800 x 600 window.
    bool HasRoomForFrames() const
    {
        return width >= LAYOUT_WIDTH + 2 * SCREEN_FRAME_WIDTH
            && height >= LAYOUT_HEIGHT + 2 * SCREEN_FRAME_WIDTH;
    }
    // Room round the canvas on one side at least, so that windows are
    // drawn with their decorations (the frame, the backdrop, the dimmed
    // screen). Never with the high-resolution layout off.
    bool HasRoomForBackdrop() const
    {
        return highResolutionLayout
            && (width >= LAYOUT_WIDTH + 2 * SCREEN_FRAME_WIDTH
                || height >= LAYOUT_HEIGHT + 2 * SCREEN_FRAME_WIDTH);
    }
};

extern TScreenGeometry gScreen;

// Choose the screen size from the options and measure the screen: HD's
// large one, else the one of the mods' wide panels (era_display.h), else
// 800 x 600. Call once at start-up, before the game window is created.
void InitScreenGeometry();

#endif
