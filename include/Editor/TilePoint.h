#ifndef HOMM3_TILEPOINT_H
#define HOMM3_TILEPOINT_H

#include "fixed_ints.h"
#include "Point.h"

// The game and editor index the same eight neighbors clockwise from
// north.
enum ETileDirection {
    TILE_DIR_NORTH = 0,
    TILE_DIR_NORTHEAST = 1,
    TILE_DIR_EAST = 2,
    TILE_DIR_SOUTHEAST = 3,
    TILE_DIR_SOUTH = 4,
    TILE_DIR_SOUTHWEST = 5,
    TILE_DIR_WEST = 6,
    TILE_DIR_NORTHWEST = 7,
    kNumDirs = 8
};

// Terrain and line tiles can be mirrored independently on each axis.
const u32 TILE_REFLECTION_COUNT = 4;

// Wrap a turn around the eight neighbours. A turn is clockwise in both
// the tile painter (north first) and the map generator (east first).
const i32 TILE_DIRECTION_MASK = kNumDirs - 1;

extern const TPoint<i32> akAdjOffset[kNumDirs];

// Clear each direction that would lead off the edge of the map.
void computeAdjacentDirs(u32 width, u32 height,
                         u32 x, u32 y,
                         bool (&abDir)[kNumDirs]);

#endif
