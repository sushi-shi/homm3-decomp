#ifndef HOMM3_TOWNMGR_GLOBALS_H
#define HOMM3_TOWNMGR_GLOBALS_H

#include "game.h"

// Map shipyards and town docks charge the same price for a boat.
const int BOAT_GOLD_COST = 1000;
const int BOAT_WOOD_COST = 10;

// Conflux towns always teach the four schools of magic. The town screen
// and the AI both use this fixed list when visiting the building.
struct t_magic_university : public type_university {
    t_magic_university();
};
SIZE(t_magic_university, 0x10);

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

void GetCategoryStats(int whichCat, long value[], signed char index[]);
void SortStats(long value[], signed char index[]);

#endif  /* HOMM3_TOWNMGR_GLOBALS_H */
