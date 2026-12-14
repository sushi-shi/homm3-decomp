#include "va.h"

#include <string.h>

#include "terrain.h"
#include "town.h"
#include "initialize.h"

// The nine town_buildings walks create_building_masks feeds to
// create_requirement_masks, town types 0..8, then the ten include
// lists for create_included_masks. Row grammar (byte-derived from the
// 0x4ebb10/0x4ebc50 loops): building id, its direct requirements until
// -1, next building...; -100 ends the list. Ids are the 0..43
// bitNumber slot space; every value below is the retail .rdata run
// 0x63ec80..0x63fe10 verbatim.
DATA(0x0063ec80)
static const int g_castleBuildingRequirements[] = {
    0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 6, -1, 5, -1, 22, 5, -1, 14, -1,
    15, 14, -1, 16, -1, 17, 6, -1, 7, -1, 8, 7, -1, 9, 8, -1, 11, 5, -1,
    12, 11, 16, 0, 14, -1, 13, 12, 9, -1, 30, 7, -1, 37, 30, -1, 31, 30, -1,
    38, 31, -1, 33, 30, 16, -1, 40, 33, -1, 32, 33, -1, 18, 32, -1,
    39, 32, -1, 19, 39, -1, 21, 33, -1, 35, 21, -1, 42, 35, -1, 34, 33, 0, -1,
    41, 34, -1, 36, 34, -1, 43, 36, -1, 26, -1,
    -100,
};

DATA(0x0063ee24)
static const int g_rampartBuildingRequirements[] = {
    7, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1, 0, -1,
    1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 17, -1, 21, 17, -1, 11, 5, -1,
    12, 11, 0, 16, 14, -1, 13, 12, 9, -1, 30, 7, -1, 37, 30, -1, 31, 30, -1,
    18, 31, -1, 22, 18, -1, 38, 31, -1, 19, 38, -1, 32, 30, -1, 39, 32, -1,
    34, 32, -1, 24, 34, -1, 41, 34, -1, 25, 41, -1, 33, 32, -1, 40, 33, -1,
    35, 33, 34, -1, 42, 35, -1, 36, 35, 1, -1, 43, 36, 2, -1, 26, -1,
    -100,
};

DATA(0x0063efe4)
static const int g_towerBuildingRequirements[] = {
    7, -1, 21, 7, -1, 8, 7, -1, 9, 8, -1, 0, -1, 22, 0, -1, 23, 0, -1,
    1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1,
    17, 14, -1, 11, 5, -1, 12, 11, 14, 16, 0, -1, 13, 12, 9, -1, 30, 7, -1,
    37, 30, -1, 31, 30, -1, 18, 31, -1, 38, 31, -1, 19, 38, -1, 32, 30, -1,
    39, 32, -1, 33, 31, 32, 0, -1, 40, 33, 22, -1, 34, 33, -1, 41, 34, -1,
    35, 33, -1, 42, 35, -1, 36, 34, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

DATA(0x0063f1a0)
static const int g_infernoBuildingRequirements[] = {
    7, -1, 21, 7, -1, 8, 7, -1, 22, 8, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1,
    15, 14, -1, 0, -1, 23, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1,
    11, 5, -1, 12, 11, 16, 14, 0, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, -1, 19, 37, -1, 32, 30, -1, 24, 32, -1, 39, 32, -1, 25, 39, -1,
    31, 30, -1, 38, 31, -1, 33, 31, -1, 40, 33, -1, 35, 33, 0, -1, 42, 35, -1,
    34, 33, -1, 41, 34, 1, -1, 36, 34, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

DATA(0x0063f364)
static const int g_necropolisBuildingRequirements[] = {
    7, -1, 17, 7, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1,
    6, -1, 0, -1, 21, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1,
    11, 5, -1, 12, 11, 14, 16, 0, -1, 13, 12, 9, -1, 30, 7, -1, 22, 30, -1,
    18, 22, -1, 37, 30, -1, 19, 37, 22, -1, 32, 30, -1, 39, 32, -1,
    31, 30, -1, 38, 31, -1, 33, 31, -1, 40, 33, 21, -1, 34, 31, 0, -1,
    41, 34, -1, 35, 33, 34, -1, 42, 35, -1, 36, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

DATA(0x0063f51c)
static const int g_dungeonBuildingRequirements[] = {
    7, -1, 8, 7, -1, 9, 8, -1, 22, -1, 23, -1, 5, -1, 16, -1, 14, -1,
    15, 14, -1, 17, 14, -1, 0, -1, 21, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1,
    4, 3, -1, 11, 5, -1, 12, 11, 16, 14, 0, -1, 13, 12, 9, -1, 30, 7, -1,
    18, 30, -1, 37, 30, -1, 19, 37, -1, 32, 30, -1, 39, 32, -1, 31, 30, -1,
    38, 31, -1, 33, 32, 31, -1, 40, 33, -1, 34, 33, -1, 41, 34, -1,
    35, 33, -1, 42, 35, -1, 36, 34, 35, 1, -1, 43, 36, 2, -1, 26, -1,
    -100,
};

DATA(0x0063f6d0)
static const int g_strongholdBuildingRequirements[] = {
    7, -1, 17, 7, -1, 23, 7, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1,
    22, 16, -1, 14, -1, 15, 14, -1, 21, 14, -1, 0, -1, 1, 0, -1, 2, 1, -1,
    11, 5, -1, 12, 11, 0, 14, 16, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, -1, 19, 37, -1, 31, 30, -1, 38, 31, 37, -1, 34, 31, -1,
    41, 34, -1, 36, 34, -1, 43, 36, -1, 32, 30, -1, 39, 32, 16, -1,
    33, 32, -1, 40, 33, 0, -1, 35, 33, -1, 42, 35, -1, 26, -1,
    -100,
};

DATA(0x0063f870)
static const int g_fortressBuildingRequirements[] = {
    7, -1, 21, 7, -1, 22, 21, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1,
    15, 14, -1, 0, -1, 1, 0, -1, 2, 1, -1, 11, 5, -1, 17, 11, 21, -1,
    12, 11, 14, 16, 0, -1, 6, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, 5, -1, 19, 37, -1, 31, 30, -1, 38, 31, -1, 35, 31, -1, 42, 35, -1,
    32, 30, -1, 39, 32, -1, 33, 32, -1, 40, 33, -1, 34, 32, 31, -1,
    41, 34, 15, -1, 36, 35, 33, -1, 43, 36, -1, 26, -1,
    -100,
};

DATA(0x0063fa14)
static const int g_confluxBuildingRequirements[] = {
    7, -1, 8, 7, -1, 9, 8, -1, 6, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1,
    17, 14, -1, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 21, 0, -1,
    11, 5, -1, 12, 11, 14, 16, 0, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, -1, 19, 37, -1, 31, 30, 0, -1, 38, 31, -1, 32, 30, 0, -1,
    39, 32, -1, 33, 31, -1, 40, 33, 38, -1, 34, 32, -1, 41, 34, -1,
    35, 33, 34, -1, 42, 35, 1, -1, 36, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

// The town-independent half of every included mask: each upgraded
// dwelling / guild tier includes its base (37 includes 30, 12 includes
// 11, ...). create_included_mask adds this before the per-town list.
DATA(0x0063fbc4)
static const int g_commonBuildingInclusions[] = {
    1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 8, 7, -1, 9, 8, -1, 11, 10, -1,
    12, 11, -1, 13, 12, -1, 19, 18, -1, 25, 24, -1, 37, 30, -1, 38, 31, -1,
    39, 32, -1, 40, 33, -1, 41, 34, -1, 42, 35, -1, 43, 36, -1,
    -100,
};

DATA(0x0063fca0)
static const int g_castleBuildingInclusions[] = {
    22, 5, -1, 18, 32, -1, 19, 39, 18, -1,
    -100,
};

DATA(0x0063fccc)
static const int g_rampartBuildingInclusions[] = {
    18, 31, -1, 19, 38, 18, -1, 24, 34, -1, 25, 41, 24, -1, 21, 17, -1,
    -100,
};

DATA(0x0063fd14)
static const int g_towerBuildingInclusions[] = {
    18, 31, -1, 19, 38, 18, -1,
    -100,
};

DATA(0x0063fd34)
static const int g_infernoBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1, 24, 32, -1, 25, 39, 24, -1,
    -100,
};

DATA(0x0063fd70)
static const int g_necropolisBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

DATA(0x0063fd90)
static const int g_dungeonBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

DATA(0x0063fdb0)
static const int g_strongholdBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

DATA(0x0063fdd0)
static const int g_fortressBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

DATA(0x0063fdf0)
static const int g_confluxBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

// SoD 3.1 /Od 0x5882f0 advances the list as it reads each included
// building, before both mask updates (create_requirement_masks' shape).
VA(0x004ebb10, 0x5A)
DC_ADDRESS(0x0dc368, 0x64)
MAC_ADDRESS(0x10d630, 0x88)
DC_LOC(496, 22)
static void add_to_included_mask(const int* include_list, __int64* included_buildings)
{
    do {
        int building = *include_list++;
        while (*include_list >= 0) {
            int included = *include_list++;
            included_buildings[building] |= bitNumber[included];
            included_buildings[building] |= included_buildings[included];
        }
    } while (*++include_list >= 0);
}

// SoD 3.1 /Od 0x588270 clears the table with a plain counted loop (its one
// local, -4) and passes g_commonBuildingInclusions straight to
// add_to_included_mask, with no commonList local; this body is then exact
// in Complete too, but initialize_game_data expands a fifth row of it and
// keeps two add_to_included_mask calls (58.91%): the local's cost is what
// leaves retail's four inline rows. Kept until that cost is accounted for.
VA(0x004ebb70, 0xD8)
DC_ADDRESS(0x0dc3cc, 0x7c)
MAC_ADDRESS(0x10d6b8, 0xdc)
DC_LOC(524, 9)
static void create_included_mask(const int* include_list, __int64* included_buildings)
{
    const int* const commonList = g_commonBuildingInclusions;
    MEMSET_LOCAL(included_buildings, 0,
                 MAX_BUILDING_TYPE * sizeof(included_buildings[0]),
                 MAX_BUILDING_TYPE, index);
    add_to_included_mask(commonList, included_buildings);
    add_to_included_mask(include_list, included_buildings);
}

// No retail body: called once from initialize_game_data, fully inlined
// there (rows 0/1/3/2 as inline copies, 4..8 as calls to 0x4ebb70),
// and - a file static with no reference left - not emitted. The 3/2
// call order is retail's own (the row-3 copy precedes the row-2 copy
// at 0x4eba42/0x4eba7d).
DC_ADDRESS(0x0dc448, 0x5c)
MAC_ADDRESS(0x10d794, 0x94)
DC_LOC(538, 18)
static void create_included_masks()
{
    create_included_mask(g_castleBuildingInclusions, town::included_buildings[eTownCastle]);
    create_included_mask(g_rampartBuildingInclusions, town::included_buildings[eTownRampart]);
    create_included_mask(g_infernoBuildingInclusions, town::included_buildings[eTownInferno]);
    create_included_mask(g_towerBuildingInclusions, town::included_buildings[eTownTower]);
    create_included_mask(g_necropolisBuildingInclusions, town::included_buildings[eTownNecropolis]);
    create_included_mask(g_dungeonBuildingInclusions, town::included_buildings[eTownDungeon]);
    create_included_mask(g_strongholdBuildingInclusions, town::included_buildings[eTownStronghold]);
    create_included_mask(g_fortressBuildingInclusions, town::included_buildings[eTownFortress]);
    create_included_mask(g_confluxBuildingInclusions, town::included_buildings[eTownConflux]);
}

// DC 579 tests the list entry; 581 advances the list before the two mask
// updates attributed to 582/583. Mac 10d87c/10d880 likewise loads and
// advances before both updates. Keep the consumed entry local to the loop
// body.
VA(0x004ebc50, 0x99)
DC_ADDRESS(0x0dc4a4, 0x90)
MAC_ADDRESS(0x10d828, 0xc4)
OD_ADDRESS(0x5884e0, 0xe9)
DC_LOC(565, 24)
static void create_requirement_masks(const int* town_buildings, __int64* requirements, __int64& legal_buildings)
{
    legal_buildings = 0;
    do {
        int building = *town_buildings++;
        legal_buildings |= bitNumber[building];
        requirements[building] = 0;
        while (*town_buildings >= 0) {
            int required = *town_buildings++;
            requirements[building] |= bitNumber[required];
            requirements[building] |= requirements[required];
        }
    } while (*++town_buildings >= 0);
}

// No retail body: called once from initialize_game_data, fully inlined
// (rows 0..2 as inline copies of create_requirement_masks, 3..8 as
// calls to 0x4ebc50), then dropped as an unreferenced static.
DC_ADDRESS(0x0dc534, 0xe0)
MAC_ADDRESS(0x10d8ec, 0xc4)
DC_LOC(594, 26)
static void create_building_masks()
{
    create_requirement_masks(g_castleBuildingRequirements, gHierarchyMask[eTownCastle],
                             gTownEligibleBuildMask[eTownCastle]);
    create_requirement_masks(g_rampartBuildingRequirements, gHierarchyMask[eTownRampart],
                             gTownEligibleBuildMask[eTownRampart]);
    create_requirement_masks(g_towerBuildingRequirements, gHierarchyMask[eTownTower],
                             gTownEligibleBuildMask[eTownTower]);
    create_requirement_masks(g_infernoBuildingRequirements, gHierarchyMask[eTownInferno],
                             gTownEligibleBuildMask[eTownInferno]);
    create_requirement_masks(g_necropolisBuildingRequirements, gHierarchyMask[eTownNecropolis],
                             gTownEligibleBuildMask[eTownNecropolis]);
    create_requirement_masks(g_dungeonBuildingRequirements, gHierarchyMask[eTownDungeon],
                             gTownEligibleBuildMask[eTownDungeon]);
    create_requirement_masks(g_strongholdBuildingRequirements, gHierarchyMask[eTownStronghold],
                             gTownEligibleBuildMask[eTownStronghold]);
    create_requirement_masks(g_fortressBuildingRequirements, gHierarchyMask[eTownFortress],
                             gTownEligibleBuildMask[eTownFortress]);
    create_requirement_masks(g_confluxBuildingRequirements, gHierarchyMask[eTownConflux],
                             gTownEligibleBuildMask[eTownConflux]);
}

// Declaration-handle state (docs/vc6/handle-period.md): the function's
// bytes follow the unit's declaration count mod 64. compile-m, 2026-12-07,
// without an extra include: 100 at top-of-TU offsets 33..45, 97.04 at
// 16..18 and 31..32, 94.07 at 19..21 and 23..30, 90.14 at 22, the current
// 96.06 elsewhere. Of the 181 headers outside the unit's closure, ten
// included alone after town.h give 100 with no other function moving:
// border.h, button.h, campaignmusic.h, castle.h, combatwindowchatedit.h,
// heroid.h, secondaryskill.h, spellbookwindow.h, subwindow.h and
// towngatewindow.h. None is evidenced. The unit uses nothing from them,
// and none changes the object beyond this function's registers: symbols,
// data and initializers stay the same (only button.h and
// combatwindowchatedit.h add a .drectve default library, which the linked
// image does not keep). Retail initialize.obj runs the ten terrain-mask
// initializers and the <string> guard, as ours does, and Dreamcast's line
// table names only terrain.h, a lower bound. Bisect, 2026-12-06: exact
// through 84740355e; 9c9c5fa1f's fourteen inferred negative TCreatureType
// enumerators moved the count, and c93a1c294's enum dedup moved it again.
// MAX 100 was banked (2026-12-07) from a commit that included castle.h
// after town.h; the include was removed after banking, and without it
// CUR was 96.06. 2026-12-11: with initialize.h included in place of the
// carcass's commented-out include and local redeclaration (which carried
// this claim), CUR is 100 without any extra include.
VA(0x004eb730, 0x3D5)
DC_ADDRESS(0x0dc614, 0x20)
MAC_ADDRESS(0x10d9b0, 0x28)
OD_ADDRESS(0x588160, 0x1f)
DC_LOC(625, 5)
void initialize_game_data()
{
    create_building_masks();
    create_included_masks();
    town::initialize_hordes();
}
