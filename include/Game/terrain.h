#ifndef HOMM3_TERRAIN_H
#define HOMM3_TERRAIN_H

#include "terrainmask.h"

// Only the ten base terrains have bits. Beach, Magic Plains and Cursed
// Ground have separate terrain IDs. Sand and Grass together set bits 1 and 2.
//
//   bit   9     8     7      6         5     4     3     2     1    0
//        Rock Water Lava Subterranean Rough Swamp Snow Grass Sand Dirt
//         .     .     .      .         .     .     .     1     1    .
//                                           kGrassMask | kSandMask
//
// Each source file that includes this header gets its own set of masks.

// Evidence: Dreamcast terrain.h lines 70-79 name these statics. The
// Windows initializers each shift a one-bit mask by its terrain index.
static TTerrainMask kDirtMask = TTerrainMask(1) << eTerrainDirt;
static TTerrainMask kSandMask = TTerrainMask(1) << eTerrainSand;
static TTerrainMask kGrassMask = TTerrainMask(1) << eTerrainGrass;
static TTerrainMask kSnowMask = TTerrainMask(1) << eTerrainSnow;
static TTerrainMask kSwampMask = TTerrainMask(1) << eTerrainSwamp;
static TTerrainMask kRoughMask = TTerrainMask(1) << eTerrainRough;
static TTerrainMask kSubterraneanMask = TTerrainMask(1) << eTerrainSubterranean;
static TTerrainMask kLavaMask = TTerrainMask(1) << eTerrainLava;
static TTerrainMask kWaterMask = TTerrainMask(1) << eTerrainWater;
static TTerrainMask kRockMask = TTerrainMask(1) << eTerrainRock;

#endif  // HOMM3_TERRAIN_H
