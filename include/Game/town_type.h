#ifndef HOMM3_TOWN_TYPE_H
#define HOMM3_TOWN_TYPE_H

// Castle through Tower are good, Inferno through Dungeon evil, and
// Stronghold through Conflux neutral.
enum TTownType {
    eTownNeutral = -1,
    eTownCastle = 0x0,
    eTownRampart = 0x1,
    eTownTower = 0x2,
    eTownInferno = 0x3,
    eTownNecropolis = 0x4,
    eTownDungeon = 0x5,
    eTownStronghold = 0x6,
    eTownFortress = 0x7,
    eTownConflux = 0x8,
    kNumTownTypes
};

#endif
