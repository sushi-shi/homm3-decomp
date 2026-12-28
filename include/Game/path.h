#ifndef HOMM3_PATH_H
#define HOMM3_PATH_H

#include "fixed_ints.h"

// Directions 0..5 follow the six neighbors clockwise. A two-hex creature
// also has attack positions directly above and below it. GetAdjacentCellIndex
// maps those positions to neighbors of the other hex according to facing.
enum ECombatDirection {
    COMBAT_DIRECTION_NONE = -1,
    COMBAT_DIRECTION_NORTHEAST = 0x0,
    COMBAT_DIRECTION_EAST = 0x1,
    COMBAT_DIRECTION_SOUTHEAST = 0x2,
    COMBAT_DIRECTION_SOUTHWEST = 0x3,
    COMBAT_DIRECTION_WEST = 0x4,
    COMBAT_DIRECTION_NORTHWEST = 0x5,
    COMBAT_DIRECTION_COUNT = 0x6,
    COMBAT_DIRECTION_WIDE_UPPER = 0x6,
    COMBAT_DIRECTION_WIDE_LOWER = 0x7,
    COMBAT_DIRECTION_WIDE_COUNT = 0x8
};

// One bit per neighboring attack position.
const i32 COMBAT_DIRECTION_MASK = (1 << COMBAT_DIRECTION_COUNT) - 1;
const i32 COMBAT_DIRECTION_WIDE_MASK = (1 << COMBAT_DIRECTION_WIDE_COUNT) - 1;

ECombatDirection OppositeDirection(ECombatDirection direction);
// Mirror Image searches outward from the original stack without a
// facing direction.
i32 GetAdjacentCellIndexNoArmy(i32 currIndex, ECombatDirection direction);

#endif
