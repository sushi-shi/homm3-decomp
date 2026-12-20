#ifndef HOMM3_SPELLEFFECT_FLAGS_H
#define HOMM3_SPELLEFFECT_FLAGS_H

// Army effects line up with the stack's feet, center, head or flank.
// An effect on a hex can also line up with the corner of the cell.
//
// Evidence: army::DrawToBuffer at 0x43e140 and the hex target switch at
// 0x496a10 (Dreamcast 0x8703c).
enum TSpellEffectPlacement {
    SPELL_EFFECT_PLACE_BOTTOM = 0x0,
    SPELL_EFFECT_PLACE_CENTERED = 0x1,
    SPELL_EFFECT_PLACE_ABOVE = 0x2,
    SPELL_EFFECT_PLACE_FLANK = 0x3,
    SPELL_EFFECT_PLACE_HEX = 0x4,
    SPELL_EFFECT_PLACE_MANUAL = 0xf
};

enum ESpellEffectFlags {
    SPELL_EFFECT_PLACEMENT_MASK = 0xf,
    SPELL_EFFECT_ALPHA_BLEND = 0x100
};

#endif
