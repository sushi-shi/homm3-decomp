#ifndef HOMM3_WINGRAPH_H
#define HOMM3_WINGRAPH_H

#include <ddraw.h>

extern DDPIXELFORMAT PixelFormat;

// Shared view of the locked DirectDraw back surface.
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

bool SetFullScreenStatus(int bFullScreenOn);
void CleanUpWinGraphics();
int AppPaint(void* hwnd, void* hdc);
void InitGraphics();
void DDInitGraphics();
int GetDesktopWidth();
int GetDesktopHeight();
// GetDesktopInfo's verdict: the engine's 16-bit surfaces need a desktop
// already at 16bpp, so the GetDeviceCaps(BITSPIXEL) reading is compared
// against this depth and the result is the function's return value.
enum { DESKTOP_REQUIRED_BITS_PER_PIXEL = 16 };
bool GetDesktopInfo();
long DDRestoreSurfaces();

// The windowed frame DDSetFullScreenStatus restores, written as a raw
// immediate by; the style decomposes exactly. The 565 green mask it tests
// the rebuilt surface against is bitmap16.h's GREEN_MASK_565.
enum {
    WINDOWED_WINDOW_STYLE = 0x10ca0000
};

// The blitter AppPaint hands its damaged rectangle to.
struct tagRECT;
void RobAppBlit(tagRECT* comb_rect);

// Fullscreen-toggle inhibitor read by SetFullScreenStatus's leading test.
// The descriptive name follows the mode-change guard; wingraph.cpp owns the
// storage.
extern int gbInSmackMgr;

struct IDirectDrawSurface;
struct tagRECT;
IDirectDrawSurface* DDCreateSurface(unsigned long width,
                                   unsigned long height,
                                   int bPrimary);
void DDBlit(IDirectDrawSurface* dst_surface, const tagRECT& dstRect,
            IDirectDrawSurface* src_surface, const tagRECT& srcRect,
            unsigned long flags);

// The DirectDraw surface pair (Blt target and game draw surface). The DD
// lifecycle lives in wingraph.cpp, which defines the pair. The forward
// declaration keeps <ddraw.h> out of includers that never touch
// DirectDraw.
extern IDirectDrawSurface* lpFrontBuffer;
extern IDirectDrawSurface* lpBackBuffer;

#endif
