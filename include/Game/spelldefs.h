#ifndef HOMM3_SPELLDEFS_H
#define HOMM3_SPELLDEFS_H

#include <vector>

#include "armygrp.h"

inline bool IsMindSpell(int spell)
{
    return (akSpellTraits[spell].m_flags & SPELL_FLAG_MIND) != 0;
}

// The TSpellTraits::m_flags bit names (ESpellTraitFlags)
// and SpellTargetsASingleArmy (spelldefs.cpp) are declared in armygrp.h,
// beside the akSpellTraits view their AI and combat callers already include.
bool InitializeSpellTraitsTable();

// Mutable implementation storage filled from sptraits.txt. The public
// akSpellTraits pointer/reference cell is.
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

#endif
