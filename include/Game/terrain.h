// WHY THIS HEADER EXISTS AT ALL.

//     Lava, Rock, Dirt, Snow, Rough, Swamp, Subterranean, Water,
//     Grass, Sand
// The run repeats the identical permutation (with one unrelated dword
// interleaved). A chance agreement of two independent ten-element orderings
// is 1 in 10!. Hence: mask K belongs to terrain K.

// These per-TU statics have no single DATA address.

// EFFECT: the first function of an including TU is no longer the first one C2
// compiles.

#ifndef HOMM3_TERRAIN_H
#define HOMM3_TERRAIN_H

#include <bitset>

static std::bitset<10> kDirtMask = std::bitset<10>(1) << 0;          // eTerrainDirt
static std::bitset<10> kSandMask = std::bitset<10>(1) << 1;          // eTerrainSand
static std::bitset<10> kGrassMask = std::bitset<10>(1) << 2;         // eTerrainGrass
static std::bitset<10> kSnowMask = std::bitset<10>(1) << 3;          // eTerrainSnow
static std::bitset<10> kSwampMask = std::bitset<10>(1) << 4;         // eTerrainSwamp
static std::bitset<10> kRoughMask = std::bitset<10>(1) << 5;         // eTerrainRough
static std::bitset<10> kSubterraneanMask = std::bitset<10>(1) << 6;  // eTerrainSubterranean
static std::bitset<10> kLavaMask = std::bitset<10>(1) << 7;          // eTerrainLava
static std::bitset<10> kWaterMask = std::bitset<10>(1) << 8;         // eTerrainWater
static std::bitset<10> kRockMask = std::bitset<10>(1) << 9;          // eTerrainRock

#endif
