// The neighbour offsets and the map edge test. The directions run
// clockwise from north; x grows to the east and y to the south.
//
//     7  0  1
//     6  .  2
//     5  4  3
#include <assert.h>
#include <algorithm>

#include "TilePoint.h"

const TPoint<i32> akAdjOffset[kNumDirs] = {
    TPoint<i32>(0, -1),
    TPoint<i32>(1, -1),
    TPoint<i32>(1, 0),
    TPoint<i32>(1, 1),
    TPoint<i32>(0, 1),
    TPoint<i32>(-1, 1),
    TPoint<i32>(-1, 0),
    TPoint<i32>(-1, -1),
};

// The neighbours a cell has: those that are on the map.
void computeAdjacentDirs(u32 width, u32 height,
                         u32 x, u32 y, bool (&abDir)[kNumDirs])
{
    assert(width > 0);
    assert(height > 0);
    assert(x >= 0 && x < width);
    assert(y >= 0 && y < height);
    assert(abDir != NULL);

    std::fill(abDir, abDir + kNumDirs, true);
    if (y == 0)
        abDir[TILE_DIR_NORTH] = abDir[TILE_DIR_NORTHWEST] =
            abDir[TILE_DIR_NORTHEAST] = false;
    else if (y == height - 1)
        abDir[TILE_DIR_SOUTH] = abDir[TILE_DIR_SOUTHWEST] =
            abDir[TILE_DIR_SOUTHEAST] = false;
    if (x == 0)
        abDir[TILE_DIR_WEST] = abDir[TILE_DIR_NORTHWEST] =
            abDir[TILE_DIR_SOUTHWEST] = false;
    else if (x == width - 1)
        abDir[TILE_DIR_EAST] = abDir[TILE_DIR_NORTHEAST] =
            abDir[TILE_DIR_SOUTHEAST] = false;
}
