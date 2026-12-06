#ifndef HOMM3_BITMAP816_H
#define HOMM3_BITMAP816_H

#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

class Bitmap816 : public resource {
public:
    Bitmap816(int w, int h);
    Bitmap816(const char* name, int w, int h, unsigned char* data,
              TPalette16* p16, int csize);
    Bitmap816(const char* name, int rbits, int rshift,
              int gbits, int gshift, int bbits, int bshift);
    Bitmap816(const char* name, const char* path,
              int rbits, int rshift, int gbits, int gshift,
              int bbits, int bshift);
    virtual ~Bitmap816();
    void import(int w, int h, unsigned char* data, TPalette16& p16, int size);
    void clear();
    void zBufferDraw(int sx, int sy, int sw, int sh, unsigned short* dst,
        int dx, int dy, int dw, int dh, int dpitch, int id) const;
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst, int dx,
        int dy, int dw, int dh, int dpitch, bool tblit) const;
    void Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst, int dx,
        int dy, bool tblit) const;
    void mark_puzzle(bool* visible, long dest_x, long dest_y);
    void SetPalette(const unsigned short* pal);
    void SetPalette(TPalette24* pal24);
    void ResetPalette();

    int GetWidth() const { return Width; }

    int GetHeight() const { return Height; }

    int GetPitch() const { return Width; }

    TPalette16& GetPalette() { return Palette; }

    const TPalette16& GetPalette() const { return Palette; }

    // Complete embeds both palettes.
    TPalette24& GetPalette24() { return Palette24; }

    unsigned char* GetMap(int x, int y) { return map + Pitch * y + x; }

    const unsigned char* GetMap(int x, int y) const
    {
        return map + Pitch * y + x;
    }

private:
    int importPCXFile(const char* filename, int rbits, int rshift,
        int gbits, int gshift, int bbits, int bshift);
    int DataSize;
    int ImageSize;
    int Width;
    int Height;
    int Pitch;
    unsigned char* map;

    TPalette16 Palette;
    TPalette24 Palette24;

public:
    virtual unsigned int getSize() const;
    virtual void zBufferDraw(int sx, int sy, int sw, int sh,
        unsigned short* zBuffer, int dx, int dy, int id) const;
};

#endif
