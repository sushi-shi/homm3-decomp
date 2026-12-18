#ifndef HOMM3_CREATURETYPE_H
#define HOMM3_CREATURETYPE_H

#include "va.h"

#include <assert.h>

#include "armygrp.h"
#include "creaturetype_fwd.h"
#include "town.h"

// The creature generators' 80 creature types; creaturetype.cpp defines it
// (advmgr_objects.h declares it too, for rmg, which does not include this).
extern const TCreatureType gCreatureGenerator1Types[];

// Complete Mac expands this four-valued town classifier in armyGroup's
// morale/luck getters and descriptions and army::SetMorale/SetLuck. Examples:
// 0x58c24..58c68, 0x59fa0..59fe4, 0x49c60..49ca4. Cross-TU Windows
// expansions support a shared header body. The inline qualifier is inferred:
// CodeWarrior retains the ordinary definition but expands the inline spelling
// at the native sites; VC6 emits the same callers for both. Name is inferred.
// Creature callers preserve the canonical game::get_creature_alignment lookup before it.
enum {
    moralAlignmentNone = 0,
    moralAlignmentGood = 1,
    moralAlignmentNeutral = 2,
    moralAlignmentEvil = 3
};

inline int classifyTownAlignment(int townType)
{
    switch (townType) {
    case eTownCastle:
    case eTownRampart:
    case eTownTower:
        return moralAlignmentGood;
    case eTownInferno:
    case eTownNecropolis:
    case eTownDungeon:
        return moralAlignmentEvil;
    case eTownStronghold:
    case eTownFortress:
    case eTownConflux:
        return moralAlignmentNeutral;
    default:
        return moralAlignmentNone;
    }
}

// Complete retains the army.obj copy;
// events.cpp also inlines it at monsters_flee/join/sell_out with a literal
// count. DC 299..307 keeps the else arm (row 303 is its own jump). Loki's
// range assert (DC leaves 297..298 unrecorded) is not ported
// (docs/vc6/inliner.md).
VA(0x00440100, 0x3E)  // two-register /Gr ABI + trait lookup
DC_ADDRESS(0x01ef94, 0x5c)
DC_LOC(296, 12)
inline const char* GetArmyName(int type, int count)
{
    if (type < 0 || type > g_creatureTypeLast) {
        return DATA_COMPGEN(0x00691210, emptyCreatureName, "");
    } else {
        return count == 1 ? akCreatureTypeTraits[type].m_name
                          : akCreatureTypeTraits[type].m_plural_name;
    }
}

// Windows CombatMonsterEvent retains four equality arms for this predicate.
// Keep its canonical membership expression: the unsigned-range spelling
// loses the retail expansions in army alignment, morale, luck and terrain.
// Mac can lower equivalent membership tests differently; it is a reference.
#define isBaseElemental(type) \
    ((type) == eCreatureAirElemental \
        || (type) == eCreatureEarthElemental \
        || (type) == eCreatureFireElemental \
        || (type) == eCreatureWaterElemental)

// Dead in retail (never called; unconfirmed in Complete): the first half
// of a dwelling row lists base creatures. Out-of-range slots return zero.
//
// Dreamcast 0x718dc, Loki 0x813a104 and Android 0xf5efc use a seven-entry
// row. Loki's assertions at CreatureType.cpp lines 201 and 202 supply
// the parameter names and the upper bound. These builds define the
// function in CreatureType.cpp. The header placement here is inferred.
// SoD 3.1 has no standalone copy. Its popup reads the fourteen-entry
// table directly, as in Complete. See docs/reference/removed-helpers.md.
DC_ADDRESS(0x0718dc, 0x20)
DC_LOC(202, 6)  // creaturetype.cpp
inline TCreatureType GetBaseCreature(TTownType townType, int baseCreatureNbr)
{
    assert(townType != eTownNeutral);
    assert(baseCreatureNbr >= 0 && baseCreatureNbr < kNumCreatureTypesPerTown);
    return baseCreatureNbr < 0 || baseCreatureNbr >= kNumCreatureTypesPerTown
        ? TCreatureType(0) : gDwellingType[townType][baseCreatureNbr];
}

// The crtraits.txt loader (creaturetype.cpp).
bool InitializeCreatureTypeTraitsTable();

#endif  /* HOMM3_CREATURETYPE_H */
