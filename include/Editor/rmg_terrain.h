// Complete-only random-map terrain transition support.
#ifndef HOMM3_RMG_TERRAIN_H
#define HOMM3_RMG_TERRAIN_H

#include "terrainplacement.h"
#include "TilePoint.h"

// Brush strength scales each terrain's special base-frame chance, which is
// a percentage at full strength. The generator always paints at half.
enum ERmgBrushStrength {
    RMG_FULL_BRUSH_STRENGTH = 8,
    RMG_BRUSH_STRENGTH = 4
};

SIZE(TTerrainPlacementOp, 0x08);

#endif  // HOMM3_RMG_TERRAIN_H
