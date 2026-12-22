#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include "platform.h"
#include <ddraw.h>

#include "truecolor.h"

// The surface format determines where each color component goes in a pixel.
extern DDPIXELFORMAT PixelFormat;

// A bitmap view of the locked DirectDraw back buffer.
class Bitmap16Bit;
extern Bitmap16Bit InitWin;

inline unsigned RGBto16(int r, int g, int b)
{
    unsigned color;
    color = (r * PixelFormat.dwRBitMask / 255) & PixelFormat.dwRBitMask;
    color |= (g * PixelFormat.dwGBitMask / 255) & PixelFormat.dwGBitMask;
    color |= (b * PixelFormat.dwBBitMask / 255) & PixelFormat.dwBBitMask;

    return color;
}

class TPalette16;
class TPalette24;

extern TPalette16* gPlayerPalette;
extern TPalette24* gPlayerPalette24;

// wingraph.cpp copies one player's 32 colors to either palette format.
// Buttons, icons and bitmap borders set both representations together.
void SetPlayerPaletteColors(TPalette16& pal, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

bool SetFullScreenStatus(int bFullScreenOn);
void CleanUpWinGraphics();
int AppPaint(HWND hwnd, HDC hdc);
void InitGraphics();
int GetDesktopWidth();
int GetDesktopHeight();
// Windowed mode needs a desktop of the screen pixels' depth to match the
// game's surfaces: 16 bits, or 32 in the true-colour mode 4.
enum { SCREEN_BITS_PER_PIXEL = 16 };
inline int ScreenBitsPerPixel()
{
    return TrueColorScreen() ? 32 : SCREEN_BITS_PER_PIXEL;
}
bool GetDesktopInfo();
long DDRestoreSurfaces();
// Full screen needs a display mode of the screen's size.
bool FullScreenModeAvailable();
// A larger screen without such a mode runs in a window, which DirectDraw
// can show only on a 16-bit desktop; with neither the game cannot start.
void CheckFullScreenMode();

// Restored when the game leaves full-screen mode.
enum {
    WINDOWED_WINDOW_STYLE = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX
};

// AppPaint supplies the rectangle that needs repainting.
struct tagRECT;
void RobAppBlit(tagRECT* comb_rect);

// SetFullScreenStatus ignores requests while this flag is set.
extern int gbInSmackMgr;

struct IDirectDrawSurface;
struct tagRECT;
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& udst_rect,
            IDirectDrawSurface* src_surface, const tagRECT& usrc_rect,
            unsigned long flags);

// Draw into the back buffer and copy the updated area to the front.
extern IDirectDrawSurface* lpFrontBuffer;
extern IDirectDrawSurface* lpBackBuffer;

#endif
