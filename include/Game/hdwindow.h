#ifndef HOMM3_HDWINDOW_H
#define HOMM3_HDWINDOW_H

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

#endif
