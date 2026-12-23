#ifndef HOMM3_BITMAP8_H
#define HOMM3_BITMAP8_H

#include "fixed_ints.h"
#include "palette.h"
#include "resource.h"

// One byte per pixel indexes the bitmap's own 24-bit palette.
class Bitmap8Bit : public resource {
public:
    typedef u8 TPixel;

private:
    i32 DataSize;
    i32 ImageSize;
    i32 Width;
    i32 Height;
    u8* map;
    TPalette24 palette;

public:
    Bitmap8Bit();
    Bitmap8Bit(const char* name, i32 w, i32 h, u8* data,
               const TPalette24& p24, i32 csize);
    Bitmap8Bit(const char* name, const char* path);
    virtual ~Bitmap8Bit();

    void import(i32 w, i32 h, u8* data, const TPalette24& p24,
                i32 csize);
#ifdef _WIN32
    i32 exportPCXFile(const char* filename);
#endif
    void clear();

    i32 GetDataSize() const { return DataSize; }
    i32 GetImageSize() const { return ImageSize; }
    i32 GetWidth() const { return Width; }
    i32 GetHeight() const { return Height; }
    i32 GetPitch() const { return Width; }

    u8* GetPalette() { return palette.Palette; }
    u8* GetMap(i32 x, i32 y) { return map + y * GetPitch() + x; }

private:
    i32 importPCXFile(const char* filename);
};

#endif
