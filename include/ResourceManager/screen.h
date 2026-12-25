#ifndef HOMM3_SCREEN_H
#define HOMM3_SCREEN_H

#include "Platform/Window.h"

// Center this axis on the screen. The other axis can still be fixed.
#define DIALOG_CENTER (-1)

// The game draws to a fixed-size screen even in windowed mode.
//
// On a wide display the adventure map also covers a margin on each side:
//
//   x  -margin    0                          800   800 + margin
//         +-------+---------------------------+-------+
//         |       |  every screen of 800x600  |       |
//         |       |                           |       |
//         +-------+---------------------------+-------+
//         |<------------ the adventure map ---------->|
//
// The display's shape gives the margin, 132 for 16:9. It changes only in
// heroWindowManager::FitScreen. Without HOMM3_WIDE_SCREEN, and on Windows, it
// is always 0.
enum EWindowMetrics {
    SCREEN_WIDTH = 800,
    SCREEN_HEIGHT = 600
};

inline i32 screenMargin()
{
    return platform::windowMargin();
}

inline i32 canvasWidth()
{
    return SCREEN_WIDTH + 2 * screenMargin();
}

#endif
