// terrain_type.h - shared adventure-map terrain domain.
#ifndef HOMM3_TERRAIN_TYPE_H
#define HOMM3_TERRAIN_TYPE_H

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
    // The length of the per-terrain tables and masks.
    kNumTerrainTypes = 10,
    eTerrainBeach = 12,
    eTerrainMagicPlains = 13,
    eTerrainCursedGround = 14
};

// A map cell's river and road kinds, 0 for none. The map editor paints them and
// the random map generator (rmg.cpp) lays them. The kinds follow the river and
// road tilesets (clrrvr, icyrvr, mudrvr, lavrvr; dirtrd, gravrd, cobbrd) and the
// map view's tool commands.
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

#endif
