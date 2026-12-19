#ifndef HOMM3_BITMAP816_H
#define HOMM3_BITMAP816_H

#include "va.h"

#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

// One byte per pixel indexes a palette. Separate the display colors
// from the original 24-bit colors.
class Bitmap816 : public resource {
public:
    typedef unsigned char TPixel;
    enum { PixelSize = 1 };

    Bitmap816(int w, int h);
    // The palette is passed by const reference in each overload.
    //
    // Evidence: SoD 0x494ec0, 0x495330 and 0x495ce0 jump slots agree with
    // Loki h3maped's RC10TPalette16 and RC10TPalette24 parameter types.
    Bitmap816(const char* name, int w, int h, unsigned char* data,
              const TPalette16& p16, int csize);
    Bitmap816(const char* name, int rbits, int rshift,
              int gbits, int gshift, int bbits, int bshift);
    Bitmap816(const char* name, const char* path,
              int rbits, int rshift, int gbits, int gshift,
              int bbits, int bshift);
    virtual ~Bitmap816();
    void import(int w, int h, unsigned char* data, const TPalette16& p16,
                int size);
    void clear();
    void zBufferDraw(int sx, int sy, int sw, int sh, unsigned short* dst,
        int dx, int dy, int dw, int dh, int dpitch, int id) const;
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst, int dx,
        int dy, int dw, int dh, int dpitch, bool tblit) const;
    void Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst, int dx,
        int dy, bool tblit) const;
    void mark_puzzle(bool* visible, long dest_x, long dest_y);
    void SetPalette(const unsigned short* pal);
    void SetPalette(const TPalette24& pal24);
    void ResetPalette();

    // Loki h3maped 0x08192a60 and 0x08192a78 return the two sizes.
    // @dc-declaration-only: 0x2444
    int GetDataSize() const { return DataSize; }
    // @dc-declaration-only: 0x2444
    int GetImageSize() const { return ImageSize; }

    DC_ADDRESS(0x020164, 0xc)
    DC_LOC(69, 1)
    int GetWidth() const { return Width; }

    DC_ADDRESS(0x020170, 0xc)
    DC_LOC(70, 1)
    int GetHeight() const { return Height; }

    // Masked Darken steps by Width after locating its first row with Pitch.
    DC_ADDRESS(0x05256c, 0x4)
    DC_LOC(71, 1)  // DC stub
    int GetPitch() const { return Width; }

    DC_ADDRESS(0x02017c, 0x10)
    DC_LOC(72, 1)
    TPalette16& GetPalette() { return Palette; }

    DC_ADDRESS(0x19c5e8, 0x8)
    DC_LOC(73, 1)
    const TPalette16& GetPalette() const { return Palette; }

    // Complete embeds both palettes; DC stored pointers to the same types.
    DC_ADDRESS(0x054300, 0x8)
    DC_LOC(74, 1)
    TPalette24& GetPalette24() { return Palette24; }

    // Both Loki overloads return this + 0x250 (0x08192b0c, 0x08192b24).
    // @dc-declaration-only: 0x2447
    const TPalette24& GetPalette24() const { return Palette24; }

    DC_ADDRESS(0x052570, 0xe)
    DC_LOC(98, 2)
    unsigned char* GetMap(int x, int y) { return map + y * Pitch + x; }

    DC_ADDRESS(0x19c5f0, 0xe)
    DC_LOC(104, 2)
    const unsigned char* GetMap(int x, int y) const
    {
        return map + y * Pitch + x;
    }

private:
    int importPCXFile(const char* filename, int rbits, int rshift,
        int gbits, int gshift, int bbits, int bshift);
    int DataSize;  // +0x1c
    int ImageSize;  // +0x20
    int Width;  // +0x24
    int Height;  // +0x28
    int Pitch;  // +0x2c
    TPixel* map;  // +0x30

    TPalette16 Palette;
    TPalette24 Palette24;

public:
    virtual int get_memory_usage() const;
    virtual void zBufferDraw(int sx, int sy, int sw, int sh,
        unsigned short* zBuffer, int dx, int dy, int id) const;
};
SIZE(Bitmap816, 0x56c);

#endif  /* HOMM3_BITMAP816_H */
