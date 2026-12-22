#ifndef HOMM3_CSPRITE_H
#define HOMM3_CSPRITE_H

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
    CSprite(const char* name, int sprtype, int w, int h);
    virtual ~CSprite();

    int GetWidth() const { return Width; }

    int GetHeight() const { return Height; }
    void AllocateSeq(int seqnum, int numFrames);
    int AddFrame(int seqnum, CSpriteFrame* frame);
    void AddFrame(int seqnum, const char* name);
    int AddFrame(int seqnum, const char* name, int w, int h,
                 unsigned char* data, int csize, TEncodingMethod encoding,
                 int CroppedWidth, int CroppedHeight, int CroppedX, int CroppedY);
    int AddFrame(int seqnum, const char* name, int w, int h,
                 unsigned char* data, int csize, TEncodingMethod encoding);
    void clear();

private:
    CSequence** s;

public:
    TPalette16* p;
    TPalette24* p24;

private:
    int numSequences;
    int* validSeqMask;
    int Width;
    int Height;

public:
    virtual void Dispose();
    virtual int get_memory_usage() const;

    int GetCroppedX(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedX();
    }

    int GetCroppedY(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedY();
    }

    int GetCroppedWidth(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedWidth();
    }

    int GetCroppedHeight(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedHeight();
    }

    CSequence* GetSequence(int seqnum) { return s[seqnum]; }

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

    CSpriteFrame* GetFrame(int seqnum, int framenum)
    {
        return s[seqnum]->f[framenum];
    }

    static void SetPixelFormat(unsigned int rmask, unsigned int gmask, unsigned int bmask)
    {
        CSpriteFrame::SetPixelFormat(rmask, gmask, bmask);
    }
    void Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
              unsigned short* dst, int dx, int dy, int dw, int dh,
              int dpitch, bool hflip, bool tblit) const;

    void Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
              Bitmap16Bit* dst, int dx, int dy, bool hflip,
              bool tblit) const;
    void DrawCropped(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                     Bitmap16Bit* dst, int dx, int dy, bool hflip) const;
    void DrawCropped(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                     unsigned short* dst, int dx, int dy, int dw, int dh,
                     int dpitch, bool hflip) const;
    void DrawCreature(int seqnum, int framenum, int sx, int sy, int sw,
                      int sh, unsigned short* dst, int dx, int dy, int dw,
                      int dh, int dpitch, bool hflip,
                      unsigned short outcolor) const;

    void DrawCreature(int seqnum, int framenum, int sx, int sy, int sw,
                      int sh, Bitmap16Bit* dst, int dx, int dy,
                      bool hflip, unsigned short outcolor) const;
    void DrawCreatureAlpha(int seqnum, int framenum, int sx, int sy,
                           int sw, int sh, unsigned short* dst, int dx, int dy,
                           int dw, int dh, int dpitch, bool hflip,
                           unsigned short outcolor) const;

    void DrawCreatureAlpha(int seqnum, int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy, bool hflip,
        unsigned short outcolor) const;
    void DrawAdvObj(int framenum, int sx, int sy, int sw, int sh,
                    unsigned short* dst, int dx, int dy, int dw, int dh,
                    int dpitch, bool hflip) const;

    void DrawAdvObj(int framenum, int sx, int sy, int sw, int sh,
                    Bitmap16Bit* dst, int dx, int dy, bool hflip) const;
    void DrawAdvObjWithFlag(int framenum, int sx, int sy, int sw, int sh,
                            unsigned short* dst, int dx, int dy, int dw,
                            int dh, int dpitch, unsigned short outcolor,
                            bool hflip) const;

    void DrawAdvObjWithFlag(int framenum, int sx, int sy, int sw, int sh,
                            Bitmap16Bit* dst, int dx, int dy,
                            unsigned short outcolor, bool hflip) const;
    void DrawAdvObjWithFlagAlpha(int framenum, int sx, int sy, int sw, int sh,
                                 unsigned short* dst, int dx, int dy, int dw,
                                 int dh, int dpitch, unsigned short outcolor,
                                 bool hflip) const;
    void DrawAdvObjWithFlagAlpha(int framenum, int sx, int sy, int sw, int sh,
                                 Bitmap16Bit* dst, int dx, int dy,
                                 unsigned short outcolor, bool hflip) const;
    void DrawAdvObjShadow(int framenum, int sx, int sy, int sw, int sh,
                          unsigned short* dst, int dx, int dy, int dw,
                          int dh, int dpitch, bool hflip) const;

    void DrawAdvObjShadow(int framenum, int sx, int sy, int sw, int sh,
                          Bitmap16Bit* dst, int dx, int dy,
                          bool hflip) const;
    void DrawPointer(int framenum, unsigned short* dst, int dx, int dy,
                     int dw, int dh, int dpitch, bool hflip) const;

    void DrawPointer(int framenum, Bitmap16Bit* dst, int dx, int dy,
                     bool hflip) const;
    void DrawInterface(int framenum, int sx, int sy, int sw, int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch, bool hflip) const;

    void DrawInterface(int framenum, int sx, int sy, int sw, int sh,
                       Bitmap16Bit* dst, int dx, int dy,
                       bool hflip) const;
    // Windows callers use the overload with an explicit source area.
    void DrawTile(int framenum, unsigned short* dst, int dx, int dy,
                  int dpitch, bool hflip, bool vflip) const;
    void DrawTile(int framenum, int sx, int sy, int sw, int sh,
                  unsigned short* dst, int dx, int dy, int dw, int dh,
                  int dpitch, bool hflip, bool vflip) const;

    void DrawTile(int tilenum, int sx, int sy, int sw, int sh,
                  Bitmap16Bit* dst, int dx, int dy, bool hflip,
                  bool vflip) const;
    void DrawTile(int tilenum, Bitmap16Bit* dst, int dx, int dy,
                  bool hflip, bool vflip) const;
    void DrawTileShadow(int framenum, int sx, int sy, int sw, int sh,
                        unsigned short* dst, int dx, int dy, int dw, int dh,
                        int dpitch, bool hflip,
                        bool vflip) const;

    void DrawTileShadow(int framenum, int sx, int sy, int sw, int sh,
                        Bitmap16Bit* dst, int dx, int dy,
                        bool hFlipped, bool vFlipped) const;
    void DrawShroudTile(int framenum, int sx, int sy, int sw, int sh,
                        unsigned short* dst, int dx, int dy, int dw, int dh,
                        int dpitch, bool hflip,
                        bool vflip) const;

    void DrawShroudTile(int tilenum, int sx, int sy, int sw, int sh,
                        Bitmap16Bit* dst, int dx, int dy,
                        bool hflip, bool vflip) const;
    void DrawHero(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                  unsigned short* dst, int dx, int dy, int dw, int dh,
                  int dpitch, bool hflip) const;

    void DrawHero(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                  Bitmap16Bit* dst, int dx, int dy, bool hflip) const;
    void DrawHeroShadow(int seqnum, int framenum, int sx, int sy, int sw,
                        int sh, unsigned short* dst, int dx, int dy, int dw,
                        int dh, int dpitch, bool hflip) const;

    void DrawHeroShadow(int seqnum, int framenum, int sx, int sy, int sw,
                        int sh, Bitmap16Bit* dst, int dx, int dy,
                        bool hflip) const;
    void DrawHeroAlpha(int seqnum, int framenum, int sx, int sy, int sw,
                       int sh, unsigned short* dst, int dx, int dy, int dw,
                       int dh, int dpitch, bool hflip) const;
    void DrawHeroAlpha(int seqnum, int framenum, int sx, int sy, int sw,
                       int sh, Bitmap16Bit* dst, int dx, int dy,
                       bool hflip) const;
    void DrawCombatHero(int seqnum, int framenum, int sx, int sy, int sw,
                        int sh, unsigned short* dst, int dx, int dy, int dw,
                        int dh, int dpitch, bool hflip) const;

    void DrawCombatHero(int seqnum, int framenum, int sx, int sy, int sw,
                        int sh, Bitmap16Bit* dst, int dx, int dy,
                        bool hflip) const;
    void DrawSpellEffect(int seqnum, int framenum, int sx, int sy, int sw,
                         int sh, unsigned short* dst, int dx, int dy, int dw,
                         int dh, int dpitch, bool hflip,
                         bool alpha) const;

    void DrawSpellEffect(int seqnum, int framenum, int sx, int sy, int sw,
                         int sh, Bitmap16Bit* dst, int dx, int dy,
                         bool hflip, bool alpha) const;
    void DrawAdvObjWithFlagScaled50(int framenum, int sx, int sy, int sw,
        int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        unsigned short outcolor) const;
    void DrawAdvObjWithFlagScaled50(int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy, unsigned short outcolor) const;
    void DrawAdvObjShadowScaled50(int framenum, int sx, int sy, int sw,
        int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch) const;
    void DrawAdvObjShadowScaled50(int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy) const;
    void DrawTileScaled50(int framenum, int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        bool hFlipped, bool vFlipped) const;
    void DrawTileScaled50(int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy, bool hFlipped, bool vFlipped) const;
    void DrawAdvObjWithFlagScaled25(int framenum, int sx, int sy, int sw,
        int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        unsigned short outcolor) const;
    void DrawAdvObjWithFlagScaled25(int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy, unsigned short outcolor) const;
    void DrawAdvObjShadowScaled25(int framenum, int sx, int sy, int sw,
        int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch) const;
    void DrawAdvObjShadowScaled25(int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy) const;
    void DrawTileScaled25(int framenum, int sx, int sy, int sw, int sh,
        unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
        bool hFlipped, bool vFlipped) const;
    void DrawTileScaled25(int framenum, int sx, int sy, int sw,
        int sh, Bitmap16Bit* dst, int dx, int dy, bool hFlipped, bool vFlipped) const;
    void SetPalette(const unsigned short* pal);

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
    unsigned short* GetPalette();
    const unsigned short* GetPalette() const;

    TPalette24& GetPalette24() { return *p24; }

    const TPalette24& GetPalette24() const { return *p24; }

    unsigned short GetPaletteColor(unsigned char index) const
    {
        return p->Palette[index];
    }
    void ColorCycle(int begin, int end, int step);
    static int GetNumSeqs(int type);

    int GetNumSeqs() const { return numSequences; }

    // An empty sequence slot contributes no frames.
    int GetNumFrames(int seqnum = 0) const
    {
        return IsValidSeq(seqnum) ? s[seqnum]->numFrames : 0;
    }

    // Callers supply a nonnegative sequence number.
    int IsValidSeq(int seqnum) const
    {
        return seqnum < numSequences && validSeqMask[seqnum];
    }
    static int GetSpriteType(const char* name);
    static int GetSequenceID(int type, const char* name);
    static const char* GetSequenceName(int type, int num);
    static const char* GetSpriteTypeName(const int type);
};

inline void CSprite::Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                          Bitmap16Bit* dst, int dx, int dy, bool hflip,
                          bool tblit) const
{
    Draw(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip,
         tblit);
}

inline void CSprite::DrawCreature(int seqnum, int framenum, int sx, int sy, int sw,
                                  int sh, Bitmap16Bit* dst, int dx, int dy,
                                  bool hflip, unsigned short outcolor) const
{
    DrawCreature(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                 dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip, outcolor);
}

inline void CSprite::DrawCreatureAlpha(int seqnum, int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, bool hflip,
    unsigned short outcolor) const
{
    DrawCreatureAlpha(seqnum, framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hflip, outcolor);
}

inline void CSprite::DrawAdvObj(int framenum, int sx, int sy, int sw, int sh,
                                Bitmap16Bit* dst, int dx, int dy, bool hflip) const
{
    DrawAdvObj(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
               dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawAdvObjWithFlag(int framenum, int sx, int sy, int sw, int sh,
                                        Bitmap16Bit* dst, int dx, int dy,
                                        unsigned short outcolor, bool hflip) const
{
    DrawAdvObjWithFlag(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                       dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), outcolor,
                       hflip);
}

inline void CSprite::DrawAdvObjWithFlagAlpha(int framenum, int sx, int sy,
    int sw, int sh, Bitmap16Bit* dst, int dx, int dy,
    unsigned short outcolor, bool hflip) const
{
    DrawAdvObjWithFlagAlpha(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                            dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
                            outcolor, hflip);
}

inline void CSprite::DrawAdvObjShadow(int framenum, int sx, int sy, int sw, int sh,
                                      Bitmap16Bit* dst, int dx, int dy,
                                      bool hflip) const
{
    DrawAdvObjShadow(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                     dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawPointer(int framenum, Bitmap16Bit* dst, int dx, int dy,
                                 bool hflip) const
{
    DrawPointer(framenum, dst->GetMap(), dx, dy,
                dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawInterface(int framenum, int sx, int sy, int sw, int sh,
                                   Bitmap16Bit* dst, int dx, int dy,
                                   bool hflip) const
{
    DrawInterface(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawTile(int tilenum, int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool hflip,
                              bool vflip) const
{
    DrawTile(tilenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
             dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
             hflip, vflip);
}

inline void CSprite::DrawTile(int tilenum, Bitmap16Bit* dst, int dx, int dy,
                              bool hflip, bool vflip) const
{
    DrawTile(tilenum, dst->GetMap(), dx, dy, dst->GetPitch(), hflip, vflip);
}

inline void CSprite::DrawTileShadow(int framenum, int sx, int sy, int sw, int sh,
                                    Bitmap16Bit* dst, int dx, int dy,
                                    bool hFlipped, bool vFlipped) const
{
    DrawTileShadow(framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hFlipped, vFlipped);
}

inline void CSprite::DrawShroudTile(int tilenum, int sx, int sy, int sw, int sh,
                                    Bitmap16Bit* dst, int dx, int dy,
                                    bool hflip, bool vflip) const
{
    DrawShroudTile(tilenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip, vflip);
}

inline void CSprite::DrawHero(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool hflip) const
{
    DrawHero(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
             dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawHeroShadow(int seqnum, int framenum, int sx, int sy, int sw,
                                    int sh, Bitmap16Bit* dst, int dx, int dy,
                                    bool hflip) const
{
    DrawHeroShadow(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

inline void CSprite::DrawHeroAlpha(int seqnum, int framenum, int sx, int sy, int sw,
                                   int sh, Bitmap16Bit* dst, int dx, int dy,
                                   bool hflip) const
{
    DrawHeroAlpha(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// Combat heroes use the creature renderer with no outline.
inline void CSprite::DrawCombatHero(int seqnum, int framenum, int sx, int sy, int sw,
                                    int sh, Bitmap16Bit* dst, int dx, int dy,
                                    bool hflip) const
{
    DrawCreature(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(), dx, dy,
                 dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
                 hflip, 0);
}

inline void CSprite::DrawSpellEffect(int seqnum, int framenum, int sx, int sy, int sw,
                                     int sh, Bitmap16Bit* dst, int dx, int dy,
                                     bool hflip, bool alpha) const
{
    DrawSpellEffect(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(),
                    dx, dy, dst->GetWidth(), dst->GetHeight(),
                    dst->GetPitch(), hflip, alpha);
}

inline void CSprite::DrawAdvObjWithFlagScaled50(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, unsigned short outcolor) const
{
    DrawAdvObjWithFlagScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), outcolor);
}

inline void CSprite::DrawAdvObjShadowScaled50(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy) const
{
    DrawAdvObjShadowScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch());
}

inline void CSprite::DrawTileScaled50(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, bool hFlipped, bool vFlipped) const
{
    DrawTileScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hFlipped, vFlipped);
}

inline void CSprite::DrawAdvObjWithFlagScaled25(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, unsigned short outcolor) const
{
    DrawAdvObjWithFlagScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), outcolor);
}

inline void CSprite::DrawAdvObjShadowScaled25(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy) const
{
    DrawAdvObjShadowScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch());
}

inline void CSprite::DrawTileScaled25(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, bool hFlipped, bool vFlipped) const
{
    DrawTileScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hFlipped, vFlipped);
}

#endif
