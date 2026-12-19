#ifndef HOMM3_CSPRITEFRAME_H
#define HOMM3_CSPRITEFRAME_H

#include "va.h"

#include "resource.h"

class TPalette16;

// Frame encoding stored in the DEF header.
enum TEncodingMethod {
    eEncodeRaw = 0,
    eEncodeGeneralRLE = 1,
    eEncodeTilesetRLE = 2,
    eEncodeAdvObjRLE = 3,
    kNumEncodingMethods = 4
};

// A control run repeats one index. Its effect depends on which part
// of the sprite is being drawn and whether an outline color is set.
enum TRleControlCode {
    eRleControlShadow75 = 1,
    // Tile shadows retain 3/4 of the background for codes 1 and 2,
    // and 1/2 for codes 3 and 4.
    eRleControlShadow2 = 2,
    eRleControlShadow3 = 3,
    eRleControlShadow50 = 4,
    eRleControlOutline5 = 5,
    eRleControlOutline6 = 6,
    eRleControlOutline7 = 7
};

// A run of n pixels stores n - 1. Only a literal run carries pixel bytes.
//
//     General RLE    [ code  ][ n - 1 ]    up to 256 pixels
//     Packed RLE     [ccc|nnnnn]           up to 32 pixels
//
// In hex, the same five pixels (01 01 20 24 30) encode as
//
//     General        01 01   ff 02 20 24 30
//     Tile or object 21      e2    20 24 30
//                    repeat  literal
enum TPackedRleControlCode {
    ePackedRleLiteral = 7,
    ePackedRleMaxRunLength = 32
};

// Duff-loop entry selected by a raw row's width modulo eight. A zero
// remainder enters the full eight-pixel arm.
enum TRawRowUnrollEntry {
    eRawRowUnroll8 = 0,
    eRawRowUnroll1 = 1,
    eRawRowUnroll2 = 2,
    eRawRowUnroll3 = 3,
    eRawRowUnroll4 = 4,
    eRawRowUnroll5 = 5,
    eRawRowUnroll6 = 6,
    eRawRowUnroll7 = 7
};

class CSpriteFrame : public resource {
public:
    typedef unsigned char TPixel;
    enum { PixelSize = 1 };

private:
    // Evidence: The SoD jump to 0x4d9f80 requires private access.
    CSpriteFrame();

public:
    CSpriteFrame(const char* name, bool cropped);
    // Evidence: Loki h3maped assertion strings retain the defaults here
    // and on the draw routines below.
    CSpriteFrame(const char* name, int w, int h, TPixel* data,
                 int csize, TEncodingMethod encoding = eEncodeRaw);
    CSpriteFrame(const char* name, int w, int h, TPixel* data,
                 int csize, TEncodingMethod encoding,
                 int cw, int ch, int cx, int cy);
    int Crop();
    void Encode(TEncodingMethod method);
    virtual ~CSpriteFrame();
    void clear();

    virtual int get_memory_usage() const;
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
              int dx, int dy, int dw, int dh, int dpitch,
              TPalette16& pal, bool hflip = false,
              bool tblit = true) const;

    void DrawCreature(int sx, int sy, int sw, int sh,
                      unsigned short* dst, int dx, int dy, int dw, int dh,
                      int dpitch, TPalette16& pal, bool hflip,
                      unsigned short outcolor) const;
    void DrawCreatureAlpha(int sx, int sy, int sw, int sh,
                           unsigned short* dst, int dx, int dy, int dw, int dh,
                           int dpitch, TPalette16& pal, bool hflip,
                           unsigned short outcolor) const;
    void DrawAdvObj(int sx, int sy, int sw, int sh, unsigned short* dst,
                    int dx, int dy, int dw, int dh, int dpitch,
                    TPalette16& pal, bool hflip) const;
    void DrawAdvObjWithFlag(int sx, int sy, int sw, int sh,
                            unsigned short* dst, int dx, int dy, int dw,
                            int dh, int dpitch, TPalette16& pal,
                            unsigned short flagcolor, bool hflip) const;
    void DrawAdvObjWithFlagAlpha(int sx, int sy, int sw, int sh,
                                 unsigned short* dst, int dx, int dy,
                                 int dw, int dh, int dpitch, TPalette16& pal,
                                 unsigned short flagcolor,
                                 bool hflip = false) const;
    void DrawAdvObjShadow(int sx, int sy, int sw, int sh, unsigned short* dst,
                          int dx, int dy, int dw, int dh, int dpitch,
                          TPalette16& pal, bool hflip) const;
    void DrawPointer(unsigned short* dst, int dx, int dy, int dw, int dh,
                     int dpitch, TPalette16& pal, bool hflip) const;
    void DrawInterface(int sx, int sy, int sw, int sh, unsigned short* dst,
                       int dx, int dy, int dw, int dh, int dpitch,
                       TPalette16& pal, bool hflip) const;
    void DrawTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                  int dx, int dy, int dw, int dh, int dpitch,
                  TPalette16& pal, bool hFlipped = false,
                  bool vFlipped = false) const;
    void DrawTileShadow(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hFlipped = false,
                        bool vFlipped = false) const;
    void DrawShroudTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hFlipped,
                        bool vFlipped) const;
    void DrawHero(int sx, int sy, int sw, int sh, unsigned short* dst,
                  int dx, int dy, int dw, int dh, int dpitch,
                  TPalette16& pal, bool hflip) const;
    void DrawHeroShadow(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hflip) const;
    void DrawHeroAlpha(int sx, int sy, int sw, int sh, unsigned short* dst,
                       int dx, int dy, int dw, int dh, int dpitch,
                       TPalette16& pal, bool hflip) const;
    void DrawCombatHero(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hflip) const;
    void DrawSpellEffect(int sx, int sy, int sw, int sh,
                         unsigned short* dst, int dx, int dy, int dw, int dh,
                         int dpitch, TPalette16& pal, bool hflip = false,
                         bool alpha = false) const;
    void DrawAdvObjWithFlagScaled50(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, unsigned short flagcolor) const;
    void DrawAdvObjShadowScaled50(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal) const;
    void DrawTileScaled50(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, bool hFlipped = false, bool vFlipped = false) const;
    void DrawAdvObjWithFlagScaled25(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, unsigned short flagcolor) const;
    void DrawAdvObjShadowScaled25(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal) const;
    void DrawTileScaled25(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, bool hFlipped = false, bool vFlipped = false) const;

    // Evidence: Loki h3maped retains these accessors at 0x81a4668..0x81a4773.
    // @dc-declaration-only: 0x1799
    int GetDataSize() const { return DataSize; }
    // @dc-declaration-only: 0x1799
    int GetImageSize() const { return ImageSize; }
    // @dc-declaration-only: 0x179a
    TEncodingMethod GetEncodingMethod() const { return EncodingMethod; }
    // @dc-declaration-only: 0x1799
    int GetWidth() const { return Width; }
    // @dc-declaration-only: 0x1799
    int GetHeight() const { return Height; }

    DC_ADDRESS(0x04cb90, 0x4)
    DC_LOC(87, 1)  // DC stub
    int GetCroppedWidth() const { return CroppedWidth; }

    DC_ADDRESS(0x08734c, 0x4)
    DC_LOC(88, 1)  // DC stub
    int GetCroppedHeight() const { return CroppedHeight; }

    DC_ADDRESS(0x04cb94, 0x4)
    DC_LOC(89, 1)  // DC stub
    int GetCroppedX() const { return CroppedX; }

    DC_ADDRESS(0x04cb98, 0x4)
    DC_LOC(90, 1)  // DC stub
    int GetCroppedY() const { return CroppedY; }

    // @dc-declaration-only: 0x1799
    int GetPitch() const { return Pitch; }
    // @dc-declaration-only: 0x179b
    unsigned char* GetMap() { return map; }
    TPixel GetPixel(int x, int y) const;

    static void SetPixelFormat(unsigned rmask, unsigned gmask,
                               unsigned bmask);
    static unsigned short div2mask;
    static unsigned short div4mask;

private:
    int importPCXFile(const char* filename);
    int importCroppedPCXFile(const char* filename);
    int DataSize;
    int ImageSize;
    TEncodingMethod EncodingMethod;
    int Width;
    int Height;
    int CroppedWidth;
    int CroppedHeight;
    int CroppedX;
    int CroppedY;
    int Pitch;
    TPixel* map;
    void EncodeGeneral();
    void EncodeTileset();
    void EncodeAdvObj();
    void DrawCreatureImpl(int sx, int sy, int sw, int sh,
                          unsigned short* dst, int dx, int dy, int dw,
                          int dh, int dpitch, TPalette16& pal,
                          bool hflip, unsigned short outcolor,
                          bool bAlpha) const;
    void DrawAdvObjImpl(int sx, int sy, int sw, int sh,
                        unsigned short* dst, int dx, int dy, int dw, int dh,
                        int dpitch, TPalette16& pal, bool hflip,
                        unsigned short flagcolor) const;
    void DrawAdvObjShadowImpl(int sx, int sy, int sw, int sh,
                              unsigned short* dst, int dx, int dy, int dw,
                              int dh, int dpitch, TPalette16& pal,
                              bool hflip) const;
    void Clip(int& sx, int& sy, int& sw, int& sh, int& dx, int& dy,
              int dw, int dh, bool bHFlip,
              bool bVFlip) const;
    void ClipScaled50(int& sx, int& sy, int& sw, int& sh, int& dx, int& dy,
        int dw, int dh, bool bHFlip, bool bVFlip) const;
    void ClipScaled25(int& sx, int& sy, int& sw, int& sh, int& dx, int& dy,
        int dw, int dh, bool bHFlip, bool bVFlip) const;
};
SIZE(CSpriteFrame, 0x48);

// Creature and hero drawing share these entry points for their normal
// and translucent variants.
DC_ADDRESS(0x074068, 0x68)
DC_LOC(147, 3)
inline void CSpriteFrame::DrawCreature(int sx, int sy, int sw, int sh,
                                       unsigned short* dst, int dx, int dy,
                                       int dw, int dh, int dpitch,
                                       TPalette16& pal, bool hflip,
                                       unsigned short outcolor) const
{
    DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, outcolor, false);
}

DC_ADDRESS(0x0740d0, 0x68)
DC_LOC(152, 3)
inline void CSpriteFrame::DrawCreatureAlpha(int sx, int sy, int sw, int sh,
                                            unsigned short* dst, int dx,
                                            int dy, int dw, int dh,
                                            int dpitch, TPalette16& pal,
                                            bool hflip,
                                            unsigned short outcolor) const
{
    DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, outcolor, true);
}

DC_ADDRESS(0x074138, 0x60)
DC_LOC(157, 3)
inline void CSpriteFrame::DrawAdvObj(int sx, int sy, int sw, int sh,
                                     unsigned short* dst, int dx, int dy,
                                     int dw, int dh, int dpitch,
                                     TPalette16& pal, bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

DC_ADDRESS(0x074198, 0x64)
DC_LOC(162, 3)
inline void CSpriteFrame::DrawAdvObjWithFlag(int sx, int sy, int sw, int sh,
                                             unsigned short* dst, int dx,
                                             int dy, int dw, int dh,
                                             int dpitch, TPalette16& pal,
                                             unsigned short flagcolor,
                                             bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, flagcolor);
}

DC_ADDRESS(0x0741fc, 0x5c)
DC_LOC(167, 3)
inline void CSpriteFrame::DrawAdvObjShadow(int sx, int sy, int sw, int sh,
                                           unsigned short* dst, int dx,
                                           int dy, int dw, int dh, int dpitch,
                                           TPalette16& pal, bool hflip) const
{
    DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
}

DC_ADDRESS(0x074258, 0x60)
DC_LOC(172, 3)
inline void CSpriteFrame::DrawHero(int sx, int sy, int sw, int sh,
                                   unsigned short* dst, int dx, int dy,
                                   int dw, int dh, int dpitch,
                                   TPalette16& pal, bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

DC_ADDRESS(0x0742b8, 0x5c)
DC_LOC(177, 3)
inline void CSpriteFrame::DrawHeroShadow(int sx, int sy, int sw, int sh,
                                         unsigned short* dst, int dx, int dy,
                                         int dw, int dh, int dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
}

DC_ADDRESS(0x074314, 0x68)
DC_LOC(182, 3)
inline void CSpriteFrame::DrawPointer(unsigned short* dst, int dx, int dy,
                                      int dw, int dh, int dpitch,
                                      TPalette16& pal, bool hflip) const
{
    Draw(0, 0, Width, Height, dst, dx, dy, dw, dh, dpitch,
         pal, hflip, true);
}

DC_ADDRESS(0x07437c, 0x60)
DC_LOC(187, 3)
inline void CSpriteFrame::DrawInterface(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal, bool hflip) const
{
    Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, true);
}

// Draw the shroud in two passes, with identical flips.
DC_ADDRESS(0x0743dc, 0xa8)
DC_LOC(192, 4)
inline void CSpriteFrame::DrawShroudTile(int sx, int sy, int sw, int sh,
                                         unsigned short* dst, int dx, int dy,
                                         int dw, int dh, int dpitch,
                                         TPalette16& pal, bool hFlipped,
                                         bool vFlipped) const
{
    DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hFlipped, vFlipped);
    DrawTileShadow(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                   pal, hFlipped, vFlipped);
}

DC_ADDRESS(0x074484, 0x60)
DC_LOC(198, 3)
inline void CSpriteFrame::DrawHeroAlpha(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal, bool hflip) const
{
    DrawAdvObjWithFlagAlpha(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                            pal, 0, hflip);
}

// Evidence: Loki h3maped 0x081a4c0c calls DrawCreature with no outline.
// @dc-declaration-only: 0x1794
inline void CSpriteFrame::DrawCombatHero(int sx, int sy, int sw, int sh,
                                         unsigned short* dst, int dx, int dy,
                                         int dw, int dh, int dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawCreature(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

#endif  /* HOMM3_CSPRITEFRAME_H */
