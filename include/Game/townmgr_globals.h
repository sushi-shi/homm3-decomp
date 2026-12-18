#ifndef HOMM3_TOWNMGR_GLOBALS_H
#define HOMM3_TOWNMGR_GLOBALS_H

// Claimed by townmgr.obj and toggled by the adventure-map "nwczion"
// command; SetupExtraStuff is its reader. This narrow owner interface keeps
// consumers from importing townmgr.h's UI closure merely to name one byte.
extern bool townCheat;

// The statistics appear in this order in the thieves' guild and in
// GetCategoryStats. SetSpecialRumour uses the last three categories.
// The switch fixes the values. The names are inferred because the
// Dreamcast callers pass plain integers.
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
