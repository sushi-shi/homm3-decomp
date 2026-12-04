#ifndef HOMM3_DRAWING_H
#define HOMM3_DRAWING_H

#include "cmbtmgr.h"

// Dreamcast CodeView's combatManager draw-pass constants (DP_*, an
// anonymous enum of combatManager there): DrawFrame's passes DP_MIN ..
// DP_MAX (walls, corpses and obstacles first) and each army's
// iDrawPriority by animation, walking up 3 .. walking down 7. DrawOccupant
// draws every occupant for DP_ALL and skips the moat redraw for a stack
// walking down. The war-machine hexes and the fidget time below belong to
// the same Dreamcast enum. Declared at namespace scope here: as
// combatManager members, or added to cmbtmgr.h's ECombatGrid beside the
// other *_GRIDINDEX names, they move combatManager::GetCommand in
// command.obj from 100% to 99.95% (measured).
enum {
    DP_MIN = 0,
    DP_WALLS = 0,
    DP_DEAD_ARMIES = 1,
    DP_OBSTACLES = 2,
    DP_WALKING_UP = 3,
    DP_NORMAL = 4,
    DP_WINCING = 5,
    DP_ATTACKING = 6,
    DP_WALKING_DOWN = 7,
    DP_MAX = 7,
    DP_ALL = 8,
    // The same Dreamcast enum's war-machine hexes (the catapult stands at
    // 119, attacker only; ballista, first-aid tent and ammo cart left and
    // right) and the idle time before a combat hero fidgets.
    LEFT_AMMOCART_GRIDINDEX = 18,
    RIGHT_AMMOCART_GRIDINDEX = 32,
    LEFT_BALLISTA_GRIDINDEX = 51,
    RIGHT_BALLISTA_GRIDINDEX = 67,
    LEFT_CATAPULT_GRIDINDEX = 119,
    RIGHT_CATAPULT_GRIDINDEX = 135,
    LEFT_FIRSTAID_GRIDINDEX = 153,
    RIGHT_FIRSTAID_GRIDINDEX = 169,
    COMBAT_HERO_FIDGET_TIME = 4500
};

enum ECombatWallDrawingConstants {
    COMBAT_WALL_HEX_WIDTH = 44,
    COMBAT_ARCHER_DEFENDING_SIDE = 1,
    COMBAT_ARCHER_ACTIVE_SEQUENCE = 2,
    COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE = 1
};

// Retail's battlefield indexing: eleven rows of seventeen cells, with the
// first and last column reserved as off-grid borders.
enum ECombatGridDimensions {
    // The same geometry cmbtmgr.h's ECombatGrid names.
    COMBAT_GRID_COLUMN_COUNT = COMBAT_GRID_ROW_STRIDE,
    COMBAT_GRID_ROW_COUNT = COMBAT_GRID_CELLS / COMBAT_GRID_ROW_STRIDE,
    COMBAT_GRID_RIGHT_BORDER_COLUMN = COMBAT_GRID_LAST_COLUMN,
    COMBAT_GRID_HEX_COUNT = COMBAT_GRID_CELLS
};

#endif  /* HOMM3_DRAWING_H */
