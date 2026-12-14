#include "va.h"

#include <string.h>

#include "csprite.h"

#include "cspriteframe.h"
#include "palette.h"

// DC's const draw/accessor bodies first test *Sp_loaded (object +0x20) and
// call SpriteDataReload when zero, which reads DEF data, rebuilds
// sequences/frames and palettes, then sets the loaded flag. Complete
// instead loads them in ResourceManager::getSprite; its +0x20 field is the
// owned palette and there is no reload guard. The DC-only alpha and scaled
// wrappers below keep their frame calls with this ownership model.

// CSprite vtable slot 0.
VA_COMPGEN(0x0047b8f0, 0x21, SCALAR_DELETING_DTOR, CSprite)

// Complete omits the DC heap-allocated Sp_loaded cache flag. The seven
// remaining owned fields have the same null/zero initial state.
DC_ADDRESS(0x07215c, 0x80)
DC_LOC(82, 5)
CSprite::CSprite()
    : resource(NULL, RType_null), s(NULL), p(NULL), p24(NULL),
      numSequences(0), validSeqMask(NULL), Width(0), Height(0)
{
}

// Retail bug (latent): validSeqMask is set only when the type has
// sequences; for a type GetNumSeqs answers with 0 the destructor tests and
// frees an uninitialized pointer.
VA(0x0047b920, 0x118)
DC_ADDRESS(0x0721dc, 0xa6)
MAC_ADDRESS(0x08a37c, 0xd4)
OD_ADDRESS(0x4d7500, 0x12e)
DC_LOC(92, 21)
CSprite::CSprite(const char* name, int sprtype, int w, int h)
    : resource(name, (EResourceType)sprtype),
      s(NULL), p(NULL), p24(NULL), numSequences(0), Width(w), Height(h)
{
    numSequences = GetNumSeqs(sprtype);
    if (numSequences) {
        s = new CSequence*[numSequences];
        validSeqMask = new int[numSequences];
        for (int i = 0; i < numSequences; ++i) {
            s[i] = NULL;
            validSeqMask[i] = 0;
        }
    }
}

VA(0x0047ba40, 0xae)
DC_ADDRESS(0x072284, 0xc8)
MAC_ADDRESS(0x08a450, 0x108)  // vtable identity + complete owned-field teardown
OD_ADDRESS(0x4d7680, 0x149)
DC_LOC(116, 27)
CSprite::~CSprite()
{
    for (int i = 0; i < numSequences; ++i)
        delete s[i];
    if (s)
        delete[] s;
    if (p)
        delete p;
    if (p24)
        delete p24;
    if (validSeqMask)
        delete[] validSeqMask;
}

// The reusable clear operation nulls each released pointer. Both DC and
// Complete destructors instead perform their own final teardown.
DC_ADDRESS(0x07234c, 0x8c)
DC_LOC(147, 30)
void CSprite::clear()
{
    for (int i = 0; i < numSequences; ++i)
        delete s[i];
    if (s) {
        delete[] s;
        s = NULL;
    }
    if (p) {
        delete p;
        p = NULL;
    }
    if (p24) {
        delete p24;
        p24 = NULL;
    }
    if (validSeqMask) {
        delete[] validSeqMask;
        validSeqMask = NULL;
    }
}

VA(0x0047baf0, 0x67)
DC_ADDRESS(0x0723d8, 0x40)
MAC_ADDRESS(0x08a558, 0x7c)
OD_ADDRESS(0x4d79f0, 0x92)
DC_LOC(180, 4)
void CSprite::AllocateSeq(int seqnum, int numFrames)
{
    s[seqnum] = new CSequence(numFrames);
    validSeqMask[seqnum] = 1;
}

DC_ADDRESS(0x072418, 0x18)
DC_LOC(187, 3)
void CSprite::AddFrame(int seqnum, const char* name)
{
    s[seqnum]->AddFrame(name);
}

DC_ADDRESS(0x072430, 0x5c)
DC_LOC(194, 2)
int CSprite::AddFrame(int seqnum, const char* name, int w, int h,
                      unsigned char* data, int csize, TEncodingMethod encoding,
                      int CroppedWidth, int CroppedHeight, int CroppedX, int CroppedY)
{
    return s[seqnum]->AddFrame(name, w, h, data, csize, encoding,
                                CroppedWidth, CroppedHeight, CroppedX, CroppedY);
}

DC_ADDRESS(0x07248c, 0x3a)
DC_LOC(200, 2)
int CSprite::AddFrame(int seqnum, const char* name, int w, int h,
                      unsigned char* data, int csize, TEncodingMethod encoding)
{
    return s[seqnum]->AddFrame(name, w, h, data, csize, encoding);
}

VA(0x0047bb60, 0x19)
DC_ADDRESS(0x0724c8, 0x18)
MAC_ADDRESS(0x08a5d4, 0x30)
DC_LOC(206, 2)
int CSprite::AddFrame(int seqnum, CSpriteFrame* frame)
{
    return s[seqnum]->AddFrame(frame);
}

VA(0x0047bb80, 0x79)
DC_ADDRESS(0x0724e0, 0x56)
MAC_ADDRESS(0x08a604, 0x80)
OD_ADDRESS(0x4d7bf0, 0xb5)
DC_LOC(212, 6)
void CSprite::SetPalette(const unsigned short* pal)
{
    if (p)
        delete p;
    p = new TPalette16(pal);
}

// The stored 24-bit palette reaches TPalette16 through TPalette24's
// implicit conversion: Dreamcast line 222 holds the whole call, and SoD 3.1
// /Od (0x4d7ce0) builds no named TPalette24 ahead of the conversion.
VA(0x0047bc00, 0xb8)
DC_ADDRESS(0x072538, 0x52)
MAC_ADDRESS(0x08a684, 0xa8)
OD_ADDRESS(0x4d7ce0, 0xa9)
DC_LOC(220, 4)
void CSprite::ResetPalette()
{
#ifdef __clang__
    TPalette16 palette16(p24->Palette);
    SetPalette(palette16);
#else
    SetPalette(TPalette16(p24->Palette));
#endif
}

// DC 228 returns the unsigned-short table, not the bootstrap palette view.
// The older SpriteDataReload guard depends on cache fields absent from this
// class (as in its GetNumFrames and IsValidSeq accessors).
VA(0x0047bcc0, 0x0e)
DC_ADDRESS(0x07258c, 0x2c)
MAC_ADDRESS(0x08a72c, 0x1c)  // vtable-era TU order + p/data layout
OD_ADDRESS(0x4d7eb0, 0x34)
DC_LOC(226, 3)
unsigned short* CSprite::GetPalette()
{
    return p ? p->Palette : NULL;
}

// As in the retained non-const overload, Complete owns its palette directly;
// the DC Sp_loaded/SpriteDataReload cache guard has no Complete fields.
DC_ADDRESS(0x0725b8, 0x70)
DC_LOC(232, 3)
const unsigned short* CSprite::GetPalette() const
{
    return p ? p->Palette : NULL;
}

VA(0x0047bcd0, 0x1b)
DC_ADDRESS(0x072628, 0x3c)
MAC_ADDRESS(0x08a748, 0x24)
OD_ADDRESS(0x4d7f50, 0x2c)
DC_LOC(238, 4)
void CSprite::ColorCycle(int begin, int end, int step)
{
    p->Cycle(begin, end, step);
}

VA(0x0047bcf0, 0x52)
DC_ADDRESS(0x072664, 0x90)
MAC_ADDRESS(0x08a76c, 0xa4)
OD_ADDRESS(0x4d7f90, 0x66)
DC_LOC(244, 6)
void CSprite::Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                   unsigned short* dst, int dx, int dy, int dw, int dh,
                   int dpitch, bool hflip, bool tblit) const
{
    s[seqnum]->f[framenum]->Draw(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, tblit);
}

// SoD 3.1 /Od 0x4d8010 form: the named size.
VA(0x0047bd50, 0x06)
MAC_ADDRESS(0x08a810, 0x8)  // CSprite vtable slot 2 + literal sizeof(CSprite)
OD_ADDRESS(0x4d8010, 0x1d)
unsigned int CSprite::getSize() const
{
    unsigned int size = sizeof(*this);
    return size;
}

VA(0x0047bd60, 0x54)
DC_ADDRESS(0x0726f4, 0x90)
MAC_ADDRESS(0x08a818, 0xb4)
OD_ADDRESS(0x4d8040, 0x67)
DC_LOC(265, 6)
void CSprite::DrawCreature(int seqnum, int framenum, int sx, int sy,
                           int sw, int sh, unsigned short* dst,
                           int dx, int dy, int dw, int dh, int dpitch,
                           bool hflip, unsigned short outcolor) const
{
    s[seqnum]->f[framenum]->DrawCreature(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
        *p, hflip, outcolor);
}

DC_ADDRESS(0x072784, 0x90)
DC_LOC(274, 5)
void CSprite::DrawCreatureAlpha(int seqnum, int framenum, int sx, int sy,
                                int sw, int sh, unsigned short* dst,
                                int dx, int dy, int dw, int dh, int dpitch,
                                bool hflip, unsigned short outcolor) const
{
    s[seqnum]->f[framenum]->DrawCreatureAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, outcolor);
}

VA(0x0047bdc0, 0x4c)
DC_ADDRESS(0x072814, 0x86)
MAC_ADDRESS(0x08a8cc, 0x94)  // sequence zero + adv-object implementation
OD_ADDRESS(0x4d8220, 0x5e)
DC_LOC(282, 5)
void CSprite::DrawAdvObj(int framenum, int sx, int sy, int sw, int sh,
                         unsigned short* dst, int dx, int dy, int dw, int dh,
                         int dpitch, bool hflip) const
{
    s[0]->f[framenum]->DrawAdvObj(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

VA(0x0047be10, 0x4e)
DC_ADDRESS(0x07289c, 0xa8)
MAC_ADDRESS(0x08a960, 0x94)  // sequence zero + adv-object flag forwarding
OD_ADDRESS(0x4d8310, 0x63)
DC_LOC(290, 5)
void CSprite::DrawAdvObjWithFlag(int framenum, int sx, int sy, int sw,
                                 int sh, unsigned short* dst, int dx, int dy,
                                 int dw, int dh, int dpitch,
                                 unsigned short outcolor,
                                 bool hflip) const
{
    s[0]->f[framenum]->DrawAdvObjWithFlag(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor, hflip);
}

DC_ADDRESS(0x072944, 0x8c)
DC_LOC(298, 5)
void CSprite::DrawAdvObjWithFlagAlpha(int framenum, int sx, int sy,
                                     int sw, int sh, unsigned short* dst,
                                     int dx, int dy, int dw, int dh, int dpitch,
                                     unsigned short outcolor,
                                     bool hflip) const
{
    s[0]->f[framenum]->DrawAdvObjWithFlagAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor, hflip);
}

VA(0x0047be60, 0x4a)
DC_ADDRESS(0x0729d0, 0x86)
MAC_ADDRESS(0x08a9f4, 0x84)  // sequence zero + shadow implementation
OD_ADDRESS(0x4d8480, 0x5e)
DC_LOC(306, 5)
void CSprite::DrawAdvObjShadow(int framenum, int sx, int sy, int sw, int sh,
                               unsigned short* dst, int dx, int dy, int dw,
                               int dh, int dpitch, bool hflip) const
{
    s[0]->f[framenum]->DrawAdvObjShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

VA(0x0047beb0, 0x4a)
DC_ADDRESS(0x072a58, 0x6a)
MAC_ADDRESS(0x08aa78, 0x8c)  // full-frame pointer draw through sequence zero
OD_ADDRESS(0x4d8560, 0x4e)
DC_LOC(314, 8)
void CSprite::DrawPointer(int framenum, unsigned short* dst, int dx, int dy,
                          int dw, int dh, int dpitch, bool hflip) const
{
    s[0]->f[framenum]->DrawPointer(
        dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

VA(0x0047bf00, 0x4c)
DC_ADDRESS(0x072ac4, 0x86)
MAC_ADDRESS(0x08ab04, 0x94)  // sequence zero + transparent draw forwarding
OD_ADDRESS(0x4d8640, 0x5e)
DC_LOC(325, 5)
void CSprite::DrawInterface(int framenum, int sx, int sy, int sw, int sh,
                            unsigned short* dst, int dx, int dy, int dw,
                            int dh, int dpitch, bool hflip) const
{
    s[0]->f[framenum]->DrawInterface(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

VA(0x0047bf50, 0x4e)
DC_ADDRESS(0x072b4c, 0x8c)
MAC_ADDRESS(0x08ab98, 0x94)  // sequence zero + tile forwarding
OD_ADDRESS(0x4d8730, 0x62)
DC_LOC(338, 5)
void CSprite::DrawTile(int framenum, int sx, int sy, int sw, int sh,
                       unsigned short* dst, int dx, int dy, int dw, int dh,
                       int dpitch, bool hflip, bool vflip) const
{
    s[0]->f[framenum]->DrawTile(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

VA(0x0047bfa0, 0x4e)
DC_ADDRESS(0x072bd8, 0x8c)
MAC_ADDRESS(0x08ac2c, 0x94)  // sequence zero + tile-shadow forwarding
OD_ADDRESS(0x4d87b0, 0x62)
DC_LOC(346, 5)
void CSprite::DrawTileShadow(int framenum, int sx, int sy, int sw, int sh,
                             unsigned short* dst, int dx, int dy, int dw,
                             int dh, int dpitch, bool hflip,
                             bool vflip) const
{
    s[0]->f[framenum]->DrawTileShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

VA(0x0047bff0, 0x8b)
DC_ADDRESS(0x072c64, 0xac)
MAC_ADDRESS(0x08acc0, 0xe4)  // paired tile + shadow calls on one selected frame
OD_ADDRESS(0x4d8830, 0x62)
DC_LOC(365, 5)
void CSprite::DrawShroudTile(int framenum, int sx, int sy, int sw, int sh,
                             unsigned short* dst, int dx, int dy, int dw,
                             int dh, int dpitch, bool hflip,
                             bool vflip) const
{
    s[0]->f[framenum]->DrawShroudTile(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

VA(0x0047c080, 0x50)
DC_ADDRESS(0x072d10, 0x88)
MAC_ADDRESS(0x08ada4, 0xac)  // selected sequence + adv-object implementation
OD_ADDRESS(0x4d8960, 0x62)
DC_LOC(372, 5)
void CSprite::DrawHero(int seqnum, int framenum, int sx, int sy, int sw,
                       int sh, unsigned short* dst, int dx, int dy, int dw,
                       int dh, int dpitch, bool hflip) const
{
    s[seqnum]->f[framenum]->DrawHero(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

VA(0x0047c0d0, 0x4e)
DC_ADDRESS(0x072d98, 0x88)
MAC_ADDRESS(0x08ae50, 0x9c)  // selected sequence + shadow implementation
OD_ADDRESS(0x4d8a50, 0x62)
DC_LOC(380, 5)
void CSprite::DrawHeroShadow(int seqnum, int framenum, int sx, int sy,
                             int sw, int sh, unsigned short* dst,
                             int dx, int dy, int dw, int dh, int dpitch,
                             bool hflip) const
{
    s[seqnum]->f[framenum]->DrawHeroShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

VA(0x0047c120, 0x50)
DC_ADDRESS(0x072e20, 0x88)
MAC_ADDRESS(0x08aeec, 0xac)  // selected sequence + hero-alpha implementation
OD_ADDRESS(0x4d8b30, 0x62)
DC_LOC(388, 5)
void CSprite::DrawHeroAlpha(int seqnum, int framenum, int sx, int sy,
                            int sw, int sh, unsigned short* dst,
                            int dx, int dy, int dw, int dh, int dpitch,
                            bool hflip) const
{
    s[seqnum]->f[framenum]->DrawHeroAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

// The retained Complete bitmap facade instead uses DrawCreature(..., 0).
DC_ADDRESS(0x072ea8, 0x8c)
DC_LOC(396, 5)
void CSprite::DrawCombatHero(int seqnum, int framenum, int sx, int sy,
                             int sw, int sh, unsigned short* dst,
                             int dx, int dy, int dw, int dh, int dpitch,
                             bool hflip) const
{
    s[seqnum]->f[framenum]->DrawCreature(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, 0);
}

VA(0x0047c170, 0x52)
DC_ADDRESS(0x072f34, 0x8e)
MAC_ADDRESS(0x08af98, 0xa4)  // selected sequence + spell-effect implementation
OD_ADDRESS(0x4d8ca0, 0x66)
DC_LOC(404, 5)
void CSprite::DrawSpellEffect(int seqnum, int framenum, int sx, int sy,
                              int sw, int sh, unsigned short* dst,
                              int dx, int dy, int dw, int dh, int dpitch,
                              bool hflip, bool alpha) const
{
    s[seqnum]->f[framenum]->DrawSpellEffect(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, alpha);
}

DC_ADDRESS(0x072fc4, 0x9c)
DC_LOC(411, 5)
void CSprite::DrawAdvObjWithFlagScaled50(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    unsigned short outcolor) const
{
    s[0]->f[framenum]->DrawAdvObjWithFlagScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor);
}

DC_ADDRESS(0x073060, 0x78)
DC_LOC(418, 5)
void CSprite::DrawAdvObjShadowScaled50(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch) const
{
    s[0]->f[framenum]->DrawAdvObjShadowScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p);
}

DC_ADDRESS(0x0730d8, 0x8a)
DC_LOC(425, 5)
void CSprite::DrawTileScaled50(int framenum, int sx, int sy, int sw, int sh,
    unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    bool hFlipped, bool vFlipped) const
{
    s[0]->f[framenum]->DrawTileScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hFlipped, vFlipped);
}

DC_ADDRESS(0x073164, 0x84)
DC_LOC(432, 5)
void CSprite::DrawAdvObjWithFlagScaled25(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    unsigned short outcolor) const
{
    s[0]->f[framenum]->DrawAdvObjWithFlagScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor);
}

DC_ADDRESS(0x0731e8, 0x78)
DC_LOC(439, 5)
void CSprite::DrawAdvObjShadowScaled25(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch) const
{
    s[0]->f[framenum]->DrawAdvObjShadowScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p);
}

DC_ADDRESS(0x073260, 0x8a)
DC_LOC(446, 5)
void CSprite::DrawTileScaled25(int framenum, int sx, int sy, int sw, int sh,
    unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    bool hFlipped, bool vFlipped) const
{
    s[0]->f[framenum]->DrawTileScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hFlipped, vFlipped);
}

DC_ADDRESS(0x0732ec, 0xc8)
DC_LOC(454, 39)
int CSprite::GetSpriteType(const char* name)
{
    if (!stricmp(name, "sprite"))
        return RType_sprite;
    if (!stricmp(name, "creature"))
        return RType_creature;
    if (!stricmp(name, "advobj"))
        return RType_advobj;
    if (!stricmp(name, "hero"))
        return RType_hero;
    if (!stricmp(name, "tileset"))
        return RType_tileset;
    if (!stricmp(name, "pointer"))
        return RType_pointer;
    if (!stricmp(name, "interface"))
        return RType_interface;
    if (!stricmp(name, "combathero"))
        return RType_combat_hero;
    return RType_invalid;
}

DC_ADDRESS(0x0733b4, 0x78)
DC_LOC(506, 63)
const char* CSprite::GetSpriteTypeName(const int type)
{
    switch (type) {
    case RType_sprite: return "Sprite";
    case RType_spritedef: return "SpriteDef";
    case RType_palette: return "Palette";
    case RType_creature: return "Creature";
    case RType_advobj: return "AdvObj";
    case RType_hero: return "Hero";
    case RType_tileset: return "Tileset";
    case RType_pointer: return "Pointer";
    case RType_interface: return "Interface";
    case RType_spriteframe: return "SpriteFrame";
    case RType_advmask: return "AdvObjMask";
    case RType_combat_hero: return "CombatHero";
    default: return "?";
    }
}

// SoD 0x4d92b1 sends the unused values 74 through 78 to the default
// arm at 0x4d92a8. The three explicit zero cases go to 0x4d92a4.
VA(0x0047c1d0, 0x6c)
DC_ADDRESS(0x07342c, 0x3a)
MAC_ADDRESS(0x08b03c, 0x50)
OD_ADDRESS(0x4d9260, 0x91)
DC_LOC(574, 27)
int CSprite::GetNumSeqs(int type)
{
    switch (type) {
    case RType_creature:
        return 22;
    case RType_hero:
        return hs_max;
    case RType_combat_hero:
        return 5;
    case RType_sprite:
    case RType_advobj:
    case RType_tileset:
    case RType_pointer:
    case RType_interface:
        return 1;
    case RType_spritedef:
    case RType_spriteframe:
    case RType_advmask:
        return 0;
    default:
        return 0;
    }
}

// The debug strings and switch tables retain the animation-file vocabulary.
DC_ADDRESS(0x073468, 0x416)
DC_LOC(605, 165)
int CSprite::GetSequenceID(int type, const char* name)
{
    switch (type) {
    case RType_creature:
        if (!stricmp(name, "cs_walk")) return cs_walk;
        if (!stricmp(name, "cs_fidget")) return cs_fidget;
        if (!stricmp(name, "cs_wait")) return cs_wait;
        if (!stricmp(name, "cs_wince")) return cs_wince;
        if (!stricmp(name, "cs_defend")) return cs_defend;
        if (!stricmp(name, "cs_death")) return cs_death;
        if (!stricmp(name, "cs_specdeath")) return cs_specdeath;
        if (!stricmp(name, "cs_turn_rf")) return cs_turn_rf;
        if (!stricmp(name, "cs_turn_fr")) return cs_turn_fr;
        if (!stricmp(name, "cs_turn_lf")) return cs_turn_lf;
        if (!stricmp(name, "cs_turn_fl")) return cs_turn_fl;
        if (!stricmp(name, "cs_attack_ur")) return cs_attack_ur;
        if (!stricmp(name, "cs_attack_r")) return cs_attack_r;
        if (!stricmp(name, "cs_attack_dr")) return cs_attack_dr;
        if (!stricmp(name, "cs_range_ur")) return cs_range_ur;
        if (!stricmp(name, "cs_range_r")) return cs_range_r;
        if (!stricmp(name, "cs_range_dr")) return cs_range_dr;
        if (!stricmp(name, "cs_special_ur")) return cs_special_ur;
        if (!stricmp(name, "cs_special_r")) return cs_special_r;
        if (!stricmp(name, "cs_special_dr")) return cs_special_dr;
        if (!stricmp(name, "cs_prewalk")) return cs_prewalk;
        if (!stricmp(name, "cs_postwalk")) return cs_postwalk;
        break;
    case RType_hero:
        if (!stricmp(name, "hs_stand_n")) return hs_stand_n;
        if (!stricmp(name, "hs_stand_ne")) return hs_stand_ne;
        if (!stricmp(name, "hs_stand_e")) return hs_stand_e;
        if (!stricmp(name, "hs_stand_se")) return hs_stand_se;
        if (!stricmp(name, "hs_stand_s")) return hs_stand_s;
        if (!stricmp(name, "hs_walk_n")) return hs_walk_n;
        if (!stricmp(name, "hs_walk_ne")) return hs_walk_ne;
        if (!stricmp(name, "hs_walk_e")) return hs_walk_e;
        if (!stricmp(name, "hs_walk_se")) return hs_walk_se;
        if (!stricmp(name, "hs_walk_s")) return hs_walk_s;
        if (!stricmp(name, "hs_turn_n_ne")) return hs_turn_n_ne;
        if (!stricmp(name, "hs_turn_ne_n")) return hs_turn_ne_n;
        if (!stricmp(name, "hs_turn_ne_e")) return hs_turn_ne_e;
        if (!stricmp(name, "hs_turn_e_ne")) return hs_turn_e_ne;
        if (!stricmp(name, "hs_turn_e_se")) return hs_turn_e_se;
        if (!stricmp(name, "hs_turn_se_e")) return hs_turn_se_e;
        if (!stricmp(name, "hs_turn_se_s")) return hs_turn_se_s;
        if (!stricmp(name, "hs_turn_s_se")) return hs_turn_s_se;
        break;
    case RType_combat_hero:
        if (!stricmp(name, "chs_stand")) return chs_stand;
        if (!stricmp(name, "chs_fidget")) return chs_fidget;
        if (!stricmp(name, "chs_defeat")) return chs_defeat;
        if (!stricmp(name, "chs_victory")) return chs_victory;
        if (!stricmp(name, "chs_cast")) return chs_cast;
        break;
    case RType_sprite:
    case RType_advobj:
    case RType_tileset:
    case RType_pointer:
    case RType_interface:
        if (!stricmp(name, "default")) return 0;
        break;
    case RType_spritedef:
    case RType_spriteframe:
    case RType_advmask:
        return -1;
    }
    return -1;
}

DC_ADDRESS(0x073880, 0x290)
DC_LOC(774, 168)
const char* CSprite::GetSequenceName(int type, int num)
{
    switch (type) {
    case RType_creature:
        switch (num) {
        case cs_walk: return "cs_walk";
        case cs_fidget: return "cs_fidget";
        case cs_wait: return "cs_wait";
        case cs_wince: return "cs_wince";
        case cs_defend: return "cs_defend";
        case cs_death: return "cs_death";
        case cs_specdeath: return "cs_specdeath";
        case cs_turn_rf: return "cs_turn_rf";
        case cs_turn_fr: return "cs_turn_fr";
        case cs_turn_lf: return "cs_turn_lf";
        case cs_turn_fl: return "cs_turn_fl";
        case cs_attack_ur: return "cs_attack_ur";
        case cs_attack_r: return "cs_attack_r";
        case cs_attack_dr: return "cs_attack_dr";
        case cs_range_ur: return "cs_range_ur";
        case cs_range_r: return "cs_range_r";
        case cs_range_dr: return "cs_range_dr";
        case cs_special_ur: return "cs_special_ur";
        case cs_special_r: return "cs_special_r";
        case cs_special_dr: return "cs_special_dr";
        case cs_prewalk: return "cs_prewalk";
        case cs_postwalk: return "cs_postwalk";
        }
        break;
    case RType_hero:
        switch (num) {
        case hs_stand_n: return "hs_stand_n";
        case hs_stand_ne: return "hs_stand_ne";
        case hs_stand_e: return "hs_stand_e";
        case hs_stand_se: return "hs_stand_se";
        case hs_stand_s: return "hs_stand_s";
        case hs_walk_n: return "hs_walk_n";
        case hs_walk_ne: return "hs_walk_ne";
        case hs_walk_e: return "hs_walk_e";
        case hs_walk_se: return "hs_walk_se";
        case hs_walk_s: return "hs_walk_s";
        case hs_turn_n_ne: return "hs_turn_n_ne";
        case hs_turn_ne_n: return "hs_turn_ne_n";
        case hs_turn_ne_e: return "hs_turn_ne_e";
        case hs_turn_e_ne: return "hs_turn_e_ne";
        case hs_turn_e_se: return "hs_turn_e_se";
        case hs_turn_se_e: return "hs_turn_se_e";
        case hs_turn_se_s: return "hs_turn_se_s";
        case hs_turn_s_se: return "hs_turn_s_se";
        }
        break;
    case RType_combat_hero:
        switch (num) {
        case chs_stand: return "chs_stand";
        case chs_fidget: return "chs_fidget";
        case chs_defeat: return "chs_defeat";
        case chs_victory: return "chs_victory";
        case chs_cast: return "chs_cast";
        }
        break;
    case RType_sprite:
    case RType_advobj:
    case RType_tileset:
    case RType_pointer:
    case RType_interface:
        return "default";
    case RType_spritedef:
    case RType_spriteframe:
    case RType_advmask:
        return "?";
    }
    return "?";
}
