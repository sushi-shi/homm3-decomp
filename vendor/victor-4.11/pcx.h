// Victor Image Processing Library 4.11, Catenary Systems.
// Public declarations used by the game's PCX reader and writer.
#ifndef HOMM3_PCX_H
#define HOMM3_PCX_H

// Bitmap24Bit uses numeric_limits::max() after including this header.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#if defined(_WIN32) && !defined(HOMM3_WINDOWS_SDL3)
#include <windows.h>
#else
#include "Platform/Rgb.h"
#ifndef WINAPI
#define WINAPI
#endif
#endif

#define _export

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int PCXvers;
    unsigned int width;
    unsigned int length;
    int BPPixel;
    int Nplanes;
    int BytesPerLine;
    int PalInt;
    int vbitcount;
} PcxData;

// Selected area coordinates are inclusive. buffwidth is the full row
// stride in bytes. ibuff points to the bottom row in memory.
//
//     (stx,sty) +---------+       higher addresses
//               |         |
//               +---------+ (endx,endy)
//     ibuff   -> [ bottom row ]   lower addresses
typedef struct {
    unsigned char* ibuff;
    unsigned int stx;
    unsigned int sty;
    unsigned int endx;
    unsigned int endy;
    unsigned int buffwidth;
    RGBQUAD* palette;
    int colors;
    int imgtype;
#if defined(_WIN32) && !defined(HOMM3_WINDOWS_SDL3)
    BITMAPINFOHEADER* bmh;
    HBITMAP hBitmap;
#endif
} imgdes;

int _export WINAPI allocimage(imgdes* image, int width, int length,
                             int bppixel);
int _export WINAPI flipimage(imgdes* srcimg, imgdes* desimg);
void _export WINAPI freeimage(imgdes* image);
int _export WINAPI loadpcx(const char* fname, imgdes* desimg);
int _export WINAPI loadpcxpalette(const char* fname, RGBQUAD* paltab);
int _export WINAPI pcxinfo(const char* fname, PcxData* pdata);
int _export WINAPI savepcx(const char* fname, imgdes* srcimg);

#ifdef __cplusplus
}
#endif

#endif
