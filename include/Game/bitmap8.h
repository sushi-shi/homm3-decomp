#ifndef HOMM3_BITMAP8_H
#define HOMM3_BITMAP8_H

#include "va.h"

#include "palette.h"
#include "resource.h"

// PCX files store one RGB triple for each possible pixel value.
enum { bitmap8PaletteColors = 256 };

// One byte per pixel indexes the bitmap's own 24-bit palette.
//
// Evidence: Dreamcast bitmap8.obj and Loki 0x08196074..0x08196514
// retain the class. Complete discards it.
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
    int exportPCXFile(const char* filename);
    void clear();

    // Evidence: Loki h3maped 0x0819649c..0x08196514 retains the accessors.
    // @dc-declaration-only: 0x58bb
    int GetDataSize() const { return DataSize; }
    // @dc-declaration-only: 0x58bb
    int GetImageSize() const { return ImageSize; }
    // @dc-declaration-only: 0x58bb
    int GetWidth() const { return Width; }
    // @dc-declaration-only: 0x58bb
    int GetHeight() const { return Height; }
    // @dc-declaration-only: 0x58bb
    int GetPitch() const { return Width; }

    // Loki 0x08196500 returns this + 0x4c, the palette's colour array.
    // @dc-declaration-only: 0x58be
    unsigned char* GetPalette() { return palette.Palette; }
    // @dc-declaration-only: 0x58bf
    unsigned char* GetMap(int x, int y) { return map + y * GetPitch() + x; }

private:
    int importPCXFile(const char* filename);
};

#endif  /* HOMM3_BITMAP8_H */
