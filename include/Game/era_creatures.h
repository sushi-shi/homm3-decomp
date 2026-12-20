#ifndef HOMM3_ERA_CREATURES_H
#define HOMM3_ERA_CREATURES_H

#include "armygrp.h"

namespace Era {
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
}
#endif
