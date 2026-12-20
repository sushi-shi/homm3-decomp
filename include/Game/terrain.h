#ifndef HOMM3_TERRAIN_H
#define HOMM3_TERRAIN_H

#include <bitset>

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
// The header reads no terrain enumeration: nothing native shows it, and
// with terrain_type.h read here the map editor's vertical ruler
// constructor (h3maped 0x4bf61b) leaves retail's bytes, because the
// enumerations' handles move its unit's period-64 state.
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

#endif  // HOMM3_TERRAIN_H
