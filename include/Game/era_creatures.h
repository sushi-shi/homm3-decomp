#ifndef HOMM3_ERA_CREATURES_H
#define HOMM3_ERA_CREATURES_H

#include "armygrp.h"

namespace Era {
struct CreatureCombat;
const CreatureCombat& combatTraits(int id);

inline bool isDevil(int id)
{
    return id == eCreatureDevil || id == eCreatureArchDevil || id == eCreatureHellBaron;
}

inline bool deathCloud(int id)
{
    return id == eCreatureLich || id == eCreaturePowerLich || id == eCreatureDracolich;
}

inline bool sharpshooter(int id)
{
    return id == eCreatureSharpshooter || id == eCreatureArcticSharpshooter
        || id == eCreatureLavaSharpshooter;
}

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
inline bool unitAvailable(int id)
{
    return id >= 0 && (id < kNumCreatureTypes ||
        (id >= eCreatureSupremeArchangel && id < kNumCreatureAndSiegeWeaponTypes &&
         akCreatureTypeTraits[id].m_name != NULL && akCreatureTypeTraits[id].hitPoints > 0));
}

inline bool commanderUnit(int id)
{
    return id >= eCreatureCommanderAttacker && id < eCreatureCommanderDefender + kNumTownTypes;
}

// WOG_CheckIfMonsterIsValid: not a war machine, commander or emissary.
inline bool ordinaryUnit(int id)
{
    return unitAvailable(id) && !(id >= 160 && id <= 163) && !(id >= 174 && id <= 191);
}
}
namespace Era {
// The upgrades of the definitions, before the rules add theirs.
void configureUpgrades();
// The creature can become another one everywhere.
void trainInto(int unit, int next);
// Only a Hill Fort offers it. False if there is an upgrade already.
bool retrain(int unit, int next, bool free);
}
#endif
