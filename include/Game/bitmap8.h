#ifndef HOMM3_BITMAP8_H
#define HOMM3_BITMAP8_H

#include "palette.h"
#include "resource.h"

// One byte per pixel indexes the bitmap's own 24-bit palette.
class Bitmap8Bit : public resource {
public:
    typedef unsigned char TPixel;

private:
    int DataSize;
    int ImageSize;
    int Width;
    int Height;
    unsigned char* map;
    TPalette24 palette;

public:
    Bitmap8Bit();
    Bitmap8Bit(const char* name, int w, int h, unsigned char* data,
               const TPalette24& p24, int csize);
    Bitmap8Bit(const char* name, const char* path);
    virtual ~Bitmap8Bit();

    void import(int w, int h, unsigned char* data, const TPalette24& p24,
                int csize);
#ifdef _WIN32
    int exportPCXFile(const char* filename);
#endif
    void clear();

    int GetDataSize() const { return DataSize; }
    int GetImageSize() const { return ImageSize; }
    int GetWidth() const { return Width; }
    int GetHeight() const { return Height; }
    int GetPitch() const { return Width; }

    unsigned char* GetPalette() { return palette.Palette; }
    unsigned char* GetMap(int x, int y) { return map + y * GetPitch() + x; }

private:
    int importPCXFile(const char* filename);
};

#endif
