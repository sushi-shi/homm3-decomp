#ifndef HOMM3_SPELLDEFS_H
#define HOMM3_SPELLDEFS_H

#include "va.h"

#include <vector>

#include "armygrp.h"

// Dreamcast SpellDefs.h:345..346: original IsMindSpell.
// Its header definition and get_spell_work_chance line 505 establish the
// canonical accessor boundary; inlined in the caller.
DC_ADDRESS(0x04fd34, 0x20)
DC_LOC(345, 2)
inline bool IsMindSpell(int spell)
{
    return (akSpellTraits[spell].m_flags & SPELL_FLAG_MIND) != 0;
}

// The TSpellTraits::m_flags bit names (ESpellTraitFlags)
// and SpellTargetsASingleArmy (spelldefs.cpp) are declared in armygrp.h,
// beside the akSpellTraits view their AI and combat callers already include.
bool InitializeSpellTraitsTable();

// Mutable implementation storage filled from sptraits.txt. The public
// akSpellTraits pointer/reference cell is at 0x687f58; retail writes this
// adjacent 81*136-byte backing array directly. Name is provisional because
// only the public DC array name survives.
extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

// The first sptraits.txt column of each group after the mana costs, as
// InitializeSpellTraits's asserts check them.
enum ESpellTraitsColumn {
    SPELL_TRAITS_COLUMN_POWER_FACTOR = 11,
    SPELL_TRAITS_COLUMN_MASTERY_BONUS = 12,
    SPELL_TRAITS_COLUMN_TOWN_CHANCE = 16,
    SPELL_TRAITS_COLUMN_AI_VALUE = 25,
    SPELL_TRAITS_COLUMN_DESCRIPTION = 29
};

// The spell-effect table spelldefs.cpp defines behind akSpellTraits; the
// combat code reads it through cmbtmgr.h, which includes this header.
// One spell-effect row, at .rdata 0x641e08 with a TWELVE-byte stride.
// Two retail bodies fix the layout between them and neither needs the
// other: LoadSpellEffect (0x5a92f0) forms `[12*effect + 0x641e08]` and
// hands +0 to ResourceManager::GetSprite, so +0 is a .def sprite name;
// PowEffect (0x468990) forms the same row and hands +4 to the
// Immersion helper at 0x4b69f0, so +4 is a force-feedback effect name.
// The remaining dword is unread by anything decoded here and stays a
// pad. The Dreamcast record is EIGHT bytes (m_name at 0), so the +4 Immersion slot is a
// retail insertion and its name is a bootstrap invention.
struct TSpellEffectTraits {
public:
    const char* m_name;  // +0x0, the .def sprite
    const char* m_immName;  // +0x4, the Immersion effect
    // +0x8: army::DrawToBuffer (0x43e140)
    // reads it as the pow overlay's placement word - bits 0..3 select
    // a TSpellEffectPlacement anchor mode over the stack and bit 8 is
    // the draw-alpha flag it hands to DrawSpellEffect.
    unsigned int m_flags;  // +0x8
};
SIZE(TSpellEffectTraits, 0xc);
extern const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects];

#endif  /* HOMM3_SPELLDEFS_H */
