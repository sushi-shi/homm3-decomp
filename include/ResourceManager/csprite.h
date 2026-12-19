#ifndef HOMM3_CSPRITE_H
#define HOMM3_CSPRITE_H

#include "va.h"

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
    // Evidence: The SoD jump to 0x4d7420 requires private access.
    CSprite();

public:
    CSprite(const char* name, int sprtype, int w, int h);
    virtual ~CSprite();  // slot 0

    DC_ADDRESS(0x01f148, 0x2c)
    DC_LOC(145, 1)
    int GetWidth() const { return Width; }

    DC_ADDRESS(0x01f174, 0x2c)
    DC_LOC(146, 1)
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
    virtual int get_memory_usage() const;  // slot 2

    DC_ADDRESS(0x04cb9c, 0x44)
    DC_LOC(148, 1)
    int GetCroppedX(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedX();
    }

    DC_ADDRESS(0x04cbe0, 0x44)
    DC_LOC(149, 1)
    int GetCroppedY(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedY();
    }

    DC_ADDRESS(0x04cc24, 0x44)
    DC_LOC(150, 1)
    int GetCroppedWidth(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedWidth();
    }

    DC_ADDRESS(0x087350, 0x44)
    DC_LOC(151, 1)
    int GetCroppedHeight(int seq, int frame) const
    {
        return s[seq]->f[frame]->GetCroppedHeight();
    }

    // Loki h3maped 0x0819a88c indexes the sequence array.
    // @dc-declaration-only: 0x17dd
    CSequence* GetSequence(int seqnum) { return s[seqnum]; }

    DC_ADDRESS(0x122ba8, 0xe)
    DC_LOC(154, 1)
    CSpriteFrame* GetFrame(int seqnum, int framenum)
    {
        return s[seqnum]->f[framenum];
    }

    DC_ADDRESS(0x122bb8, 0x18)
    DC_LOC(157, 4)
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
    // Dreamcast declares both cropped overloads. No body is known.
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
    // Loki h3maped 0x08199480 uses a short draw on CSpriteFrame.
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

    // Evidence: The SoD jump to 0x4d7dc0 takes a const reference.
    DC_ADDRESS(0x0744e4, 0x64)
    DC_LOC(259, 8)
    void SetPalette(const TPalette16& pal)
    {
        if (p)
            delete p;
        p = new TPalette16(pal);
    }

    // Evidence: SoD GetSprite at 0x643760 installs both palettes.
    // The second target at 0x645950 also takes a const reference.
    void SetPalette(const TPalette24& pal)
    {
        if (p24)
            delete p24;
        p24 = new TPalette24(pal);
    }
    void ResetPalette();
    unsigned short* GetPalette();
    const unsigned short* GetPalette() const;

    DC_ADDRESS(0x057dbc, 0x24)
    DC_LOC(284, 1)
    TPalette24& GetPalette24() { return *p24; }

    // Loki h3maped 0x0819aad4 loads p24 at +0x24.
    // @dc-declaration-only: 0x180e
    const TPalette24& GetPalette24() const { return *p24; }

    DC_ADDRESS(0x01f1a0, 0x3c)
    DC_LOC(287, 1)
    unsigned short GetPaletteColor(unsigned char index) const
    {
        return p->Palette[index];
    }
    void ColorCycle(int begin, int end, int step);
    static int GetNumSeqs(int type);

    // Loki h3maped 0x0819ab1c returns numSequences at +0x28.
    // @dc-declaration-only: 0x17d9
    int GetNumSeqs() const { return numSequences; }

    // An empty sequence slot contributes no frames.
    DC_ADDRESS(0x01f1dc, 0x58)
    DC_LOC(293, 1)
    int GetNumFrames(int seqnum) const
    {
        return IsValidSeq(seqnum) ? s[seqnum]->numFrames : 0;
    }

    // Callers supply a nonnegative sequence number.
    DC_ADDRESS(0x01f234, 0x32)
    DC_LOC(294, 1)
    int IsValidSeq(int seqnum) const
    {
        return seqnum < numSequences && validSeqMask[seqnum];
    }
    static int GetSpriteType(const char* name);
    static int GetSequenceID(int type, const char* name);
    static const char* GetSequenceName(int type, int num);
    static const char* GetSpriteTypeName(const int type);
};

VA(0x004f0050, 0x47)  // COMDAT owner (kb.obj emits ?Draw@CSprite@@QBEXHHHHHHPAVBitmap16Bit@@HHEE@Z), body in csprite.h
DC_ADDRESS(0x01f268, 0xbc)
DC_LOC(324, 3)
inline void CSprite::Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                          Bitmap16Bit* dst, int dx, int dy, bool hflip,
                          bool tblit) const
{
    Draw(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip,
         tblit);
}

DC_ADDRESS(0x087394, 0xa4)
DC_LOC(342, 3)
inline void CSprite::DrawCreature(int seqnum, int framenum, int sx, int sy, int sw,
                                  int sh, Bitmap16Bit* dst, int dx, int dy,
                                  bool hflip, unsigned short outcolor) const
{
    DrawCreature(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                 dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip, outcolor);
}

DC_ADDRESS(0x087438, 0xa4)
DC_LOC(348, 3)
inline void CSprite::DrawCreatureAlpha(int seqnum, int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, bool hflip,
    unsigned short outcolor) const
{
    DrawCreatureAlpha(seqnum, framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hflip, outcolor);
}

DC_ADDRESS(0x01f324, 0xa4)
DC_LOC(354, 3)
inline void CSprite::DrawAdvObj(int framenum, int sx, int sy, int sw, int sh,
                                Bitmap16Bit* dst, int dx, int dy, bool hflip) const
{
    DrawAdvObj(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
               dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

DC_ADDRESS(0x01f3c8, 0xb8)
DC_LOC(360, 3)
inline void CSprite::DrawAdvObjWithFlag(int framenum, int sx, int sy, int sw, int sh,
                                        Bitmap16Bit* dst, int dx, int dy,
                                        unsigned short outcolor, bool hflip) const
{
    DrawAdvObjWithFlag(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                       dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), outcolor,
                       hflip);
}

// Loki h3maped 0x0819aef0 calls the same four bitmap accessors as
// DrawAdvObjWithFlag above before forwarding to 0x081992e4.
// @dc-declaration-only: 0x17ee
inline void CSprite::DrawAdvObjWithFlagAlpha(int framenum, int sx, int sy,
    int sw, int sh, Bitmap16Bit* dst, int dx, int dy,
    unsigned short outcolor, bool hflip) const
{
    DrawAdvObjWithFlagAlpha(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                            dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
                            outcolor, hflip);
}

DC_ADDRESS(0x01f480, 0xa4)
DC_LOC(372, 3)
inline void CSprite::DrawAdvObjShadow(int framenum, int sx, int sy, int sw, int sh,
                                      Bitmap16Bit* dst, int dx, int dy,
                                      bool hflip) const
{
    DrawAdvObjShadow(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                     dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

DC_ADDRESS(0x0d9f98, 0x80)
DC_LOC(378, 4)
inline void CSprite::DrawPointer(int framenum, Bitmap16Bit* dst, int dx, int dy,
                                 bool hflip) const
{
    DrawPointer(framenum, dst->GetMap(0, 0), dx, dy,
                dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

DC_ADDRESS(0x01f524, 0xa4)
DC_LOC(385, 4)
inline void CSprite::DrawInterface(int framenum, int sx, int sy, int sw, int sh,
                                   Bitmap16Bit* dst, int dx, int dy,
                                   bool hflip) const
{
    DrawInterface(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

DC_ADDRESS(0x01f5c8, 0xb8)
DC_LOC(392, 3)
inline void CSprite::DrawTile(int tilenum, int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool hflip,
                              bool vflip) const
{
    DrawTile(tilenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
             dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
             hflip, vflip);
}

// Loki h3maped 0x0819b1ec passes only the origin and pitch.
// @dc-declaration-only: 0x17f6
inline void CSprite::DrawTile(int tilenum, Bitmap16Bit* dst, int dx, int dy,
                              bool hflip, bool vflip) const
{
    DrawTile(tilenum, dst->GetMap(0, 0), dx, dy, dst->GetPitch(), hflip, vflip);
}

DC_ADDRESS(0x01f680, 0xb8)
DC_LOC(404, 3)
inline void CSprite::DrawTileShadow(int framenum, int sx, int sy, int sw, int sh,
                                    Bitmap16Bit* dst, int dx, int dy,
                                    bool hFlipped, bool vFlipped) const
{
    DrawTileShadow(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hFlipped, vFlipped);
}

DC_ADDRESS(0x01f738, 0xb8)
DC_LOC(421, 3)
inline void CSprite::DrawShroudTile(int tilenum, int sx, int sy, int sw, int sh,
                                    Bitmap16Bit* dst, int dx, int dy,
                                    bool hflip, bool vflip) const
{
    DrawShroudTile(tilenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip, vflip);
}

DC_ADDRESS(0x01f7f0, 0xb4)
DC_LOC(426, 3)
inline void CSprite::DrawHero(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool hflip) const
{
    DrawHero(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
             dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

DC_ADDRESS(0x01f8a4, 0xb4)
DC_LOC(432, 3)
inline void CSprite::DrawHeroShadow(int seqnum, int framenum, int sx, int sy, int sw,
                                    int sh, Bitmap16Bit* dst, int dx, int dy,
                                    bool hflip) const
{
    DrawHeroShadow(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                   dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// DrawCursorAlpha expands this overload at four sites in Dreamcast.
// @dc-inline-origin: 0x17e5 0x7a1e8
inline void CSprite::DrawHeroAlpha(int seqnum, int framenum, int sx, int sy, int sw,
                                   int sh, Bitmap16Bit* dst, int dx, int dy,
                                   bool hflip) const
{
    DrawHeroAlpha(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// Combat heroes use the creature renderer with no outline.
DC_ADDRESS(0x0874dc, 0xa0)
DC_LOC(444, 3)
inline void CSprite::DrawCombatHero(int seqnum, int framenum, int sx, int sy, int sw,
                                    int sh, Bitmap16Bit* dst, int dx, int dy,
                                    bool hflip) const
{
    DrawCreature(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                 dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
                 hflip, 0);
}

DC_ADDRESS(0x08757c, 0xa4)
DC_LOC(450, 3)
inline void CSprite::DrawSpellEffect(int seqnum, int framenum, int sx, int sy, int sw,
                                     int sh, Bitmap16Bit* dst, int dx, int dy,
                                     bool hflip, bool alpha) const
{
    DrawSpellEffect(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0),
                    dx, dy, dst->GetWidth(), dst->GetHeight(),
                    dst->GetPitch(), hflip, alpha);
}

// Loki h3maped retains the six scaled bitmap overloads together at
// 0x0819b6c0, 0x0819b75c, 0x0819b7ec, 0x0819b88c, 0x0819b92c and
// 0x0819b9bc. Each calls GetMap, GetWidth, GetHeight and GetPitch
// before forwarding to the corresponding raw draw operation.
// @dc-declaration-only: 0x17fb
inline void CSprite::DrawAdvObjWithFlagScaled50(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, unsigned short outcolor) const
{
    DrawAdvObjWithFlagScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), outcolor);
}

// @dc-declaration-only: 0x17fe
inline void CSprite::DrawAdvObjShadowScaled50(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy) const
{
    DrawAdvObjShadowScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch());
}

// @dc-declaration-only: 0x17f4
inline void CSprite::DrawTileScaled50(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, bool hFlipped, bool vFlipped) const
{
    DrawTileScaled50(framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hFlipped, vFlipped);
}

// @dc-declaration-only: 0x17fb
inline void CSprite::DrawAdvObjWithFlagScaled25(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, unsigned short outcolor) const
{
    DrawAdvObjWithFlagScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), outcolor);
}

// @dc-declaration-only: 0x17fe
inline void CSprite::DrawAdvObjShadowScaled25(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy) const
{
    DrawAdvObjShadowScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch());
}

// @dc-declaration-only: 0x17f4
inline void CSprite::DrawTileScaled25(int framenum, int sx, int sy, int sw,
    int sh, Bitmap16Bit* dst, int dx, int dy, bool hFlipped, bool vFlipped) const
{
    DrawTileScaled25(framenum, sx, sy, sw, sh,
        dst->GetMap(0, 0), dx, dy, dst->GetWidth(), dst->GetHeight(),
        dst->GetPitch(), hFlipped, vFlipped);
}

#endif  /* HOMM3_CSPRITE_H */
