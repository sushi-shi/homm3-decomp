#ifndef HOMM3_SCREEN_H
#define HOMM3_SCREEN_H

// Center this axis on the screen. The other axis can still be fixed.
#define DIALOG_CENTER (-1)

// Screens and windows are laid out on an 800 x 600 canvas. The game's
// screen can be larger; it then draws the canvas centred on it (see
// TScreenGeometry in the game's screengeometry.h).
enum ELayoutMetrics {
    LAYOUT_WIDTH = 800,
    LAYOUT_HEIGHT = 600
};

#endif
