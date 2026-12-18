// pcx.h - retail PCX helper ABI, corroborated by the Dreamcast type stream.

// LIBRARY: the entry points below are the **Victor Image Processing
// Library** (Catenary Systems), linked statically.
// `imgdes` with exactly these eleven fields under exactly these names -
// ibuff / stx / sty / endx / endy / buffwidth / palette / colors / imgtype /
// bmh / hBitmap - is Victor's own image descriptor, and allocimage /
// freeimage / flipimage / loadpcx / savepcx / pcxinfo / loadpcxpalette
// are its documented API.

// It occupies the tail at 0x603590..0x604823,
// about 4.7 KB in 22 functions, ending where zlib's own band begins at
// 0x604830. The two callers on the game side are Bitmap24Bit::importPCXFile
// (0x44eef0) and Bitmap816::importPCXFile (0x44fa40); each calls five of the
// band's rows and their call ORDER order-maps the exports one for one:

//   0x6042a0  295 B   pcxinfo(const char*, PcxData*)
//   0x603590   37 B   allocimage(imgdes*, int, int, int)   -> worker 0x6035c0
//   0x603e00 1172 B   loadpcx(const char*, imgdes*)
//   0x603b20  722 B   flipimage(imgdes*, imgdes*)
//   0x6037a0  110 B   freeimage(imgdes*)

// Corroboration inside the band: 0x6035c0 zeroes 11 dwords (`mov ecx,0xb /
// rep stosd`) - sizeof(imgdes) - validates bits-per-pixel against {1, 8, 24}
// with 4 folded onto 8, returns -26 for anything else, and writes
// `colors = 1 << bpp` at +0x1c (zero for 24bpp); 0x6037a0 releases `bmh` at
// +0x24 through GlobalHandle/GlobalUnlock/GlobalFree and `hBitmap` at +0x28
// through DeleteObject, then re-zeroes the same eleven dwords. The band's
// import set is the rest of the fingerprint: OpenFile/_lread/_llseek/_lclose,
// GlobalAlloc/Lock/Unlock/Free/Handle, CreateCompatibleDC/SelectObject/
// DeleteDC/DeleteObject, GetDesktopWindow/GetDC/ReleaseDC and IsBadReadPtr -
// public wrappers use stdcall (ret N), while the allocation worker and
// dimension helper use cdecl. The compiled wrappers omit EBP frames.

// Recovered external-library code is in vendor/victor-4.11/, one C file per
// library member under its original module name (viccore.c, flip.c,
// savepcx.c, onebit.c, ...); see README.md there.
#ifndef HOMM3_PCX_H
#define HOMM3_PCX_H

// Use the SDK declarations for the external RGBQUAD, BITMAPINFOHEADER and
// HBITMAP ABI instead of maintaining a second Windows structure definition.
// Bitmap24Bit also uses numeric_limits::max(); suppress the SDK function
// macros while importing these ABI types.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "platform.h"

// VICDEFS.H declares the API `_export WINAPI` and defines `_export` away
// for Win32.
#define _export

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PcxData {
    int PCXvers;
    unsigned int width;
    unsigned int length;
    int BPPixel;
    int Nplanes;
    int BytesPerLine;
    int PalInt;
    int vbitcount;
} PcxData;

typedef struct imgdes {
    unsigned char* ibuff;
    unsigned int stx;
    unsigned int sty;
    unsigned int endx;
    unsigned int endy;
    unsigned int buffwidth;
    RGBQUAD* palette;
    int colors;
    int imgtype;
    BITMAPINFOHEADER* bmh;
    HBITMAP hBitmap;
} imgdes;

// VICDEFS.H 4.11 declares the PCX reader, palette reader, file info and
// writer together with the image allocation and conversion entry points.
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

#endif  // HOMM3_PCX_H
