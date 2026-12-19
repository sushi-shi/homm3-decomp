#ifndef HOMM3_SPELLDEFS_H
#define HOMM3_SPELLDEFS_H

#include "va.h"

#include <vector>

#include "armygrp.h"

// Dreamcast SpellDefs.h defines the test used by get_spell_work_chance.
DC_ADDRESS(0x04fd34, 0x20)
DC_LOC(345, 2)
inline bool IsMindSpell(int spell)
{
    return (akSpellTraits[spell].m_flags & SPELL_FLAG_MIND) != 0;
}

bool InitializeSpellTraitsTable();

// Each effect pairs its sprite with an Immersion effect. The low nibble
// of the flags controls placement. Bit 8 enables alpha blending.
//
// Evidence: LoadSpellEffect at 0x5a92f0 reads the sprite at +0. PowEffect at
// 0x468990 reads the force feedback effect name at +4. The extra name
// moves the flags from +4 in Dreamcast type 0x54bf to +8 in Windows.
struct TSpellEffectTraits {
public:
    const char* m_name;  // +0x0, the .def sprite
    const char* m_immName;  // +0x4, the Immersion effect
    unsigned int m_flags;  // +0x8
};
SIZE(TSpellEffectTraits, 0xc);
extern const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects];

#endif  /* HOMM3_SPELLDEFS_H */
