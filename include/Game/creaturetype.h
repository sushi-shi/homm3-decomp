#ifndef HOMM3_CREATURETYPE_H
#define HOMM3_CREATURETYPE_H

#include "va.h"

#include <assert.h>

#include "armygrp.h"
#include "creaturetype_fwd.h"
#include "town.h"

// The subtype of a single-creature dwelling indexes this table.
extern const TCreatureType gCreatureGenerator1Types[];

// Morale and luck use the alignment of the creature's town. Creatures
// without a town belong to none of the three groups.
//
// Complete Mac 0x58c24, 0x59fa0 and 0x49c60 expand the same test across
// army and armyGroup. CodeWarrior expands the inline definition there.
// Windows also shares it between translation units.
enum {
    moralAlignmentNone = 0,
    moralAlignmentGood = 1,
    moralAlignmentNeutral = 2,
    moralAlignmentEvil = 3
};

inline int classifyTownAlignment(TTownType townType)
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

// The default count selects the plural.
//
// Evidence: Loki CreatureType.h:294 at 0x8389444 records both the default and
// the assertion. Its following guard accepts type == 122. Complete
// 0x440104 makes the same inclusive comparison with 150.
VA(0x00440100, 0x3E)  // two-register /Gr ABI + trait lookup
DC_ADDRESS(0x01ef94, 0x5c)
DC_LOC(296, 12)
inline const char* GetArmyName(int type, int count = CREATURE_NAME_PLURAL)
{
    assert((type >= 0) && (type < kNumCreatureAndSiegeWeaponTypes));

    // Retail bug: The release check accepts the table size as an index.
    if (type < 0 || type > kNumCreatureAndSiegeWeaponTypes) {
        return DATA_COMPGEN(0x00691210, emptyCreatureName, "");
    } else {
        return count == CREATURE_NAME_SINGULAR
            ? akCreatureTypeTraits[type].m_name
            : akCreatureTypeTraits[type].m_plural_name;
    }
}

// The four elemental upgrades have their own creature types.
//
// Evidence: Windows CombatMonsterEvent compares all four values separately.
// A range check changes the expansions in morale, luck and terrain.
#define isBaseElemental(type) \
    ((type) == eCreatureAirElemental \
        || (type) == eCreatureEarthElemental \
        || (type) == eCreatureFireElemental \
        || (type) == eCreatureWaterElemental)

// Dead in retail (never called; unconfirmed in Complete): the first half
// of a dwelling row lists base creatures. Out-of-range slots return zero.
//
// Dreamcast 0x718dc, Loki 0x813a104 and Android 0xf5efc use seven slots.
// Loki CreatureType.cpp lines 201 and 202 supply the parameter names
// and bounds. SoD 3.1 and Complete read the fourteen-entry table
// directly in the popup. See docs/reference/removed-helpers.md.
DC_ADDRESS(0x0718dc, 0x20)
DC_LOC(202, 6)  // creaturetype.cpp
inline TCreatureType GetBaseCreature(TTownType townType, int baseCreatureNbr)
{
    assert(townType != eTownNeutral);
    assert(baseCreatureNbr >= 0 && baseCreatureNbr < kNumCreatureTypesPerTown);
    return baseCreatureNbr < 0 || baseCreatureNbr >= kNumCreatureTypesPerTown
        ? TCreatureType(0) : gDwellingType[townType][baseCreatureNbr];
}

bool InitializeCreatureTypeTraitsTable();

#endif  /* HOMM3_CREATURETYPE_H */
