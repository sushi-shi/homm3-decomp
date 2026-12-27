// What the original asks Windows for: the values that Windows has unless its
// user changed them.
#ifndef HOMM3_EDITOR_WINDOWSMETRICS_H
#define HOMM3_EDITOR_WINDOWSMETRICS_H

#include "fixed_ints.h"

// The time between the presses of a double click in milliseconds, and how far
// apart they may be in pixels.
enum { kDoubleClickTime = 500, kDoubleClickSize = 4 };
// The lines that a notch of the wheel scrolls.
enum { kWheelScrollLines = 3 };

// The colors of a window and of a button's face in the pictures of 15-bit
// pixels, and in Dialogs/Canvas.h's 32 bits.
enum : u16 { kWindowPixel = 0x7fff, kButtonFacePixel = 0x7bde, kWindowFramePixel = 0 };
enum : u32 { kWindowColor = 0xffffffff, kWindowTextColor = 0xff000000 };

#endif
