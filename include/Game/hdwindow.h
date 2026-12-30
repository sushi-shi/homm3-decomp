#ifndef HOMM3_HDWINDOW_H
#define HOMM3_HDWINDOW_H

#include "fixed_ints.h"
#include "platform.h"

// Where the game window opens. With the HD data folder its place is
// kept in the settings as a monitor name (Window.Monitor) and a position
// relative to that monitor (Window.Position) instead of the game's own
// "Main Game X" and "Main Game Y", so it opens on the monitor it was
// last on.
//
// HDPlaceWindow sets gConfig.wc.winX and winY from them after the
// preferences are read; HDWindowMoved records a move of the windowed
// game; HDWindowPositionChanged records the window reaching another
// monitor.
void HDPlaceWindow();
void HDWindowMoved(HWND window, const RECT& frame);
void HDWindowPositionChanged(HWND window, const WINDOWPOS& position);

// The room for the picture on the monitor the window will open on, the
// one it was last on: the whole monitor, or with maximized the inside of
// a window with a menu that fills what the taskbar leaves. The automatic
// screen size takes its shape. Can be asked before any window exists.
SIZE OpeningMonitorRoom(bool maximized);

// Per-monitor DPI awareness for a window that scales its own picture, so
// Windows does not scale it a second time. Call before any window exists.
void SetDpiAwareness(bool scalesItself);
// The display's pixels per inch for sizing the pointer, 96 when the
// picture scales itself.
i32 PointerDpi();

// The style, extended style and desktop rectangle of the game window
// when the presenter shows the picture itself. A window has a client
// area of the screen's size at winX, winY; a resizable one is no larger
// than its monitor's work area. Full screen is a display mode at 0, 0,
// or for a resizable window the whole monitor without a frame, and as many
// rows more as the presenter asks for.
void GameWindowShape(bool fullScreen, DWORD& style, DWORD& exStyle,
                     RECT& window);
// The monitor the game window is on.
RECT WindowMonitorArea();
// Give the game window that shape, and the menu bar a window has.
void SwitchGameWindow(bool fullScreen);

// Called by the window procedure before the game handles a message:
// Shift+Esc and the keys and window states that confine the pointer.
// True when the message is used up.
bool HandleWindowRules(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Confine the pointer to the picture, or release it, by the rules of
// UI.ClipCursor. The presenter calls it when the picture moves.
void UpdatePointerConfinement();

bool WindowsVistaOrLater();
// The game runs under Wine, and that on a Mac.
bool UnderWine();
bool UnderWineOnMac();

#endif
