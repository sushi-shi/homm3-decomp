#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include "fixed_ints.h"
#include "platform.h"
#include "Platform/Surface.h"

#include "truecolor.h"

// The surface format determines where each color component goes in a pixel.
extern platform::ColorMasks PixelFormat;

// A bitmap view of the back buffer.
class Bitmap16Bit;
extern Bitmap16Bit InitWin;

inline u32 RGBto16(i32 r, i32 g, i32 b)
{
    u32 color;
    color = (r * PixelFormat.red / 255) & PixelFormat.red;
    color |= (g * PixelFormat.green / 255) & PixelFormat.green;
    color |= (b * PixelFormat.blue / 255) & PixelFormat.blue;

    return color;
}

class TPalette16;
class TPalette24;

extern TPalette16* gPlayerPalette;
extern TPalette24* gPlayerPalette24;
// For the picture that a mod has in place of that one.
void SetPlayerPaletteColors(const char* picture, i32 whichPlayer);

// wingraph.cpp copies one player's 32 colors to either palette format.
// Buttons, icons and bitmap borders set both representations together.
void SetPlayerPaletteColors(TPalette16& pal, i32 whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, i32 whichPlayer);

void SetFullScreenStatus(i32 bFullScreenOn);
void CleanUpWinGraphics();
void InitGraphics();

// Show a part of the back buffer.
void RobAppBlit(tagRECT* comb_rect);

// Draw into the back buffer and copy the updated area to the front.
extern platform::Surface lpFrontBuffer;
extern platform::Surface lpBackBuffer;

#endif
