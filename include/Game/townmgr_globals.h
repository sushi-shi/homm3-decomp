#ifndef HOMM3_TOWNMGR_GLOBALS_H
#define HOMM3_TOWNMGR_GLOBALS_H

#include "fixed_ints.h"
#include "game.h"

// Map shipyards and town docks charge the same price for a boat.
const i32 BOAT_GOLD_COST = 1000;
const i32 BOAT_WOOD_COST = 10;

// Conflux towns always teach the four schools of magic. The town screen
// and the AI both use this fixed list when visiting the building.
struct t_magic_university : public type_university {
    t_magic_university();
};

// With the town cheat enabled, opening a town builds every available structure.
extern bool townCheat;

// GetCategoryStats and the Thieves' Guild use this order. The last three
// categories also supply the special tavern rumors.
enum EThievesGuildStat {
    TG_STAT_TOWNS = 0,
    TG_STAT_HEROES = 1,
    TG_STAT_GOLD = 2,
    TG_STAT_WOOD_ORE = 3,
    TG_STAT_RARE_RESOURCES = 4,
    TG_STAT_OBELISKS = 5,
    TG_STAT_ARTIFACTS = 6,
    TG_STAT_ARMY_STRENGTH = 7,
    TG_STAT_INCOME = 8
};

void GetCategoryStats(i32 whichCat, i32 value[], i8 index[]);
void SortStats(i32 value[], i8 index[]);

#endif
