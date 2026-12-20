#ifndef HOMM3_TERRAIN_TYPE_H
#define HOMM3_TERRAIN_TYPE_H

// A terrain mask uses one bit per base terrain. The extra terrain
// values at the end cannot be used to index the ten-entry tables.
enum TTerrainType {
    eTerrainNone = -1,
    eTerrainDirt = 0,
    eTerrainSand = 1,
    eTerrainGrass = 2,
    eTerrainSnow = 3,
    eTerrainSwamp = 4,
    eTerrainRough = 5,
    eTerrainSubterranean = 6,
    eTerrainLava = 7,
    eTerrainWater = 8,
    eTerrainRock = 9,
    kNumTerrainTypes = 10,
    eTerrainBeach = 12,
    eTerrainMagicPlains = 13,
    eTerrainCursedGround = 14
};

// The water tileset places shoreline shapes before plain water.
enum ETerrainWaterFrames {
    WATER_BASE_FRAME = 21
};

// Zero clears a line on the map. The remaining values index the river
// and road tilesets, in the same order as the editor tools.
enum TRiverType {
    eRiverNone,
    eRiverClear,
    eRiverIcy,
    eRiverMuddy,
    eRiverLava,
    kNumRiverTypes
};

enum TRoadType {
    eRoadNone,
    eRoadDirt,
    eRoadGravel,
    eRoadCobblestone,
    kNumRoadTypes
};

#endif  // HOMM3_TERRAIN_TYPE_H
