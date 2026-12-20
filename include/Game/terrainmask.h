#ifndef HOMM3_TERRAINMASK_H
#define HOMM3_TERRAINMASK_H

#include <bitset>
#include "terrain_type.h"

// One bit per base terrain. Map objects have two such masks for the
// terrains they can use and the ones they prefer.
// Include terrain.h for the individual masks such as kGrassMask.
//
// Evidence: Loki names TTerrainMask in the assertions for setTerrainMask
// and setRecommendedTerrainMask at 0x081a5f20 and 0x081a5f88.
typedef std::bitset<kNumTerrainTypes> TTerrainMask;

#endif  // HOMM3_TERRAINMASK_H
