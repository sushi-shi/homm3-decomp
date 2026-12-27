// Shared creature-combo ordering and insertion for editor dialogs.
#ifndef HOMM3_EDITOR_CREATURECOMBO_H
#define HOMM3_EDITOR_CREATURECOMBO_H

#include "armygrp.h"

namespace dialogs {
class Combo;
}

// The creature lists' order: by town (the neutrals last), then level, then
// id. The army and creature-stack dialogs sort with compareCreatureType,
// the victory-condition and reward creature lists with isCreatureBefore,
// an identical copy.
bool compareCreatureType(TCreatureType lhs, TCreatureType rhs);

bool isCreatureBefore(TCreatureType lhs, TCreatureType rhs);
void insertCreature(dialogs::Combo& combo, TCreatureType creature);

#endif
