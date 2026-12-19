#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include "va.h"

#include "platform.h"
#include <ddraw.h>

// The surface format determines where each color component goes in a pixel.
DATA(0x0068c850) extern DDPIXELFORMAT PixelFormat;

// A bitmap view of the locked DirectDraw back buffer.
class Bitmap16Bit;
extern Bitmap16Bit InitWin;

DC_ADDRESS(0x0ff780, 0x60)
DC_LOC(55, 8)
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
void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

bool SetFullScreenStatus(int bFullScreenOn);    // 0x6019a0
void CleanUpWinGraphics();                               // 0x601890
int AppPaint(HWND hwnd, HDC hdc);                        // 0x601820
void InitGraphics();
int GetDesktopWidth();                                   // 0x6014c0
int GetDesktopHeight();                                  // 0x6014d0
// Windowed mode needs a 16-bit desktop to match the game's surfaces.
enum { DESKTOP_REQUIRED_BITS_PER_PIXEL = 16 };
bool GetDesktopInfo();
long DDRestoreSurfaces();                                // 0x6013a0

// Restored when the game leaves full-screen mode.
enum {
    WINDOWED_WINDOW_STYLE = WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX
};

// AppPaint supplies the rectangle that needs repainting.
struct tagRECT;
void RobAppBlit(tagRECT* comb_rect);                     // 0x5ffe70

// SetFullScreenStatus ignores requests while this flag is set.
extern int gbInSmackMgr;             // .bss 0x6989d4

struct IDirectDrawSurface;
struct tagRECT;
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& udst_rect,
            IDirectDrawSurface* src_surface, const tagRECT& usrc_rect,
            unsigned long flags);

// Draw into the back buffer and copy the updated area to the front.
extern IDirectDrawSurface* lpFrontBuffer;  // .bss 0x6aacbc
extern IDirectDrawSurface* lpBackBuffer;     // .bss 0x6aacc0

#endif  /* HOMM3_WINGRAPH_H */
