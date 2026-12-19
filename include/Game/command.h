#ifndef HOMM3_COMMAND_H
#define HOMM3_COMMAND_H

#include "va.h"

// Eagle Eye and captured artifacts share the eight-picture dialog.
// Eagle Eye inserts " and " before the final spell on each page.
enum EVictoryDialog {
    VICTORY_DIALOG_PAGE_SIZE = 8
};

// The losing side forfeits the Grail. If neither side wins, both
// heroes lose it.
enum ELosingSide {
    LOSING_SIDE_ATTACKER = 0,
    LOSING_SIDE_DEFENDER = 1,
    LOSING_SIDE_BOTH = 2
};

// Network position of the player controlling each side.
extern int iCombatControlNetPos[2];

#endif  /* HOMM3_COMMAND_H */
