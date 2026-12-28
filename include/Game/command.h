#ifndef HOMM3_COMMAND_H
#define HOMM3_COMMAND_H

#include "fixed_ints.h"
#include "cmbtmgr.h"

// The losing side forfeits the Grail. If neither side wins, both
// heroes lose it.
enum ELosingSide {
    LOSING_SIDE_BOTH = 1 - COMBAT_WINNER_NONE
};

// Network position of the player controlling each side.
extern i32 iCombatControlNetPos[combatManager::NUM_SIDES];

#endif
