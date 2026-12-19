// Loki names the editor source TilePoint.cpp. The game uses the same
// operation. Its original Windows filename is unknown.
#include "va.h"

#include <assert.h>
#include <algorithm>

#include "TilePoint.h"

// Clockwise from north. The constructor at 0x5bc890 writes all eight
// offsets before any map can be generated.
DATA(0x006a80a8)
const TPoint<int> akAdjOffset[kNumDirs] = {
    TPoint<int>(0, -1),  TPoint<int>(1, -1),  TPoint<int>(1, 0),   TPoint<int>(1, 1),
    TPoint<int>(0, 1),   TPoint<int>(-1, 1),  TPoint<int>(-1, 0),  TPoint<int>(-1, -1)
};

// Each edge rules out one cardinal direction and its two diagonals.
// The edge tests assume that both map dimensions exceed one.
//
// Loki 0x08184ee0 retains the assertions and the chained assignments.
VA(0x005BC910, 0x7D)
MAC_ADDRESS(0x25bcd4, 0xf8)
OD_ADDRESS(0x6cde60, 0xa4)
void computeAdjacentDirs(unsigned int width, unsigned int height,
                         unsigned int x, unsigned int y,
                         bool (&abDir)[kNumDirs])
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
