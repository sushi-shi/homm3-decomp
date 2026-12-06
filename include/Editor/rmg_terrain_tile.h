// The terrain, river or road tile the placement adapters exchange.
#ifndef HOMM3_RMG_TERRAIN_TILE_H
#define HOMM3_RMG_TERRAIN_TILE_H

#include "homm3_bool.h"
#include "homm3_int.h"

// The first two dwords are the layer kind and frame fields: m_terrain holds
// terrain, road or river kind according to the adapter. The low two bytes of
// the last dword are the independent sprite flips.
struct TRmgTerrainTile {
    s32 m_terrain;
    s32 m_frame;
    bool m_flipX;
    bool m_flipY;
    // Painter copies transfer the two dwords and only these two flip
    // bytes.

    TRmgTerrainTile() {}
    TRmgTerrainTile(s32 newTerrain, s32 newFrame)
        : m_terrain(newTerrain), m_frame(newFrame), m_flipX(false), m_flipY(false) {}
    // Those returns keep an implicit copy boundary.
    TRmgTerrainTile& operator=(const TRmgTerrainTile& other)
    {
        m_terrain = other.m_terrain;
        m_frame = other.m_frame;
        m_flipX = other.m_flipX;
        m_flipY = other.m_flipY;
        return *this;
    }
};

#endif
