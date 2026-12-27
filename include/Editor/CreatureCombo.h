// Shared creature-combo ordering and insertion for editor dialogs.
#ifndef HOMM3_EDITOR_CREATURECOMBO_H
#define HOMM3_EDITOR_CREATURECOMBO_H

#include "armygrp.h"

namespace dialogs {
class Combo;
}

// The creature lists' order: by town (the neutrals last), then level, then
// id. The original had this function twice.
bool compareCreatureType(TCreatureType lhs, TCreatureType rhs);

void insertCreature(dialogs::Combo& combo, TCreatureType creature);

#endif
