// Shared creature-combo ordering and insertion for editor dialogs.
#ifndef HOMM3_EDITOR_CREATURECOMBO_H
#define HOMM3_EDITOR_CREATURECOMBO_H

#include "armygrp.h"

class CComboBox;

// The creature lists' order: by town (the neutrals last), then level, then
// id.
bool compareCreatureType(TCreatureType lhs, TCreatureType rhs);

bool isCreatureBefore(TCreatureType lhs, TCreatureType rhs);
void insertCreature(CComboBox& combo, TCreatureType creature);

#endif
