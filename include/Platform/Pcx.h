#ifndef HOMM3_PLATFORM_PCX_H
#define HOMM3_PLATFORM_PCX_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "Platform/Rgb.h"

// A loose PCX picture in the Data folder takes the place of an archive's.
// The original read it with the Victor image library. The records and
// calls below keep that library's names. src/Platform/Pcx.cpp reads pictures
// of 256 colors and of 24-bit RGB.

// What the file's header says.
struct PcxData {
    i32 PCXvers;
    u32 width;
    u32 length;
    i32 BPPixel; // bits per pixel of one plane
    i32 Nplanes;
    i32 BytesPerLine; // of one plane
    i32 PalInt;
    i32 vbitcount; // BPPixel * Nplanes
};

// A picture in memory. The corners of its area are inclusive, and
// buffwidth is a row's length in bytes. loadpcx leaves the bottom row first,
// until flipimage.
//
//     ibuff -> [ bottom row ]   (stx,sty) +---------+
//              [    ...     ]             |         |
//              [  top row   ]             +---------+ (endx,endy)
struct imgdes {
    u8* ibuff;
    u32 stx;
    u32 sty;
    u32 endx;
    u32 endy;
    u32 buffwidth;
    RGBQUAD* palette;
    i32 colors;
    i32 imgtype;
};

// Each returns 0, or a negative number when it fails.
i32 pcxinfo(utf8::View name, PcxData* data);
i32 allocimage(imgdes* image, i32 width, i32 length, i32 bitsPerPixel);
i32 loadpcx(utf8::View name, imgdes* image);
// Turns the picture upside down. The two images must be the same one.
i32 flipimage(imgdes* source, imgdes* target);

void freeimage(imgdes* image);

#endif
