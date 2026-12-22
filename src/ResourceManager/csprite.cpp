#include <string.h>

#include "csprite.h"

#include "cspriteframe.h"
#include "palette.h"

// ResourceManager::GetSprite builds all sequences when it loads a DEF.
// A sequence holds references to named frames in the resource cache.

CSprite::CSprite()
    : resource(NULL, RType_null), s(NULL), p(NULL), p24(NULL),
      numSequences(0), validSeqMask(NULL), Width(0), Height(0)
{
}

// Retail bug: If GetNumSeqs returns zero, the destructor tests an
// uninitialized validSeqMask pointer.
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

CSprite::~CSprite()
{
    for (int i = 0; i < numSequences; ++i) {
        delete s[i];
    }
    if (s) {
        delete[] s;
    }
    if (p) {
        delete p;
    }
    if (p24) {
        delete p24;
    }
    if (validSeqMask) {
        delete[] validSeqMask;
    }
}

// Never called.
// Clear resets the released pointers but leaves numSequences unchanged.
void CSprite::clear()
{
    for (int i = 0; i < numSequences; ++i) {
        delete s[i];
    }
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

void CSprite::AllocateSeq(int seqnum, int numFrames)
{
    s[seqnum] = new CSequence(numFrames);
    validSeqMask[seqnum] = 1;
}

// The frame to draw, or NULL when the sequence or frame does not exist
// (a damaged or replaced file, or a caller asking past the end). Every
// draw skips a missing frame; the original drew through whatever lay
// past the arrays.
CSpriteFrame* CSprite::GetFrame(int seqnum, int framenum) const
{
    if (seqnum < 0 || seqnum >= numSequences || !validSeqMask[seqnum])
        return NULL;
    const CSequence* seq = s[seqnum];
    if (!seq || framenum < 0 || framenum >= seq->numFrames)
        return NULL;
    return seq->f[framenum];
}

// Exchange two frames of a sequence, but only while the first one still
// carries the given name, so a corrected file is left alone.
void CSprite::SwapFrames(int seqnum, int first, int second, const char* firstName)
{
    if (seqnum < 0 || seqnum >= numSequences || !validSeqMask[seqnum])
        return;
    CSequence* seq = s[seqnum];
    if (first < 0 || second < 0 || first >= seq->numFrames
        || second >= seq->numFrames)
        return;
    if (!seq->f[first] || stricmp(seq->f[first]->get_Name(), firstName) != 0)
        return;
    CSpriteFrame* frame = seq->f[first];
    seq->f[first] = seq->f[second];
    seq->f[second] = frame;
}

void CSprite::AddFrame(int seqnum, const char* name)
{
    s[seqnum]->AddFrame(name);
}

int CSprite::AddFrame(int seqnum, const char* name, int w, int h,
                      unsigned char* data, int csize, TEncodingMethod encoding,
                      int CroppedWidth, int CroppedHeight, int CroppedX, int CroppedY)
{
    return s[seqnum]->AddFrame(name, w, h, data, csize, encoding,
                                CroppedWidth, CroppedHeight, CroppedX, CroppedY);
}

int CSprite::AddFrame(int seqnum, const char* name, int w, int h,
                      unsigned char* data, int csize, TEncodingMethod encoding)
{
    return s[seqnum]->AddFrame(name, w, h, data, csize, encoding);
}

int CSprite::AddFrame(int seqnum, CSpriteFrame* frame)
{
    return s[seqnum]->AddFrame(frame);
}

void CSprite::SetPalette(const unsigned short* pal)
{
    if (p)
        delete p;
    p = new TPalette16(pal);
}

// Rebuild the display palette from the original 24-bit colors.
void CSprite::ResetPalette()
{
    SetPalette(TPalette16(p24->Palette));
}

unsigned short* CSprite::GetPalette()
{
    return p ? p->Palette : NULL;
}

const unsigned short* CSprite::GetPalette() const
{
    return p ? p->Palette : NULL;
}

void CSprite::ColorCycle(int begin, int end, int step)
{
    p->Cycle(begin, end, step);
}

void CSprite::Draw(int seqnum, int framenum, int sx, int sy, int sw, int sh,
                   unsigned short* dst, int dx, int dy, int dw, int dh,
                   int dpitch, bool hflip, bool tblit) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->Draw(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, tblit);
}

// Counts the sprite itself, excluding its sequences, frames and palettes.
int CSprite::get_memory_usage() const
{
    unsigned int size = sizeof(*this);
    return size;
}

void CSprite::DrawCreature(int seqnum, int framenum, int sx, int sy,
                           int sw, int sh, unsigned short* dst,
                           int dx, int dy, int dw, int dh, int dpitch,
                           bool hflip, unsigned short outcolor) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawCreature(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
        *p, hflip, outcolor);
}

void CSprite::DrawCreatureAlpha(int seqnum, int framenum, int sx, int sy,
                                int sw, int sh, unsigned short* dst,
                                int dx, int dy, int dw, int dh, int dpitch,
                                bool hflip, unsigned short outcolor) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawCreatureAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, outcolor);
}

void CSprite::DrawAdvObj(int framenum, int sx, int sy, int sw, int sh,
                         unsigned short* dst, int dx, int dy, int dw, int dh,
                         int dpitch, bool hflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObj(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawAdvObjWithFlag(int framenum, int sx, int sy, int sw,
                                 int sh, unsigned short* dst, int dx, int dy,
                                 int dw, int dh, int dpitch,
                                 unsigned short outcolor,
                                 bool hflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlag(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor, hflip);
}

void CSprite::DrawAdvObjWithFlagAlpha(int framenum, int sx, int sy,
                                     int sw, int sh, unsigned short* dst,
                                     int dx, int dy, int dw, int dh, int dpitch,
                                     unsigned short outcolor,
                                     bool hflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlagAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor, hflip);
}

void CSprite::DrawAdvObjShadow(int framenum, int sx, int sy, int sw, int sh,
                               unsigned short* dst, int dx, int dy, int dw,
                               int dh, int dpitch, bool hflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawPointer(int framenum, unsigned short* dst, int dx, int dy,
                          int dw, int dh, int dpitch, bool hflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawPointer(
        dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawInterface(int framenum, int sx, int sy, int sw, int sh,
                            unsigned short* dst, int dx, int dy, int dw,
                            int dh, int dpitch, bool hflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawInterface(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawTile(int framenum, int sx, int sy, int sw, int sh,
                       unsigned short* dst, int dx, int dy, int dw, int dh,
                       int dpitch, bool hflip, bool vflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawTile(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

void CSprite::DrawTileShadow(int framenum, int sx, int sy, int sw, int sh,
                             unsigned short* dst, int dx, int dy, int dw,
                             int dh, int dpitch, bool hflip,
                             bool vflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawTileShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

void CSprite::DrawShroudTile(int framenum, int sx, int sy, int sw, int sh,
                             unsigned short* dst, int dx, int dy, int dw,
                             int dh, int dpitch, bool hflip,
                             bool vflip) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawShroudTile(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

void CSprite::DrawHero(int seqnum, int framenum, int sx, int sy, int sw,
                       int sh, unsigned short* dst, int dx, int dy, int dw,
                       int dh, int dpitch, bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawHero(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawHeroShadow(int seqnum, int framenum, int sx, int sy,
                             int sw, int sh, unsigned short* dst,
                             int dx, int dy, int dw, int dh, int dpitch,
                             bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawHeroShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawHeroAlpha(int seqnum, int framenum, int sx, int sy,
                            int sw, int sh, unsigned short* dst,
                            int dx, int dy, int dw, int dh, int dpitch,
                            bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawHeroAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

// A combat hero uses the creature renderer with no outline.
void CSprite::DrawCombatHero(int seqnum, int framenum, int sx, int sy,
                             int sw, int sh, unsigned short* dst,
                             int dx, int dy, int dw, int dh, int dpitch,
                             bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawCreature(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, 0);
}

void CSprite::DrawSpellEffect(int seqnum, int framenum, int sx, int sy,
                              int sw, int sh, unsigned short* dst,
                              int dx, int dy, int dw, int dh, int dpitch,
                              bool hflip, bool alpha) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawSpellEffect(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, alpha);
}

void CSprite::DrawAdvObjWithFlagScaled50(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    unsigned short outcolor) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlagScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor);
}

void CSprite::DrawAdvObjShadowScaled50(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjShadowScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p);
}

void CSprite::DrawTileScaled50(int framenum, int sx, int sy, int sw, int sh,
    unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    bool hFlipped, bool vFlipped) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawTileScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hFlipped, vFlipped);
}

void CSprite::DrawAdvObjWithFlagScaled25(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    unsigned short outcolor) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlagScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor);
}

void CSprite::DrawAdvObjShadowScaled25(int framenum, int sx, int sy, int sw,
    int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjShadowScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p);
}

void CSprite::DrawTileScaled25(int framenum, int sx, int sy, int sw, int sh,
    unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch,
    bool hFlipped, bool vFlipped) const
{
    CSpriteFrame* frame = GetFrame(0, framenum);
    if (!frame)
        return;
    frame->DrawTileScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hFlipped, vFlipped);
}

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

// Return the number of sequence slots, including any absent from the DEF.
int CSprite::GetNumSeqs(int type)
{
    switch (type) {
    case RType_creature:
        return cs_max;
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

// The animation names are specific to the sprite type.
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
