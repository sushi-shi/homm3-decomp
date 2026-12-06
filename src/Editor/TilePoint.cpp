// TilePoint.cpp - the neighbour offsets and the map edge test.
#include <assert.h>
#include <algorithm>

#include "TilePoint.h"

const TPoint<int> akAdjOffset[TILE_DIR_COUNT] = {
    TPoint<int>(0, -1),
    TPoint<int>(1, -1),
    TPoint<int>(1, 0),
    TPoint<int>(1, 1),
    TPoint<int>(0, 1),
    TPoint<int>(-1, 1),
    TPoint<int>(-1, 0),
    TPoint<int>(-1, -1),
};

void computeAdjacentDirs(unsigned int width, unsigned int height,
                         unsigned int x, unsigned int y, bool (&abDir)[TILE_DIR_COUNT])
{
    assert(width > 0);
    assert(height > 0);
    assert(x >= 0 && x < width);
    assert(y >= 0 && y < height);
    assert(abDir != NULL);

    std::fill(abDir, abDir + TILE_DIR_COUNT, true);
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
