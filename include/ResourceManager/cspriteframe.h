#ifndef HOMM3_CSPRITEFRAME_H
#define HOMM3_CSPRITEFRAME_H

#include "fixed_ints.h"
#include "resource.h"
#include "truecolor.h"

class Bitmap16Bit;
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
    typedef u8 TPixel;
    enum { PixelSize = 1 };

private:
    CSpriteFrame();

public:
    CSpriteFrame(const char* name, bool cropped);
    CSpriteFrame(const char* name, i32 w, i32 h, TPixel* data,
                 i32 csize, TEncodingMethod encoding = eEncodeRaw);
    CSpriteFrame(const char* name, i32 w, i32 h, TPixel* data,
                 i32 csize, TEncodingMethod encoding,
                 i32 cw, i32 ch, i32 cx, i32 cy);
    // A frame made while the game runs, in the screen's own colours: a
    // picture at cx, cy of a frame that is transparent elsewhere. The frame
    // owns the picture. Only Draw, DrawPointer and DrawInterface show it.
    CSpriteFrame(const char* name, i32 w, i32 h, Bitmap16Bit* picture,
                 i32 cx, i32 cy);
    i32 Crop();
    void Encode(TEncodingMethod method);
    virtual ~CSpriteFrame();
    void clear();
    // Whether the frame, found in the cache by its name, is this picture.
    bool IsImage(i32 method, i32 width, i32 height, i32 croppedWidth, i32 croppedHeight,
                 i32 croppedX, i32 croppedY, const TPixel* data, i32 size) const;

    // Exchange pixels with the same frame of another copy of its sprite,
    // as a language switch does.
    void swap_content(CSpriteFrame& other)
    {
        swap_resource_value(DataSize, other.DataSize);
        swap_resource_value(ImageSize, other.ImageSize);
        swap_resource_value(EncodingMethod, other.EncodingMethod);
        swap_resource_value(Width, other.Width);
        swap_resource_value(Height, other.Height);
        swap_resource_value(CroppedWidth, other.CroppedWidth);
        swap_resource_value(CroppedHeight, other.CroppedHeight);
        swap_resource_value(CroppedX, other.CroppedX);
        swap_resource_value(CroppedY, other.CroppedY);
        swap_resource_value(Pitch, other.Pitch);
        swap_resource_value(map, other.map);
        swap_resource_value(m_picture, other.m_picture);
    }

    virtual i32 get_memory_usage() const;
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
              i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
              TPalette16& pal, bool hflip = false,
              bool tblit = true) const;

    void DrawCreature(i32 sx, i32 sy, i32 sw, i32 sh,
                      TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                      i32 dpitch, TPalette16& pal, bool hflip,
                      u16 outcolor) const;
    void DrawCreatureAlpha(i32 sx, i32 sy, i32 sw, i32 sh,
                           TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                           i32 dpitch, TPalette16& pal, bool hflip,
                           u16 outcolor) const;
    void DrawAdvObj(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                    i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                    TPalette16& pal, bool hflip) const;
    void DrawAdvObjWithFlag(i32 sx, i32 sy, i32 sw, i32 sh,
                            TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                            i32 dh, i32 dpitch, TPalette16& pal,
                            u16 flagcolor, bool hflip) const;
    void DrawAdvObjWithFlagAlpha(i32 sx, i32 sy, i32 sw, i32 sh,
                                 TScreenPixels dst, i32 dx, i32 dy,
                                 i32 dw, i32 dh, i32 dpitch, TPalette16& pal,
                                 u16 flagcolor,
                                 bool hflip = false) const;
    void DrawAdvObjShadow(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                          i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                          TPalette16& pal, bool hflip) const;
    void DrawPointer(TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                     i32 dpitch, TPalette16& pal, bool hflip) const;
    void DrawInterface(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                       i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                       TPalette16& pal, bool hflip) const;
    void DrawTile(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                  i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                  TPalette16& pal, bool hFlipped = false,
                  bool vFlipped = false) const;
    void DrawTileShadow(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                        i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                        TPalette16& pal, bool hFlipped = false,
                        bool vFlipped = false) const;
    void DrawShroudTile(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                        i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                        TPalette16& pal, bool hFlipped,
                        bool vFlipped) const;
    void DrawHero(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                  i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                  TPalette16& pal, bool hflip) const;
    void DrawHeroShadow(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                        i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                        TPalette16& pal, bool hflip) const;
    void DrawHeroAlpha(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                       i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                       TPalette16& pal, bool hflip) const;
    void DrawCombatHero(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
                        i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                        TPalette16& pal, bool hflip) const;
    void DrawSpellEffect(i32 sx, i32 sy, i32 sw, i32 sh,
                         TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                         i32 dpitch, TPalette16& pal, bool hflip = false,
                         bool alpha = false) const;
    void DrawAdvObjWithFlagScaled50(i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        TPalette16& pal, u16 flagcolor) const;
    void DrawAdvObjShadowScaled50(i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        TPalette16& pal) const;
    void DrawTileScaled50(i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        TPalette16& pal, bool hFlipped = false, bool vFlipped = false) const;
    void DrawAdvObjWithFlagScaled25(i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        TPalette16& pal, u16 flagcolor) const;
    void DrawAdvObjShadowScaled25(i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        TPalette16& pal) const;
    void DrawTileScaled25(i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        TPalette16& pal, bool hFlipped = false, bool vFlipped = false) const;

    i32 GetDataSize() const { return DataSize; }
    i32 GetImageSize() const { return ImageSize; }
    TEncodingMethod GetEncodingMethod() const { return EncodingMethod; }
    i32 GetWidth() const { return Width; }
    i32 GetHeight() const { return Height; }

    i32 GetCroppedWidth() const { return CroppedWidth; }

    i32 GetCroppedHeight() const { return CroppedHeight; }

    i32 GetCroppedX() const { return CroppedX; }

    i32 GetCroppedY() const { return CroppedY; }

    i32 GetPitch() const { return Pitch; }
    u8* GetMap() { return map; }
    const u8* GetMap() const { return map; }
    TPixel GetPixel(i32 x, i32 y) const;

    static void SetPixelFormat(u32 rmask, u32 gmask,
                               u32 bmask);
    static u16 div2mask;
    static u16 div4mask;

private:
    i32 importPCXFile(const char* filename);
    i32 importCroppedPCXFile(const char* filename);
    i32 DataSize;
    i32 ImageSize;
    TEncodingMethod EncodingMethod;
    i32 Width;
    i32 Height;
    i32 CroppedWidth;
    i32 CroppedHeight;
    i32 CroppedX;
    i32 CroppedY;
    i32 Pitch;
    TPixel* map;
    // In place of map, or NULL.
    Bitmap16Bit* m_picture;
    void EncodeGeneral();
    void EncodeTileset();
    void EncodeAdvObj();
    void DrawCreatureImpl(i32 sx, i32 sy, i32 sw, i32 sh,
                          TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                          i32 dh, i32 dpitch, TPalette16& pal,
                          bool hflip, u16 outcolor,
                          bool bAlpha) const;
    void DrawAdvObjImpl(i32 sx, i32 sy, i32 sw, i32 sh,
                        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                        i32 dpitch, TPalette16& pal, bool hflip,
                        u16 flagcolor) const;
    void DrawAdvObjShadowImpl(i32 sx, i32 sy, i32 sw, i32 sh,
                              TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                              i32 dh, i32 dpitch, TPalette16& pal,
                              bool hflip) const;
    void Clip(i32& sx, i32& sy, i32& sw, i32& sh, i32& dx, i32& dy,
              i32 dw, i32 dh, bool bHFlip,
              bool bVFlip) const;
    void ClipScaled50(i32& sx, i32& sy, i32& sw, i32& sh, i32& dx, i32& dy,
        i32 dw, i32 dh, bool bHFlip, bool bVFlip) const;
    void ClipScaled25(i32& sx, i32& sy, i32& sw, i32& sh, i32& dx, i32& dy,
        i32 dw, i32 dh, bool bHFlip, bool bVFlip) const;
};

// Creature and hero drawing share these entry points for their normal
// and translucent variants.
inline void CSpriteFrame::DrawCreature(i32 sx, i32 sy, i32 sw, i32 sh,
                                       TScreenPixels dst, i32 dx, i32 dy,
                                       i32 dw, i32 dh, i32 dpitch,
                                       TPalette16& pal, bool hflip,
                                       u16 outcolor) const
{
    DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, outcolor, false);
}

inline void CSpriteFrame::DrawCreatureAlpha(i32 sx, i32 sy, i32 sw, i32 sh,
                                            TScreenPixels dst, i32 dx,
                                            i32 dy, i32 dw, i32 dh,
                                            i32 dpitch, TPalette16& pal,
                                            bool hflip,
                                            u16 outcolor) const
{
    DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, outcolor, true);
}

inline void CSpriteFrame::DrawAdvObj(i32 sx, i32 sy, i32 sw, i32 sh,
                                     TScreenPixels dst, i32 dx, i32 dy,
                                     i32 dw, i32 dh, i32 dpitch,
                                     TPalette16& pal, bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

inline void CSpriteFrame::DrawAdvObjWithFlag(i32 sx, i32 sy, i32 sw, i32 sh,
                                             TScreenPixels dst, i32 dx,
                                             i32 dy, i32 dw, i32 dh,
                                             i32 dpitch, TPalette16& pal,
                                             u16 flagcolor,
                                             bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, flagcolor);
}

inline void CSpriteFrame::DrawAdvObjShadow(i32 sx, i32 sy, i32 sw, i32 sh,
                                           TScreenPixels dst, i32 dx,
                                           i32 dy, i32 dw, i32 dh, i32 dpitch,
                                           TPalette16& pal, bool hflip) const
{
    DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
}

inline void CSpriteFrame::DrawHero(i32 sx, i32 sy, i32 sw, i32 sh,
                                   TScreenPixels dst, i32 dx, i32 dy,
                                   i32 dw, i32 dh, i32 dpitch,
                                   TPalette16& pal, bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

inline void CSpriteFrame::DrawHeroShadow(i32 sx, i32 sy, i32 sw, i32 sh,
                                         TScreenPixels dst, i32 dx, i32 dy,
                                         i32 dw, i32 dh, i32 dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
}

inline void CSpriteFrame::DrawPointer(TScreenPixels dst, i32 dx, i32 dy,
                                      i32 dw, i32 dh, i32 dpitch,
                                      TPalette16& pal, bool hflip) const
{
    Draw(0, 0, Width, Height, dst, dx, dy, dw, dh, dpitch,
         pal, hflip, true);
}

inline void CSpriteFrame::DrawInterface(i32 sx, i32 sy, i32 sw, i32 sh,
                                        TScreenPixels dst, i32 dx, i32 dy,
                                        i32 dw, i32 dh, i32 dpitch,
                                        TPalette16& pal, bool hflip) const
{
    Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, true);
}

// Draw the shroud in two passes, with identical flips.
inline void CSpriteFrame::DrawShroudTile(i32 sx, i32 sy, i32 sw, i32 sh,
                                         TScreenPixels dst, i32 dx, i32 dy,
                                         i32 dw, i32 dh, i32 dpitch,
                                         TPalette16& pal, bool hFlipped,
                                         bool vFlipped) const
{
    DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hFlipped, vFlipped);
    DrawTileShadow(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                   pal, hFlipped, vFlipped);
}

inline void CSpriteFrame::DrawHeroAlpha(i32 sx, i32 sy, i32 sw, i32 sh,
                                        TScreenPixels dst, i32 dx, i32 dy,
                                        i32 dw, i32 dh, i32 dpitch,
                                        TPalette16& pal, bool hflip) const
{
    DrawAdvObjWithFlagAlpha(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                            pal, 0, hflip);
}

inline void CSpriteFrame::DrawCombatHero(i32 sx, i32 sy, i32 sw, i32 sh,
                                         TScreenPixels dst, i32 dx, i32 dy,
                                         i32 dw, i32 dh, i32 dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawCreature(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

#endif
