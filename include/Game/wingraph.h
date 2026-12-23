#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include "platform.h"
#include "Platform/Surface.h"

// The surface format determines where each color component goes in a pixel.
extern platform::ColorMasks PixelFormat;

// A bitmap view of the locked DirectDraw back buffer.
class Bitmap16Bit;
extern Bitmap16Bit InitWin;

inline unsigned RGBto16(int r, int g, int b)
{
    unsigned color;
    color = (r * PixelFormat.red / 255) & PixelFormat.red;
    color |= (g * PixelFormat.green / 255) & PixelFormat.green;
    color |= (b * PixelFormat.blue / 255) & PixelFormat.blue;

    return color;
}

class TPalette16;
class TPalette24;

extern TPalette16* gPlayerPalette;
extern TPalette24* gPlayerPalette24;

// wingraph.cpp copies one player's 32 colors to either palette format.
// Buttons, icons and bitmap borders set both representations together.
void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

bool SetFullScreenStatus(int bFullScreenOn);
void CleanUpWinGraphics();
#ifdef _WIN32
int AppPaint(HWND hwnd, HDC hdc);
#endif
void InitGraphics();
int GetDesktopWidth();
int GetDesktopHeight();
// Windowed mode needs a 16-bit desktop to match the game's surfaces.
enum { SCREEN_BITS_PER_PIXEL = 16 };
bool GetDesktopInfo();
long DDRestoreSurfaces();

// AppPaint supplies the rectangle that needs repainting.
void RobAppBlit(tagRECT* comb_rect);

// SetFullScreenStatus ignores requests while this flag is set.
extern int gbInSmackMgr;

void DDBlit(platform::Surface dst_surface, const tagRECT& udst_rect,
            platform::Surface src_surface, const tagRECT& usrc_rect,
            unsigned long flags);

// Draw into the back buffer and copy the updated area to the front.
extern platform::Surface lpFrontBuffer;
extern platform::Surface lpBackBuffer;

#endif
