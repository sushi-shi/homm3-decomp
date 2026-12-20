#ifndef HOMM3_TERRAINMASK_H
#define HOMM3_TERRAINMASK_H

#include <bitset>
#include "terrain_type.h"

// One bit per base terrain. Map objects have two such masks for the
// terrains they can use and the ones they prefer.
// Include terrain.h for the individual masks such as kGrassMask.
typedef std::bitset<kNumTerrainTypes> TTerrainMask;

#endif
