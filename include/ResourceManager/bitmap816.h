#ifndef HOMM3_BITMAP816_H
#define HOMM3_BITMAP816_H

#include "va.h"

#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

// Partial model: the resource base is byte-proven by
// bitmapBorder::SetImage (name strcmp at +4, Dispose vcall); the
// embedded palette pair at +0x50/+0x250 by SetPlayerPaletteColors.
class Bitmap816 : public resource {
public:
    typedef unsigned char TPixel;
    enum { PixelSize = 1 };

    Bitmap816(int w, int h);
    // The palette parameters below are const references.
    //
    // Evidence: only ??0Bitmap816@@QAE@PBDHHPAEABVTPalette16@@H@Z,
    // ?import@Bitmap816@@QAEXHHPAEABVTPalette16@@H@Z and
    // ?SetPalette@Bitmap816@@QAEXABVTPalette24@@@Z fit the SoD 3.1 /Od
    // incremental jumps of their bodies 0x494ec0, 0x495330 and 0x495ce0
    // (buckets 2736 in 2736..2737, 2069 in 2064..2070, 6246 in 6246..6247);
    // Loki h3maped mangles the same three (RC10TPalette16, RC10TPalette24).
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

    // Dreamcast declares both before GetWidth. Loki h3maped 0x08192a60
    // and 0x08192a78 return the fields at +0x1c and +0x20.
    // @dc-declaration-only: 0x2444
    int GetDataSize() const { return DataSize; }
    // @dc-declaration-only: 0x2444
    int GetImageSize() const { return ImageSize; }

    // Bitmap816.h:70/71 header accessors. DrawBackground's Dreamcast xref
    // graph records both inlined uses.
    DC_ADDRESS(0x020164, 0xc)
    DC_LOC(69, 1)
    int GetWidth() const { return Width; }

    DC_ADDRESS(0x020170, 0xc)
    DC_LOC(70, 1)
    int GetHeight() const { return Height; }

    // DC Bitmap816.h:71 returns Width, while GetMap below addresses rows
    // through Pitch; masked Darken depends on that distinction.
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

    // DC Bitmap816.h:98/99; inlined in masked Darken.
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
    // DC names both dwords; retail vtable slot 2 reads DataSize directly
    // and adds the fixed 0x56c-byte object extent.
    int DataSize;  // +0x1c
    int ImageSize;  // +0x20
    // Byte-proven by bitmapBorder::GetRealWidth /
    // GetRealHeight (0x4504a0 / 0x4504b0), which read +0x24 and +0x28
    // off this object; the names are the DC fieldlist's (Width@36,
    // Height@40 - the same offsets, since resource is 0x1c on both
    // builds).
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
