#ifndef HOMM3_SPELLDEFS_H
#define HOMM3_SPELLDEFS_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "armygrp.h"

inline bool IsMindSpell(i32 spell)
{
    return (akSpellTraits[spell].m_flags & SPELL_FLAG_MIND) != 0;
}

bool InitializeSpellTraitsTable();
// Take the names of the selected language; keep the numbers.
void RefreshSpellTraitsText();

// The low nibble of the flags controls placement. Bit 8 enables alpha
// blending.
struct TSpellEffectTraits {
public:
    utf8::View m_name;  // the .def sprite
    u32 m_flags;
};
extern const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects];

#endif
