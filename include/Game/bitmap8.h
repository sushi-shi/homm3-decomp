#ifndef HOMM3_BITMAP8_H
#define HOMM3_BITMAP8_H

#include "palette.h"
#include "resource.h"

// The 24-bit palette's colour count: the PCX exporter and importer copy
// this many RGB triples between the palette and Victor's image.
enum { bitmap8PaletteColors = 256 };

// The layout is Bitmap24Bit's with a 24-bit palette behind it.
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

    int GetDataSize() const;
    int GetImageSize() const;
    int GetWidth() const;
    int GetHeight() const;
    int GetPitch() const;
    unsigned char* GetPalette();
    unsigned char* GetMap(int x, int y);

private:
    int importPCXFile(const char* filename);
};

#endif
