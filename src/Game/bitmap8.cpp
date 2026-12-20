// Dead in retail (never called; SoD 3.1 /Od 0x494450, unconfirmed in Complete):
// The game does not use this indexed bitmap class.
//
// Evidence: Bitmap8.cpp remains between the 24-bit and 8-to-16-bit bitmap
// modules. DC and SoD retain PCX I/O. Loki h3maped stubs it out.
#include <string>

#include <string.h>

#include "bitmap8.h"

#include "pcx.h"

DC_ADDRESS(0x0533f0, 0x58)
DC_LOC(32, 3)
Bitmap8Bit::Bitmap8Bit()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
}

DC_ADDRESS(0x053448, 0x84)
DC_LOC(40, 10)
Bitmap8Bit::Bitmap8Bit(const char* name, int w, int h, unsigned char* data,
                       const TPalette24& p24, int csize)
    : resource(name, RType_bitmap8),
      ImageSize(w * h), Width(w), Height(h), palette(p24)
{
    DataSize = csize ? csize : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

DC_ADDRESS(0x0534cc, 0x74)
DC_LOC(55, 9)
Bitmap8Bit::Bitmap8Bit(const char* name, const char* path)
    : resource(name, RType_bitmap8),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
    char fileName[MAX_PATH + 1];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

DC_ADDRESS(0x053540, 0x46)
DC_LOC(68, 4)
Bitmap8Bit::~Bitmap8Bit()
{
    if (map)
        delete[] map;
}

DC_ADDRESS(0x053588, 0x64)
DC_LOC(75, 22)
void Bitmap8Bit::import(int w, int h, unsigned char* data, const TPalette24& p24,
                        int csize)
{
    clear();
    Width = w;
    Height = h;
    ImageSize = w * h;
    DataSize = csize ? csize : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
    palette = p24;
}

DC_ADDRESS(0x0535ec, 0x2a)
DC_LOC(102, 13)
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

// Retail bug: Export swaps green and blue relative to import.
//
// Evidence: SoD 3.1 at 0x4949a0 stores the three channels at offsets
// 2, 0, 1 in the Victor palette. Import at 0x494b00 reads 2, 1, 0.
DC_ADDRESS(0x053618, 0xf0)
DC_LOC(208, 35)
int Bitmap8Bit::exportPCXFile(const char* filename)
{
    imgdes pcxfile;
    int result;
    int i;

    if (!map)
        return 2;

    result = allocimage(&pcxfile, Width, Height, 8);
    for (i = 0; i < Height; ++i) {
        unsigned char* src;
        unsigned char* dst;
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

DC_ADDRESS(0x053708, 0x118)
DC_LOC(248, 55)
int Bitmap8Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    int result;
    PcxData pdat;
    int i;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    ImageSize = Width * Height;
    DataSize = ImageSize;
    map = new unsigned char[DataSize];
    if (!map)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);

    for (i = 0; i < Height; ++i) {
        unsigned char* src = pcxfile.ibuff + i * pcxfile.buffwidth;
        unsigned char* dst = map + i * Width;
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
