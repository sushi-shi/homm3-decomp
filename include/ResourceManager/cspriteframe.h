#ifndef HOMM3_CSPRITEFRAME_H
#define HOMM3_CSPRITEFRAME_H

#include "resource.h"

class TPalette16;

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
    // Named for the domain, not for an effect, like the outline codes
    // below.
    eRleControlShadow2 = 2,
    eRleControlShadow3 = 3,
    eRleControlShadow50 = 4,
    eRleControlOutline5 = 5,
    eRleControlOutline6 = 6,
    eRleControlOutline7 = 7
};

// The packed tile/adventure RLE stores a three-bit tag and a five-bit run
// length. Tag 7 introduces literal palette bytes; general RLE uses 255.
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
    // Native nested pixel type and enum.
    typedef unsigned char TPixel;
    enum { PixelSize = 1 };

    CSpriteFrame();
    CSpriteFrame(const char* name, bool cropped);
    CSpriteFrame(const char* name, int w, int h, TPixel* data,
                 int csize, TEncodingMethod encoding);
    CSpriteFrame(const char* name, int w, int h, TPixel* data,
                 int csize, TEncodingMethod encoding,
                 int cw, int ch, int cx, int cy);
    int Crop();
    void Encode(TEncodingMethod method);
    virtual ~CSpriteFrame();
    void clear();

    virtual unsigned int getSize() const;
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
              int dx, int dy, int dw, int dh, int dpitch,
              TPalette16& pal, bool hflip,
              bool tblit) const;

    void DrawCreature(int sx, int sy, int sw, int sh,
                      unsigned short* dst, int dx, int dy, int dw, int dh,
                      int dpitch, TPalette16& pal, bool hflip,
                      unsigned short outcolor) const
    {
        DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                         pal, hflip, outcolor, false);
    }

    void DrawCreatureAlpha(int sx, int sy, int sw, int sh,
                           unsigned short* dst, int dx, int dy, int dw, int dh,
                           int dpitch, TPalette16& pal, bool hflip,
                           unsigned short outcolor) const
    {
        DrawCreatureImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                         pal, hflip, outcolor, true);
    }

    void DrawAdvObj(int sx, int sy, int sw, int sh, unsigned short* dst,
                 int dx, int dy, int dw, int dh, int dpitch, TPalette16& pal, bool hflip) const
    {
        DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
    }

    void DrawAdvObjWithFlag(int sx, int sy, int sw, int sh, unsigned short* dst,
                 int dx, int dy, int dw, int dh, int dpitch, TPalette16& pal, unsigned short flagcolor, bool hflip) const
    {
        DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, flagcolor);
    }
    void DrawAdvObjWithFlagAlpha(int sx, int sy, int sw, int sh,
                                 unsigned short* dst, int dx, int dy,
                                 int dw, int dh, int dpitch, TPalette16& pal,
                                 unsigned short flagcolor,
                                 bool hflip) const;

    void DrawAdvObjShadow(int sx, int sy, int sw, int sh, unsigned short* dst,
                 int dx, int dy, int dw, int dh, int dpitch, TPalette16& pal, bool hflip) const
    {
        DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
    }

    void DrawPointer(unsigned short* dst, int dx, int dy, int dw, int dh,
                     int dpitch, TPalette16& pal, bool hflip) const
    {
        Draw(0, 0, Width, Height, dst, dx, dy, dw, dh, dpitch,
             pal, hflip, true);
    }

    void DrawInterface(int sx, int sy, int sw, int sh, unsigned short* dst,
                       int dx, int dy, int dw, int dh, int dpitch,
                       TPalette16& pal, bool hflip) const
    {
        Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, true);
    }
    void DrawTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                  int dx, int dy, int dw, int dh, int dpitch,
                  TPalette16& pal, bool hFlipped,
                  bool vFlipped) const;
    void DrawTileShadow(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hFlipped,
                        bool vFlipped) const;

    // The original public ends in _N2: both flip parameters are bool.
    // Its palette/frame parameter lifetimes span both calls.
    void DrawShroudTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hFlipped,
                        bool vFlipped) const
    {
        DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hFlipped, vFlipped);
        DrawTileShadow(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                       pal, hFlipped, vFlipped);
    }

    void DrawHero(int sx, int sy, int sw, int sh, unsigned short* dst,
                 int dx, int dy, int dw, int dh, int dpitch, TPalette16& pal, bool hflip) const
    {
        DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
    }

    void DrawHeroShadow(int sx, int sy, int sw, int sh, unsigned short* dst,
                 int dx, int dy, int dw, int dh, int dpitch, TPalette16& pal, bool hflip) const
    {
        DrawAdvObjShadowImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
    }
    void DrawHeroAlpha(int sx, int sy, int sw, int sh, unsigned short* dst,
                       int dx, int dy, int dw, int dh, int dpitch,
                       TPalette16& pal, bool hflip) const
    {
        DrawAdvObjWithFlagAlpha(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                                pal, 0, hflip);
    }

    void DrawCombatHero(int sx, int sy, int sw, int sh, unsigned short* dst,
                        int dx, int dy, int dw, int dh, int dpitch,
                        TPalette16& pal, bool hflip) const;
    void DrawSpellEffect(int sx, int sy, int sw, int sh,
                         unsigned short* dst, int dx, int dy, int dw, int dh,
                         int dpitch, TPalette16& pal, bool hflip,
                         bool alpha) const;
    void DrawAdvObjWithFlagScaled50(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, unsigned short flagcolor) const;
    void DrawAdvObjShadowScaled50(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal) const;
    void DrawTileScaled50(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, bool hFlipped, bool vFlipped) const;
    void DrawAdvObjWithFlagScaled25(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, unsigned short flagcolor) const;
    void DrawAdvObjShadowScaled25(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal) const;
    void DrawTileScaled25(int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        TPalette16& pal, bool hFlipped, bool vFlipped) const;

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

#endif
