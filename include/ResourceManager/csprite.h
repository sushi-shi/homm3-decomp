#ifndef HOMM3_CSPRITE_H
#define HOMM3_CSPRITE_H

#include "fixed_ints.h"
#include "bitmap16.h"
#include "csequence.h"
#include "cspriteframe.h"
#include "palette.h"
#include "resource.h"

// Animation sequences in creature DEF files.
enum creature_seqid {
    cs_walk = 0,
    cs_fidget = 1,
    cs_wait = 2,
    cs_wince = 3,
    cs_defend = 4,
    // A dead stack holds the last frame of this sequence.
    cs_death = 5,
    cs_specdeath = 6,
    cs_turn_rf = 7,
    cs_turn_fr = 8,
    cs_turn_lf = 9,
    cs_turn_fl = 10,
    cs_attack_ur = 11,
    cs_attack_r = 12,
    cs_attack_dr = 13,
    cs_range_ur = 14,
    cs_range_r = 15,
    cs_range_dr = 16,
    // When these spell animations are missing, use the attack frames.
    cs_special_ur = 17,
    cs_special_r = 18,
    cs_special_dr = 19,
    cs_prewalk = 0x14,
    cs_postwalk = 0x15,
    cs_max = 22
};

// Combat hero sequence names follow GetSequenceName.
enum combat_hero_seqid {
    chs_stand = 0,
    chs_fidget = 1,
    chs_defeat = 2,
    chs_victory = 3,
    chs_cast = 4
};

// Heroes and boats use five standing sequences for eight directions.
// A star marks a sequence reflected horizontally.
//
//      NW 1*      N 0      NE 1
//       W 2*       +        E 2
//      SW 3*      S 4      SE 3
enum hero_seqid {
    hs_stand_n = 0,
    hs_stand_ne = 1,
    hs_stand_e = 2,
    hs_stand_se = 3,
    hs_stand_s = 4,
    hs_walk_n = 5,
    hs_walk_ne = 6,
    hs_walk_e = 7,
    hs_walk_se = 8,
    hs_walk_s = 9,
    hs_turn_n_ne = 10,
    hs_turn_ne_n = 11,
    hs_turn_ne_e = 12,
    hs_turn_e_ne = 13,
    hs_turn_e_se = 14,
    hs_turn_se_e = 15,
    hs_turn_se_s = 16,
    hs_turn_s_se = 17,
    hs_max = 18
};

// A sprite owns its sequences and both palettes. Each sequence holds
// the frames for one animation.
class CSprite : public resource {
private:
    CSprite();

public:
    // The draws that take no sequence show the frames of this one.
    enum { FIRST_SEQUENCE = 0 };

    CSprite(const char* name, i32 sprtype, i32 w, i32 h);
    virtual ~CSprite();

    i32 GetWidth() const { return Width; }

    i32 GetHeight() const { return Height; }
    void AllocateSeq(i32 seqnum, i32 numFrames);
    i32 AddFrame(i32 seqnum, CSpriteFrame* frame);
    void AddFrame(i32 seqnum, const char* name);
    i32 AddFrame(i32 seqnum, const char* name, i32 w, i32 h,
                 u8* data, i32 csize, TEncodingMethod encoding,
                 i32 CroppedWidth, i32 CroppedHeight, i32 CroppedX, i32 CroppedY);
    i32 AddFrame(i32 seqnum, const char* name, i32 w, i32 h,
                 u8* data, i32 csize, TEncodingMethod encoding);
    void clear();
    void SwapFrames(i32 seqnum, i32 first, i32 second, const char* firstName);

private:
    CSequence** s;
    CSpriteFrame* GetFrame(i32 seqnum, i32 framenum) const;

public:
    TPalette16* p;
    TPalette24* p24;

private:
    i32 numSequences;
    i32* validSeqMask;
    i32 Width;
    i32 Height;

public:
    virtual void Dispose();
    virtual i32 get_memory_usage() const;

    i32 GetCroppedX(i32 seq, i32 frame) const
    {
        return s[seq]->f[frame]->GetCroppedX();
    }

    i32 GetCroppedY(i32 seq, i32 frame) const
    {
        return s[seq]->f[frame]->GetCroppedY();
    }

    i32 GetCroppedWidth(i32 seq, i32 frame) const
    {
        return s[seq]->f[frame]->GetCroppedWidth();
    }

    i32 GetCroppedHeight(i32 seq, i32 frame) const
    {
        return s[seq]->f[frame]->GetCroppedHeight();
    }

    CSequence* GetSequence(i32 seqnum) { return s[seqnum]; }

    // Exchange sequences, frames and colors with another copy, as a
    // language switch does when the two copies differ in their frames.
    void swap_content(CSprite& other)
    {
        swap_resource_value(s, other.s);
        swap_resource_value(p, other.p);
        swap_resource_value(p24, other.p24);
        swap_resource_value(numSequences, other.numSequences);
        swap_resource_value(validSeqMask, other.validSeqMask);
        swap_resource_value(Width, other.Width);
        swap_resource_value(Height, other.Height);
    }

    CSpriteFrame* GetFrame(i32 seqnum, i32 framenum)
    {
        return s[seqnum]->f[framenum];
    }

    static void SetPixelFormat(u32 rmask, u32 gmask, u32 bmask)
    {
        CSpriteFrame::SetPixelFormat(rmask, gmask, bmask);
    }
    void Draw(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
              TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
              i32 dpitch, bool hflip, bool tblit) const;

    void Draw(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
              Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip,
              bool tblit) const;
    void DrawCropped(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                     Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip) const;
    void DrawCropped(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                     TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                     i32 dpitch, bool hflip) const;
    void DrawCreature(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                      i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                      i32 dh, i32 dpitch, bool hflip,
                      u16 outcolor) const;

    void DrawCreature(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                      i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                      bool hflip, u16 outcolor) const;
    void DrawCreatureAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                           i32 sw, i32 sh, TScreenPixels dst, i32 dx, i32 dy,
                           i32 dw, i32 dh, i32 dpitch, bool hflip,
                           u16 outcolor) const;

    void DrawCreatureAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip,
        u16 outcolor) const;
    void DrawAdvObj(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                    TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                    i32 dpitch, bool hflip) const;

    void DrawAdvObj(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                    Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip) const;
    void DrawAdvObjWithFlag(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                            TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                            i32 dh, i32 dpitch, u16 outcolor,
                            bool hflip) const;

    void DrawAdvObjWithFlag(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                            Bitmap16Bit* dst, i32 dx, i32 dy,
                            u16 outcolor, bool hflip) const;
    void DrawAdvObjWithFlagAlpha(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                 TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                                 i32 dh, i32 dpitch, u16 outcolor,
                                 bool hflip) const;
    void DrawAdvObjWithFlagAlpha(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                 Bitmap16Bit* dst, i32 dx, i32 dy,
                                 u16 outcolor, bool hflip) const;
    void DrawAdvObjShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                          TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                          i32 dh, i32 dpitch, bool hflip) const;

    void DrawAdvObjShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                          Bitmap16Bit* dst, i32 dx, i32 dy,
                          bool hflip) const;
    void DrawPointer(i32 framenum, TScreenPixels dst, i32 dx, i32 dy,
                     i32 dw, i32 dh, i32 dpitch, bool hflip) const;

    void DrawPointer(i32 framenum, Bitmap16Bit* dst, i32 dx, i32 dy,
                     bool hflip) const;
    void DrawInterface(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch, bool hflip) const;

    void DrawInterface(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                       Bitmap16Bit* dst, i32 dx, i32 dy,
                       bool hflip) const;
    // Windows callers use the overload with an explicit source area.
    void DrawTile(i32 framenum, TScreenPixels dst, i32 dx, i32 dy,
                  i32 dpitch, bool hflip, bool vflip) const;
    void DrawTile(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                  TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                  i32 dpitch, bool hflip, bool vflip) const;

    void DrawTile(i32 tilenum, i32 sx, i32 sy, i32 sw, i32 sh,
                  Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip,
                  bool vflip) const;
    void DrawTile(i32 tilenum, Bitmap16Bit* dst, i32 dx, i32 dy,
                  bool hflip, bool vflip) const;
    void DrawTileShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                        i32 dpitch, bool hflip,
                        bool vflip) const;

    void DrawTileShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                        Bitmap16Bit* dst, i32 dx, i32 dy,
                        bool hFlipped, bool vFlipped) const;
    void DrawShroudTile(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                        i32 dpitch, bool hflip,
                        bool vflip) const;

    void DrawShroudTile(i32 tilenum, i32 sx, i32 sy, i32 sw, i32 sh,
                        Bitmap16Bit* dst, i32 dx, i32 dy,
                        bool hflip, bool vflip) const;
    void DrawHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                  TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                  i32 dpitch, bool hflip) const;

    void DrawHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                  Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip) const;
    void DrawHeroShadow(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                        i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                        i32 dh, i32 dpitch, bool hflip) const;

    void DrawHeroShadow(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                        bool hflip) const;
    void DrawHeroAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                       i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                       i32 dh, i32 dpitch, bool hflip) const;
    void DrawHeroAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                       i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                       bool hflip) const;
    void DrawCombatHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                        i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                        i32 dh, i32 dpitch, bool hflip) const;

    void DrawCombatHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                        bool hflip) const;
    void DrawSpellEffect(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                         i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                         i32 dh, i32 dpitch, bool hflip,
                         bool alpha) const;

    void DrawSpellEffect(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                         i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                         bool hflip, bool alpha) const;
    void DrawAdvObjWithFlagScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        u16 outcolor) const;
    void DrawAdvObjWithFlagScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, u16 outcolor) const;
    void DrawAdvObjShadowScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch) const;
    void DrawAdvObjShadowScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy) const;
    void DrawTileScaled50(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        bool hFlipped, bool vFlipped) const;
    void DrawTileScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, bool hFlipped, bool vFlipped) const;
    void DrawAdvObjWithFlagScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        u16 outcolor) const;
    void DrawAdvObjWithFlagScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, u16 outcolor) const;
    void DrawAdvObjShadowScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch) const;
    void DrawAdvObjShadowScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy) const;
    void DrawTileScaled25(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
        TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
        bool hFlipped, bool vFlipped) const;
    void DrawTileScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
        i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, bool hFlipped, bool vFlipped) const;
    void SetPalette(const TPalette16& pal)
    {
        if (p)
            delete p;
        p = new TPalette16(pal);
    }

    void SetPalette(const TPalette24& pal)
    {
        if (p24)
            delete p24;
        p24 = new TPalette24(pal);
    }
    void ResetPalette();
    u16* GetPalette();
    const u16* GetPalette() const;

    // The palette with its 16-bit and 32-bit colours.
    TPalette16& GetPalette16() { return *p; }

    TPalette24& GetPalette24() { return *p24; }

    const TPalette24& GetPalette24() const { return *p24; }

    u16 GetPaletteColor(u8 index) const
    {
        return p->Palette[index];
    }
    void ColorCycle(i32 begin, i32 end, i32 step);
    static i32 GetNumSeqs(i32 type);

    i32 GetNumSeqs() const { return numSequences; }

    // An empty sequence slot contributes no frames.
    i32 GetNumFrames(i32 seqnum = 0) const
    {
        return IsValidSeq(seqnum) ? s[seqnum]->numFrames : 0;
    }

    i32 IsValidSeq(i32 seqnum) const
    {
        return u32(seqnum) < u32(numSequences) && validSeqMask[seqnum];
    }

    // An optional sprite pack can have fewer frames than the game uses.
    bool HasFrame(i32 seqnum, i32 frame) const
    {
        return u32(frame) < u32(GetNumFrames(seqnum));
    }
    static i32 GetSpriteType(const char* name);
    static i32 GetSequenceID(i32 type, const char* name);
    static const char* GetSequenceName(i32 type, i32 num);
    static const char* GetSpriteTypeName(const i32 type);
};

inline void CSprite::Draw(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                          Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip,
                          bool tblit) const
{
    Draw(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip,
         tblit);
}

inline void CSprite::DrawCreature(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                                  i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                                  bool hflip, u16 outcolor) const
{
    DrawCreature(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                 dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip, outcolor);
}

inline void CSprite::DrawCreatureAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip,
    u16 outcolor) const
{
    DrawCreatureAlpha(seqnum, framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hflip, outcolor);
}

inline void CSprite::DrawAdvObj(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip) const
{
    DrawAdvObj(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
               dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawAdvObjWithFlag(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                        Bitmap16Bit* dst, i32 dx, i32 dy,
                                        u16 outcolor, bool hflip) const
{
    DrawAdvObjWithFlag(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                       dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), outcolor,
                       hflip);
}

inline void CSprite::DrawAdvObjWithFlagAlpha(i32 framenum, i32 sx, i32 sy,
    i32 sw, i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
    u16 outcolor, bool hflip) const
{
    DrawAdvObjWithFlagAlpha(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                            dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
                            outcolor, hflip);
}

inline void CSprite::DrawAdvObjShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                      Bitmap16Bit* dst, i32 dx, i32 dy,
                                      bool hflip) const
{
    DrawAdvObjShadow(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                     dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawPointer(i32 framenum, Bitmap16Bit* dst, i32 dx, i32 dy,
                                 bool hflip) const
{
    DrawPointer(framenum, dst->GetMap(), dx, dy,
                dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawInterface(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                   Bitmap16Bit* dst, i32 dx, i32 dy,
                                   bool hflip) const
{
    DrawInterface(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawTile(i32 tilenum, i32 sx, i32 sy, i32 sw, i32 sh,
                              Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip,
                              bool vflip) const
{
    DrawTile(tilenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
             dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
             hflip, vflip);
}

inline void CSprite::DrawTile(i32 tilenum, Bitmap16Bit* dst, i32 dx, i32 dy,
                              bool hflip, bool vflip) const
{
    DrawTile(tilenum, dst->GetMap(), dx, dy, dst->GetPitch(), hflip, vflip);
}

inline void CSprite::DrawTileShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                    Bitmap16Bit* dst, i32 dx, i32 dy,
                                    bool hFlipped, bool vFlipped) const
{
    DrawTileShadow(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hFlipped, vFlipped);
}

inline void CSprite::DrawShroudTile(i32 tilenum, i32 sx, i32 sy, i32 sw, i32 sh,
                                    Bitmap16Bit* dst, i32 dx, i32 dy,
                                    bool hflip, bool vflip) const
{
    DrawShroudTile(tilenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip, vflip);
}

inline void CSprite::DrawHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                              Bitmap16Bit* dst, i32 dx, i32 dy, bool hflip) const
{
    DrawHero(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
             dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawHeroShadow(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                                    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                                    bool hflip) const
{
    DrawHeroShadow(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawHeroAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                                   i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                                   bool hflip) const
{
    DrawHeroAlpha(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// Combat heroes use the creature renderer with no outline.
inline void CSprite::DrawCombatHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                                    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                                    bool hflip) const
{
    DrawCreature(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                 dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
                 hflip, 0);
}

inline void CSprite::DrawSpellEffect(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                                     i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy,
                                     bool hflip, bool alpha) const
{
    DrawSpellEffect(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(),
                    dx, dy, dst->GetWidth(), dst->GetHeight(),
                    dst->GetPitch(), hflip, alpha);
}

inline void CSprite::DrawAdvObjWithFlagScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, u16 outcolor) const
{
    DrawAdvObjWithFlagScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), outcolor);
}

inline void CSprite::DrawAdvObjShadowScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy) const
{
    DrawAdvObjShadowScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch());
}

inline void CSprite::DrawTileScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, bool hFlipped, bool vFlipped) const
{
    DrawTileScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hFlipped, vFlipped);
}

inline void CSprite::DrawAdvObjWithFlagScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, u16 outcolor) const
{
    DrawAdvObjWithFlagScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), outcolor);
}

inline void CSprite::DrawAdvObjShadowScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy) const
{
    DrawAdvObjShadowScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch());
}

inline void CSprite::DrawTileScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, Bitmap16Bit* dst, i32 dx, i32 dy, bool hFlipped, bool vFlipped) const
{
    DrawTileScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hFlipped, vFlipped);
}

#endif
