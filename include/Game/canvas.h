#ifndef HOMM3_CANVAS_H
#define HOMM3_CANVAS_H

#include "fixed_ints.h"
#include "bitmap16.h"
#include "screen.h"
#include "struct.h"

class Bitmap816;
class heroWindow;

// A rectangle of the screen bitmap that can be drawn into like a bitmap
// of its own: it shares the screen's pixels and pitch, and drawing is
// clipped at its edges. Screens laid out for 800 x 600 that draw
// straight into the screen draw into a view of the canvas or of their
// window instead, so they keep the coordinates they were written for.
// On an 800 x 600 screen the canvas view is the whole screen.
//
//     screen +-------------------------------+
//            |   view (x, y)                 |
//            |     +-----------+             |
//            |     | (0, 0)    |  pitch of   |
//            |     |   drawn   |  the screen |
//            |     +-----------+             |
//            +-------------------------------+
//
// A view lives for the drawing it is made for: the screen bitmap can
// change when the display mode does.
class TScreenView : public Bitmap16Bit {
public:
    // The 800 x 600 canvas.
    TScreenView();
    // The window's rectangle.
    explicit TScreenView(const heroWindow& window);
    TScreenView(i32 x, i32 y, i32 width, i32 height);

    // Show a rectangle of the view, in view coordinates.
    void Update(i32 x, i32 y, i32 width, i32 height) const;

    i32 ScreenX() const { return m_screenX; }
    i32 ScreenY() const { return m_screenY; }

private:
    void Place(i32 x, i32 y, i32 width, i32 height);

    i32 m_screenX;
    i32 m_screenY;
};

// Show a rectangle of the canvas, in canvas coordinates.
void UpdateCanvas(i32 x, i32 y, i32 width, i32 height);
// Show the right-hand column of the menus, which holds their buttons.
void UpdateMenuColumn();

// The battle window's rectangle of the screen: the battlefield and the
// control bar below it, 800 pixels wide. Combat draws into it with the
// battlefield coordinates it was written for.
class TBattleView : public TScreenView {
public:
    TBattleView();
};

// A rectangle in battlefield coordinates as screen coordinates, for the
// window manager's updates and fizzles.
SLimitData OnBattleScreen(const SLimitData& limits);
SLimitData OnBattleScreen(i32 x, i32 y, i32 width, i32 height);
// Show a rectangle of the battlefield.
void UpdateBattle(i32 x, i32 y, i32 width, i32 height);
void UpdateBattle(const SLimitData& limits);


// Fill the screen round the canvas with the backdrop: a leather texture,
// a frame along the screen's edges when there is room for frames, and a
// frame just outside the canvas. The canvas itself is left as it is.
// Nothing is drawn unless the screen has room round the canvas
// (TScreenGeometry::HasRoomForBackdrop).
void DrawScreenBackdrop();

// Draw the frame just outside a rectangle of the screen.
void DrawFrameAround(i32 x, i32 y, i32 width, i32 height);

// A part of a picture that acts as a button: while it is held its
// pixels move one down and to the right inside a dark edge, and Release
// puts back what was there. Screen coordinates.
class TPressedArea {
public:
    TPressedArea();
    ~TPressedArea();

    void Press(i32 x, i32 y, i32 width, i32 height);
    void Release();
    bool IsPressed() const { return m_saved != NULL; }

private:
    Bitmap16Bit* m_saved;
    i32 m_x;
    i32 m_y;
};

// One of the high-resolution interface's own 8-bit pictures, by file
// name (for example the backdrop texture "hd_fr_f.bmp"), from the
// resource folders of _HD3_Data; NULL when the player's copy has none.
// Every caller then draws a fallback from the game's own pictures. The
// picture is not cached: the caller deletes it.
Bitmap816* GetInterfaceArt(const char* name);
// Whether the player's copy has the picture a widget would load under
// this .pcx name (ResourceManager::GetBitmap816, or GetBitmap16 for a
// 24-bit one): the file itself or, as HD's pictures come, a .bmp in its
// place.
bool HasInterfaceArt(const char* name);

// The high-resolution interface has its own pictures of the 800 x 600
// screens that open in a frame: the town and the screens over it, the
// thieves guild, the kingdom overview. They end with the status line, and
// the resource bar, on the screens that show it, stands above that line:
//
//         game's picture             interface's picture
//     555 | status line   |      554 | resource bar  |
//     575 | resource bar  |      578 | status line   |
//     600 +---------------+      600 +---------------+
//
// True when the screen has room for the frame and the player's copy has
// the background, the status line's picture (HD_TStat.pcx) and, unless
// it is NULL, the resource bar's.
bool HasFramedScreenArt(const char* background, const char* resourceBar);
// The status line there runs across the screen; on the town's screens it
// ends before the button in the corner.
enum {
    FRAMED_SCREEN_STATUS_X = 4,
    FRAMED_SCREEN_STATUS_Y = 578,
    FRAMED_SCREEN_STATUS_WIDTH = LAYOUT_WIDTH - 2 * FRAMED_SCREEN_STATUS_X
};

#endif
