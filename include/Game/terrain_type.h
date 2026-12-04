// terrain_type.h - shared adventure-map terrain domain.
#ifndef HOMM3_TERRAIN_TYPE_H
#define HOMM3_TERRAIN_TYPE_H

// The ten-mask analysis recovers the complete ordering
// {Dirt=0, Sand=1, Grass=2, Snow=3, Swamp=4, Rough=5,
// Subterranean=6, Lava=7, Water=8, Rock=9}.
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
    // Dreamcast TTerrainType::kNumTerrainTypes: the length of the
    // per-terrain tables and masks.
    kNumTerrainTypes = 10,
    // Dreamcast TTerrainType's three special grounds after the table.
    eTerrainBeach = 12,
    eTerrainMagicPlains = 13,
    eTerrainCursedGround = 14
};

// A map cell's river and road kinds, 0 for none: Dreamcast's CodeView enums
// TRiverType and TRoadType, member for member. The map editor paints them
// and the random map generator (rmg.cpp) lays them. Loki h3maped mangles them as
// enums (TCell::setRiverType(TRiverType), TMapView::_setRiverType(TRiverType),
// TMapDoc::startRiverPlacementOp(bool, TRiverType, unsigned int, unsigned
// int) and the road twins), and TCell's setters assert "newRiverType <
// kNumRiverTypes" and "newRoadType < kNumRoadTypes".
// The kinds follow the river and road tilesets (clrrvr, icyrvr, mudrvr,
// lavrvr; dirtrd, gravrd, cobbrd) and the map view's tool commands.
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
