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
    kNumTownTypes,
    kNumRoETownTypes = eTownConflux
};

enum ETownConstants {
    ALL_TOWN_TYPES_MASK = (1 << kNumTownTypes) - 1,
    // Each town has seven base dwellings followed by seven upgrades.
    // Evidence: Loki CreatureType.cpp uses kNumCreatureTypesPerTown for the first group.
    kNumCreatureTypesPerTown = 7,
    TOWN_DWELLING_SLOTS = 2 * kNumCreatureTypesPerTown,
    MAGE_GUILD_LEVELS = 5,
    TOWN_NAMES_PER_FACTION = 16,
    // The editor caps towns at the number of bits in a hero's visit mask.
    MAX_TOWNS_ON_MAP = 48
};

// The town size names follow the hall icons in itmtl.def and itmtls.def.
enum ETownHallFrame {
    HALL_FRAME_VILLAGE = 0,
    HALL_FRAME_TOWN,
    HALL_FRAME_CITY,
    HALL_FRAME_CAPITOL,
    HALL_FRAME_COUNT
};

// The fourth frame in itmcl.def represents an unfortified town.
enum ETownFortFrame {
    FORT_FRAME_FORT = 0,
    FORT_FRAME_CITADEL,
    FORT_FRAME_CASTLE,
    FORT_FRAME_NONE
};

#endif
