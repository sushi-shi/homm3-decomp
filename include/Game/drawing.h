#ifndef HOMM3_DRAWING_H
#define HOMM3_DRAWING_H

#include "cmbtmgr.h"

// The two outside columns are included in cell indices. The visible
// grid begins in column one and alternate rows start half a hex later.
// Each row overlaps the previous row by the tips of the hexes.
//
//              first hex             last hex
//   odd    58 +---------+ ... +---------+ 718
//   even        80 +---------+ ... +---------+ 740
//
// The saved rectangle spans both rows from 58 through 740, including
// the rightmost pixel of the last visible hex.
enum ECombatDrawingConstants {
    COMBAT_GRID_LEFT = 58,
    COMBAT_GRID_TOP = 86,
    COMBAT_HEX_WIDTH = 44,
    COMBAT_HEX_HEIGHT = 52,
    COMBAT_HEX_ROW_STEP = 42,
    COMBAT_HEX_OVERLAP = COMBAT_HEX_HEIGHT - COMBAT_HEX_ROW_STEP,
    COMBAT_GRID_FULL_WIDTH = COMBAT_GRID_ROW_STRIDE * COMBAT_HEX_WIDTH,
    COMBAT_GRID_VISIBLE_WIDTH = (COMBAT_GRID_ROW_STRIDE - 2) * COMBAT_HEX_WIDTH
                              + COMBAT_HEX_WIDTH / 2 + 1,
    COMBAT_MOUSE_HEX_COUNT = 19,
    COMBAT_GRID_HEIGHT = COMBAT_GRID_ROW_COUNT * COMBAT_HEX_ROW_STEP + COMBAT_HEX_OVERLAP
};

// Spell effects use the same origins to place each hero's cast point.
// The defender's sprite is mirrored but its flag faces the same way.
enum ECombatHeroPosition {
    COMBAT_ATTACKER_HERO_X = -43,
    COMBAT_DEFENDER_HERO_X = 693,
    COMBAT_HERO_Y = -19,
    COMBAT_ATTACKER_FLAG_X = 29,
    COMBAT_DEFENDER_FLAG_X = 755,
    COMBAT_FLAG_Y = 20
};

#endif  /* HOMM3_DRAWING_H */
