#ifndef HOMM3_SCREEN_H
#define HOMM3_SCREEN_H

// Center this axis on the screen. The other axis can still be fixed.
#define DIALOG_CENTER (-1)

// The game draws to a fixed-size screen even in windowed mode.
//
// Evidence: Dreamcast uses the shorts SCREEN_WIDTH at 0x1e9a54 and
// SCREEN_HEIGHT at 0x1e9a50. Windows embeds the dimensions directly.
enum EWindowMetrics {
    SCREEN_WIDTH = 800,
    SCREEN_HEIGHT = 600
};

#endif  // HOMM3_SCREEN_H
