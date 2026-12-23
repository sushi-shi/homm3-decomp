#ifndef HOMM3_CSPRITEFRAME_H
#define HOMM3_CSPRITEFRAME_H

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
    CSpriteFrame();

public:
    CSpriteFrame(const char* name, bool cropped);
    CSpriteFrame(const char* name, int w, int h, TPixel* data,
                 int csize, TEncodingMethod encoding = eEncodeRaw);
    CSpriteFrame(const char* name, int w, int h, TPixel* data,
                 int csize, TEncodingMethod encoding,
                 int cw, int ch, int cx, int cy);
    int Crop();
    void Encode(TEncodingMethod method);
    virtual ~CSpriteFrame();
    void clear();
    // Whether the frame, found in the cache by its name, is this picture.
    bool IsImage(int method, int width, int height, int croppedWidth, int croppedHeight,
                 int croppedX, int croppedY, const TPixel* data, int size) const;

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
    }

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

    int GetDataSize() const { return DataSize; }
    int GetImageSize() const { return ImageSize; }
    TEncodingMethod GetEncodingMethod() const { return EncodingMethod; }
    int GetWidth() const { return Width; }
    int GetHeight() const { return Height; }

    int GetCroppedWidth() const { return CroppedWidth; }

    int GetCroppedHeight() const { return CroppedHeight; }

    int GetCroppedX() const { return CroppedX; }

    int GetCroppedY() const { return CroppedY; }

    int GetPitch() const { return Pitch; }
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

// Creature and hero drawing share these entry points for their normal
// and translucent variants.
inline void CSpriteFrame::DrawCreature(int sx, int sy, int sw, int sh,
                                       unsigned short* dst, int dx, int dy,
                                       int dw, int dh, int dpitch,
                                       TPalette16& pal, bool hflip,
                                       unsigned short outcolor) const
{
    DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, outcolor, false);
}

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

inline void CSpriteFrame::DrawAdvObj(int sx, int sy, int sw, int sh,
                                     unsigned short* dst, int dx, int dy,
                                     int dw, int dh, int dpitch,
                                     TPalette16& pal, bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

inline void CSpriteFrame::DrawAdvObjWithFlag(int sx, int sy, int sw, int sh,
                                             unsigned short* dst, int dx,
                                             int dy, int dw, int dh,
                                             int dpitch, TPalette16& pal,
                                             unsigned short flagcolor,
                                             bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, flagcolor);
}

inline void CSpriteFrame::DrawAdvObjShadow(int sx, int sy, int sw, int sh,
                                           unsigned short* dst, int dx,
                                           int dy, int dw, int dh, int dpitch,
                                           TPalette16& pal, bool hflip) const
{
    DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
}

inline void CSpriteFrame::DrawHero(int sx, int sy, int sw, int sh,
                                   unsigned short* dst, int dx, int dy,
                                   int dw, int dh, int dpitch,
                                   TPalette16& pal, bool hflip) const
{
    DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

inline void CSpriteFrame::DrawHeroShadow(int sx, int sy, int sw, int sh,
                                         unsigned short* dst, int dx, int dy,
                                         int dw, int dh, int dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
}

inline void CSpriteFrame::DrawPointer(unsigned short* dst, int dx, int dy,
                                      int dw, int dh, int dpitch,
                                      TPalette16& pal, bool hflip) const
{
    Draw(0, 0, Width, Height, dst, dx, dy, dw, dh, dpitch,
         pal, hflip, true);
}

inline void CSpriteFrame::DrawInterface(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal, bool hflip) const
{
    Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, true);
}

// Draw the shroud in two passes, with identical flips.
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

inline void CSpriteFrame::DrawHeroAlpha(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal, bool hflip) const
{
    DrawAdvObjWithFlagAlpha(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                            pal, 0, hflip);
}

inline void CSpriteFrame::DrawCombatHero(int sx, int sy, int sw, int sh,
                                         unsigned short* dst, int dx, int dy,
                                         int dw, int dh, int dpitch,
                                         TPalette16& pal, bool hflip) const
{
    DrawCreature(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

#endif
