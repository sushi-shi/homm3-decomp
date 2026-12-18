#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include "va.h"

#include "platform.h"
#include <ddraw.h>

// E:\gamedcs\WinGraph.h:55.  Dreamcast keeps this header helper out of
// line, and its xref graph proves calls from mousemgr, spells, and wingraph.
// Retail VC6 /Ob2 expands every observed Windows use instead.  Keep the
// pixel-format declaration with the helper so each consumer sees the same public
// source boundary rather than a TU-local facsimile.  Retail DrawBolt fixes
// their order as R/G/B: its green ramp selects only 0x68c864, while Chain
// Lightning keeps 0x68c868 saturated as its other two components fade.
// DC wingraph.cpp:235 names PixelFormat as _DDPIXELFORMAT; line 239 reads
// its RGB mask members. Retail 0x6014f0 passes this complete 32-byte SDK
// object at 0x68c850 to GetPixelFormat, then reads masks at +0x10/+0x14/+0x18.
DATA(0x0068c850) extern DDPIXELFORMAT PixelFormat;

// Original InitWin; shared view of the locked DirectDraw back surface.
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

// Dreamcast publishes these as gPlayerPalette/gPlayerPalette24. Retail
// oldmain stores the consecutive Players.pal results at 0x6aaca8/0x6aacac.
extern TPalette16* gPlayerPalette;
extern TPalette24* gPlayerPalette24;

// wingraph.cpp copies one player's 32 colors to either palette format.
// Buttons, icons and bitmap borders set both representations together.
void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

// Live prototypes (claimed wingraph.cpp bodies; called from kbwin's
// AppCommand fullscreen arm, AppExit, WM_PAINT and WinMain).
bool SetFullScreenStatus(int bFullScreenOn);    // 0x6019a0
void CleanUpWinGraphics();                               // 0x601890
int AppPaint(HWND hwnd, HDC hdc);                        // 0x601820
void InitGraphics();
int GetDesktopWidth();                                   // 0x6014c0
int GetDesktopHeight();                                  // 0x6014d0
// GetDesktopInfo's verdict: the engine's 16-bit surfaces need a desktop
// already at 16bpp, so the GetDeviceCaps(BITSPIXEL) reading is compared
// against this depth and the result is the function's return value.
enum { DESKTOP_REQUIRED_BITS_PER_PIXEL = 16 };
bool GetDesktopInfo();
long DDRestoreSurfaces();                                // 0x6013a0

// The windowed frame DDSetFullScreenStatus restores, written as a raw
// immediate by retail (0x10ca0000); the style decomposes exactly.
// (this header is included where <windows.h> is not, so the style is
// spelled as its own value: WS_VISIBLE 0x10000000 | WS_CAPTION 0x00c00000
// | WS_SYSMENU 0x00080000 | WS_MINIMIZEBOX 0x00020000.)
enum {
    WINDOWED_WINDOW_STYLE = 0x10ca0000
};

// The blitter AppPaint hands its damaged rectangle to; the wingraph roster's
// RobAppBlit slot (fastcall, one tagRECT* in ecx).
struct tagRECT;
void RobAppBlit(tagRECT* comb_rect);                     // 0x5ffe70

// Fullscreen-toggle inhibitor read by SetFullScreenStatus's leading test.
// That test is the ONLY reference to .bss 0x6989d4 anywhere in the image (a
// whole-image scan for the absolute operand returns exactly one hit), so no
// writer attests its producer. The descriptive name follows the mode-change
// guard; wingraph.cpp owns the storage.
extern int gbInSmackMgr;             // .bss 0x6989d4

struct IDirectDrawSurface;
struct tagRECT;
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& udst_rect,
            IDirectDrawSurface* src_surface, const tagRECT& usrc_rect,
            unsigned long flags);

// The DirectDraw surface pair (Blt target and game draw surface).
// The DD lifecycle (DDCreatePrimary/DDCreateSurface per the roster above)
// lives in wingraph.cpp, which defines the pair. The forward declaration
// keeps <ddraw.h> out of includers that never touch DirectDraw.
extern IDirectDrawSurface* lpFrontBuffer;  // .bss 0x6aacbc
extern IDirectDrawSurface* lpBackBuffer;     // .bss 0x6aacc0

#endif  /* HOMM3_WINGRAPH_H */
