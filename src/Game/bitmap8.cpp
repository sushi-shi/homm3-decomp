// bitmap8.cpp - E:\gamedcs\bitmap8.cpp
//
// Retail links this object between bitmap24 and bitmap816. Its one
// surviving contribution is the <string> guard at 0x44f7b0, behind
// bitmap24's own guard 0x44f790 and ahead of Bitmap816's deleting
// destructor 0x44f7d0. Nothing in Complete references Bitmap8Bit, so the
// linker's /OPT:REF removed every function below and the class's vtable
// (none lies between Bitmap24Bit's 0x63b9f4 and Bitmap816's 0x63ba14): no
// function here has a retail body.
//
// Dreamcast's bitmap8.obj defines the class: three constructors
// (bitmap8.cpp lines 32, 40, 55), the destructor (68), import (75), clear
// (102), exportPCXFile (208) and importPCXFile (248). Loki h3maped compiles
// Bitmap8.cpp with all of it (0x08196074..0x08196514), the seven accessors
// included, its PCX bodies emptied for Linux; the bodies below follow
// Dreamcast. exportPCXFile calls Victor's allocimage, savepcx and freeimage,
// importPCXFile pcxinfo, allocimage, loadpcx, flipimage and freeimage.
// savepcx is declared here, with the C linkage of Victor's savepcx.c:
// pcx.h is also the head of the library's own header, and one more
// declaration there moves the handle numbering VC5's Store1bppBits_ and
// loadpcx depend on (docs/vc6/victor-library.md, "The declaration count").
#include <string>

#include <string.h>

#include "bitmap8.h"

#include "pcx.h"

extern "C" int __stdcall savepcx(const char* fname, imgdes* srcimg);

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
    : resource(name, RType_bitmap),
      ImageSize(w * h), Width(w), Height(h), palette(&p24)
{
    DataSize = csize ? csize : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

DC_ADDRESS(0x0534cc, 0x74)
DC_LOC(55, 9)
Bitmap8Bit::Bitmap8Bit(const char* name, const char* path)
    : resource(name, RType_bitmap),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
    char fileName[261];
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

// Dreamcast stores the second palette byte in rgbBlue and the third in
// rgbGreen, the reverse of importPCXFile's order; kept as compiled.
DC_ADDRESS(0x053618, 0xf0)
DC_LOC(208, 35)
int Bitmap8Bit::exportPCXFile(const char* filename)
{
    imgdes pcxfile;
    if (!map)
        return 2;

    allocimage(&pcxfile, Width, Height, 8);
    for (int y = 0; y < Height; ++y) {
        memcpy(pcxfile.ibuff + y * pcxfile.buffwidth, map + y * Width,
               Width);
    }
    for (int i = 0; i < bitmap8PaletteColors; ++i) {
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
    PcxData pdat;
    imgdes pcxfile;
    int error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    ImageSize = Width * Height;
    DataSize = ImageSize;
    map = new unsigned char[ImageSize];
    if (!map)
        return 2;

    allocimage(&pcxfile, pdat.width, pdat.length, pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);

    for (int y = 0; y < Height; ++y) {
        memcpy(map + y * Width, pcxfile.ibuff + y * pcxfile.buffwidth,
               Width);
    }
    for (int i = 0; i < bitmap8PaletteColors; ++i) {
        palette.Palette[i * 3] = pcxfile.palette[i].rgbRed;
        palette.Palette[i * 3 + 1] = pcxfile.palette[i].rgbGreen;
        palette.Palette[i * 3 + 2] = pcxfile.palette[i].rgbBlue;
    }
    freeimage(&pcxfile);
    return 0;
}

// Loki h3maped 0x0819649c..0x08196514, behind importPCXFile. Dreamcast's
// Bitmap8Bit record declares the seven accessors and emits no body.
// @dc-unemitted-body: 0x58bb loki:0x0819649c GetDataSize__C10Bitmap8Bit
int Bitmap8Bit::GetDataSize() const
{
    return DataSize;
}

// @dc-unemitted-body: 0x58bb loki:0x081964b0 GetImageSize__C10Bitmap8Bit
int Bitmap8Bit::GetImageSize() const
{
    return ImageSize;
}

// @dc-unemitted-body: 0x58bb loki:0x081964c4 GetWidth__C10Bitmap8Bit
int Bitmap8Bit::GetWidth() const
{
    return Width;
}

// @dc-unemitted-body: 0x58bb loki:0x081964d8 GetHeight__C10Bitmap8Bit
int Bitmap8Bit::GetHeight() const
{
    return Height;
}

// @dc-unemitted-body: 0x58bb loki:0x081964ec GetPitch__C10Bitmap8Bit
int Bitmap8Bit::GetPitch() const
{
    return Width;
}

// Dreamcast declares the raw palette bytes as the result (unsigned char*),
// and Loki 0x08196500 returns this + 0x4c, the palette's colour array.
// @dc-unemitted-body: 0x58be loki:0x08196500 GetPalette__10Bitmap8Bit
unsigned char* Bitmap8Bit::GetPalette()
{
    return palette.Palette;
}

// @dc-unemitted-body: 0x58bf loki:0x08196514 GetMap__10Bitmap8Bitii
unsigned char* Bitmap8Bit::GetMap(int x, int y)
{
    return map + y * GetPitch() + x;
}
