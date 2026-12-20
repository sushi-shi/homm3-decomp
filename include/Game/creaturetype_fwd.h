#ifndef HOMM3_CREATURETYPE_FWD_H
#define HOMM3_CREATURETYPE_FWD_H

#include "armygrp.h"

bool IsBaseCreature(TCreatureType monType);
bool IsSiegeWeapon(TCreatureType creature);
TCreatureType UpgradedCreatureType(TCreatureType type);
TCreatureType get_base_creature(TCreatureType type);

#endif
