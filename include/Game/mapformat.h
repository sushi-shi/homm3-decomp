#ifndef HOMM3_MAPFORMAT_H
#define HOMM3_MAPFORMAT_H

#include "fixed_ints.h"

// The first four bytes of a decompressed map give its file format.
//
//                            RoE   AB   Shadow of Death
//   product (EGameVersion)     0    1          2
//   map file                  14   21         28
//
// The editors also read intermediate layouts. For a victory condition,
// format 20 already uses two bytes for creature IDs. Artifact IDs widen
// one version later.
enum EMapFormatVersion {
    MAP_FORMAT_PLAYER_MASKS = 8,
    MAP_FORMAT_MAIN_TOWN = 9,
    MAP_FORMAT_PLAYABLE_FLAG = 10,
    MAP_FORMAT_STARTING_HERO = 13,
    MAP_FORMAT_RESTORATION_OF_ERATHIA = 14,
    MAP_FORMAT_EXPANDED_MASKS = 16,
    MAP_FORMAT_MAIN_TOWN_HERO = 17,
    MAP_FORMAT_HERO_PLACEHOLDERS = 17,
    MAP_FORMAT_PLAYER_HERO_LISTS = 18,
    MAP_FORMAT_WIDE_CREATURE_IDS = 20,
    MAP_FORMAT_HERO_LEVEL_LIMIT = 20,
    MAP_FORMAT_ARMAGEDDONS_BLADE = 21,
    MAP_FORMAT_CUSTOM_HEROES = 25,
    MAP_FORMAT_CUSTOM_TOWN_TYPES = 26,
    MAP_FORMAT_HERO_AVAILABILITY = 26,
    MAP_FORMAT_SHADOW_OF_DEATH = 28,
    MAP_FORMAT_HORN_OF_THE_ABYSS = 32,
    // The layout of Shadow of Death. ERA's editor and its random maps write it.
    MAP_FORMAT_WAKE_OF_GODS = 51
};

// Menu frames and size labels use indices into the four map widths.
enum EMapSizeIndex {
    MAP_SIZE_SMALL = 0,
    MAP_SIZE_MEDIUM,
    MAP_SIZE_LARGE,
    MAP_SIZE_EXTRA_LARGE,
    MAP_SIZE_COUNT
};

// A map has its surface and may have an underground below it.
enum EMapLevel {
    MAP_LEVEL_SURFACE = 0,
    MAP_LEVEL_UNDERGROUND = 1
};
enum EMapLevelCount {
    MAP_LEVELS_SURFACE_ONLY = 1,
    MAP_LEVELS_WITH_UNDERGROUND = 2
};

// Each side of a square map is measured in tiles.
enum EMapDimension {
    MAP_DIMENSION_SMALL = 36,
    MAP_DIMENSION_MEDIUM = 72,
    MAP_DIMENSION_LARGE = 108,
    MAP_DIMENSION_EXTRA_LARGE = 144,
    // ERA's sizes. Its editor and its random maps go up to the last one.
    MAP_DIMENSION_HUGE = 180,
    MAP_DIMENSION_EXTRA_HUGE = 216,
    MAP_DIMENSION_GIANT = 252
};

// The editor and generator cap the number of each object on a map.
enum EMapObjectLimit {
    MAX_EVENTS_ON_MAP = 200,
    MAX_BLACK_BOXES_ON_MAP = 200,
    MAX_OBELISKS_ON_MAP = 48,
    MAX_BUILT_BOATS = 64,
    MAX_SEER_HUTS_ON_MAP = 48,
    // A hero or player has one 32-bit visit mask per type.
    MAX_VISITS_PER_OBJECT_TYPE = 32
};

// A random scholar reward is chosen when the game reads the map.
const i32 MAP_SCHOLAR_RANDOM_REWARD = -1;

// Reserved fields in the map header and individual object records.
// The readers skip these bytes and the writers fill them with zeros.
const u32 kNumObjectReserved = 5;
const u32 kNumMapReserved = 31;
const u32 kNumObjectTypeReserved = 16;
const u32 kNumTimedEventReserved = 16;
const u32 kNumTownEventReserved = 4;
const u32 kNumTownReserved = 3;
const u32 kNumHeroReserved = 16;
const u32 kNumMonsterReserved = 2;
const u32 kNumBlackBoxReserved = 8;
const u32 kNumEventReserved = 4;
const u32 kNumFlaggableObjectReserved = 3;
const u32 kNumAbandonedMineReserved = 3;
const u32 kNumGarrisonReserved = 8;
const u32 kNumTreasureReserved = 4;
const u32 kNumSpellScrollReserved = 3;
const u32 kNumGameResourceReserved = 4;
const u32 kNumSignReserved = 4;
const u32 kNumScholarReserved = 6;
const u32 kNumHolyGrailReserved = 3;
const u32 kNumShrineReserved = 3;

// A cell's flips in the map file's flags byte, and the beach border the
// file keeps for the game (see readCell).
const u8 kCellHFlipped = 0x01;
const u8 kCellVFlipped = 0x02;
const u8 kCellRiverHFlipped = 0x04;
const u8 kCellRiverVFlipped = 0x08;
const u8 kCellRoadHFlipped = 0x10;
const u8 kCellRoadVFlipped = 0x20;
const u8 kCellBeachBorder = 0x40;

// RoE limits treasure, wandering monster and timed event messages.
const i32 kMaxRoEMapMessageLength = 300;

// readMonsterData turns the map's five choices into actual dispositions
// of -4, 1..7, 1..10, 4..10 or 10. Compliant monsters always offer to join.
enum EMonsterDisposition {
    MONSTER_DISPOSITION_COMPLIANT = 0,
    MONSTER_DISPOSITION_FRIENDLY = 1,
    MONSTER_DISPOSITION_AGGRESSIVE = 2,
    MONSTER_DISPOSITION_HOSTILE = 3,
    MONSTER_DISPOSITION_SAVAGE = 4,
    MONSTER_DISPOSITION_COUNT
};

// The editor's quantity limit also caps weekly growth.
const i32 MAX_MAP_MONSTER_QUANTITY = 4000;

// A missing creature is written as -1 in byte-sized map and save fields.
const i32 CREATURE_ID_NONE_BYTE = 0xff;

// Maps without a level cap use the same value as pre-limit headers.
const i32 MAP_NO_HERO_LEVEL_LIMIT = 0;

// The hero record stores signed bytes for these overrides.
#define MAP_HERO_NO_PATROL (-1)
#define MAP_HERO_DEFAULT_SEX (-1)

// Armageddon's Blade stores a single spell byte. Shadow of Death
// has a separate flag and a mask for the whole spell book.
//
//   -2           keep the hero's starting spells
//   -1           start with an empty list (eSpellNone)
//   spell ID     start with just that spell
#define MAP_HERO_DEFAULT_SPELL (-2)

#endif
