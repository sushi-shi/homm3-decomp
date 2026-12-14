#ifndef HOMM3_CSPRITEFRAME_H
#define HOMM3_CSPRITEFRAME_H

#include "va.h"

#include "resource.h"

class TPalette16;

// Retail layout is byte-proven by both constructors at 0x47c2b0/0x47c360
// and the destructor at 0x47c430.  The Dreamcast field roster agrees
// through map@0x44; retail omits that build's DirectDraw tail, leaving a
// 0x48-byte resource.  Retail vtable 0x63d6bc has the ordinary resource
// trio: scalar deleting destructor, Dispose, and the memory-size query.
// The blend masks live at retail .bss 0x6968a4 and 0x6968aa. Dreamcast
// CodeView proves their public static-member ownership, names, and older
// unsigned-short view. Complete preserves word writes and a word div4mask,
// while selected div2mask expressions use wider loads whose high bits
// are discarded. The next byte, 0x6968a6, is the separate RLE run code.

// Dreamcast CodeView enum 0x1772. Retail GetSprite passes the on-disk value
// through both CSpriteFrame constructor overloads, proving the same 32-bit
// domain on x86.
enum TEncodingMethod {
    eEncodeRaw = 0,
    eEncodeGeneralRLE = 1,
    eEncodeTilesetRLE = 2,
    eEncodeAdvObjRLE = 3,
    kNumEncodingMethods = 4
};

// General-RLE control values consumed by the specialized frame renderers.
// Their effects vary with the renderer and whether an outline color is live,
// so the names preserve the encoded domain rather than inventing one effect.
enum TRleControlCode {
    eRleControlShadow75 = 1,
    // Codes 2 and 3 are proven by DrawTileShadow's jump table alone: its
    // dispatch is `dec eax / cmp eax,3 / ja default / jmp [table+eax*4]`
    // over four entries at 0x47ef20, and the table pairs 1 with 2 onto the
    // three-quarter blend and 3 with 4 onto the half blend. Named for the
    // domain, not for an effect, like the outline codes below - no other
    // renderer in this compiland dispatches on either value.
    eRleControlShadow2 = 2,
    eRleControlShadow3 = 3,
    eRleControlShadow50 = 4,
    eRleControlOutline5 = 5,
    eRleControlOutline6 = 6,
    eRleControlOutline7 = 7
};

// The packed tile/adventure RLE stores a three-bit tag and a five-bit
// run length. Tag 7 introduces literal palette bytes; general RLE uses 255.
// DC CodeView keeps function-local kOpaqueRunCode/kMaxRunLength statics in
// each packed encoder and decoder (constant .data); they take these values.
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
    // Native nested pixel type and enum (DC fieldlist 0x1787).
    typedef unsigned char TPixel;
    enum { PixelSize = 1 };

private:
    // Evidence: only the private ??0CSpriteFrame@@AAE@XZ fits the SoD 3.1
    // /Od incremental jump of the default constructor's body 0x4d9f80
    // (bucket 6555 in 6553..6557; public hashes to 5557, protected to 6573).
    // Dreamcast's older class record has it public.
    CSpriteFrame();

public:
    CSpriteFrame(const char* name, bool cropped);
    // The default arguments in this class are the ones Loki h3maped's
    // __PRETTY_FUNCTION__ strings print (GCC 2.95 keeps them): this
    // constructor's `TEncodingMethod = eEncodeRaw`, Draw's `bool = false,
    // bool = true`, DrawAdvObjWithFlagAlpha's `bool = false` and the two
    // `bool = false` flips of DrawTile, DrawTileShadow, DrawSpellEffect,
    // DrawTileScaled50 and DrawTileScaled25.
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

    // DC field list 0x1787 declares these public accessors. Loki retains
    // their header bodies at 0x81a4668..0x81a4773; only the cropped
    // accessors keep DC source lines (CSpriteFrame.h:87-90), so the others
    // sit beside them without a claimed source order.
    // @dc-declaration-only: 0x1799
    int GetDataSize() const { return DataSize; }
    // @dc-declaration-only: 0x1799
    int GetImageSize() const { return ImageSize; }
    // @dc-declaration-only: 0x179a
    TEncodingMethod GetEncodingMethod() const { return EncodingMethod; }
    // Width loads in retail CSprite::DrawPointer identify this field.
    // @dc-declaration-only: 0x1799
    int GetWidth() const { return Width; }
    // Height loads in retail CSprite::DrawPointer identify this field.
    // @dc-declaration-only: 0x1799
    int GetHeight() const { return Height; }

    // CSpriteFrame.h:87-90. DC emits standalone copies; inlined in the
    // consumers.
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

// The Draw facades are defined behind the class, in Dreamcast's line order.
//
// Evidence: Dreamcast's line table puts their bodies at CSpriteFrame.h
// 147..200, behind the in-class accessors of lines 87..90, while the class
// record declares every Draw member ahead of those accessors.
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

// Inlined in CSprite's draw members, which call the private impls.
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

// Inlined in CSprite::DrawPointer.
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

// The original public ends in _N2: both flip parameters are bool.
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

// The zero-flag wrapper DrawSpellEffect calls (Dreamcast line 3792).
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

// DrawCreature with outcolor 0, a header wrapper like the three above.
// Nothing calls it: CSprite::DrawCombatHero calls DrawCreature itself.
//
// Evidence: Loki h3maped keeps it at 0x081a4c0c among the header
// wrappers DrawHeroAlpha precedes; Dreamcast's class record declares it
// (type 0x1794) between DrawHeroAlpha and DrawSpellEffect and emits no
// body, and neither does SoD 3.1 /Od.
// @dc-declaration-only: 0x1794
inline void CSpriteFrame::DrawCombatHero(int sx, int sy, int sw, int sh,
                                         unsigned short* dst, int dx, int dy,
                                         int dw, int dh, int dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawCreature(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

#endif  /* HOMM3_CSPRITEFRAME_H */
