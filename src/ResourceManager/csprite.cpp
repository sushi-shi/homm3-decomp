#include <string.h>

#include "csprite.h"

#include "cspriteframe.h"
#include "drawprobe.h"
#include "modpicture.h"
#include "palette.h"
#include "text_compare.h"

// ResourceManager::GetSprite builds all sequences when it loads a DEF.
// A sequence holds references to named frames in the resource cache.

CSprite::CSprite()
    : resource(NULL, RType_null), s(NULL), p(NULL), p24(NULL),
      numSequences(0), validSeqMask(NULL), Width(0), Height(0)
{
}

// Retail bug: If GetNumSeqs returns zero, the destructor tests an
// uninitialized validSeqMask pointer. No sprite in the game's archives
// has a type without sequences.
CSprite::CSprite(const char* name, i32 sprtype, i32 w, i32 h)
    : resource(name, (EResourceType)sprtype),
      s(NULL), p(NULL), p24(NULL), numSequences(0), Width(w), Height(h)
{
    numSequences = GetNumSeqs(sprtype);
    if (numSequences) {
        s = new CSequence*[numSequences];
        validSeqMask = new i32[numSequences];
        for (i32 i = 0; i < numSequences; ++i) {
            s[i] = NULL;
            validSeqMask[i] = 0;
        }
    }
}

CSprite::~CSprite()
{
    for (i32 i = 0; i < numSequences; ++i) {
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
    for (i32 i = 0; i < numSequences; ++i) {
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

void CSprite::AllocateSeq(i32 seqnum, i32 numFrames)
{
    s[seqnum] = new CSequence(numFrames);
    validSeqMask[seqnum] = 1;
}

// The frame to draw, or NULL when the sequence or frame does not exist
// (a damaged or replaced file, or a caller asking past the end). Every
// draw skips a missing frame; the original drew through whatever lay
// past the arrays.
CSpriteFrame* CSprite::GetFrame(i32 seqnum, i32 framenum) const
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
void CSprite::SwapFrames(i32 seqnum, i32 first, i32 second, const char* firstName)
{
    if (seqnum < 0 || seqnum >= numSequences || !validSeqMask[seqnum])
        return;
    CSequence* seq = s[seqnum];
    if (first < 0 || second < 0 || first >= seq->numFrames
        || second >= seq->numFrames)
        return;
    if (!seq->f[first] || compareIgnoringCase(seq->f[first]->get_Name(), firstName) != 0)
        return;
    CSpriteFrame* frame = seq->f[first];
    seq->f[first] = seq->f[second];
    seq->f[second] = frame;
}

void CSprite::AddFrame(i32 seqnum, const char* name)
{
    s[seqnum]->AddFrame(name);
}

i32 CSprite::AddFrame(i32 seqnum, const char* name, i32 w, i32 h,
                      u8* data, i32 csize, TEncodingMethod encoding,
                      i32 CroppedWidth, i32 CroppedHeight, i32 CroppedX, i32 CroppedY)
{
    return s[seqnum]->AddFrame(name, w, h, data, csize, encoding,
                                CroppedWidth, CroppedHeight, CroppedX, CroppedY);
}

i32 CSprite::AddFrame(i32 seqnum, const char* name, i32 w, i32 h,
                      u8* data, i32 csize, TEncodingMethod encoding)
{
    return s[seqnum]->AddFrame(name, w, h, data, csize, encoding);
}

i32 CSprite::AddFrame(i32 seqnum, CSpriteFrame* frame)
{
    return s[seqnum]->AddFrame(frame);
}

// Rebuild the display palette from the original 24-bit colors.
void CSprite::ResetPalette()
{
    SetPalette(TPalette16(p24->Palette));
}

u16* CSprite::GetPalette()
{
    return p ? p->Palette : NULL;
}

const u16* CSprite::GetPalette() const
{
    return p ? p->Palette : NULL;
}

void CSprite::ColorCycle(i32 begin, i32 end, i32 step)
{
    p->Cycle(begin, end, step);
}

// ERA shows the pictures of the mods in true colour wherever the game draws the
// frame, and such a frame has no shadow of its own (Era.dll 0x46F4D6).
void CSprite::Draw(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                   TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                   i32 dpitch, bool hflip, bool tblit) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), seqnum, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip);
        return;
    }
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->Draw(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, tblit);
}

// Counts the sprite itself, excluding its sequences, frames and palettes.
i32 CSprite::get_memory_usage() const
{
    u32 size = sizeof(*this);
    return size;
}

void CSprite::DrawCreature(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                           i32 sw, i32 sh, TScreenPixels dst,
                           i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                           bool hflip, u16 outcolor) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), seqnum, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip, outcolor ? outcolor : ModPicture::NoOutline);
        return;
    }
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    // The sequence tells a stack from the corpse of its kind on its hex.
    const draw_probe::SeeThrough watched(
        "DrawCreature", draw_probe::PROBE_SHADOW, this, dx - sx + (seqnum << 12), dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawCreature(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
        *p, hflip, outcolor);
}

void CSprite::DrawCreatureAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                                i32 sw, i32 sh, TScreenPixels dst,
                                i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                                bool hflip, u16 outcolor) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), seqnum, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip, outcolor ? outcolor : ModPicture::NoOutline);
        return;
    }
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawCreatureAlpha", draw_probe::PROBE_BLEND, this, dx - sx + (seqnum << 12), dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawCreatureAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, outcolor);
}

void CSprite::DrawAdvObj(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                         TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                         i32 dpitch, bool hflip) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), FIRST_SEQUENCE, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip);
        return;
    }
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawAdvObj(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawAdvObjWithFlag(i32 framenum, i32 sx, i32 sy, i32 sw,
                                 i32 sh, TScreenPixels dst, i32 dx, i32 dy,
                                 i32 dw, i32 dh, i32 dpitch,
                                 u16 outcolor,
                                 bool hflip) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), FIRST_SEQUENCE, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip, outcolor);
        return;
    }
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlag(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor, hflip);
}

void CSprite::DrawAdvObjWithFlagAlpha(i32 framenum, i32 sx, i32 sy,
                                     i32 sw, i32 sh, TScreenPixels dst,
                                     i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                                     u16 outcolor,
                                     bool hflip) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), FIRST_SEQUENCE, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip, outcolor);
        return;
    }
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawAdvObjWithFlagAlpha", draw_probe::PROBE_BLEND, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawAdvObjWithFlagAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor, hflip);
}

void CSprite::DrawAdvObjShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                               TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                               i32 dh, i32 dpitch, bool hflip) const
{
    if (ResourceManager::GetModPicture(get_Name(), FIRST_SEQUENCE, framenum))
        return;
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawAdvObjShadow", draw_probe::PROBE_MAP_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawAdvObjShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawPointer(i32 framenum, TScreenPixels dst, i32 dx, i32 dy,
                          i32 dw, i32 dh, i32 dpitch, bool hflip) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), FIRST_SEQUENCE, framenum)) {
        picture->Draw(0, 0, Width, Height, dst, dx, dy, dw, dh, dpitch, hflip);
        return;
    }
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawPointer(
        dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawInterface(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                            TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                            i32 dh, i32 dpitch, bool hflip) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), FIRST_SEQUENCE, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip);
        return;
    }
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawInterface(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawTile(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                       TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh,
                       i32 dpitch, bool hflip, bool vflip) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawTile(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

void CSprite::DrawTileShadow(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                             TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                             i32 dh, i32 dpitch, bool hflip,
                             bool vflip) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawTileShadow", draw_probe::PROBE_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawTileShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

void CSprite::DrawShroudTile(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
                             TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                             i32 dh, i32 dpitch, bool hflip,
                             bool vflip) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawShroudTile", draw_probe::PROBE_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawShroudTile(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, vflip);
}

void CSprite::DrawHero(i32 seqnum, i32 framenum, i32 sx, i32 sy, i32 sw,
                       i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                       i32 dh, i32 dpitch, bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    frame->DrawHero(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawHeroShadow(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                             i32 sw, i32 sh, TScreenPixels dst,
                             i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                             bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawHeroShadow", draw_probe::PROBE_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawHeroShadow(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

void CSprite::DrawHeroAlpha(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                            i32 sw, i32 sh, TScreenPixels dst,
                            i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                            bool hflip) const
{
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawHeroAlpha", draw_probe::PROBE_BLEND, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawHeroAlpha(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip);
}

// A combat hero uses the creature renderer with no outline.
void CSprite::DrawCombatHero(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                             i32 sw, i32 sh, TScreenPixels dst,
                             i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                             bool hflip) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), seqnum, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip, ModPicture::NoOutline);
        return;
    }
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawCombatHero", draw_probe::PROBE_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawCreature(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, 0);
}

void CSprite::DrawSpellEffect(i32 seqnum, i32 framenum, i32 sx, i32 sy,
                              i32 sw, i32 sh, TScreenPixels dst,
                              i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
                              bool hflip, bool alpha) const
{
    if (const ModPicture* picture = ResourceManager::GetModPicture(get_Name(), seqnum, framenum)) {
        picture->Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, hflip);
        return;
    }
    CSpriteFrame* frame = GetFrame(seqnum, framenum);
    if (!frame)
        return;
    // A repeated opaque picture says nothing: only the blend is watched.
    const draw_probe::SeeThrough watched(
        "DrawSpellEffect", draw_probe::PROBE_BLEND, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, alpha ? sw : 0, sh, dw, dh);
    frame->DrawSpellEffect(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hflip, alpha);
}

void CSprite::DrawAdvObjWithFlagScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
    u16 outcolor) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlagScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor);
}

void CSprite::DrawAdvObjShadowScaled50(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawAdvObjShadowScaled50", draw_probe::PROBE_MAP_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawAdvObjShadowScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p);
}

void CSprite::DrawTileScaled50(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
    TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
    bool hFlipped, bool vFlipped) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawTileScaled50(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hFlipped, vFlipped);
}

void CSprite::DrawAdvObjWithFlagScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
    u16 outcolor) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawAdvObjWithFlagScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, outcolor);
}

void CSprite::DrawAdvObjShadowScaled25(i32 framenum, i32 sx, i32 sy, i32 sw,
    i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    const draw_probe::SeeThrough watched(
        "DrawAdvObjShadowScaled25", draw_probe::PROBE_MAP_SHADOW, this, dx - sx, dy - sy,
        dst, dpitch, dx, dy, sw, sh, dw, dh);
    frame->DrawAdvObjShadowScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p);
}

void CSprite::DrawTileScaled25(i32 framenum, i32 sx, i32 sy, i32 sw, i32 sh,
    TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
    bool hFlipped, bool vFlipped) const
{
    CSpriteFrame* frame = GetFrame(FIRST_SEQUENCE, framenum);
    if (!frame)
        return;
    frame->DrawTileScaled25(
        sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, *p, hFlipped, vFlipped);
}

i32 CSprite::GetSpriteType(const char* name)
{
    if (!compareIgnoringCase(name, "sprite"))
        return RType_sprite;
    if (!compareIgnoringCase(name, "creature"))
        return RType_creature;
    if (!compareIgnoringCase(name, "advobj"))
        return RType_advobj;
    if (!compareIgnoringCase(name, "hero"))
        return RType_hero;
    if (!compareIgnoringCase(name, "tileset"))
        return RType_tileset;
    if (!compareIgnoringCase(name, "pointer"))
        return RType_pointer;
    if (!compareIgnoringCase(name, "interface"))
        return RType_interface;
    if (!compareIgnoringCase(name, "combathero"))
        return RType_combat_hero;
    return RType_invalid;
}

const char* CSprite::GetSpriteTypeName(const i32 type)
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
i32 CSprite::GetNumSeqs(i32 type)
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
i32 CSprite::GetSequenceID(i32 type, const char* name)
{
    switch (type) {
    case RType_creature:
        if (!compareIgnoringCase(name, "cs_walk")) return cs_walk;
        if (!compareIgnoringCase(name, "cs_fidget")) return cs_fidget;
        if (!compareIgnoringCase(name, "cs_wait")) return cs_wait;
        if (!compareIgnoringCase(name, "cs_wince")) return cs_wince;
        if (!compareIgnoringCase(name, "cs_defend")) return cs_defend;
        if (!compareIgnoringCase(name, "cs_death")) return cs_death;
        if (!compareIgnoringCase(name, "cs_specdeath")) return cs_specdeath;
        if (!compareIgnoringCase(name, "cs_turn_rf")) return cs_turn_rf;
        if (!compareIgnoringCase(name, "cs_turn_fr")) return cs_turn_fr;
        if (!compareIgnoringCase(name, "cs_turn_lf")) return cs_turn_lf;
        if (!compareIgnoringCase(name, "cs_turn_fl")) return cs_turn_fl;
        if (!compareIgnoringCase(name, "cs_attack_ur")) return cs_attack_ur;
        if (!compareIgnoringCase(name, "cs_attack_r")) return cs_attack_r;
        if (!compareIgnoringCase(name, "cs_attack_dr")) return cs_attack_dr;
        if (!compareIgnoringCase(name, "cs_range_ur")) return cs_range_ur;
        if (!compareIgnoringCase(name, "cs_range_r")) return cs_range_r;
        if (!compareIgnoringCase(name, "cs_range_dr")) return cs_range_dr;
        if (!compareIgnoringCase(name, "cs_special_ur")) return cs_special_ur;
        if (!compareIgnoringCase(name, "cs_special_r")) return cs_special_r;
        if (!compareIgnoringCase(name, "cs_special_dr")) return cs_special_dr;
        if (!compareIgnoringCase(name, "cs_prewalk")) return cs_prewalk;
        if (!compareIgnoringCase(name, "cs_postwalk")) return cs_postwalk;
        break;
    case RType_hero:
        if (!compareIgnoringCase(name, "hs_stand_n")) return hs_stand_n;
        if (!compareIgnoringCase(name, "hs_stand_ne")) return hs_stand_ne;
        if (!compareIgnoringCase(name, "hs_stand_e")) return hs_stand_e;
        if (!compareIgnoringCase(name, "hs_stand_se")) return hs_stand_se;
        if (!compareIgnoringCase(name, "hs_stand_s")) return hs_stand_s;
        if (!compareIgnoringCase(name, "hs_walk_n")) return hs_walk_n;
        if (!compareIgnoringCase(name, "hs_walk_ne")) return hs_walk_ne;
        if (!compareIgnoringCase(name, "hs_walk_e")) return hs_walk_e;
        if (!compareIgnoringCase(name, "hs_walk_se")) return hs_walk_se;
        if (!compareIgnoringCase(name, "hs_walk_s")) return hs_walk_s;
        if (!compareIgnoringCase(name, "hs_turn_n_ne")) return hs_turn_n_ne;
        if (!compareIgnoringCase(name, "hs_turn_ne_n")) return hs_turn_ne_n;
        if (!compareIgnoringCase(name, "hs_turn_ne_e")) return hs_turn_ne_e;
        if (!compareIgnoringCase(name, "hs_turn_e_ne")) return hs_turn_e_ne;
        if (!compareIgnoringCase(name, "hs_turn_e_se")) return hs_turn_e_se;
        if (!compareIgnoringCase(name, "hs_turn_se_e")) return hs_turn_se_e;
        if (!compareIgnoringCase(name, "hs_turn_se_s")) return hs_turn_se_s;
        if (!compareIgnoringCase(name, "hs_turn_s_se")) return hs_turn_s_se;
        break;
    case RType_combat_hero:
        if (!compareIgnoringCase(name, "chs_stand")) return chs_stand;
        if (!compareIgnoringCase(name, "chs_fidget")) return chs_fidget;
        if (!compareIgnoringCase(name, "chs_defeat")) return chs_defeat;
        if (!compareIgnoringCase(name, "chs_victory")) return chs_victory;
        if (!compareIgnoringCase(name, "chs_cast")) return chs_cast;
        break;
    case RType_sprite:
    case RType_advobj:
    case RType_tileset:
    case RType_pointer:
    case RType_interface:
        if (!compareIgnoringCase(name, "default")) return 0;
        break;
    case RType_spritedef:
    case RType_spriteframe:
    case RType_advmask:
        return -1;
    }
    return -1;
}

const char* CSprite::GetSequenceName(i32 type, i32 num)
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
