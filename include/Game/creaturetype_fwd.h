#ifndef HOMM3_CREATURETYPE_FWD_H
#define HOMM3_CREATURETYPE_FWD_H

#include "armygrp.h"

const int g_creatureTypeLast = 0x96;

bool IsBaseCreature(TCreatureType monType);
bool IsSiegeWeapon(TCreatureType creature);
TCreatureType UpgradedCreatureType(TCreatureType type);
TCreatureType downgradedCreatureType(TCreatureType type);

#endif
