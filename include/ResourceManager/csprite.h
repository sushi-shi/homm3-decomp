#ifndef HOMM3_CSPRITE_H
#define HOMM3_CSPRITE_H

#include "va.h"

#include "bitmap16.h"
#include "csequence.h"
#include "cspriteframe.h"
#include "palette.h"
#include "resource.h"

// Creature sprite sequence ids (DC CodeView enum creature_seqid,
// NH3API creatures.hpp identical); GetSequenceID/GetSequenceName retain
// the complete file-format vocabulary.
enum creature_seqid {
    cs_walk = 0,
    cs_fidget = 1,
    cs_wait = 2,
    cs_wince = 3,
    cs_defend = 4,
    // DC creature_seqid.cs_death. combatManager::PowEffect (0x468990)
    // proves the value three times over: it selects sequence 5 exactly
    // when a stack's bAllUnitsKilled is up, budgets that sequence's
    // frame count into the same wince slot, and excludes 5 alongside
    // cs_wait from the frames that fall back to idle - a dead stack
    // holds its last frame.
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
    // DC creature_seqid.cs_special_{ur,r,dr} (dump enum 0x4962), the
    // cast-animation triple. Byte-proven by army::cast_spell
    // (0x448260): it selects 17/18/19 from the missile angle and falls
    // back to the cs_attack triple when the sprite has no frames for
    // them.
    cs_special_ur = 17,
    cs_special_r = 18,
    cs_special_dr = 19,
    cs_prewalk = 0x14,
    cs_postwalk = 0x15,
    cs_max = 22
};

// CSprite::GetSequenceID (DC csprite.cpp:605, 0x73468) and GetSequenceName
// (774, 0x73880) map these five named combat-hero animation sequences to 0..4.
// Dreamcast has no enum for them; the spelling is NH3API's combat_hero_seqid,
// whose members are the sequence strings themselves ("chs_stand" ..
// "chs_cast"), as Dreamcast's hero_seqid and creature_seqid members are.
enum combat_hero_seqid {
    chs_stand = 0,
    chs_fidget = 1,
    chs_defeat = 2,
    chs_victory = 3,
    chs_cast = 4
};

// CSprite::GetSequenceName spells these members, so the enumeration is
// the sprite library's: csprite.cpp is a Libraries archive member in both
// editors and reads no game header. Until 2026-12-04 it stood at the end of
// herotraits.h. A header of its own was measured before: the extra file
// alone shifts the count (events' advManager::ReceiveHeroTownData 100 ->
// 99.98).
//
// Hero/boat sprite sequence ids, transcribed COMPLETE from the
// Dreamcast CodeView enum `hero_seqid` (the creature_seqid precedent in
// csprite.h). Retail proves the five STAND values and their order
// directly: hero::GetStandSequence (0x4d9110) and boat::GetStandSequence
// (0x4d9160) are one eight-entry jump table each over the compass
// facing, returning 0/1/2/3/4 with 5,6,7 folded back onto 3,2,1 - i.e.
// the west-facing frames are the east-facing ones mirrored, which is
// exactly what a n/ne/e/se/s roster with no west members implies.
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

// Retail layout proven
// by consumers: GetPalette (0x47bcc0) returns p ? p + 0x1c : 0;
// button::Draw reads s@0x1c (CSequence**), numSequences@0x28,
// validSeqMask@0x2c, Width@0x30, Height@0x34; the button-family dtors
// call Dispose through slot 1. The DC roster names the fields (retail
// dropped SpecialCacheFlag/Sp_loaded and hoisted s ahead of p).
// Retail vtable 0x63d6b0: slot 0 = scalar deleting dtor (0x47b8f0),
// slot 1 = Dispose (0x55d1a0), slot 2 = resource size (0x47bd50).
class CSprite : public resource {
private:
    // Evidence: only the private ??0CSprite@@AAE@XZ fits the SoD 3.1 /Od
    // incremental jump of the default constructor's body 0x4d7420 (bucket
    // 1869 in 1869..1873; public hashes to 2841, protected to 1808).
    // Dreamcast's older class record has it public.
    CSprite();

public:
    CSprite(const char* name, int sprtype, int w, int h);
    virtual ~CSprite();  // slot 0

    // CSprite.h:145. DrawWallAt inlines this DC header accessor at its
    // archer site.
    DC_ADDRESS(0x01f148, 0x2c)
    DC_LOC(145, 1)
    int GetWidth() const { return Width; }

    // The adjacent size accessor is inlined throughout drawing's
    // hex-targeted spell animation; Dreamcast retains out-of-line copies of
    // both accessors.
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
    // DC CodeView type 0x17d1 is TPalette24*. Retail ResetPalette confirms
    // it by passing p24+0x1c (the resource head) to the raw palette ctor.
    TPalette24* p24;

private:
    int numSequences;
    int* validSeqMask;
    int Width;
    int Height;

public:
    virtual void Dispose();
    virtual int get_memory_usage() const;  // slot 2

    // CSprite.h:148-151. The Dreamcast image carries out-of-line copies;
    // inlined in the remote caller.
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

    // Dreamcast's class record lists this sequence accessor between
    // GetCroppedHeight and GetFrame; nothing calls it there, so it has no
    // Dreamcast body. Loki h3maped compiles it (0x0819a88c): s[seqnum].
    // @dc-declaration-only: 0x17dd
    CSequence* GetSequence(int seqnum) { return s[seqnum]; }

    // DC CSprite.h:154 proves this non-const header accessor.
    // Inlined in Complete's dispose frame loop.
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
    // CodeView LF_MFUNCTION marks every Draw-family receiver const.
    // Drawing writes through the destination/frame pointers, not this object.
    void Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
              unsigned short* dst, int dx, int dy, int dw, int dh,
              int dpitch, bool hflip, bool tblit) const;

    void Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
              Bitmap16Bit* dst, int dx, int dy, bool hflip,
              bool tblit) const;
    // Dreamcast declares this cropped pair after Draw (Bitmap16Bit and raw
    // overloads, one flag each); nothing calls them in any native image, and
    // no body survives.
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
    // DC declares the short raw draw (0x17f7). The Linux editor uses
    // it at 0x8199480, with a second short overload on CSpriteFrame.
    // The Windows game and editor call the full path. The Chinese SoD
    // bodies at 0x4d8730 and 0x4df170 have no adjacent short definitions.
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

    // Inlined in ResetPalette. The parameter is a const reference.
    //
    // Evidence: only ?SetPalette@CSprite@@QAEXABVTPalette16@@@Z fits the
    // SoD 3.1 /Od incremental jump of its body 0x4d7dc0 (bucket 6220 in
    // 6218..6221).
    DC_ADDRESS(0x0744e4, 0x64)
    DC_LOC(259, 8)
    void SetPalette(const TPalette16& pal)
    {
        if (p)
            delete p;
        p = new TPalette16(pal);
    }

    // The 24-bit twin; ResourceManager::GetSprite installs both palettes
    // through these two.
    //
    // Evidence: SoD 3.1 /Od GetSprite (0x643760) calls 0x4d7dc0 and then this
    // body, 0x645950, whose jump fits
    // ?SetPalette@CSprite@@QAEXABVTPalette24@@@Z (bucket 6200 in
    // 6198..6200). Dreamcast's csprite.cpp has the pair as the free
    // functions addPal16 and addPal24 (lines 978 and 986).
    void SetPalette(const TPalette24& pal)
    {
        if (p24)
            delete p24;
        p24 = new TPalette24(pal);
    }
    void ResetPalette();
    unsigned short* GetPalette();
    const unsigned short* GetPalette() const;

    // Original GetPalette24, CSprite.h:284.
    DC_ADDRESS(0x057dbc, 0x24)
    DC_LOC(284, 1)
    TPalette24& GetPalette24() { return *p24; }

    // Loki h3maped 0x0819aad4 loads p24 at +0x24.
    // @dc-declaration-only: 0x180e
    const TPalette24& GetPalette24() const { return *p24; }

    // Complete keeps the sprite resident; inlined twice in UpdateRadar.
    // DC's removed reload/cache guard is absent.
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

    // Header inline, DC CSprite.h:293 (emitted into advmgr.obj there).
    // Each use re-tests the sequence. DC 0x1f1fc calls IsValidSeq; its
    // true/false values join before a single return, a conditional
    // expression. The preceding DC SpriteDataReload guard belongs to its
    // removed cache fields.
    DC_ADDRESS(0x01f1dc, 0x58)
    DC_LOC(293, 1)
    int GetNumFrames(int seqnum) const
    {
        return IsValidSeq(seqnum) ? s[seqnum]->numFrames : 0;
    }

    // The attack-frame chooser uses this header boundary rather than reading
    // numSequences/validSeqMask directly.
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

// CSprite.h:342 header wrapper (DC retains its own copy); inlined in remote.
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

// DC CSprite.h:355 calls all four Bitmap16Bit accessors before the
// raw-map overload.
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

// CSprite.h:378..381: bitmap DrawPointer facade.
DC_ADDRESS(0x0d9f98, 0x80)
DC_LOC(378, 4)
inline void CSprite::DrawPointer(int framenum, Bitmap16Bit* dst, int dx, int dy,
                                 bool hflip) const
{
    DrawPointer(framenum, dst->GetMap(0, 0), dx, dy,
                dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// Header wrapper (DC CSprite.h:385); inlined at KeyAccel's four call
// sites.
DC_ADDRESS(0x01f524, 0xa4)
DC_LOC(385, 4)
inline void CSprite::DrawInterface(int framenum, int sx, int sy, int sw, int sh,
                                   Bitmap16Bit* dst, int dx, int dy,
                                   bool hflip) const
{
    DrawInterface(framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// DC CSprite.h:393 forwards through the same four bitmap accessors.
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

// Header wrapper (DC CSprite.h:426), inlined in advmgr before the
// raw-map overload above.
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

// E:\\gamedcs\\CSprite.h:438. DrawCursorAlpha reaches the bitmap
// overload four times; Dreamcast's line table shows this header boundary
// and Complete expands it into the raw map/width/height/pitch call.
// DC 0x7a1e8 in DrawCursorAlpha expands the bitmap overload declared
// by function type 0x17e5, loading its map/width/height/pitch and calling
// the raw DrawHeroAlpha member. The same row recurs at three more sites.
// The inlined facade carries the raw overload's bool flip domain;
// only the latter retains an independently typed original public.
// @dc-inline-origin: 0x17e5 0x7a1e8
inline void CSprite::DrawHeroAlpha(int seqnum, int framenum, int sx, int sy, int sw,
                                   int sh, Bitmap16Bit* dst, int dx, int dy,
                                   bool hflip) const
{
    DrawHeroAlpha(seqnum, framenum, sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
                  dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), hflip);
}

// DC CSprite.h:444/445: const bitmap facade.
// Complete's combatManager::DrawCombatHero calls the general
// CSprite::DrawCreature with color zero, bypassing the older raw-map
// DrawCombatHero overload.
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

// CSprite.h:450/451 (DC drawing.obj) preserves the same
// bitmap forwarding boundary; its four bitmap accessors remain source
// calls.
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
