#include <string>

#include <string.h>

#include "bitmap8.h"

#include "pcx.h"

int __stdcall savepcx(const char* filename, imgdes* image);

Bitmap8Bit::Bitmap8Bit()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
}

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

Bitmap8Bit::Bitmap8Bit(const char* name, const char* path)
    : resource(name, RType_bitmap),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
    char fileName[261];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

Bitmap8Bit::~Bitmap8Bit()
{
    if (map)
        delete[] map;
}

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

int Bitmap8Bit::GetDataSize() const
{
    return DataSize;
}

int Bitmap8Bit::GetImageSize() const
{
    return ImageSize;
}

int Bitmap8Bit::GetWidth() const
{
    return Width;
}

int Bitmap8Bit::GetHeight() const
{
    return Height;
}

int Bitmap8Bit::GetPitch() const
{
    return Width;
}

unsigned char* Bitmap8Bit::GetPalette()
{
    return palette.Palette;
}

unsigned char* Bitmap8Bit::GetMap(int x, int y)
{
    return map + y * GetPitch() + x;
}
