// Terrain transition settings for the random map generator.
#ifndef HOMM3_RMG_TERRAIN_H
#define HOMM3_RMG_TERRAIN_H

#include "terrainplacement.h"
#include "TilePoint.h"

// Brush strength scales each terrain's special base-frame chance, which is
// a percentage at full strength. The generator always paints at half.
enum ERmgBrushStrength {
    RMG_BRUSH_STRENGTH = TTerrainPlacementOp::s_kMaxSpecialTileFrequency / 2
};

SIZE(TTerrainPlacementOp, 0x08);

#endif  // HOMM3_RMG_TERRAIN_H
