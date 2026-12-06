#ifndef HOMM3_CREATURETYPE_H
#define HOMM3_CREATURETYPE_H

#include <assert.h>

#include "armygrp.h"
#include "creaturetype_fwd.h"
#include "town.h"

// The creature generators' 80 creature types; creaturetype.cpp defines it
// (advmgr_objects.h declares it too, for rmg, which does not include this).
extern const TCreatureType gCreatureGenerator1Types[];

enum {
    moralAlignmentNone = 0,
    moralAlignmentGood = 1,
    moralAlignmentNeutral = 2,
    moralAlignmentEvil = 3
};

inline int classifyTownAlignment(int townType)
{
    switch (townType) {
    case TOWN_CASTLE:
    case TOWN_RAMPART:
    case TOWN_TOWER:
        return moralAlignmentGood;
    case TOWN_INFERNO:
    case TOWN_NECROPOLIS:
    case TOWN_DUNGEON:
        return moralAlignmentEvil;
    case TOWN_STRONGHOLD:
    case TOWN_FORTRESS:
    case TOWN_CONFLUX:
        return moralAlignmentNeutral;
    default:
        return moralAlignmentNone;
    }
}

inline const char* GetArmyName(int type, int count)
{
    if (type < 0 || type > g_creatureTypeLast) {
        return "";
    } else {
        return count == 1 ? akCreatureTypeTraits[type].m_name
                          : akCreatureTypeTraits[type].m_plural_name;
    }
}

#define isBaseElemental(type) \
    ((type) == eCreatureAirElemental \
        || (type) == eCreatureEarthElemental \
        || (type) == eCreatureFireElemental \
        || (type) == eCreatureWaterElemental)

inline TCreatureType GetBaseCreature(TTownType townType, int baseCreatureNbr)
{
    assert(townType != eTownNeutral);
    assert(baseCreatureNbr >= 0 && baseCreatureNbr < TOWN_DWELLING_COUNT);
    return gDwellingType[townType][baseCreatureNbr];
}

// The crtraits.txt loader (creaturetype.cpp).
bool InitializeCreatureTypeTraitsTable();

#endif
