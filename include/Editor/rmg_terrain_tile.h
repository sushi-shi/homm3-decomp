// The tile exchanged with the terrain placement adapter.
#ifndef HOMM3_RMG_TERRAIN_TILE_H
#define HOMM3_RMG_TERRAIN_TILE_H

#include "homm3_int.h"

// Terrain placement passes a kind and a frame followed by two independent
// flip bytes. The two bytes after them are alignment padding. SoD 3.1's
// terrain adapter (0x5f86f0) passes all four fields to 0x5ff110.
struct TRmgTerrainTile {
    s32 m_terrain;
    s32 m_frame;
    bool m_flipX;
    bool m_flipY;

    TRmgTerrainTile() {}
    TRmgTerrainTile(s32 terrain, s32 frame, bool flipX = false, bool flipY = false)
        : m_terrain(terrain), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
};

#endif  // HOMM3_RMG_TERRAIN_TILE_H
