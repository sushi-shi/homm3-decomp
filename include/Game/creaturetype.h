#ifndef HOMM3_CREATURETYPE_H
#define HOMM3_CREATURETYPE_H

#include <assert.h>

#include "fixed_ints.h"
#include "armygrp.h"
#include "creaturetype_fwd.h"
#include "town.h"

// The subtype of a single-creature dwelling indexes this table.
extern TCreatureType gCreatureGenerator1Types[];

// Morale and luck use the alignment of the creature's town. Creatures
// without a town belong to none of the three groups.
enum {
    moralAlignmentNone = 0,
    moralAlignmentGood = 1,
    moralAlignmentNeutral = 2,
    moralAlignmentEvil = 3
};

inline i32 classifyTownAlignment(TTownType townType)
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
inline const char* GetArmyName(TCreatureType type, i32 count = CREATURE_NAME_PLURAL)
{
    // Only installed rows extend the catalogue. Keep the retail check
    // at its original boundary even when the storage is larger.
    const bool added = type >= kNumCreatureAndSiegeWeaponTypes && type < kMaxCreatureRows &&
                       akCreatureTypeTraits[type].m_name != 0;
#if HOMM3_FIX_BUGS
    if (type < 0 || (type >= kNumCreatureAndSiegeWeaponTypes && !added))
        return "";
#else
    assert(type >= 0 && (type < kNumCreatureAndSiegeWeaponTypes || added));
    // Retail bug: The release check accepts the table size as an index.
    if (type < 0 || (type > kNumCreatureAndSiegeWeaponTypes && !added))
        return "";
#endif
    return count == CREATURE_NAME_SINGULAR
        ? akCreatureTypeTraits[type].m_name
        : akCreatureTypeTraits[type].m_plural_name;
}

// The four elemental upgrades have their own creature types.
#define isBaseElemental(type) \
    ((type) == eCreatureAirElemental \
        || (type) == eCreatureEarthElemental \
        || (type) == eCreatureFireElemental \
        || (type) == eCreatureWaterElemental)

// Never called. The first half
// of a dwelling row lists base creatures. Out-of-range slots return zero.
inline TCreatureType GetBaseCreature(TTownType townType, i32 baseCreatureNbr)
{
    assert(townType != eTownNeutral);
    assert(baseCreatureNbr >= 0 && baseCreatureNbr < kNumCreatureTypesPerTown);
    return baseCreatureNbr < 0 || baseCreatureNbr >= kNumCreatureTypesPerTown
        ? TCreatureType(0) : gDwellingType[townType][baseCreatureNbr];
}

bool InitializeCreatureTypeTraitsTable();

#endif
