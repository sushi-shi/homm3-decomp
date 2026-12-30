#ifndef HOMM3_PRESENTER_H
#define HOMM3_PRESENTER_H

#include "fixed_ints.h"
#include "platform.h"

// Graphics.v2.Mode: how the picture the game draws reaches the window.
//
//   mode  shown with                pixels  window          full screen
//   0     DirectDraw, the original  16      fixed size      display mode
//   1     GDI, pixel for pixel      16      fixed size      display mode
//   2     GDI, scaled               16      resizable       covers the monitor
//   3     OpenGL, scaled            16      resizable       covers the monitor
//   4     DirectDraw                32      fixed size      display mode
//   5     GDI, scaled               32      resizable       covers the monitor
//   6     OpenGL, scaled            32      resizable       covers the monitor
//
// A resizable window keeps the picture's proportions and fills the rest
// of its client area with black bars. Its filter is Graphics.DD.Scaling
// at 16 bits and Graphics.GDI.Scaling at 32 bits.
enum EGraphicsMode {
    GRAPHICS_MODE_DIRECTDRAW = 0,
    GRAPHICS_MODE_GDI = 1,
    GRAPHICS_MODE_GDI_RESIZABLE = 2,
    GRAPHICS_MODE_OPENGL = 3,
    GRAPHICS_MODE_DIRECTDRAW_32 = 4,
    GRAPHICS_MODE_GDI_32_RESIZABLE = 5,
    GRAPHICS_MODE_OPENGL_32 = 6
};

// The game draws every picture into the screen buffer and then names the
// rectangle that changed (heroWindowManager::UpdateScreen calls
// RobAppBlit). A presenter owns the buffer and gets the changed pixels
// to the window; it also turns the pointer's position on the desktop
// into the screen pixel under it.
//
//        game                 presenter                 window
//   +-------------+  rect  +---------------+       +----------------+
//   | screen      | -----> | the picture   | ----> |##+----------+##|
//   | buffer      |        | as shown, the |       |##| picture  |##|
//   | (bitmaps)   |        | pointer on it |       |##+----------+##|
//   +-------------+        +---------------+       +----------------+
//          ^                                         | pointer
//          +--------- screen pixel <-----------------+ position
class TPresenter {
public:
    virtual ~TPresenter();

    // Create the display for hwndApp in the current full-screen setting
    // and point InitWin and the window manager's screen bitmap at the
    // screen buffer.
    virtual void Open() = 0;
    // Release the display; the desktop gets its display mode back.
    virtual void Close() = 0;
    // Show a rectangle of the screen buffer, in screen pixels, with the
    // software pointer over it.
    virtual void Present(const RECT& rect) = 0;
    // Show everything again after the window was covered (WM_PAINT).
    // rect is the part of the client area Windows asks for.
    virtual void Paint(const RECT& rect) = 0;
    // Switch between full screen and a window. False when the desktop
    // cannot show the game in a window, which keeps it in full screen.
    virtual bool SetFullScreen(i32 fullScreen) = 0;

    // Whether the desktop can show the game in a window. It also
    // measures the desktop (GetDesktopWidth/Height).
    virtual bool DesktopShowsWindow() = 0;
    // Full screen is a display mode of the screen's size, so it needs a
    // display that offers one.
    virtual bool ChangesDisplayMode() const = 0;
    // The window can be resized and maximised; full screen is then a
    // window without a frame that covers its monitor.
    virtual bool Resizable() const { return false; }
    // The client area changed size (WM_SIZE).
    virtual void Resize() {}
    // A window message, before the game handles it: the presenter
    // redraws after activation and moves.
    virtual void WindowMessage(UINT msg, WPARAM wParam) {}

    // The screen pixel under a position on the desktop (GetCursorPos).
    // With evenX the pointer moves in steps of two pixels across.
    virtual POINT DesktopToGame(POINT desktop, bool evenX) const = 0;
    // The screen pixel under a position in the client area (the
    // position of a mouse message).
    virtual POINT ClientToGame(POINT client) const { return client; }
    // Where the picture lies in the client area, for confining the
    // pointer to it.
    virtual RECT PictureRect() const;

    // The presenter draws the software pointer over the picture it
    // shows; otherwise mouseManager draws it on the display itself.
    virtual bool DrawsPointer() const { return false; }
    // The software pointer was drawn at oldRect and now belongs at
    // newRect (screen pixels; either may be empty).
    virtual void RedrawPointer(const RECT& oldRect, const RECT& newRect) {}

    // The pixel layout Bink decodes into the screen buffer.
    virtual i32 BinkSurfaceType() const = 0;
};

extern TPresenter* gpPresenter;

// Make the presenter of gHDOptions.graphicsMode. Call once at start-up,
// after the options are read.
void CreatePresenter();

// The DirectDraw display (wingraph.cpp) and the GDI window
// (gdipresenter.cpp).
TPresenter* NewDirectDrawPresenter();
TPresenter* NewGdiPresenter(EGraphicsMode mode);

#endif
