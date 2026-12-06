#include <string.h>

#include "terrain.h"
#include "town.h"

// #include "initialize.h"
void initialize_game_data();

// The nine town_buildings walks create_building_masks feeds to
// create_requirement_masks, town types 0..8, then the ten include lists
// for create_included_masks. Row grammar: building id, its direct
// requirements until -1, next building...; -100 ends the list. Ids are
// the 0..43 bitNumber slot space.
static const int g_castleBuildingRequirements[] = {
    0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 6, -1, 5, -1, 22, 5, -1, 14, -1,
    15, 14, -1, 16, -1, 17, 6, -1, 7, -1, 8, 7, -1, 9, 8, -1, 11, 5, -1,
    12, 11, 16, 0, 14, -1, 13, 12, 9, -1, 30, 7, -1, 37, 30, -1, 31, 30, -1,
    38, 31, -1, 33, 30, 16, -1, 40, 33, -1, 32, 33, -1, 18, 32, -1,
    39, 32, -1, 19, 39, -1, 21, 33, -1, 35, 21, -1, 42, 35, -1, 34, 33, 0, -1,
    41, 34, -1, 36, 34, -1, 43, 36, -1, 26, -1,
    -100,
};

static const int g_rampartBuildingRequirements[] = {
    7, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1, 0, -1,
    1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 17, -1, 21, 17, -1, 11, 5, -1,
    12, 11, 0, 16, 14, -1, 13, 12, 9, -1, 30, 7, -1, 37, 30, -1, 31, 30, -1,
    18, 31, -1, 22, 18, -1, 38, 31, -1, 19, 38, -1, 32, 30, -1, 39, 32, -1,
    34, 32, -1, 24, 34, -1, 41, 34, -1, 25, 41, -1, 33, 32, -1, 40, 33, -1,
    35, 33, 34, -1, 42, 35, -1, 36, 35, 1, -1, 43, 36, 2, -1, 26, -1,
    -100,
};

static const int g_towerBuildingRequirements[] = {
    7, -1, 21, 7, -1, 8, 7, -1, 9, 8, -1, 0, -1, 22, 0, -1, 23, 0, -1,
    1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1,
    17, 14, -1, 11, 5, -1, 12, 11, 14, 16, 0, -1, 13, 12, 9, -1, 30, 7, -1,
    37, 30, -1, 31, 30, -1, 18, 31, -1, 38, 31, -1, 19, 38, -1, 32, 30, -1,
    39, 32, -1, 33, 31, 32, 0, -1, 40, 33, 22, -1, 34, 33, -1, 41, 34, -1,
    35, 33, -1, 42, 35, -1, 36, 34, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

static const int g_infernoBuildingRequirements[] = {
    7, -1, 21, 7, -1, 8, 7, -1, 22, 8, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1,
    15, 14, -1, 0, -1, 23, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1,
    11, 5, -1, 12, 11, 16, 14, 0, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, -1, 19, 37, -1, 32, 30, -1, 24, 32, -1, 39, 32, -1, 25, 39, -1,
    31, 30, -1, 38, 31, -1, 33, 31, -1, 40, 33, -1, 35, 33, 0, -1, 42, 35, -1,
    34, 33, -1, 41, 34, 1, -1, 36, 34, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

static const int g_necropolisBuildingRequirements[] = {
    7, -1, 17, 7, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1, 15, 14, -1,
    6, -1, 0, -1, 21, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1,
    11, 5, -1, 12, 11, 14, 16, 0, -1, 13, 12, 9, -1, 30, 7, -1, 22, 30, -1,
    18, 22, -1, 37, 30, -1, 19, 37, 22, -1, 32, 30, -1, 39, 32, -1,
    31, 30, -1, 38, 31, -1, 33, 31, -1, 40, 33, 21, -1, 34, 31, 0, -1,
    41, 34, -1, 35, 33, 34, -1, 42, 35, -1, 36, 35, -1, 43, 36, -1, 26, -1,
    -100,
};

static const int g_dungeonBuildingRequirements[] = {
    7, -1, 8, 7, -1, 9, 8, -1, 22, -1, 23, -1, 5, -1, 16, -1, 14, -1,
    15, 14, -1, 17, 14, -1, 0, -1, 21, 0, -1, 1, 0, -1, 2, 1, -1, 3, 2, -1,
    4, 3, -1, 11, 5, -1, 12, 11, 16, 14, 0, -1, 13, 12, 9, -1, 30, 7, -1,
    18, 30, -1, 37, 30, -1, 19, 37, -1, 32, 30, -1, 39, 32, -1, 31, 30, -1,
    38, 31, -1, 33, 32, 31, -1, 40, 33, -1, 34, 33, -1, 41, 34, -1,
    35, 33, -1, 42, 35, -1, 36, 34, 35, 1, -1, 43, 36, 2, -1, 26, -1,
    -100,
};

static const int g_strongholdBuildingRequirements[] = {
    7, -1, 17, 7, -1, 23, 7, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1,
    22, 16, -1, 14, -1, 15, 14, -1, 21, 14, -1, 0, -1, 1, 0, -1, 2, 1, -1,
    11, 5, -1, 12, 11, 0, 14, 16, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, -1, 19, 37, -1, 31, 30, -1, 38, 31, 37, -1, 34, 31, -1,
    41, 34, -1, 36, 34, -1, 43, 36, -1, 32, 30, -1, 39, 32, 16, -1,
    33, 32, -1, 40, 33, 0, -1, 35, 33, -1, 42, 35, -1, 26, -1,
    -100,
};

static const int g_fortressBuildingRequirements[] = {
    7, -1, 21, 7, -1, 22, 21, -1, 8, 7, -1, 9, 8, -1, 5, -1, 16, -1, 14, -1,
    15, 14, -1, 0, -1, 1, 0, -1, 2, 1, -1, 11, 5, -1, 17, 11, 21, -1,
    12, 11, 14, 16, 0, -1, 6, -1, 13, 12, 9, -1, 30, 7, -1, 18, 30, -1,
    37, 30, 5, -1, 19, 37, -1, 31, 30, -1, 38, 31, -1, 35, 31, -1, 42, 35, -1,
    32, 30, -1, 39, 32, -1, 33, 32, -1, 40, 33, -1, 34, 32, 31, -1,
    41, 34, 15, -1, 36, 35, 33, -1, 43, 36, -1, 26, -1,
    -100,
};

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
static const int g_commonBuildingInclusions[] = {
    1, 0, -1, 2, 1, -1, 3, 2, -1, 4, 3, -1, 8, 7, -1, 9, 8, -1, 11, 10, -1,
    12, 11, -1, 13, 12, -1, 19, 18, -1, 25, 24, -1, 37, 30, -1, 38, 31, -1,
    39, 32, -1, 40, 33, -1, 41, 34, -1, 42, 35, -1, 43, 36, -1,
    -100,
};

static const int g_castleBuildingInclusions[] = {
    22, 5, -1, 18, 32, -1, 19, 39, 18, -1,
    -100,
};

static const int g_rampartBuildingInclusions[] = {
    18, 31, -1, 19, 38, 18, -1, 24, 34, -1, 25, 41, 24, -1, 21, 17, -1,
    -100,
};

static const int g_towerBuildingInclusions[] = {
    18, 31, -1, 19, 38, 18, -1,
    -100,
};

static const int g_infernoBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1, 24, 32, -1, 25, 39, 24, -1,
    -100,
};

static const int g_necropolisBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

static const int g_dungeonBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

static const int g_strongholdBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

static const int g_fortressBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

static const int g_confluxBuildingInclusions[] = {
    18, 30, -1, 19, 37, 18, -1,
    -100,
};

static void add_to_included_mask(const int* include_list, __int64* included_buildings)
{
    do {
        int building = *include_list++;
        int included;
        while ((included = *include_list) >= 0) {
            included_buildings[building] |= bitNumber[included];
            ++include_list;
            included_buildings[building] |= included_buildings[included];
        }
    } while (*++include_list >= 0);
}

static void create_included_mask(const int* include_list, __int64* included_buildings)
{
    const int* const commonList = g_commonBuildingInclusions;
    for (int index = 0; index < MAX_BUILDING_TYPE; ++index) {
        included_buildings[index] = 0;
    }
    add_to_included_mask(commonList, included_buildings);
    add_to_included_mask(include_list, included_buildings);
}

static void create_included_masks()
{
    create_included_mask(g_castleBuildingInclusions, town::included_buildings[TOWN_CASTLE]);
    create_included_mask(g_rampartBuildingInclusions, town::included_buildings[TOWN_RAMPART]);
    create_included_mask(g_infernoBuildingInclusions, town::included_buildings[TOWN_INFERNO]);
    create_included_mask(g_towerBuildingInclusions, town::included_buildings[TOWN_TOWER]);
    create_included_mask(g_necropolisBuildingInclusions, town::included_buildings[TOWN_NECROPOLIS]);
    create_included_mask(g_dungeonBuildingInclusions, town::included_buildings[TOWN_DUNGEON]);
    create_included_mask(g_strongholdBuildingInclusions, town::included_buildings[TOWN_STRONGHOLD]);
    create_included_mask(g_fortressBuildingInclusions, town::included_buildings[TOWN_FORTRESS]);
    create_included_mask(g_confluxBuildingInclusions, town::included_buildings[TOWN_CONFLUX]);
}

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

static void create_building_masks()
{
    create_requirement_masks(g_castleBuildingRequirements, gHierarchyMask[TOWN_CASTLE],
                             gTownEligibleBuildMask[TOWN_CASTLE]);
    create_requirement_masks(g_rampartBuildingRequirements, gHierarchyMask[TOWN_RAMPART],
                             gTownEligibleBuildMask[TOWN_RAMPART]);
    create_requirement_masks(g_towerBuildingRequirements, gHierarchyMask[TOWN_TOWER],
                             gTownEligibleBuildMask[TOWN_TOWER]);
    create_requirement_masks(g_infernoBuildingRequirements, gHierarchyMask[TOWN_INFERNO],
                             gTownEligibleBuildMask[TOWN_INFERNO]);
    create_requirement_masks(g_necropolisBuildingRequirements, gHierarchyMask[TOWN_NECROPOLIS],
                             gTownEligibleBuildMask[TOWN_NECROPOLIS]);
    create_requirement_masks(g_dungeonBuildingRequirements, gHierarchyMask[TOWN_DUNGEON],
                             gTownEligibleBuildMask[TOWN_DUNGEON]);
    create_requirement_masks(g_strongholdBuildingRequirements, gHierarchyMask[TOWN_STRONGHOLD],
                             gTownEligibleBuildMask[TOWN_STRONGHOLD]);
    create_requirement_masks(g_fortressBuildingRequirements, gHierarchyMask[TOWN_FORTRESS],
                             gTownEligibleBuildMask[TOWN_FORTRESS]);
    create_requirement_masks(g_confluxBuildingRequirements, gHierarchyMask[TOWN_CONFLUX],
                             gTownEligibleBuildMask[TOWN_CONFLUX]);
}

void initialize_game_data()
{
    create_building_masks();
    create_included_masks();
    town::initialize_hordes();
}
