#ifndef HOMM3_TERRAIN_H
#define HOMM3_TERRAIN_H

#include <bitset>
#include "terrain_type.h"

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
static std::bitset<kNumTerrainTypes> kDirtMask = std::bitset<kNumTerrainTypes>(1) << eTerrainDirt;
static std::bitset<kNumTerrainTypes> kSandMask = std::bitset<kNumTerrainTypes>(1) << eTerrainSand;
static std::bitset<kNumTerrainTypes> kGrassMask = std::bitset<kNumTerrainTypes>(1) << eTerrainGrass;
static std::bitset<kNumTerrainTypes> kSnowMask = std::bitset<kNumTerrainTypes>(1) << eTerrainSnow;
static std::bitset<kNumTerrainTypes> kSwampMask = std::bitset<kNumTerrainTypes>(1) << eTerrainSwamp;
static std::bitset<kNumTerrainTypes> kRoughMask = std::bitset<kNumTerrainTypes>(1) << eTerrainRough;
static std::bitset<kNumTerrainTypes> kSubterraneanMask = std::bitset<kNumTerrainTypes>(1) << eTerrainSubterranean;
static std::bitset<kNumTerrainTypes> kLavaMask = std::bitset<kNumTerrainTypes>(1) << eTerrainLava;
static std::bitset<kNumTerrainTypes> kWaterMask = std::bitset<kNumTerrainTypes>(1) << eTerrainWater;
static std::bitset<kNumTerrainTypes> kRockMask = std::bitset<kNumTerrainTypes>(1) << eTerrainRock;

#endif  // HOMM3_TERRAIN_H
