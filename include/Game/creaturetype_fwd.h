// Non-inline creature-type queries shared by the game interfaces.
// Keep these separate from GetArmyName's inline definition: older consumers
// still have local name-selection functions with that spelling.
#ifndef HOMM3_CREATURETYPE_FWD_H
#define HOMM3_CREATURETYPE_FWD_H

#include "armygrp.h"

bool IsBaseCreature(TCreatureType monType);
bool IsSiegeWeapon(TCreatureType creature);
TCreatureType UpgradedCreatureType(TCreatureType type);
TCreatureType get_base_creature(TCreatureType type);

#endif  /* HOMM3_CREATURETYPE_FWD_H */
