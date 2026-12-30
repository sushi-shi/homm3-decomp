#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include "fixed_ints.h"
#include "platform.h"
#include <ddraw.h>

#include "truecolor.h"

// The surface format determines where each color component goes in a pixel.
extern DDPIXELFORMAT PixelFormat;

// A bitmap view of the locked DirectDraw back buffer.
class Bitmap16Bit;
extern Bitmap16Bit InitWin;

inline u32 RGBto16(i32 r, i32 g, i32 b)
{
    u32 color;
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
void SetPlayerPaletteColors(TPalette16& pal, i32 whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, i32 whichPlayer);

bool SetFullScreenStatus(i32 bFullScreenOn);
void CleanUpWinGraphics();
i32 AppPaint(HWND hwnd, HDC hdc);
void InitGraphics();
i32 GetDesktopWidth();
i32 GetDesktopHeight();
// Windowed mode needs a desktop of the screen pixels' depth to match the
// game's surfaces: 16 bits, or 32 in the true-colour mode 4.
enum { SCREEN_BITS_PER_PIXEL = 16 };
inline i32 ScreenBitsPerPixel()
{
    return TrueColorScreen() ? kPixel32Bits : i32(SCREEN_BITS_PER_PIXEL);
}
bool GetDesktopInfo();
i32 DDRestoreSurfaces();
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
extern i32 gbInSmackMgr;

struct IDirectDrawSurface;
struct tagRECT;
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& udst_rect,
            IDirectDrawSurface* src_surface, const tagRECT& usrc_rect,
            u32 flags);

// Draw into the back buffer and copy the updated area to the front.
extern IDirectDrawSurface* lpFrontBuffer;
extern IDirectDrawSurface* lpBackBuffer;

#endif
