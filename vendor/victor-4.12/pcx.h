// LIBRARY: the five entry points below are the **Victor Image Processing
// Library** (Catenary Systems), linked statically.
// `imgdes` with exactly these eleven fields under exactly these names -
// ibuff / stx / sty / endx / endy / buffwidth / palette / colors / imgtype /
// bmh / hBitmap - is Victor's own image descriptor, and allocimage /
// freeimage / flipimage / loadpcx / savepcx / pcxinfo is its documented API.

// It occupies the tail, about 4.7 KB in 22 functions, ending where zlib's
// own band begins. The two callers on the game side are
// Bitmap24Bit::importPCXFile and Bitmap816::importPCXFile; each calls five
// of the band's rows and their call ORDER order-maps the exports one for one

#ifndef HOMM3_PCX_H
#define HOMM3_PCX_H

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "platform.h"

struct PcxData {
    int PCXvers;
    unsigned int width;
    unsigned int length;
    int BPPixel;
    int Nplanes;
    int BytesPerLine;
    int PalInt;
    int vbitcount;
};

struct imgdes {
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
};

int __stdcall pcxinfo(const char* filename, PcxData* data);
int __stdcall allocimage(imgdes* image, int width, int height,
                         int bitsPerPixel);
int __stdcall loadpcx(const char* filename, imgdes* image);
int __stdcall flipimage(imgdes* source, imgdes* destination);
void __stdcall freeimage(imgdes* image);

#endif
