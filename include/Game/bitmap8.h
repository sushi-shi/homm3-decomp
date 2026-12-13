#ifndef HOMM3_BITMAP8_H
#define HOMM3_BITMAP8_H

#include "va.h"

#include "palette.h"
#include "resource.h"

// The 24-bit palette's colour count: the PCX exporter and importer copy
// this many RGB triples between the palette and Victor's image.
enum { bitmap8PaletteColors = 256 };

// Dreamcast bitmap8.obj and Loki h3maped (0x08196074..0x08196514) define the
// class; Complete keeps no body of it (src/Game/bitmap8.cpp). The layout is
// Bitmap24Bit's with a 24-bit palette behind it: Dreamcast's import stores the
// byte count at +0x1c, the image size at +0x20, width and height at +0x24 and
// +0x28, the pixel pointer at +0x2c, and assigns the palette at +0x30.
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

    // Loki h3maped 0x0819649c..0x08196514 supplies the seven bodies.
    // SoD 3.1 has no copies after importPCXFile. As in Bitmap16Bit and
    // Bitmap24Bit, keep the accessors in the class.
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
