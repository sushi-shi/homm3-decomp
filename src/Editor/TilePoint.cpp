// TilePoint.cpp - the neighbour offsets and the map edge test (h3maped
// 0x4bf365..0x4bf463; Loki h3maped object 33).
#include <assert.h>
#include <algorithm>

#include "va.h"
#include "TilePoint.h"

DATA(0x005a5028)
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

// Evidence: Loki 0x08184ee0 takes all three element addresses, then stores
// right to left, so each edge test sets its row with one chained assignment.
VA(0x004bf3f4, 0x6f)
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
