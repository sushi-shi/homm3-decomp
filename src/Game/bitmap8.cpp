// Never called.
// The game does not use this indexed bitmap class.
#include <stdlib.h>
#include <string>

#include <string.h>

#include "bitmap8.h"

#include "pcx.h"

Bitmap8Bit::Bitmap8Bit()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
}

Bitmap8Bit::Bitmap8Bit(const char* name, i32 w, i32 h, u8* data,
                       const TPalette24& p24, i32 csize)
    : resource(name, RType_bitmap8),
      ImageSize(w * h), Width(w), Height(h), palette(p24)
{
    DataSize = csize ? csize : ImageSize;
    map = new u8[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

Bitmap8Bit::Bitmap8Bit(const char* name, const char* path)
    : resource(name, RType_bitmap8),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
    char fileName[_MAX_PATH + 1];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

Bitmap8Bit::~Bitmap8Bit()
{
    if (map)
        delete[] map;
}

void Bitmap8Bit::import(i32 w, i32 h, u8* data, const TPalette24& p24,
                        i32 csize)
{
    clear();
    Width = w;
    Height = h;
    ImageSize = w * h;
    DataSize = csize ? csize : ImageSize;
    map = new u8[DataSize];
    if (map)
        memcpy(map, data, DataSize);
    palette = p24;
}

void Bitmap8Bit::clear()
{
    Width = 0;
    Height = 0;
    DataSize = 0;
    ImageSize = 0;
    if (map) {
        delete[] map;
        map = NULL;
    }
}

#ifdef _WIN32
// Never called.
// Retail bug: Export swaps green and blue relative to import.
i32 Bitmap8Bit::exportPCXFile(const char* filename)
{
    imgdes pcxfile;
    i32 i;

    if (!map)
        return 2;

    allocimage(&pcxfile, Width, Height, 8);
    for (i = 0; i < Height; ++i) {
        u8* src;
        u8* dst;
        dst = pcxfile.ibuff + i * pcxfile.buffwidth;
        src = map + i * Width;
        memcpy(dst, src, Width);
    }
    for (i = 0; i < PALETTE_COLOR_COUNT; ++i) {
        pcxfile.palette[i].rgbRed = palette.Palette[i * 3];
        pcxfile.palette[i].rgbBlue = palette.Palette[i * 3 + 1];
        pcxfile.palette[i].rgbGreen = palette.Palette[i * 3 + 2];
    }
    savepcx(filename, &pcxfile);
    freeimage(&pcxfile);
    return 0;
}
#endif

i32 Bitmap8Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    i32 result;
    PcxData pdat;
    i32 i;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    ImageSize = Width * Height;
    DataSize = ImageSize;
    map = new u8[DataSize];
    if (!map)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);

    for (i = 0; i < Height; ++i) {
        u8* src = pcxfile.ibuff + i * pcxfile.buffwidth;
        u8* dst = map + i * Width;
        memcpy(dst, src, Width);
    }
    for (i = 0; i < PALETTE_COLOR_COUNT; ++i) {
        palette.Palette[i * 3] = pcxfile.palette[i].rgbRed;
        palette.Palette[i * 3 + 1] = pcxfile.palette[i].rgbGreen;
        palette.Palette[i * 3 + 2] = pcxfile.palette[i].rgbBlue;
    }
    freeimage(&pcxfile);
    return 0;
}
