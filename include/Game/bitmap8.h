#ifndef HOMM3_BITMAP8_H
#define HOMM3_BITMAP8_H

#include "va.h"

#include "palette.h"
#include "resource.h"

// Dreamcast bitmap8.obj and Loki h3maped (0x08196074..0x08196514) define the
// class; Complete keeps no body of it (src/Game/bitmap8.cpp). The layout is
// Bitmap24Bit's with a 24-bit palette behind it: Dreamcast's import stores the
// byte count at +0x1c, the image size at +0x20, width and height at +0x24 and
// +0x28, the pixel pointer at +0x2c, and assigns the palette at +0x30.
class Bitmap8Bit : public resource {
public:
    unsigned int m_dataSize;
    int m_imageSize;
    int m_width;
    int m_height;
    unsigned char* m_data;
    TPalette24 m_palette;

    Bitmap8Bit();
    Bitmap8Bit(const char* name, int w, int h, unsigned char* data,
               const TPalette24& p24, int csize);
    Bitmap8Bit(const char* name, const char* path);
    virtual ~Bitmap8Bit();

    void import(int w, int h, unsigned char* data, const TPalette24& p24,
                int csize);
    void clear();
    int exportPCXFile(const char* filename);
    int importPCXFile(const char* filename);

    // Loki h3maped defines the accessors out of line (0x0819649c..).
    int GetDataSize() const;
    int GetImageSize() const;
    int GetWidth() const;
    int GetHeight() const;
    int GetPitch() const;
    TPalette24* GetPalette();
    unsigned char* GetMap(int x, int y);
};

#endif  /* HOMM3_BITMAP8_H */
