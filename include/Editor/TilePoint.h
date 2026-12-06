// TilePoint.h - the neighbours of a map tile. The game and the map editor
// each define this pair.
#ifndef HOMM3_TILEPOINT_H
#define HOMM3_TILEPOINT_H

#include "Point.h"

// The eight neighbour directions, clockwise from north. The enumerator names
// are descriptive.
enum ETileDirection {
    TILE_DIR_NORTH = 0,
    TILE_DIR_NORTHEAST = 1,
    TILE_DIR_EAST = 2,
    TILE_DIR_SOUTHEAST = 3,
    TILE_DIR_SOUTH = 4,
    TILE_DIR_SOUTHWEST = 5,
    TILE_DIR_WEST = 6,
    TILE_DIR_NORTHWEST = 7,
    TILE_DIR_COUNT = 8
};

// The eight neighbour offsets, clockwise from north (0, -1).
extern const TPoint<int> akAdjOffset[TILE_DIR_COUNT];

// Clears abDir[i] for each neighbour akAdjOffset[i] that falls off a
// width x height map at (x, y). Each image uses its ordinary calling
// convention.
void computeAdjacentDirs(unsigned int width, unsigned int height,
                         unsigned int x, unsigned int y,
                         bool (&abDir)[TILE_DIR_COUNT]);

#endif
