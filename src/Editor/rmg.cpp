// rmg.cpp - the random map generator.
//
// The scenario lobby (and the map editor) fills a type_map_generator with
// a request: size, levels, humans and computers with their teams, water,
// monster strength, map format, fixed human seats and chosen towns. Its
// make_map builds a type_random_map_generator, which reads objects.txt,
// rand_trn.txt and the templates of rmg.txt, generates the map
// (type_random_map_generator::make_map lists the stages) and writes it as
// a map file:
//
//   request --> templates --> zone layout --> Voronoi zones --> terrain
//          --> towns --> paths, walls and connections --> mines
//          --> treasure groups --> rock, coast, obstacles --> roads, rivers
//          --> map file
//
// The map is a grid of type_map_square cells per level. x grows east and
// y south; an object stands at its footprint's bottom-right cell and its
// mask cell (x, y) lies x columns west and y rows north of it. Most passes
// do not draw objects directly but leave requests on the cells: asks for
// an obstacle (m_obstacleFill) and keep clear as a path (m_pathClearance),
// which the obstacle filler honours at the end.
//
// Evidence: The Dreamcast build has no RMG compiland. Retail's direct caller
// graph reaches this library from TSingleSelectionWindow::GenerateRandomMap,
// and its terrain repair sets use the shared TTilePoint comparison.
// Container end appends/removals use their public helpers; bound clamps use
// the shared min/max wrappers or reference selectors. These calls are
// inferred from retail and established project helpers.
#include "va.h"
#include <math.h>
#include <bitset>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>
#include <vector>

#if defined(HOMM3_RMG_HOTFIX)
#include <memory>
#include "keycolor.h"
#include "advmgr.h"
#endif

// Evidence: The include order follows the order of Complete's header
// bodies. Complete emits four terrain masks before place_treasure (0x535970)
// and six after it. The header groups that give this order are inferred.
// Both generator support units use the allocation failure header.
// Reading it with the town and TGzFile declarations puts the terrain map
// destructors after the generator. The resource and iterator bodies
// put the two line map destructors after get_square (0x5378e0).
// The placement interface precedes TGzFile here. In the reverse order,
// VC6 emits the vector constructor before the map deleting destructor
// and LINK folds away the copy at 0x5361e0.
// Reading the generator before the Windows SDK keeps the two vector
// calls in copy_backward (0x54dbc0) in order.
#include "armygrp.h"
#include "rmg_point.h"

#include <algorithm>
#include <functional>
#include <list>

#include "artifact.h"
#include "textresource.h"
#include "objecttype.h"
#include "progress_bar.h"
#include "terrain.h"
#include "conditiontype.h"
#include "difficulty.h"
#include "questtype.h"
#include "seerrewardtype.h"
#include "rmg_request.h"
#include "mapformat.h"
#include "map_io.h"
#include "town.h"
#include "exceptions.h"
#include "terrainplacement.h"
#include "gzfile.h"
#include "resourcemanager.h"
#include "bitset_iterator.h"
#include "rmg.h"
#include "platform.h"
#include "includes.h"

#include "advmgr_objects.h"
#include "creature_bank.h"
#include "creaturegenerator.h"
#include "events.h"
#include "hero.h"
#include "mapcell.h"
#include "objnames.h"
#include "rmg_terrain.h"

enum ERmgMapLevel {
    RMG_SURFACE_LEVEL = 0,
    RMG_UNDERGROUND_LEVEL = 1,
    RMG_MAP_LEVEL_COUNT = 2
};

// Zone index of a cell outside every zone; cleared cells start here.
enum ERmgZoneSentinel {
    RMG_NO_ZONE = -1
};

// Each coordinate of an unset map position: no path predecessor, an unplaced
// object or no requested placement.
enum ERmgPositionSentinel {
    RMG_NO_POSITION = -1
};

// Indices of g_rmgDirections, clockwise from east; y grows southward.
// North is up; . is the centre cell.
//   5 6 7
//   4 . 0
//   3 2 1
enum ERmgDirection {
    RMG_DIRECTION_EAST = 0,
    RMG_DIRECTION_SOUTH_EAST = 1,
    RMG_DIRECTION_SOUTH = 2,
    RMG_DIRECTION_SOUTH_WEST = 3,
    RMG_DIRECTION_WEST = 4,
    RMG_DIRECTION_NORTH_WEST = 5,
    RMG_DIRECTION_NORTH = 6,
    RMG_DIRECTION_NORTH_EAST = 7,
    // The extent of g_rmgDirections.
    RMG_DIRECTION_COUNT = kNumDirs,
    // From here on (NW, N, NE) the directions step north.
    RMG_FIRST_NORTHERN_DIRECTION = RMG_DIRECTION_NORTH_WEST,
    // Cardinal c is direction c * 2; stepping by this visits E, S, W, N.
    RMG_CARDINAL_DIRECTION_STEP = 2,
    RMG_CARDINAL_DIRECTION_COUNT = RMG_DIRECTION_COUNT / RMG_CARDINAL_DIRECTION_STEP
};

// Add these offsets to a direction before wrapping with TILE_DIRECTION_MASK.
enum ERmgTurn {
    RMG_TURN_RIGHT = RMG_DIRECTION_COUNT / 4,
    RMG_TURN_AROUND = RMG_DIRECTION_COUNT / 2,
    RMG_TURN_LEFT = RMG_DIRECTION_COUNT - RMG_TURN_RIGHT
};

// Candidate town types one zone terrain can list.
enum ERmgTerrainTownChoiceLimits {
    RMG_TERRAIN_TOWN_CHOICE_COUNT = 4
};

enum ERmgRadialDirectionLimits {
    RMG_RADIAL_DIRECTION_COUNT = 32
};

// Guard strengths: the zone scale (type_monster_level) shifted by the
// map strength, from 0 up to the strongest.
enum ERmgGuardStrengthLimits {
    RMG_STRONGEST_GUARD_STRENGTH = 5,
    RMG_GUARD_STRENGTH_COUNT = RMG_STRONGEST_GUARD_STRENGTH + 1
};

// rmg.txt and rand_trn.txt rows start after three header rows.
enum ERmgSpreadsheetLayout {
    RMG_FIRST_DATA_ROW = 3
};

// rmg.txt columns. A template's first row holds its name and size range;
// any row may also hold one zone and one connection.
enum ERmgTemplateColumn {
    RMG_TEMPLATE_COLUMN_NAME = 0,
    RMG_TEMPLATE_COLUMN_MINIMUM_SIZE = 1,
    RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE = 2,
    RMG_TEMPLATE_COLUMN_ZONE_INDEX = 3,
    RMG_TEMPLATE_COLUMN_KIND_HUMAN = 4,
    RMG_TEMPLATE_COLUMN_KIND_COMPUTER = 5,
    RMG_TEMPLATE_COLUMN_KIND_TREASURE = 6,
    RMG_TEMPLATE_COLUMN_KIND_JUNCTION = 7,
    RMG_TEMPLATE_COLUMN_SIZE = 8,
    RMG_TEMPLATE_COLUMN_MINIMUM_HUMAN_PLAYERS = 9,
    RMG_TEMPLATE_COLUMN_MAXIMUM_HUMAN_PLAYERS = 10,
    RMG_TEMPLATE_COLUMN_MINIMUM_PLAYERS = 11,
    RMG_TEMPLATE_COLUMN_MAXIMUM_PLAYERS = 12,
    RMG_TEMPLATE_COLUMN_PLAYER_INDEX = 13,
    RMG_TEMPLATE_COLUMN_PLAYER_BASIC_COUNT = 14,
    RMG_TEMPLATE_COLUMN_PLAYER_CASTLE_COUNT = 15,
    RMG_TEMPLATE_COLUMN_PLAYER_BASIC_DENSITY = 16,
    RMG_TEMPLATE_COLUMN_PLAYER_CASTLE_DENSITY = 17,
    RMG_TEMPLATE_COLUMN_NEUTRAL_BASIC_COUNT = 18,
    RMG_TEMPLATE_COLUMN_NEUTRAL_CASTLE_COUNT = 19,
    RMG_TEMPLATE_COLUMN_NEUTRAL_BASIC_DENSITY = 20,
    RMG_TEMPLATE_COLUMN_NEUTRAL_CASTLE_DENSITY = 21,
    RMG_TEMPLATE_COLUMN_NEUTRAL_TOWNS_MATCH_ZONE = 22,
    RMG_TEMPLATE_COLUMN_ALLOWED_TOWNS = 23,      // one per town type
    RMG_TEMPLATE_COLUMN_MINE_COUNTS = 32,        // one per resource
    RMG_TEMPLATE_COLUMN_MINE_DENSITIES = 39,     // one per resource
    RMG_TEMPLATE_COLUMN_USE_NATIVE_TERRAIN = 46,
    RMG_TEMPLATE_COLUMN_ALLOWED_TERRAIN = 47,    // one per land terrain
    RMG_TEMPLATE_COLUMN_MONSTER_STRENGTH = 55,
    RMG_TEMPLATE_COLUMN_GUARDS_MATCH_ZONE = 56,
    RMG_TEMPLATE_COLUMN_ALLOWED_MONSTERS = 57,   // neutral, then one per town type
    // Three columns per treasure tier.
    RMG_TEMPLATE_COLUMN_TREASURE_MINIMUM = 67,
    RMG_TEMPLATE_COLUMN_TREASURE_MAXIMUM = 68,
    RMG_TEMPLATE_COLUMN_TREASURE_DENSITY = 69,
    RMG_TEMPLATE_TREASURE_COLUMN_COUNT = 3,
    RMG_TEMPLATE_COLUMN_LAST_TREASURE_DENSITY = 75,
    RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE = 76,
    RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE = 77,
    RMG_TEMPLATE_COLUMN_CONNECTION_VALUE = 78,
    RMG_TEMPLATE_COLUMN_CONNECTION_UNGUARDED = 79,            // "Wide"
    RMG_TEMPLATE_COLUMN_CONNECTION_BORDER_GUARD = 80,         // "Border Guard"
    RMG_TEMPLATE_COLUMN_CONNECTION_MINIMUM_HUMAN_PLAYERS = 81,
    RMG_TEMPLATE_COLUMN_CONNECTION_MAXIMUM_HUMAN_PLAYERS = 82,
    RMG_TEMPLATE_COLUMN_CONNECTION_MINIMUM_PLAYERS = 83,
    RMG_TEMPLATE_COLUMN_CONNECTION_MAXIMUM_PLAYERS = 84
};

// Offsets from a zone's or connection's minimum human players column.
enum ERmgPlayerLimitColumn {
    RMG_PLAYER_LIMIT_MAXIMUM_HUMAN_PLAYERS = 1,
    RMG_PLAYER_LIMIT_MINIMUM_PLAYERS = 2,
    RMG_PLAYER_LIMIT_MAXIMUM_PLAYERS = 3
};

// rand_trn.txt columns. Neighbour scores take one column per rule: all
// adjacent scores, then all blocked scores.
enum ERmgPlacementRuleColumn {
    RMG_PLACEMENT_COLUMN_OBJECT_TYPE = 3,
    RMG_PLACEMENT_COLUMN_SUBTYPE = 4,
    RMG_PLACEMENT_COLUMN_TERRAIN = 6,
    RMG_PLACEMENT_COLUMN_TERRAIN_SCORES = 7,     // dirt through water
    RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES = 16
};

// hasConnectedOutline's requirePathClearance argument.
enum ERmgOutlinePathClearance {
    RMG_IGNORE_PATH_CLEARANCE = false,
    RMG_REQUIRE_PATH_CLEARANCE = true
};

// Radius of a square neighbourhood around a cell, clipped to the map.
enum ERmgNeighborhoodRadius {
    RMG_NEIGHBORHOOD_3X3 = 1,
    RMG_NEIGHBORHOOD_5X5 = 2
};

// isPlacementBlocked's rejectObstacleFill argument.
enum ERmgObstacleEntrancePolicy {
    RMG_ALLOW_OBSTACLE_ENTRANCES = false,
    RMG_REJECT_OBSTACLE_ENTRANCES = true
};

// Witch hut skill mask: the first 16 secondary skills except Navigation and
// Necromancy.
enum ERmgWitchHutSkills {
    RMG_WITCH_HUT_ALLOWED_SKILLS = 0xffff
        & ~((1 << eSecSkillNavigation) | (1 << eSecSkillNecromancy))
};

// get_value result for a treasure this zone or moment cannot offer.
enum ERmgTreasureOffer {
    RMG_TREASURE_NOT_OFFERED = -1
};

// Progress steps reported by loadObjectPrototypes, which the base
// constructor runs and budgets.
enum ERmgPrototypeLoadProgress {
    RMG_PROTOTYPE_LOAD_PROGRESS = 15300
};

// Weighted placement counts reach about (count + 1) times the product of a
// zone's enabled densities; half the int range leaves room for their total.
enum ERmgDensityLimit {
    RMG_MAXIMUM_DENSITY_PRODUCT = 0x3fffffff
};

// Indices of TRmgNoiseRegion::m_corners, named by their bounds corner.
enum ERmgNoiseCorner {
    RMG_NOISE_MIN_X_MIN_Y = 0,
    RMG_NOISE_MIN_X_MAX_Y = 1,
    RMG_NOISE_MAX_X_MIN_Y = 2,
    RMG_NOISE_MAX_X_MAX_Y = 3
};

// Island radius in tiles, and the clearance (in m_zonePathCost units, 2 per
// cardinal step) an island centre keeps from the zone edge and earlier
// island centres.
enum ERmgWaterZoneIslandLimits {
    RMG_ISLAND_MINIMUM_RADIUS = 3,
    RMG_ISLAND_MAXIMUM_RADIUS = 6,
    RMG_ISLAND_CLEARANCE = 20
};

// openConnectionPath's narrow argument; wide paths also clear nearby
// same-zone obstacle marks.
enum ERmgConnectionPathWidth {
    RMG_WIDE_CONNECTION_PATH = false,
    RMG_NARROW_CONNECTION_PATH = true
};

enum ERmgGuardPrototype {
    RMG_NO_GUARD_PROTOTYPE = -1
};

// placeBorderGuard's result when no keymaster's tent could be placed;
// otherwise it returns the guard colour.
enum ERmgBorderGuardPlacement {
    RMG_BORDER_GUARD_NOT_PLACED = -1
};

// Border guards placed side by side, eastward from the given cell.
enum ERmgBorderGuardCount {
    RMG_SINGLE_BORDER_GUARD = 1,
    // One per cell of the row below a three-tile shipyard.
    RMG_SHIPYARD_BORDER_GUARDS = 3
};

enum ERmgGroundCrossingLimits {
    RMG_BORDER_CELLS_PER_CROSSING = 40,
    RMG_MAXIMUM_CROSSING_COST = 100
};

// Squared entrance-distance areas per unit of density.
enum ERmgDensityArea {
    RMG_TOWN_AND_MINE_DENSITY_AREA = 4 * MAP_DIMENSION_EXTRA_LARGE * MAP_DIMENSION_EXTRA_LARGE,
    // 200 and 400 tiles: treasure groups on land and in water zones.
    RMG_LAND_TREASURE_DENSITY_AREA = 4 * 200,
    RMG_WATER_TREASURE_DENSITY_AREA = 4 * 400
};

enum ERmgWeightedCategory {
    RMG_NO_CATEGORY = -1
};

// Spacing arguments: the minimum m_objectDistance at a placement. Fixed
// towns and mines ignore spacing; quest groups only avoid entrance cells,
// whose distance is zero.
enum ERmgObjectSpacing {
    RMG_NO_SPACING = 0,
    RMG_QUEST_GROUP_SPACING = 1
};

// Squared tile distances of a starting mine from the town: never within 4
// tiles or beyond 200, and any site within 12 tiles ranks as 12.
enum ERmgStartingMineDistance {
    RMG_STARTING_MINE_MINIMUM_SQUARED_DISTANCE = 4 * 4,
    RMG_STARTING_MINE_NEAR_SQUARED_DISTANCE = 12 * 12,
    RMG_STARTING_MINE_MAXIMUM_SQUARED_DISTANCE = 200 * 200
};

// Weaker guards are not placed.
enum ERmgGuardValueLimits {
    RMG_MINIMUM_GUARD_VALUE = 2000
};

// Guard stacks have a maximum size and a common encounter disposition.
enum ERmgGuardConstants {
    RMG_GUARD_MAXIMUM_COUNT = 100,
    RMG_GUARD_DISPOSITION = MONSTER_DISPOSITION_HOSTILE
};

// Treasure groups are assembled on a square scratch map before placement.
enum ERmgTreasureGroupMapSize {
    RMG_TREASURE_GROUP_MAP_SIZE = 16
};

// Road search step costs; a diagonal step costs three times a cardinal one.
enum ERmgRoadStepCost {
    RMG_ROAD_MONOLITH_COST = 50,
    RMG_ROAD_GATE_COST = 1,
    RMG_ROAD_ALONG_ROAD_COST = 2,
    RMG_ROAD_OFF_ROAD_COST = 20,
    RMG_ROAD_DIAGONAL_FACTOR = 3
};

// The number of real road kinds (TRoadType's eRoadDirt..eRoadCobblestone)
// the generator picks from.
enum ERmgRoadTypeCount {
    RMG_ROAD_TYPE_COUNT = kNumRoadTypes - eRoadDirt
};

// Quest zone ranking. A zone's score is its connection distance from the
// origin times the scale plus a random tie-break below the scale; adjacent
// zones instead score from RMG_QUEST_ADJACENT_ZONE_SCORE, and zones above
// the maximum (including unreachable ones) are skipped.
enum ERmgQuestZoneScore {
    RMG_QUEST_UNREACHED_DISTANCE = 20000,
    RMG_QUEST_DISTANCE_SCALE = 10,
    RMG_QUEST_ADJACENT_ZONE_SCORE = 1000,
    RMG_QUEST_MAXIMUM_SCORE = 2000
};

// Below this many unused quest artifacts, no more seer huts are offered.
enum ERmgQuestArtifactPool {
    RMG_LOW_QUEST_ARTIFACT_COUNT = 20
};

// How many objects of each type the generator may place on the whole map
// and in one zone. The generator's constructor sets every limit to 32000,
// then applies the two override lists below; createTreasureObject skips a
// treasure whose type has reached either limit.
//
// Evidence: 0x546257 compares the map counts, 0x546270 the zone counts.
// Names are role-derived and chosen for their .bss buckets: the game walks
// the map table between the Snow and Rough masks and the zone table between
// Swamp and Subterranean; no native spelling.
DATA(0x0069CE4C)
int g_rmgMapCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
DATA(0x0069D1F4)
int g_rmgZoneCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
DATA(0x00640718)
static const TRmgObjectLimit g_rmgMapObjectLimitOverrides[30] = {
    { EVENT, MAX_EVENTS_ON_MAP },
    { BLACK_BOX, MAX_BLACK_BOXES_ON_MAP },
    { OBELISK, MAX_OBELISKS_ON_MAP },
    { BOAT, MAX_BUILT_BOATS },
    { TRAINING_GROUNDS, MAX_VISITS_PER_OBJECT_TYPE },
    { DEFENSE_TOWER, MAX_VISITS_PER_OBJECT_TYPE },
    { GARDEN_OF_REVELATION, MAX_VISITS_PER_OBJECT_TYPE },
    { MERC_CAMP, MAX_VISITS_PER_OBJECT_TYPE },
    { POWER_SCHOOL, MAX_VISITS_PER_OBJECT_TYPE },
    { TREE_OF_KNOWLEDGE, MAX_VISITS_PER_OBJECT_TYPE },
    { LIBRARY, MAX_VISITS_PER_OBJECT_TYPE },
    { ARENA, MAX_VISITS_PER_OBJECT_TYPE },
    { MAGIC_SCHOOL, MAX_VISITS_PER_OBJECT_TYPE },
    { WAR_SCHOOL, MAX_VISITS_PER_OBJECT_TYPE },
    { UNIVERSITY, MAX_VISITS_PER_OBJECT_TYPE },
    { WITCH_HUT, 32 },
    { SHRINE1, MAX_VISITS_PER_OBJECT_TYPE },
    { SHRINE2, MAX_VISITS_PER_OBJECT_TYPE },
    { SHRINE3, MAX_VISITS_PER_OBJECT_TYPE },
    { SIREN, 32 },
    { MYSTICAL_GARDEN, MAX_VISITS_PER_OBJECT_TYPE },
    { WATER_WHEEL, 32 },
    { WINDMILL, 32 },
    { MAGIC_SPRING, MAX_VISITS_PER_OBJECT_TYPE },
    { DEAD_GUY, MAX_VISITS_PER_OBJECT_TYPE },
    { LEAN_TO, MAX_VISITS_PER_OBJECT_TYPE },
    { WARRIOR_TOMB, 32 },
    { WAGON, 32 },
    { SEER, MAX_SEER_HUTS_ON_MAP },
    { BLACK_MARKET, 32 },
};
DATA(0x00640808)
static const TRmgObjectLimit g_rmgZoneObjectLimitOverrides[24] = {
    { ALTAR_OF_SACRIFICE, 1 },
    { CARTOGRAPHER, 1 },
    { CLOVER_FIELD, 1 },
    { COVER_OF_DARKNESS, 1 },
    { EYE_OF_MAGI, 1 },
    { FAERIE_RING, 1 },
    { FOUNTAIN_OF_FORTUNE, 1 },
    { FOUNTAIN_OF_YOUTH, 1 },
    { HILL_FORT, 1 },
    { IDOL_OF_FORTUNE, 1 },
    { LIGHTHOUSE, 1 },
    { MAGIC_SPRING, 1 },
    { MAGIC_WELL, 1 },
    { OASIS, 1 },
    { OBSERVATORY, 1 },
    { PILLAR_OF_FIRE, 1 },
    { RALLY_FLAG, 1 },
    { SANCTUARY, 1 },
    { STABLES, 1 },
    { TEMPLE, 1 },
    { TRADING_POST, 1 },
    { WAR_MACHINE_FACTORY, 1 },
    { WATERING_HOLE, 1 },
    { WITCH_HUT, 3 },
};

// Dead in retail (debug build only; SoD 3.1 /Od 0x5f6590, unconfirmed in
// Complete): the release build compiles the trace and its calls out.
// The generator's own debugger trace, DebugOut's body (game.cpp): it
// reports each zone's site and an unconnected cell.
//
// Evidence: The unoptimized SoD 3.1 game keeps it as this object's first
// code (0x5f6590), called from openConnectionPath and make_map. Complete and
// every map editor lack its format strings, and h3maped's import table has
// no dropped OutputDebugStringA a release body would leave, so the body is
// compiled out with its calls. The name is ours.
#ifdef _DEBUG
namespace {
void rmgTrace(const char* format, ...)
{
    va_list args;
    char buffer[4096];
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    OutputDebugString(buffer);
    OutputDebugString("\n");
}
}  // namespace
#define RMG_TRACE(args) rmgTrace args
#else
#define RMG_TRACE(args)
#endif

namespace {

// The eight steps to a cell's neighbours, clockwise from east, indexed by
// ERmgDirection. The river search advances by two entries and so takes
// only the four cardinal steps.
//
// Evidence: Defined ahead of the progress bar: retail's initializer
// (0x530da0), which writes these eight entries, is the object's first code,
// before type_progress_bar's constructor at 0x530e20.
// The /Od SoD 3.1 game shows the table's element type: markRiverCoastTarget
// copies an entry into a step built by type_2d_vector's default constructor
// (0x5fd7f0, not type_2d_point's 0x5fd6a0), and place_monster and object_fits pass
// an entry as operator+(type_2d_point, type_2d_vector)'s second operand. Relative
// offsets (this table, the shipyard and river-delta offsets, the outlines,
// the treasure-group guard offset) are TRmgVectors; positions are points.
// The type_2d_vector constructor reproduces all 127 initializer bytes after
// resolving the 16 table references, including repeated constant loads.
DATA(0x0069CDC0)
type_2d_vector g_rmgDirections[RMG_DIRECTION_COUNT] = {
    type_2d_vector(1, 0),
    type_2d_vector(1, 1),
    type_2d_vector(0, 1),
    type_2d_vector(-1, 1),
    type_2d_vector(-1, 0),
    type_2d_vector(-1, -1),
    type_2d_vector(0, -1),
    type_2d_vector(1, -1)
};

}  // namespace

VA(0x00530E20, 0x1C)
MAC_ADDRESS(0x22cf74, 0x18)
OD_ADDRESS(0x5f6760, 0x34)
type_progress_bar::type_progress_bar(int totalSteps)
{
    m_steps = totalSteps;
    m_done = 0;
}

VA_COMPGEN(0x00530E40, 0x23, SCALAR_DELETING_DTOR, type_progress_bar)

VA(0x00530E70, 0x07)
MAC_ADDRESS(0x22cf8c, 0x48)
OD_ADDRESS(0x5f6800, 0x1c)
type_progress_bar::~type_progress_bar()
{
}

// Changes the number of steps the bar counts to.
//
// Evidence: Vtable 0x6409c0 slot 1 stores the new total at +4. The derived
// progress dialog overrides the same interface while the base increment
// slot stays pure.
VA(0x00530E80, 0x0D)
MAC_ADDRESS(0x22cfd4, 0x8)  // Complete-only RMG progress base
void type_progress_bar::set_max_value(int totalSteps)
{
    m_steps = totalSteps;
}

namespace {
// How strongly a connection, mine or treasure group is guarded, per guard
// strength (getRmgGuardValue). Above the low threshold the guard gains
// low scale / 4 per point of value; above the high threshold it gains
// high scale / 4 more. Connections use the map's strength (1 to 5, the
// lobby's setting around average); treasures and mines add their zone's
// shift (get_guard_value), and a zone without monsters stays at 0, which
// never guards.
//
//   strength      low  scale   high  scale
//   0           50000    0    50000    0
//   1            2500    2     7500    2
//   2            1500    3     7500    3
//   3            1000    4     7500    4
//   4             500    6     5000    4
//   5               0    6     5000    6
//
//   guard
//     |                        /
//     |                      /   gains (low + high scale) / 4
//     |                    /
//     |              ___ /       gains low scale / 4
//     |        ___---
//     +-------+--------+-------- value
//            low      high
//
// Evidence: Six dwords per row in the pinned Complete image; the original
// names are unknown.
DATA(0x006823F0) int g_rmgGuardThresholdLow[RMG_GUARD_STRENGTH_COUNT] = {50000, 2500, 1500, 1000, 500, 0};
DATA(0x00682408) int g_rmgGuardThresholdHigh[RMG_GUARD_STRENGTH_COUNT] = {50000, 7500, 7500, 7500, 5000, 5000};
DATA(0x00682420) int g_rmgGuardScaleLow[RMG_GUARD_STRENGTH_COUNT] = {0, 2, 3, 4, 6, 6};
DATA(0x00682438) int g_rmgGuardScaleHigh[RMG_GUARD_STRENGTH_COUNT] = {0, 2, 3, 4, 4, 6};
// The town types whose creatures suit a neutral zone of each terrain
// (type_map_zone::choose_dwelling_type). A row ends at eTownNeutral and the
// rest is zero fill; the draw takes any of the four entries (see there).
//
// Evidence: Nine four-entry rows from the SHA-256-pinned retail image,
// read by the expanded selection at 0x53bf85.
DATA(0x00682450)
TTownType g_rmgTerrainTownChoices[eTerrainWater + 1][RMG_TERRAIN_TOWN_CHOICE_COUNT] = {
    {eTownCastle, eTownRampart, eTownNecropolis, eTownNeutral},   // dirt
    {eTownStronghold, eTownNeutral},                              // sand
    {eTownCastle, eTownRampart, eTownNeutral},                    // grass
    {eTownTower, eTownNeutral},                                   // snow
    {eTownFortress, eTownNecropolis, eTownNeutral},               // swamp
    {eTownStronghold, eTownConflux, eTownNeutral},                // rough
    {eTownDungeon, eTownInferno, eTownNecropolis, eTownNeutral},  // subterranean
    {eTownInferno, eTownNeutral},                                 // lava
    {eTownNeutral}                                                // water
};
// Each town type's terrain, given to a zone whose template asks for its
// town's native terrain (type_map_zone::choose_terrain). Dungeon zones on
// the surface are dirt; the underground turns every zone but lava into
// subterranean anyway.
//
// Evidence: choose_terrain 0x532ace..0x532ad5 reads these nine dwords; it
// is a table of the generator's own, not armygrp's native-terrain table at
// 0x643698. The name is role-derived: no Dreamcast RMG compiland or
// original global spelling exists.
DATA(0x006408C8)
static const TTerrainType g_rmgTownNativeTerrains[kNumTownTypes] = {
    eTerrainGrass, eTerrainGrass, eTerrainSnow, eTerrainLava, eTerrainDirt,
    eTerrainDirt, eTerrainRough, eTerrainSwamp, eTerrainGrass
};
// The scenery families place_obstacle draws from: every terrain obstacle
// but holes, rivers and roads. The six types after the reef are expansion
// scenery.
DATA(0x006408EC)
static const TAdventureObjectType g_rmgDecorationTypes[45] = {
    TERRAIN_BRUSH, TERRAIN_BUSH, TERRAIN_CACTUS, TERRAIN_CANYON,
    TERRAIN_CRATER, TERRAIN_DEAD_VEGETATION, TERRAIN_FLOWER,
    TERRAIN_FROZEN_LAKE, TERRAIN_HEDGE, TERRAIN_HILL, TERRAIN_KELP,
    TERRAIN_LAKE, TERRAIN_LAVA_FLOW, TERRAIN_LAVA_LAKE, TERRAIN_MUSHROOM,
    TERRAIN_LOG, TERRAIN_MANDRAKE, TERRAIN_MOSS, TERRAIN_MOUND,
    TERRAIN_MOUNTAIN, TERRAIN_OAK_TREE, TERRAIN_OUTCROPPING,
    TERRAIN_PINE_TREE, TERRAIN_PLANT, TERRAIN_ROCK, TERRAIN_SAND_DUNE,
    TERRAIN_SAND_PIT, TERRAIN_SHRUB, TERRAIN_SKULL, TERRAIN_STALAGMITE,
    TERRAIN_STUMP, TERRAIN_TAR_PIT, TERRAIN_TREE, TERRAIN_VINE,
    TERRAIN_VOLCANIC_VENT, TERRAIN_VOLCANO, TERRAIN_WILLOW_TREE,
    TERRAIN_YUCCA_TREE, TERRAIN_REEF, TERRAIN_DESERT_HILLS,
    TERRAIN_DIRT_HILLS, TERRAIN_GRASS_HILLS, TERRAIN_ROUGH_HILLS,
    TERRAIN_SUBTERRANEAN_ROCKS, TERRAIN_SWAMP_FOLIAGE
};
// The river delta a river mouth uses, by the side the river arrives from
// (east, south, west, north): the index among the delta prototypes allowed
// on the mouth's terrain. A river from snow uses the second table.
DATA(0x006409A0)
static const int g_rmgLandRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {2, 0, 3, 1};
DATA(0x006409B0)
static const int g_rmgSnowRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {7, 5, 4, 6};
}  // namespace

// The guard value for an amount of value at a guard strength (see the
// tables above); below RMG_MINIMUM_GUARD_VALUE nothing is guarded.
//
// Evidence: The final threshold is an early return: Mac 0x22ced8 returns
// twice, and the game's expansion in assembleTreasureGroup branches (cmp/jl,
// then the caller's test) where a conditional expression would select with
// setl/dec/and.
VA(0x00545E00, 0x5B)
MAC_ADDRESS(0x22ce7c, 0x74)
OD_ADDRESS(0x612ff0, 0x92)
static int getRmgGuardValue(int value, int strength)
{
    int guardValue = 0;
    if (value > g_rmgGuardThresholdLow[strength]) {
        guardValue = (value - g_rmgGuardThresholdLow[strength])
            * g_rmgGuardScaleLow[strength] / 4;
    }
    if (value > g_rmgGuardThresholdHigh[strength]) {
        guardValue += (value - g_rmgGuardThresholdHigh[strength])
            * g_rmgGuardScaleHigh[strength] / 4;
    }
    if (guardValue < RMG_MINIMUM_GUARD_VALUE)
        return 0;
    return guardValue;
}

// The straight-line distance between two points, rounded down.
//
// Evidence: Mac 0x22cef0 retains the shared two-point integer distance
// calculation; its by-value point arguments are spilled as two adjacent
// coordinate pairs. Windows expands it.
MAC_ADDRESS(0x22cef0, 0x84)
static int getRmgDistance(type_2d_point first, type_2d_point second)
{
    return static_cast<int>(sqrt(static_cast<double>(
        (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y))));
}

// The value of one creature reward per creature level, the base of the
// Pandora's box creature treasures, indexed by the 0-based level i. The
// steps between entries are 2000, 2000, 3000, 4000, 5000 and 6000: from
// i = 1 on, entry i is 6000 + 500 * i * (i + 1). Entry 0 is 1000 below
// that.
//
// Evidence: Seven signed dwords at 0x6824e0, after g_rmgTerrainTownChoices
// in retail .data (behind 0x682450) and before g_rmgDirectionCosines
// (0x682500), so the anonymous namespace closes around it: it is the one
// external table of the run (rmg.h).
DATA(0x006824E0)
int g_rmgCreatureValueByLevel[kNumCreatureLevels] = {
    5000, 7000, 9000, 12000, 16000, 21000, 27000
};

namespace {

// Thirty-two radial directions used by the placement and boundary passes.
// Direction k lies k * 11.25 degrees from east; y grows southward, so k turns
// clockwise.
// North is up:
//         24
//   16     .     0
//          8
//
// Every entry is the cosine or sine rounded to four places, except the
// four entries of each table that are +-0.9807: cos 11.25 is 0.98079,
// cut there rather than rounded to 0.9808.
//
// Evidence: Every pinned build that has the generator has 0.9807, from
// Restoration of Erathia 1.4 and Armageddon's Blade 2.0 to the GOG
// releases and the map editors.
DATA(0x00682500)
double g_rmgDirectionCosines[RMG_RADIAL_DIRECTION_COUNT] = {
    1.0, 0.9807, 0.9239, 0.8315, 0.7071, 0.5556, 0.3827, 0.1951,
    0.0, -0.1951, -0.3827, -0.5556, -0.7071, -0.8315, -0.9239, -0.9807,
    -1.0, -0.9807, -0.9239, -0.8315, -0.7071, -0.5556, -0.3827, -0.1951,
    0.0, 0.1951, 0.3827, 0.5556, 0.7071, 0.8315, 0.9239, 0.9807
};
DATA(0x00682600)
double g_rmgDirectionSines[RMG_RADIAL_DIRECTION_COUNT] = {
    0.0, 0.1951, 0.3827, 0.5556, 0.7071, 0.8315, 0.9239, 0.9807,
    1.0, 0.9807, 0.9239, 0.8315, 0.7071, 0.5556, 0.3827, 0.1951,
    0.0, -0.1951, -0.3827, -0.5556, -0.7071, -0.8315, -0.9239, -0.9807,
    -1.0, -0.9807, -0.9239, -0.8315, -0.7071, -0.5556, -0.3827, -0.1951
};

// The words write_header puts into the generated map's description.
DATA(0x00682700)
static const char* g_rmgWaterNames[RMG_WATER_RANDOM] = {
    DATA_COMPGEN(0x006827EC, rmgWaterNone, "None"),
    DATA_COMPGEN(0x006827E4, rmgWaterNormal, "normal"),
    DATA_COMPGEN(0x006827DC, rmgWaterIslands, "islands")
};

DATA(0x0068270C)
static const char* g_rmgPlayerNames[kNumPlayers] = {
    DATA_COMPGEN(0x006827D8, rmgPlayerRed, "red"),
    DATA_COMPGEN(0x006827D0, rmgPlayerBlue, "blue"),
    DATA_COMPGEN(0x006827CC, rmgPlayerTan, "tan"),
    DATA_COMPGEN(0x006827C4, rmgPlayerGreen, "green"),
    DATA_COMPGEN(0x006827BC, rmgPlayerOrange, "orange"),
    DATA_COMPGEN(0x006827B4, rmgPlayerPurple, "purple"),
    DATA_COMPGEN(0x006827AC, rmgPlayerTeal, "teal"),
    DATA_COMPGEN(0x006827A4, rmgPlayerPink, "pink")
};

DATA(0x0068272C)
static const char* g_rmgTownNames[kNumTownTypes] = {
    DATA_COMPGEN(0x0068279C, rmgTownCastle, "castle"),
    DATA_COMPGEN(0x00682794, rmgTownRampart, "rampart"),
    DATA_COMPGEN(0x0068278C, rmgTownTower, "tower"),
    DATA_COMPGEN(0x00682784, rmgTownInferno, "inferno"),
    DATA_COMPGEN(0x00682778, rmgTownNecropolis, "necropolis"),
    DATA_COMPGEN(0x00682770, rmgTownDungeon, "dungeon"),
    DATA_COMPGEN(0x00682764, rmgTownStronghold, "stronghold"),
    DATA_COMPGEN(0x00682758, rmgTownFortress, "fortress"),
    DATA_COMPGEN(0x00682750, rmgTownConflux, "conflux")
};

} // namespace

static void assignRmgTeams(
    int teamCount,
    int playerCount,
    int firstTeam,
    const unsigned char* players,
    char* teams);

// Evidence: Vtable 0x6409cc slot 0 and the 0x18-byte concrete map layout
// identify this scalar deleting wrapper. Its non-deleting half destroys the
// owned array of 0x30-byte type_map_square elements before restoring the
// abstract map vtable.
VA_COMPGEN(0x00530F80, 0x21, SCALAR_DELETING_DTOR, type_random_map)

VA(0x00530E90, 0x4A)
MAC_ADDRESS(0x22cfdc, 0x50)
OD_ADDRESS(0x5f6860, 0x62)
type_map_square::type_map_square()
{
    clear();
}

// Evidence: The destructor is written out: retail has it directly behind the
// constructor (0x530e90, 0x530ee0) and ahead of clear (0x530f10), where an
// implicit one, emitted behind its first caller, cannot be (that caller, the
// vector deleting destructor 0x531050, follows type_random_map's
// constructor); Mac has it in the same place (0x22d02c).
VA(0x00530EE0, 0x26)
MAC_ADDRESS(0x22d02c, 0x84)
OD_ADDRESS(0x5f68e0, 0x1b)
type_map_square::~type_map_square()
{
}

// Evidence: create_zones unwinds its local template through the connection
// vector at +0xc4; the trivial vector destructor folds with the byte vector.
VA_COMPGEN_AT(h3maped, 0x0049b3b6, 0xb, IMPLICIT_DTOR, type_zone_def)

// Resets a cell to the state generation starts from: water with no
// objects, outside every zone, passable, with a reserved path, no road or
// river, and every cost and distance at RMG_CLEARED_CELL_COST.
//
// Evidence: The array constructor at 0x530e90 calls this initializer after
// constructing m_objects, and type_random_map::clear calls it for every
// allocated cell. Dreamcast has no RMG compiland, so the original method
// spelling is unknown. SoD 0x5f6910 resets the packed fields individually.
// Each layer's frame and flips are finished before the next layer. The
// connection flag is cleared between the terrain paint flag and the river
// targets.
VA(0x00530F10, 0x6F)
MAC_ADDRESS(0x22d110, 0x15c)
OD_ADDRESS(0x5f6910, 0x250)
void type_map_square::clear()
{
    m_objects.clear();
    m_tile.m_landType = eTerrainWater;
    m_tile.m_terrainFrame = WATER_BASE_FRAME;
    m_terrainFlipX = 0;
    m_terrainFlipY = 0;
    m_tile.m_riverType = eRiverNone;
    m_tile.m_riverFrame = 0;
    m_riverFlipX = 0;
    m_riverFlipY = 0;
    m_tile.m_roadType = eRoadNone;
    m_roadFrame = 0;
    m_roadFlipX = 0;
    m_roadFlipY = 0;
    m_objectEntrance = 0;
    m_coastal = 0;
    m_placementOutline = 0;
    m_passable = 1;
    m_obstacleFill = 0;
    m_pathClearance = 1;
    m_paintZoneTerrain = 0;
    m_connection.m_present = 0;
    m_riverJoinTarget = 0;
    m_riverOutletTarget = 0;
    m_nearRiver = 0;
    m_zone = RMG_NO_ZONE;
    m_connectionZone = RMG_NO_ZONE;
    m_cost = RMG_CLEARED_CELL_COST;
    m_zonePathCost = RMG_CLEARED_CELL_COST;
    m_objectDistance = RMG_CLEARED_CELL_COST;
    m_previousTile.m_x = RMG_NO_POSITION;
    m_connectionDirection = 0;
    m_blockedDirections = 0;
}

// Takes an object off the cell. When the last one goes, the cell is
// passable again and no longer an entrance. The distance to the nearest
// object resets either way.
//
// Retail bug: the search result is tested as a pointer, not against end().
// When the cell does not hold the object, find returns end(), which is not
// null, and erase(end()) shifts the elements from one past the end until it
// meets the end again, writing through memory beyond the vector. This needs
// an objects.txt whose artifacts differ in footprint. In the game's own file
// they are all alike.
//
// Evidence: Complete expands this in remove_object; its test is `test edx,
// edx` at 0x54be6d. Mac and SoD 3.1 put both methods between clear and the
// map constructor. The editor retains this one at 0x499ee8. SoD 3.1 0x5f6c00
// calls size (0x622f30) after erase and sets passability before clearing the
// entrance.
MAC_ADDRESS(0x22d26c, 0x9c)
void type_map_square::remove(type_object* object)
{
    std::vector<type_object*>::iterator entry = std::find(m_objects.begin(), m_objects.end(), object);
#if defined(HOMM3_RMG_HOTFIX)
    if (entry != m_objects.end())
#else
    if (entry)
#endif
    {
        m_objects.erase(entry);
        if (!m_objects.size()) {
            m_passable = 1;
            m_objectEntrance = 0;
        }
        m_objectDistance = RMG_CLEARED_CELL_COST;
    }
}

// The type of the cell's first object, which on an entrance cell is the
// object whose entrance it is.
//
// Evidence: Mac keeps it out of line after remove_object; SoD 3.1 retains it
// too (0x5f6cb0). Mac floodConnectionCosts (0x22dc10, 0x22dd58) and
// mark_road_distances (0x24be20, 0x24c2a0) call it at their entrance tests.
// Windows expands it. The SoD jump fits get_trigger_type returning the
// object type.
MAC_ADDRESS(0x22d308, 0x18)
TAdventureObjectType type_map_square::get_trigger_type() const
{
    TObjectType* prototype = m_objects[0]->get_link()->m_prototype;
    return TAdventureObjectType(prototype->getType());
}

// A view of one level of the generator's map, for the passes that paint a
// single plane: zone terrain, islands, rock, roads and rivers.
//
// Evidence: The one-level view constructor is written out, ahead of the
// allocating one: retail emits the class's deleting destructor (0x530f80) BEFORE the
// three-argument constructor (0x530fb0) and behind type_map_square::clear
// (0x530f10), so a body in between was the first to need the vtable, and Mac
// keeps this constructor's body in exactly that place (0x22d320, between
// clear and the three-argument constructor). VC6 expands it at its eight
// callers and /OPT:REF drops the unreferenced body, so retail has no bytes
// for it. Mac stores its fourth argument as the level count; all callers
// pass 1 through the default.
MAC_ADDRESS(0x22d320, 0x2c)
type_random_map::type_random_map(type_map_square* items, int width, int height, int levels)
{
    m_mapItems = items;
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = false;
}

// Evidence: The allocation uses the initialized dimensions. Both forms emit the exact
// retained map constructor, but using its parameters instead over-inlines
// this body into t_abstract_random_generator::t_abstract_random_generator (0x536070).
// Member dimensions preserve that caller's retail constructor call and its
// exact match; no DC counterpart exists.
VA(0x00530FB0, 0xA0)
MAC_ADDRESS(0x22d394, 0xbc)
OD_ADDRESS(0x5f6de0, 0xf7)
type_random_map::type_random_map(int width, int height, int levels)
{
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = true;
    m_mapItems = new type_map_square[m_mapWidth * m_mapHeight * m_numberLevels];
}

// Evidence: The array-delete helper for type_map_square uses the recovered
// 0x30-byte stride and delegates every element to the destructor above.
VA_COMPGEN(0x00531050, 0x58, VECTOR_DELETING_DTOR, type_map_square)

VA(0x005310B0, 0x83)
MAC_ADDRESS(0x22d450, 0x84)
OD_ADDRESS(0x5f6fc0, 0x88)
type_random_map::~type_random_map()
{
    if (m_ownsMapItems)
        delete[] m_mapItems;
}

VA(0x00531140, 0x2A)
MAC_ADDRESS(0x22d4d4, 0x60)
void type_random_map::clear()
{
    type_map_square* mapItem = m_mapItems;
    int mapItemCount = m_mapHeight * m_mapWidth * m_numberLevels;
    while (mapItemCount--) {
        mapItem->clear();
        ++mapItem;
    }
}

// Whether an object at position leaves the ground around it in one piece.
// The walk goes once round the object's outline (see update_perimeter),
// back to its first cell. A cell is open if it is on the map, passable, not
// an entrance, in the zone and of the zone's kind (land or water), and, when
// asked, on a reserved path. The object fits if the open cells form exactly
// one run: no open cell means it is walled in, two runs mean it would cut
// the open ground in two. An entrance on the outline fails at once unless
// entrances are allowed.
//
//   one run: fits      two runs: does not fit
//     . . . x x          x . . x x
//     . # # # x          x # # # x
//     . # # # x          x # # # .
//     . . . x x          x x . . .
//
//   # footprint, . open outline cell, x closed outline cell
VA(0x00531170, 0x19C)
MAC_ADDRESS(0x22d534, 0x244)
OD_ADDRESS(0x5f70e0, 0x218)
bool type_random_map::hasConnectedOutline(
    const std::vector<type_2d_vector>& outline, type_3d_point position,
    unsigned char allowEntrances, type_map_zone* zone, unsigned char requirePathClearance)
{
    unsigned int index;
    bool blocked = true;
    bool previouslyBlocked;
    bool foundBoundary = false;
    bool waterZone = zone->get_terrain() == eTerrainWater;
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    type_3d_point nearby;
    for (index = 0; index < outline.size() + 1; ++index) {
        previouslyBlocked = blocked;
        nearby = position + outline[index % outline.size()];
        if (nearby.m_x < 0 || nearby.m_x >= m_mapWidth
            || nearby.m_y < 0 || nearby.m_y >= m_mapHeight) {
            blocked = true;
        } else {
            type_map_square* item = get_square(nearby);
            if (!allowEntrances && item->is_trigger())
                return false;
            blocked = !item->is_passable() || item->is_trigger();
            if (requirePathClearance && !item->get_should_be_passable())
                blocked = true;
            if ((item->get_terrain() == eTerrainWater) != waterZone)
                blocked = true;
            // Retail bug: the next zone's ground counts as closed. An
            // object in the mouth of an unguarded passage therefore seems
            // to cut nothing off, and can plug the passage.
            if (item->get_zone_number() != zoneIndex)
                blocked = true;
        }
        if (!blocked || previouslyBlocked)
            continue;
        if (foundBoundary)
            return false;
        foundBoundary = true;
    }
    if (blocked && !foundBoundary)
        return false;
    return true;
}

// Evidence: The clipped 3x3 and 5x5 scans below write their four limits in place
// through min/max; the order differs by author: X minimum first in the map's
// own scans (Mac 0x22e2d8), Y first in the generator's (0x241f44). The map
// and its river adapter clip against the extent members; the generator's
// scans read get_width()/get_height(). Windows decides that only in
// repairWaterZoneBorders (see there); CodeWarrior scores the rest:
// clear_point 74.35 with members and 50.65 with accessors,
// markBorderObjectArea 34.12 and 52.35, openConnectionPath 43.34 and 44.82.
// A shared per-axis helper is not the source: it packs
// repairWaterZoneBorders' limits onto the min/max argument slots in both
// Windows images (frame 0x7c against retail's 0x84).

// Marks the coast: every cell of land other than rock next to water
// (diagonals included) is flagged coastal, a flag the map file keeps.
VA(0x00531310, 0x14B)
MAC_ADDRESS(0x22d778, 0x234)
void type_random_map::mark_beach()
{
    type_3d_point position;
    type_map_square* item = m_mapItems;
    type_3d_point nearby;
    for (position.m_z = 0; position.m_z < m_numberLevels; ++position.m_z) {
        nearby.m_z = position.m_z;
        for (position.m_y = 0; position.m_y < m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_mapWidth; ++position.m_x, ++item) {
                if (item->get_terrain() != eTerrainWater)
                    continue;
                type_map_square* neighbor;
                TRmgZoneBounds bounds;
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_maximumX = min(position.m_x + 2, m_mapWidth);
                bounds.m_maximumY = min(position.m_y + 2, m_mapHeight);
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        neighbor = get_square(nearby);
                        if (neighbor->get_terrain() != eTerrainWater
                            && neighbor->get_terrain() != eTerrainRock)
                            neighbor->set_beach_border(true);
                    }
                }
            }
        }
    }
}

// Measures how far each cell is from a start cell, for the connection
// paths of the start's zone. Inside the zone a step costs 1, or 10 onto
// water; reserved path cells joined to the start cost nothing, so the
// distances count from the zone's path network. A step into a neighbouring
// zone costs 10 and the flood then stays in that zone; its cells record
// the cost and the step back as their distance to this zone's border. An
// entrance whose object blocks the way is not entered.
//
// The search keeps its open cells in a vector sorted by falling cost and
// takes the cheapest from the back.
//
// An entrance that must be approached from below joins only its own row
// and the row under it:
//
//     x x x     x: no step between E and these cells
//     . E .
//     . . .
//
// Evidence: Retail 0x5407dd/0x5408a2 pass the map, a by-value position and
// a water byte; the original name is unavailable. The 0x58 frame and the
// sorted insertion agree with retail: it inserts the cost before the
// position (+0x3c6 into costs at [ebp-0x64], stride 4; +0x3de into
// positions at [ebp-0x54], stride 12), while all eight insertions of the
// other five position worklists insert the position first
// (mark_road_distances +0x2c9/+0x41a/+0x51c/+0x6f7, floodWaterZoneDistances
// +0x252, place_object +0x2b9, createRiverToJoin +0x323,
// routeRiverBedTowardExit +0x457), so this flood keeps its own insertion
// and the shared position-first helper keeps its callers. Each neighbour is
// the by-value translation of the popped position; Mac 0x22dc38..0x22dc8c
// copies both operands.
VA(0x00531460, 0x441)
MAC_ADDRESS(0x22d9ac, 0x5cc)
VA_AT(h3maped, 0x0049a318, 0x3e1)
void type_random_map::floodConnectionCosts(type_3d_point position, bool waterZone)
{
    std::vector<int> costs;
    std::vector<type_3d_point> positions;
    type_map_square* item = get_square(position);
    int zone = item->get_zone_number();
    int currentZone;
    type_3d_point currentPosition;
    type_3d_point nextPosition;
    int cost;
    int direction;
    int last;
    int currentCost;
    int first;
    int middle;
    TAdventureObjectType objectType;
    const TAdvObjectTypeTraits* traits;
    positions.push_back(position);
    costs.push_back(0);
    item->set_distance_to_center(0, type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    while (positions.size() > 0) {
        currentPosition = positions.back();
        cost = costs.back();
        item = get_square(currentPosition);
        positions.pop_back();
        costs.pop_back();
        currentZone = item->get_zone_number();
        if (currentZone == zone)
            currentCost = item->get_distance_to_center();
        else
            currentCost = item->get_distance_to_border();
        direction = RMG_DIRECTION_COUNT;
        if (item->is_trigger()) {
            objectType = item->get_trigger_type();
            traits = &akAdvObjectTypeTraits[objectType];
            if (!traits->m_approachFromAnyDirection)
                direction = RMG_FIRST_NORTHERN_DIRECTION;
        }
        while (direction--) {
            cost = currentCost + 1;
            nextPosition = currentPosition + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_mapWidth
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_mapHeight)
                continue;
            item = get_square(nextPosition);
            if (item->get_zone_number() < 0)
                continue;
            if (!item->is_passable())
                continue;
            if (item->is_trigger()) {
                objectType = item->get_trigger_type();
                traits = &akAdvObjectTypeTraits[objectType];
                if (traits->m_stopOnTrigger && !traits->m_clearedOnVisit)
                    continue;
                if (!traits->m_approachFromAnyDirection
                    && direction > RMG_DIRECTION_EAST && direction < RMG_DIRECTION_WEST)
                    continue;
            }
            if (item->get_zone_number() != zone) {
                cost = currentCost + 10;
                if (currentZone != zone && currentZone != item->get_zone_number())
                    continue;
                if (item->get_distance_to_border() <= cost)
                    continue;
                item->set_distance_to_border(cost,
                    (direction + RMG_TURN_AROUND) & TILE_DIRECTION_MASK, zone);
            } else {
                if (currentZone != zone)
                    continue;
                if (item->get_terrain() == eTerrainWater)
                    cost = currentCost + 10;
                if (item->get_distance_to_center() <= cost)
                    continue;
                if (currentCost == 0 && item->get_should_be_passable()
                    && (item->get_terrain() != eTerrainWater || waterZone))
                    cost = 0;
                item->set_distance_to_center(cost, currentPosition);
            }
            last = positions.size();
            first = 0;
            while (true) {
                middle = (last + first) >> 1;
                if (last <= first)
                    break;
                if (cost < costs[middle])
                    first = middle + 1;
                else
                    last = middle;
            }
            costs.insert(costs.begin() + middle, cost);
            positions.insert(positions.begin() + middle, nextPosition);
        }
    }
}

// Whether an object's footprint cannot stand at position. The position is
// the footprint's bottom-right cell; mask cell (x, y) lies x columns left
// of it and y rows above it:
//
//     x: 7 6 5 4 3 2 1 0
//   y 5  . . . . . . . .
//     4  . . . . . . . .
//     3  . . . . . . . .
//     2  . . . . . # # .
//     1  . . . . # # # .
//     0  . . . . # # E P     P = position, mask cell (0, 0)
//
// The footprint must lie on the map. Its entrance cells (E) and its
// impassable cells (#) need free passable ground of the zone that is not
// already an entrance; an entrance cell also must not be marked for
// obstacle fill when rejectObstacleFill is set. A generic object that can
// stand on water must have its impassable cells on water; every other
// object must keep them off it. Passable cells of the mask may lie on
// anything.
//
// Evidence: Retail checks trigger and blocked-mask cells separately, even when both
// select the same tile. Only the trigger arm observes rejectObstacleFill. The
// category-zero water rule belongs to the blocked-mask arm, not the whole
// footprint. Bounds are signed; the two mask loops use unsigned indices.
// Mac 0x22e0a0 passes all three coordinates by value. SoD 3.1 constructs
// the position once at 0x5f7bb2, keeps the anchor's level and updates
// y per row and x per cell (0x5f7be0, 0x5f7c0c). The loop indices also
// select the two mask bits in the game and the map editor (0x49a6f9).
VA(0x005318B0, 0x212)
MAC_ADDRESS(0x22dfe0, 0x2a4) // anchor-callee 0x531d29; thiscall, ret 0x18; retail-only
OD_ADDRESS(0x5f7b50, 0x230)
bool type_random_map::isPlacementBlocked(
    type_object_type_link* properties, type_3d_point position,
    int zoneIndex, unsigned char rejectObstacleFill)
{
    TObjectType& prototype = *properties->m_prototype;
    if (position.m_x < static_cast<int>(prototype.getWidth()) - 1 || position.m_x >= m_mapWidth
        || position.m_y < static_cast<int>(prototype.getHeight()) - 1 || position.m_y >= m_mapHeight)
        return true;
    unsigned int x = 0;
    unsigned int y = 0;
    type_3d_point cell;
    cell.m_z = position.m_z;
    for (y = 0; y < prototype.getHeight(); ++y) {
        cell.m_y = position.m_y - y;
        for (x = 0; x < prototype.getWidth(); ++x) {
            cell.m_x = position.m_x - x;
            type_map_square* item = get_square(cell);
            if (prototype.getBCellTrigger(x, y)) {
                if (!item->is_passable() || item->is_trigger())
                    return true;
                if (item->get_zone_number() != zoneIndex)
                    return true;
                if (rejectObstacleFill && item->get_should_be_blocked())
                    return true;
            }
            if (prototype.getBCellPassable(x, y))
                continue;
            if (!item->is_passable() || item->is_trigger())
                return true;
            if (item->get_zone_number() != zoneIndex)
                return true;
            if (item->get_terrain() == eTerrainWater) {
                if (prototype.getSlotCategory() != eCategoryGeneric
                    || !prototype.getRecommendedTerrainMask()[eTerrainWater])
                    return true;
            } else if (prototype.getSlotCategory() == eCategoryGeneric
                       && prototype.getRecommendedTerrainMask()[eTerrainWater]) {
                return true;
            }
        }
    }
    return false;
}

// Reserves a path through a cell: the cell and its eight neighbours stay
// clear of obstacles.
//
// Evidence: Mac 0x22e284 advances a three-coordinate loop position at
// -0x24..-0x1c, storing the level once, and copies all three coordinates
// into each lookup: the by-value get_square(position), as in the obstacle
// patch. The position restores the editor's 0x1c-byte frame.
VA(0x00531AD0, 0x100)
MAC_ADDRESS(0x22e284, 0x1d0)
VA_AT(h3maped, 0x0049a85d, 0xd5)
OD_ADDRESS(0x5f7e10, 0xfb)
void type_random_map::clear_point(int x, int y, int level)
{
    TRmgZoneBounds bounds;
    type_3d_point nearbyPosition;
    get_square(x, y, level)->set_should_be_passable(true);
    bounds.m_minimumX = max(x - 1, 0);
    bounds.m_minimumY = max(y - 1, 0);
    bounds.m_maximumX = min(x + 2, m_mapWidth);
    bounds.m_maximumY = min(y + 2, m_mapHeight);
    nearbyPosition.m_z = level;
    for (nearbyPosition.m_y = bounds.m_minimumY; nearbyPosition.m_y < bounds.m_maximumY; ++nearbyPosition.m_y) {
        for (nearbyPosition.m_x = bounds.m_minimumX; nearbyPosition.m_x < bounds.m_maximumX; ++nearbyPosition.m_x) {
            type_map_square* nearby = get_square(nearbyPosition);
            nearby->set_should_be_passable(true);
        }
    }
}

// Asks for an obstacle on a cell, and withdraws the path reservation from
// it and from its eight neighbours, unless they are entrances, impassable
// or water.
//
// Evidence: Mac keeps the neighbouring cell as a three-coordinate loop
// position and copies it into get_square; that lifetime also gives the
// editor's 0x24-byte frame.
VA(0x00531BD0, 0x11F)
MAC_ADDRESS(0x22e454, 0x254) // anchor-callee 0x544343; Complete-only, ret 0xc
VA_AT(h3maped, 0x0049a962, 0x101)
void type_random_map::mark_obstacle(type_3d_point position)
{
    TRmgZoneBounds bounds;
    type_3d_point nearbyPosition;
    type_map_square* item = get_square(position);
    item->set_should_be_blocked(true);
    bounds.m_minimumX = max(position.m_x - 1, 0);
    bounds.m_minimumY = max(position.m_y - 1, 0);
    bounds.m_maximumX = min(position.m_x + 2, m_mapWidth);
    bounds.m_maximumY = min(position.m_y + 2, m_mapHeight);
    nearbyPosition.m_z = position.m_z;
    for (nearbyPosition.m_y = bounds.m_minimumY; nearbyPosition.m_y < bounds.m_maximumY; ++nearbyPosition.m_y) {
        for (nearbyPosition.m_x = bounds.m_minimumX; nearbyPosition.m_x < bounds.m_maximumX; ++nearbyPosition.m_x) {
            item = get_square(nearbyPosition);
            if (!item->is_trigger() && item->is_passable()
                && item->get_terrain() != eTerrainWater)
                item->set_should_be_passable(false);
        }
    }
}

// Whether an object can stand at position in the zone: its footprint is
// free (isPlacementBlocked), it leaves the ground around it in one piece
// (hasConnectedOutline; an entrance may touch its outline only if the
// object is removed on visit and open from every side), and a visitor can
// reach its entrance from the cell below:
//
//     # # #
//     # # E      E entrance, A the approach cell: on the map, passable,
//         A      in the zone, of the zone's kind (land or water), and no
//                entrance unless its object is removed on visit
//
// Retail bug: the paths already reserved are not looked at, so a portal, a
// gate, a shipyard or a mine can be set down on one. Only paths inside a
// zone are laid again later (buildZoneConnectionPaths); a passage into the
// next zone can stay blocked.
//
// Evidence: The footprint/outline helper calls are retained, followed by an expanded
// entrance lookup one row below the trigger. Retail checks a negative zone
// separately from a different zone, then compares water membership as ints.
// The water-membership test is one more early failure return: the map
// editor's /O1 copy then keeps the shared false-return block after the first
// placement query, as retail does. Returning the comparison, directly or
// through a byte local, leaves that block at the end.
// Written as the /Od SoD 3.1 game has it (0x5f80e0): the entrance position
// default-constructed at entry and its coordinates stored from the trigger
// accessors, the zone index through get_definition(), the cell's zone and
// the zone's terrain through their getters, and the entrance object's type
// read through get_object(0)->get_link() into the same type local (the
// /Od body calls no get_trigger_type here; the editor's /O1 veto refuses the
// /Od get_trigger_type body, 10 against 9, where retail expands this chain).
VA(0x00531CF0, 0x1A5)
MAC_ADDRESS(0x22e6a8, 0x270) // anchor-callee 0x541c73; thiscall, ret 0x14; retail-only
OD_ADDRESS(0x5f80e0, 0x23f)
bool type_random_map::canPlaceObject(
    type_object_type_link* properties, type_3d_point position, type_map_zone* zone)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x5f80ec, unconfirmed in Complete):
    // This routine starts with the same two zeroed locals as the footprint
    // loop in isPlacementBlocked. Their names are inferred from that loop.
    unsigned int x = 0;
    unsigned int y = 0;
    type_3d_point entrance;
    type_map_square* item;
    TObjectType* prototype = properties->m_prototype;
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    if (isPlacementBlocked(properties, position, zoneIndex, RMG_ALLOW_OBSTACLE_ENTRANCES))
        return false;
    int objectType = prototype->getType();
    properties->update_perimeter();
    if (!hasConnectedOutline(properties->m_outline, position,
            akAdvObjectTypeTraits[objectType].m_clearedOnVisit && akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection,
            zone, RMG_IGNORE_PATH_CLEARANCE))
        return false;
    if (!prototype->hasTrigger())
        return true;
    TTilePoint trigger = prototype->getTriggerLoc();
    entrance.m_x = position.m_x - trigger.x();
    entrance.m_y = position.m_y - trigger.y();
    entrance.m_z = position.m_z;
    ++entrance.m_y;
    if (entrance.m_y >= m_mapHeight)
        return false;
    item = get_square(entrance);
    if (!item->is_passable())
        return false;
    if (item->get_zone_number() < 0)
        return false;
    if (item->get_zone_number() != zoneIndex)
        return false;
    if (item->is_trigger()) {
        objectType = item->get_object(0)->get_link()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    if ((item->get_terrain() == eTerrainWater) != (zone->get_terrain() == eTerrainWater))
        return false;
    return true;
}

// Puts an object on the map at position (its bottom-right cell). Entrance
// cells become entrances on a reserved path, impassable cells become
// impassable; both list the object. Passable cells of the mask are left
// alone, and cells off the map are skipped.
//
// Evidence: SoD 3.1 (0x5f83b0) calls get_link, set_location and the cell's
// setters. Both paths pass the object pointer to the cell's add_object
// (0x5ff250), which takes the address of its argument for push_back.
// In Complete the expanded call accounts for the pointer at [ebp-4].
// Mac 0x22e96c keeps one position local: its level set once, its row and
// column recomputed from the anchor in each loop before the bounds tests,
// then passed by value to the lookup.
VA(0x00531EA0, 0x2E6)
MAC_ADDRESS(0x22e918, 0x1c4) // anchor-callee 0x5465d9/0x535400; thiscall, ret 0x10; MAC_ABSTRACTION_FROM(tokens1:c64c4bee3e27,33.1731): unchanged body; CodeWarrior collateral of the vptr-first type_object layout proven by Mac constructor 0x2303ec
OD_ADDRESS(0x5f83b0, 0x169)
void type_random_map::place_object(type_object* object, type_3d_point position)
{
    type_3d_point nearby;
    type_map_square* item;
    unsigned int x, y;
    TObjectType* prototype = object->get_link()->m_prototype;
    object->set_location(position);
    nearby.m_z = position.m_z;
    for (y = 0; y < prototype->getHeight(); ++y) {
        nearby.m_y = position.m_y - y;
        if (nearby.m_y < 0 || nearby.m_y >= m_mapHeight)
            continue;
        for (x = 0; x < prototype->getWidth(); ++x) {
            nearby.m_x = position.m_x - x;
            if (nearby.m_x < 0 || nearby.m_x >= m_mapWidth)
                continue;
            item = get_square(nearby);
            if (prototype->getBCellTrigger(x, y)) {
                item->set_trigger(true);
                item->set_should_be_passable(true);
                item->add_object(object);
                continue;
            }
            if (prototype->getBCellPassable(x, y))
                continue;
            item->set_passable(false);
            item->add_object(object);
        }
    }
}

// The terrain painter's view of the map (TTerrainPlacementOp::TAbstractMap):
// it reads and writes each cell's terrain, frame and flips.
//
// Evidence: SoD 3.1 /Od 0x5f8580..0x5f9090: every adapter method passes
// point.x() and point.y() to get_square. The terrain getter passes four
// arguments to the tile constructor. The line getters default-construct
// their own tiles and fill each field separately.
VA(0x00532190, 0x6D)
MAC_ADDRESS(0x22eadc, 0x70)
OD_ADDRESS(0x5f8580, 0x55)
void type_random_map::setTileInfo(const TTilePoint& point, const TTileInfo& tile)
{
    type_map_square* item = get_square(point.x(), point.y());
    item->set_terrain(tile.m_terrain, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

// Changes only the terrain frame.
VA(0x00532200, 0x3C)
MAC_ADDRESS(0x22eb4c, 0x38)
OD_ADDRESS(0x5f85f0, 0x3a)
void type_random_map::setTileNum(const TTilePoint& point, unsigned int value)
{
    get_square(point.x(), point.y())->set_tile(value);
}

// Evidence: SoD 3.1 0x5f8640 constructs the point and copies it into the
// hidden result. Its callers pass unconstructed space for that result.
VA(0x00532240, 0x15)
MAC_ADDRESS(0x22eb84, 0x14)
TTilePoint type_random_map::getDimensions() const
{
    return TTilePoint(m_mapWidth, m_mapHeight);
}

// The cell's terrain, frame and both flips.
VA(0x00532260, 0x60)
MAC_ADDRESS(0x22eb98, 0x80)
OD_ADDRESS(0x5f86a0, 0x74)
TTerrainPlacementOp::TAbstractMap::TTileInfo type_random_map::getTileInfo(const TTilePoint& point) const
{
    type_map_square* item = get_square(point.x(), point.y());
    return TTileInfo(item->get_terrain(), item->get_tile_number(),
                           item->is_flipped_horizontal(), item->is_flipped_vertical());
}

// Evidence: Vtable 0x6409cc slots 5 and 6 index the 0x30-byte cell array
// with the supplied x/y point. The two signed extracts select the six-bit
// land kind and its adjacent eight-bit terrain frame from TRmgGroundTile.
VA(0x005322C0, 0x2A)
MAC_ADDRESS(0x22ec18, 0x34)
OD_ADDRESS(0x5f8740, 0x3a)
TTerrainType type_random_map::getTileTerrainType(const TTilePoint& point) const
{
    type_map_square* item = get_square(point.x(), point.y());
    return item->get_terrain();
}

VA(0x005322F0, 0x2A)
MAC_ADDRESS(0x22ec4c, 0x34)
OD_ADDRESS(0x5f8790, 0x36)
unsigned int type_random_map::getTileNum(const TTilePoint& point) const
{
    return get_square(point.x(), point.y())->get_tile_number();
}

// The road painter's view of the map (TRoadOp::TAbstractMap): each cell's
// road kind, frame and flips, and the terrain under it.
//
// Evidence: The road map's implicit destructor: its body is the inline base
// destructor (lineplacement.h), and the deleting wrapper calls it.
VA_COMPGEN(0x00532350, 0x07, IMPLICIT_DTOR, type_road_map)
MAC_COMPGEN_ADDRESS(0x24c680, 0x54, IMPLICIT_DTOR, type_road_map)

VA_COMPGEN(0x00537940, 0x23, SCALAR_DELETING_DTOR, TRoadOp__TAbstractMap)

// Evidence: Written out, ahead of the adapter's members: retail emits the class's
// deleting destructor (0x532320) and destructor (0x532350) here, behind
// type_random_map::getTileNum and ahead of setTileRoadInfo, so a constructor body in
// this place was the first to need the vtable. VC6 expands it at its caller
// (make_road) and /OPT:REF drops the body.
MAC_ADDRESS(0x22ec80, 0x18)
type_road_map::type_road_map(type_random_map* map)
{
    m_map = map;
}

VA(0x00532360, 0x6E)
MAC_ADDRESS(0x22ece0, 0x6c)
void type_road_map::setTileRoadInfo(
    const TTilePoint& point, const TTileInfo& tile)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_road_tile(tile.m_type, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

VA(0x005323D0, 0x3C)
MAC_ADDRESS(0x22ed4c, 0x3c)
OD_ADDRESS(0x5f8940, 0x41)
void type_road_map::setTileRoadType(const TTilePoint& point, TRoadType value)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_road_type(value);
}

// Evidence: Mac 0x22ed88 and SoD 3.1 /Od 0x5f89a0 place this between setLineType
// and getTileRoadInfo, in the same order as the river adapter.
// The two concrete adapter vtables share retail 0x532790. Keep both source
// methods; the river method below owns their joint ICF representative.
MAC_ADDRESS(0x22ed88, 0x3c)
TTilePoint type_road_map::getDimensions() const
{
    return m_map->getDimensions();
}

VA(0x00532410, 0x62)
MAC_ADDRESS(0x22edc4, 0xa0)
TRoadOp::TAbstractMap::TTileInfo type_road_map::getTileRoadInfo(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    TTileInfo tile;
    tile.m_type = item->get_road_type();
    tile.m_frame = item->get_road_tile();
    tile.m_flipX = item->road_is_flipped_horizontal();
    tile.m_flipY = item->road_is_flipped_vertical();
    return tile;
}

// Evidence: The four line-type and terrain reads name the cell first, as the setters
// do: the /Od SoD 3.1 game keeps a local for it in each (0x5f8a90, 0x5f8ae0,
// 0x5f9040, 0x5f9090) and calls the cell's reader through it.
VA(0x00532480, 0x2D)
MAC_ADDRESS(0x22ee64, 0x38)
TRoadType type_road_map::getTileRoadType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_road_type();
}

VA(0x005324B0, 0x2D)
MAC_ADDRESS(0x22ee9c, 0x38)
TTerrainType type_road_map::getTileTerrainType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_terrain();
}

// Evidence: The real road-painting stack construction at 0x548120 retains the
// concrete adapter vtable and this ordinary deleting wrapper naturally.
VA_COMPGEN(0x00532320, 0x21, SCALAR_DELETING_DTOR, type_road_map)

// The river painter's view of the map (TRiverOp::TAbstractMap), as the
// road painter's, with the river marks that later rivers read.
VA_COMPGEN(0x00532510, 0x07, IMPLICIT_DTOR, type_river_map)
MAC_COMPGEN_ADDRESS(0x24ce34, 0x54, IMPLICIT_DTOR, type_river_map)

VA_COMPGEN(0x00537910, 0x23, SCALAR_DELETING_DTOR, TRiverOp__TAbstractMap)

// Evidence: Vtable 0x640a3c slot 0 and the 0x08 concrete adapter layout identify this
// scalar deleting wrapper. The retained body delegates to the adapter-interface
// destructor at 0x532510 before conditionally releasing the object.
VA_COMPGEN(0x005324E0, 0x21, SCALAR_DELETING_DTOR, type_river_map)

// Evidence: Written out like the road adapter's: retail emits the class's deleting
// destructor (0x5324e0) and destructor (0x532510) here, behind
// type_road_map::getTileTerrainType and ahead of setTileRiverInfo. The /Od SoD 3.1 game
// (0x5f8b30) stores the vptr before the map pointer: assigned in the body.
MAC_ADDRESS(0x22eed4, 0x18)
type_river_map::type_river_map(type_random_map* newMap)
{
    m_map = newMap;
}

// Draws a river tile. A cell with a river becomes a place later rivers may
// join; its eight neighbours are marked as near a river, and no cell
// within two steps that has no river of its own may be a river mouth any
// more:
//
//     m m m m m     R the river cell
//     m n n n m     n near a river, and no mouth here
//     m n R n m     m no mouth here
//     m n n n m
//     m m m m m
//
// Evidence: Mac 0x22f09c..0x22f0c0 walks one point (-0x20/-0x1c) through both
// rectangles and copies it as the by-value get_square argument; scanning
// that point (rather than separate x/y counters) also gives the editor's
// first row counter its retail stack home. SoD 3.1 reuses one map-item
// pointer for both scans (0x5f8d54, 0x5f8e22). It calls set_water_source
// on the initial cell here and in setLineType (0x5f8c7e, 0x5f8f25).
VA(0x00532520, 0x205)
MAC_ADDRESS(0x22ef34, 0x35c)
void type_river_map::setTileRiverInfo(const TTilePoint& point, const TTileInfo& tile)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_river_tile(tile.m_type, tile.m_frame, tile.m_flipX, tile.m_flipY);
    item->set_water_source(tile.m_type != eRiverNone);
    if (tile.m_type != eRiverNone) {
        TRmgZoneBounds bounds;
        type_2d_point nearby;
        bounds.m_minimumX = max(static_cast<int>(point.x()) - 1, 0);
        bounds.m_minimumY = max(static_cast<int>(point.y()) - 1, 0);
        bounds.m_maximumX = min(static_cast<int>(point.x()) + 2, m_map->get_width());
        bounds.m_maximumY = min(static_cast<int>(point.y()) + 2, m_map->get_height());
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                item = m_map->get_square(nearby);
                item->set_river_adjacent(true);
            }
        }
        bounds.m_minimumX = max(static_cast<int>(point.x()) - 2, 0);
        bounds.m_minimumY = max(static_cast<int>(point.y()) - 2, 0);
        bounds.m_maximumX = min(static_cast<int>(point.x()) + 3, m_map->get_width());
        bounds.m_maximumY = min(static_cast<int>(point.y()) + 3, m_map->get_height());
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                item = m_map->get_square(nearby);
                if (item->get_river_type() == eRiverNone) {
                    item->set_water_sink(false);
                }
            }
        }
    }
}

// Changes the river kind; a cell with a river is a place to join.
VA(0x00532730, 0x57)
MAC_ADDRESS(0x22f290, 0x54) // anchor-vtable + packed-field evidence; Complete-only
OD_ADDRESS(0x5f8ee0, 0x53)
void type_river_map::setTileRiverType(const TTilePoint& point, TRiverType value)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_river_type(value);
    item->set_water_source(value != eRiverNone);
}

// Evidence: Both concrete adapter vtables share this exact size forwarding
// body.
VA(0x00532790, 0x27)
MAC_ADDRESS(0x22f2e4, 0x3c) // vtable 0x640a3c slot 3, ICF with road slot 3
TTilePoint type_river_map::getDimensions() const
{
    return m_map->getDimensions();
}

VA(0x005327C0, 0x63)
MAC_ADDRESS(0x22f320, 0xa4) // anchor-vtable + packed-field evidence; Complete-only
TRiverOp::TAbstractMap::TTileInfo type_river_map::getTileRiverInfo(const TTilePoint& point) const
{
    const type_map_square* item = m_map->get_square(point.x(), point.y());
    TTileInfo tile;
    tile.m_type = item->get_river_type();
    tile.m_frame = item->get_river_tile();
    tile.m_flipX = item->river_is_flipped_horizontal();
    tile.m_flipY = item->river_is_flipped_vertical();
    return tile;
}

// Evidence: Concrete river-adapter vtable 0x640a3c slots 5 and 6 read the
// packed river kind and underlying land kind from the wrapped map's
// 0x30-byte cell array.
VA(0x00532830, 0x2D)
MAC_ADDRESS(0x22f3c4, 0x38)
TRiverType type_river_map::getTileRiverType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_river_type();
}

VA(0x00532860, 0x2D)
MAC_ADDRESS(0x22f3fc, 0x38)
TTerrainType type_river_map::getTileTerrainType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_terrain();
}

// Writes the cell as the map file stores it, seven bytes:
//
//   terrain  frame  river  frame  road  frame  flags
//
//   flags: bit 0, 1 terrain flipped X, Y   bit 4, 5 road flipped X, Y
//          bit 2, 3 river flipped X, Y     bit 6    coastal
//
// Evidence: SoD 3.1 /Od 0x5f90e0 writes the six tile bytes through scalar
// writers and keeps one local, the flag byte.
VA(0x00532890, 0x104)
MAC_ADDRESS(0x22f434, 0x1d4)
OD_ADDRESS(0x5f90e0, 0x16e)
void type_map_square::save(TAbstractFile* outfile)
{
    write_char(outfile, m_tile.m_landType);
    write_char(outfile, m_tile.m_terrainFrame);
    write_char(outfile, m_tile.m_riverType);
    write_char(outfile, m_tile.m_riverFrame);
    write_char(outfile, m_tile.m_roadType);
    write_char(outfile, m_roadFrame);
    char flags = 0;
    if (m_terrainFlipX) {
        flags |= kCellHFlipped;
    }
    if (m_terrainFlipY) {
        flags |= kCellVFlipped;
    }
    if (m_riverFlipX) {
        flags |= kCellRiverHFlipped;
    }
    if (m_riverFlipY) {
        flags |= kCellRiverVFlipped;
    }
    if (m_roadFlipX) {
        flags |= kCellRoadHFlipped;
    }
    if (m_roadFlipY) {
        flags |= kCellRoadVFlipped;
    }
    if (m_coastal) {
        flags |= kCellBeachBorder;
    }
    write_char(outfile, flags);
}

// A zone of a template, as rmg.txt describes it.
//
// Evidence: SoD 3.1 (0x5f92b0, 0x5f92f0) and Mac both place these two
// bodies between the tile writer and choose_town. Only m_connections needs
// construction or destruction. The editor keeps find_connection immediately
// after choose_town at 0x49b3fb.
MAC_ADDRESS(0x22f608, 0x50)
type_zone_def::type_zone_def()
{
}

VA(0x005329A0, 0x32)
MAC_ADDRESS(0x22f660, 0x68)
OD_ADDRESS(0x5f92f0, 0x21)
type_zone_def::~type_zone_def()
{
}

// Draws one of the zone's allowed town types, each equally likely; with
// none allowed, the zone is neutral and nothing is drawn.
//
// Evidence: Mac 0x22f6c8. Both the zone constructor (0x22f834) and
// additional-town placement (0x248878) call it there; Windows expands it in
// both.
MAC_ADDRESS(0x22f6c8, 0xb4)
TTownType type_zone_def::choose_town()
{
    int available = 0;
    int town;
    for (town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town])
            ++available;
    }
    if (!available)
        return eTownNeutral;
    available = rand() % available;
    for (town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town] && --available < 0)
            return TTownType(town);
    }
    return eTownNeutral;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5f93f0, unconfirmed in Complete):
// The read-only search precedes the mutable one at 0x5f9480. They call
// the const and mutable subscripts at 0x623950 and 0x623980 respectively.
// Only the latter search has known callers.
OD_ADDRESS(0x5f93f0, 0x6d)
const type_zone_connection* type_zone_def::find_connection(int destinationZone) const
{
    for (unsigned int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

// The zone's connection to another template zone, or null.
//
// Evidence: The inlined search at 0x53fe7a returns an element pointer and
// its caller then tests that pointer, even on the found arm.
MAC_ADDRESS(0x22f77c, 0x48)
type_zone_connection* type_zone_def::find_connection(int destinationZone)
{
    for (unsigned int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

// A zone of the map being generated, made from a template zone. Its town
// type is drawn at once from the template's allowed towns; its size starts
// at the template's and its bounds are empty until calculateZoneBounds.
//
// Every call draws a random number when any town is allowed, so the two
// zones create_zones makes itself (a test slot and added water zones),
// whose town flags it never sets, draw or not depending on leftover memory
// (docs/reference/rmg-undefined-behavior.md).
VA(0x005329E0, 0xCF)
MAC_ADDRESS(0x22f7c4, 0xc0) // anchor-callee 0x53e149/0x53e45c; thiscall, ret 4
OD_ADDRESS(0x5f9510, 0x100)
type_map_zone::type_map_zone(type_zone_def* newSlot)
{
    m_templateZone = newSlot;
    m_alignment = newSlot->choose_town();
    m_scaledSize = newSlot->m_size;
    m_bounds.m_minimumX = 32000;
    m_bounds.m_maximumX = -32000;
    m_bounds.m_minimumY = 32000;
    m_bounds.m_maximumY = -32000;
    m_hasPrimaryTown = false;
    memset(m_objectCountByType, 0, sizeof(m_objectCountByType));
}

// Chooses whose creatures the zone's dwellings and creature rewards offer:
// the zone's own town type, or for a neutral zone one of the town types
// that suit its terrain (g_rmgTerrainTownChoices).
//
// Retail bug: the scan was meant to stop at the row's eTownNeutral end (and
// at Conflux without the expansion), but its test asks for an entry that is
// both, which none is. Every row counts four entries. A neutral zone on any
// terrain may draw the neutral end, and on all but dirt and subterranean
// ground also the row's zero fill, Castle, as its creature town.
//
// Evidence: Mac 0x22f9d8 retains this selection; place_zones calls it at
// 0x23d1b4. SoD 3.1 0x5f9650 and Complete 0x53bf8c..0x53bf98 both compare an
// entry with -1 and then 8, and count all four entries.
MAC_ADDRESS(0x22f9d8, 0xcc)
void type_map_zone::choose_dwelling_type(bool expanded)
{
    if (m_alignment != eTownNeutral) {
        m_creatureTownType = m_alignment;
    } else {
        int count;
        for (count = 0; count < RMG_TERRAIN_TOWN_CHOICE_COUNT; ++count) {
            // No entry can be both neutral and Conflux (see above).
            if (g_rmgTerrainTownChoices[m_terrain][count] == eTownNeutral && !expanded
                && g_rmgTerrainTownChoices[m_terrain][count] == eTownConflux)
                break;
        }
        if (!count)
            m_creatureTownType = eTownNeutral;
        else
            m_creatureTownType = g_rmgTerrainTownChoices[m_terrain][rand() % count];
    }
}

// Chooses the zone's terrain: its town's native terrain when the template
// asks for it and the zone has a town type, otherwise one of the template's
// allowed land terrains at random (subterranean only underground), and
// dirt when none is allowed. Underground, everything but lava becomes
// subterranean.
VA(0x00532AB0, 0x96)
MAC_ADDRESS(0x22faa4, 0x130)
void type_map_zone::choose_terrain()
{
    if (m_templateZone->m_useNativeTerrain && m_alignment != eTownNeutral) {
        m_terrain = g_rmgTownNativeTerrains[m_alignment];
    } else {
        int count = 0;
        int terrain;
        for (terrain = 0; terrain < eTerrainWater; ++terrain) {
            if (m_templateZone->m_allowedTerrain[terrain]
                && (terrain != eTerrainSubterranean || m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL))
                ++count;
        }
        if (!count) {
            m_terrain = eTerrainDirt;
        } else {
            count = rand() % count;
            for (terrain = 0; terrain < eTerrainWater; ++terrain) {
                if (m_templateZone->m_allowedTerrain[terrain]
                    && (terrain != eTerrainSubterranean || m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL)) {
                    if (count-- <= 0)
                        break;
                }
            }
            m_terrain = static_cast<TTerrainType>(terrain);
        }
    }
    if (m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL && m_terrain != eTerrainLava)
        m_terrain = eTerrainSubterranean;
}

// Evidence: The destructor releases the three member vectors in reverse
// declaration order: entrances (+0x404), boundary (+0x3f4), then distances
// (+0x3e4); retail 0x532b62/0x532b85/0x532ba6 frees each backing allocation
// and clears its three pointers. The definition is written out here: VC6
// must see its cleanup before the generator destructor at 0x537df0. An
// implicit destructor emits the same bytes later but leaves five extra
// unwind actions and a state store in that caller.
VA(0x00532B50, 0x76)
MAC_ADDRESS(0x22fbd4, 0xa0)
OD_ADDRESS(0x5f98b0, 0x6e)
type_map_zone::~type_map_zone()
{
}

// Starts the zone's row of the zone distance table: every template zone
// unreached, the zone itself at zero. Added zones (index past the template
// zones) have no column of their own.
//
// Evidence: Mac 0x22fc74 and h3maped 0x49b61b (thiscall, ret 4) keep it out
// of line, called from joinExtraZones' zone loop; the game expands it. The
// SoD jump fits this spelling.
VA_AT(h3maped, 0x0049b61b, 0x52)
MAC_ADDRESS(0x22fc74, 0x90)
void type_map_zone::init_zone_distances(int originalZones)
{
    m_zoneDistances.resize(originalZones);
    for (int column = originalZones; column--;)
        m_zoneDistances[column] = RMG_UNREACHED_COST;
    if (m_templateZone->m_zoneIndex >= originalZones)
        return;
    m_zoneDistances[m_templateZone->m_zoneIndex] = 0;
}

// Grows the zone's bounding rectangle over one map cell; the maximum
// edges are exclusive.
//
// Evidence: Mac 0x22fd04 and h3maped 0x49b66d (thiscall, the position by
// value, ret 0xc) keep it out of line for calculateZoneBounds, its only
// caller; the game expands it. The SoD jump fits this spelling.
VA_AT(h3maped, 0x0049b66d, 0x75)
MAC_ADDRESS(0x22fd04, 0xbc)
void type_map_zone::update_extent(type_3d_point position)
{
    m_bounds.m_minimumX = min(m_bounds.m_minimumX, position.m_x);
    m_bounds.m_minimumY = min(m_bounds.m_minimumY, position.m_y);
    m_bounds.m_maximumX = max(m_bounds.m_maximumX, position.m_x + 1);
    m_bounds.m_maximumY = max(m_bounds.m_maximumY, position.m_y + 1);
}

// Whether two zone sites lie close enough for the zones to touch, while
// the zones are laid out. With sizes a and b and the sites d apart:
//
//   same level:        d <= 1.1 * (a + b)
//   different levels:  d <= a + b, and the overlap a + b - d is more
//                      than half the smaller size
//
//      A-------- a --------|
//                   |-------- b --------B
//                   |<---->| overlap = a + b - d
//
// Evidence: filterZonePositions calls this predicate at 0x53b4b7 and
// 0x53b5ae; the two centre coordinates, template sizes and level comparison
// show its role. Mac 0x22fdec calls the shared two-point distance helper,
// adds this zone's size before the other's and keeps both values live
// across the level test; separate size snapshots change VC6's allocation.
VA(0x00532BD0, 0xA8)
MAC_ADDRESS(0x22fdc0, 0xc8) // anchor-callee 0x53b4b7/0x53b5ae; thiscall, ret 4
OD_ADDRESS(0x5f9a90, 0xcc)
bool type_map_zone::is_adjacent(const type_map_zone& other) const
{
    int distance = getRmgDistance(m_levelPosition, other.m_levelPosition);
    int combinedSize = m_templateZone->m_size + other.m_templateZone->m_size;
    if (other.m_levelPosition.m_z != m_levelPosition.m_z) {
        if (combinedSize < distance)
            return false;
        int minimumSize = m_templateZone->m_size;
        if (other.m_templateZone->m_size < minimumSize)
            minimumSize = other.m_templateZone->m_size;
        return combinedSize - distance > minimumSize / 2;
    }
    return 11 * combinedSize >= 10 * distance;
}

// Builds, once per prototype, the ring of cells around the object's
// footprint (its impassable and entrance cells), as offsets from its
// bottom-right cell. The walk starts under the rightmost footprint cell of
// the bottom row and goes round clockwise with the footprint on its right,
// stepping only east, south, west or north, so the corners belong to the
// ring, and it follows the footprint's edge into any notch of the mask. An
// object whose bottom row has no footprint cell gets no ring.
//
// A full 3x2 footprint gets this ring, walked clockwise from the start S.
// North is up; # is the footprint, P its bottom-right cell, o the outline.
//   o o o o o
//   o # # # o
//   o # # P o
//   o o o S o
VA(0x00532C80, 0x1BA)
MAC_ADDRESS(0x22fe88, 0x208)
OD_ADDRESS(0x5f9bf0, 0x1fa)
void type_object_type_link::update_perimeter()
{
    if (m_outline.size() > 0)
        return;
    type_2d_vector position(0, 0);
    for (position.m_x = 0; static_cast<unsigned int>(-position.m_x) < m_prototype->getWidth(); --position.m_x) {
        if (!m_prototype->getBCellPassable(-position.m_x, 0) || m_prototype->getBCellTrigger(-position.m_x, 0))
            break;
    }
    if (position.m_x == -m_prototype->getWidth())
        return;
    position.m_y = 1;
    // Dead in retail (redundant; SoD 3.1 /Od 0x5f9c98, unconfirmed in Complete):
    // The initial direction is overwritten before the first turn.
    int direction = RMG_DIRECTION_EAST;
    type_2d_vector start = position;
    type_2d_vector nearby;
    direction = RMG_DIRECTION_NORTH;
    do {
        m_outline.push_back(position);
        for (int attempts = 0; attempts < RMG_CARDINAL_DIRECTION_COUNT; ++attempts) {
            direction = (direction + RMG_TURN_LEFT) & TILE_DIRECTION_MASK;
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x > 0 || static_cast<unsigned int>(-nearby.m_x) >= m_prototype->getWidth()
                || nearby.m_y > 0 || static_cast<unsigned int>(-nearby.m_y) >= m_prototype->getHeight())
                break;
            if (m_prototype->getBCellPassable(-nearby.m_x, -nearby.m_y) && !m_prototype->getBCellTrigger(-nearby.m_x, -nearby.m_y))
                break;
        }
        position = position + g_rmgDirections[direction];
        direction = (direction + RMG_TURN_AROUND) & TILE_DIRECTION_MASK;
    } while (start != position);
}

// Builds, once per prototype, a depth for every drawn cell of the object's
// picture, which the obstacle filler compares where two pictures overlap
// (obstacle_weight). Each column is walked from the bottom row up: the
// bottom row is 1, each row up adds one, an impassable cell standing on a
// passable one starts again at 1, and a passable cell beside an impassable
// cell to its right takes that cell's depth. Flat objects (underlays) are 0
// everywhere.
//
//   one column, bottom row first:
//     y 3   .  3    passable: one more than below
//     y 2   #  2    impassable on impassable: one more
//     y 1   #  1    impassable on passable: back to 1
//     y 0   .  1    the bottom row
VA(0x00532E40, 0x19E)
MAC_ADDRESS(0x230090, 0x16c)
OD_ADDRESS(0x5f9e70, 0x178)
void type_object_type_link::buildOverlapPriorities()
{
    if (m_prioritiesInitialized)
        return;
    m_prioritiesInitialized = true;
    for (unsigned int x = 0; x < m_prototype->getWidth(); ++x) {
        int priority = !m_prototype->getBUnderlay();
        unsigned int y = 0;
        for (;;) {
            if (m_prototype->getBCellPlaced(x, y))
                m_overlapPriorities[x][y] = priority;
            if (++y >= m_prototype->getHeight())
                break;
            if (!m_prototype->getBUnderlay()) {
                if (m_prototype->getBCellPassable(x, y)) {
                    if (x > 0 && !m_prototype->getBCellPassable(x - 1, y))
                        priority = m_overlapPriorities[x - 1][y];
                    else
                        ++priority;
                } else {
                    if (m_prototype->getBCellPassable(x, y - 1))
                        priority = 1;
                    else
                        ++priority;
                }
            }
        }
    }
}

// A template of rmg.txt: its name, the map sizes it suits, its zones and,
// through them, its connections. The template owns its zones.
//
// Evidence: Mac calls this constructor out of line from the rmg.txt reader
// (0x2373bc) and keeps it beside the destructor; it constructs only the name
// and zone vector. Windows expands it at the `new` site.
MAC_ADDRESS(0x2301fc, 0x58)
type_map_def::type_map_def()
{
}

// Evidence: The generator destructor calls this body at 0x537e84, then frees
// the template. It deletes every owned zone, then destroys the zone vector
// and the name; the member offsets agree with the rmg.txt reader.
VA(0x00532FE0, 0xB4)
MAC_ADDRESS(0x230254, 0xb0)
OD_ADDRESS(0x5fa0d0, 0xb1)
type_map_def::~type_map_def()
{
    for (int zone = 0; zone < m_zones.size(); ++zone)
        delete m_zones[zone];
}

// The template's zone with an rmg.txt zone number, or null.
//
// Evidence: The rmg.txt connection reader calls this for both endpoints. It
// searches the template's pointer vector and compares each slot's first
// field; ret 4 fixes the member's one integer argument.
VA(0x005330A0, 0x3E)
MAC_ADDRESS(0x230304, 0x48)
OD_ADDRESS(0x5fa200, 0x66)
type_zone_def* type_map_def::find_zone(int zoneIndex)
{
    for (int zone = 0; zone < m_zones.size(); ++zone) {
        if (m_zones[zone]->m_zoneIndex == zoneIndex)
            return m_zones[zone];
    }
    return NULL;
}

#if !defined(HOMM3_RMG_HOTFIX)
// Whether the template seats the players: enough human zones for the
// humans, then enough human and computer zones for everyone.
//
// Retail bug: two starting zones for the same player count twice here
// but occupy one position in make_map. If the scan runs out of positions,
// it writes m_playerIndexMap[9]. The human scan also clears allSlots[8],
// the low byte of the selected template index in the Windows game.
//
// Evidence: Complete counts zones at 0x538374..0x5383fb, clears the
// flag at 0x549a6b and stores the seat at 0x549a75 or 0x549ab8.
//
// Evidence: Mac keeps this body after find_zone (0x23034c); Windows
// loadTemplates, its one caller, expands it.
MAC_ADDRESS(0x23034c, 0xa0)
bool type_map_def::hasPlayerSlots(int humanPlayers, int computerPlayers)
{
    unsigned int slot;
    int playerSlots = 0;
    for (slot = 0; slot < m_zones.size(); ++slot)
        if (m_zones[slot]->m_kind == RMG_TEMPLATE_HUMAN)
            ++playerSlots;
    if (playerSlots < humanPlayers)
        return false;
    for (slot = 0; slot < m_zones.size(); ++slot)
        if (m_zones[slot]->m_kind == RMG_TEMPLATE_COMPUTER)
            ++playerSlots;
    return playerSlots >= humanPlayers + computerPlayers;
}
#endif

#if defined(HOMM3_RMG_HOTFIX)
type_3d_point type_object::getEntrance() const
{
    const TTilePoint& trigger = m_properties->m_prototype->getTriggerLoc();
    type_3d_point position = get_location();
    position.m_x -= trigger.m_x;
    position.m_y -= trigger.m_y;
    return position;
}
#endif

// An object the generator places. It counts as a use of its prototype, so
// save writes the prototype into the map's table, until the object is
// destroyed.
VA(0x005330E0, 0x39)
MAC_ADDRESS(0x2303ec, 0x5c)
OD_ADDRESS(0x5fa370, 0x70)
type_object::type_object(type_object_type_link* newProperties)
{
    m_properties = newProperties;
    ++m_properties->m_refCount;
    m_position.m_x = RMG_NO_POSITION;
    m_position.m_y = RMG_NO_POSITION;
    m_position.m_z = RMG_NO_POSITION;
    clearPlacementMarks();
}

// Evidence: Base-object vtable 0x640a74 slot 0 retains the generated
// deleting wrapper; its non-deleting half is the shared refcount release at
// 0x5338d0.
VA_COMPGEN(0x00533120, 0x2D, SCALAR_DELETING_DTOR, type_object)

// Evidence: Vptr restoration and the property reference release at
// 0x5338d0. The body is visible to the derived destructors so the base
// cleanup expands there: base and flaggable destructors then have identical
// 13-byte bodies and the same base-vtable relocation, their ICF identity. A
// separate TU leaves a five-byte derived tail-call thunk; an explicit empty
// derived destructor adds its own vptr store as well.
VA_AT(h3maped, 0x0049bad6, 0xd) // type_black_box unwind; base vtable and reference release
VA(0x005338D0, 0x0D)
MAC_ADDRESS(0x230448, 0x58)
OD_ADDRESS(0x5fa450, 0x31)
type_object::~type_object()
{
    --m_properties->m_refCount;
}

// Forgets how the object relates to the obstacle candidate the filler is
// scoring (see obstacle_weight).
VA(0x00533150, 0x12)
MAC_ADDRESS(0x2304a0, 0x1c)
OD_ADDRESS(0x5fa490, 0x36)
void type_object::clearPlacementMarks()
{
    m_candidateCovers = false;
    m_candidateBehind = false;
    m_adjacentToCandidate = false;
    m_overlapsCandidate = false;
    m_blockedByCandidate = false;
}

// What an object does when generation drops it (destroy) and once its
// treasure group is placed (finalize). Most objects do nothing; prisons,
// keymaster's tents and quest artifacts override them.
//
// Evidence: Vtable 0x640a74 slots 1 and 2 share 0x5bc690 and 0x484620.
// SoD 3.1 keeps both behind clearPlacementMarks (0x5fa4e0, 0x5fa500).
void type_object::destroy() {}
bool type_object::finalize() { return true; }

// Writes the object record every object of the map file starts with:
//
//   x  y  level  prototype index (4 bytes)  5 zero bytes
//
// The subclasses follow it with their own fields.
VA(0x00533170, 0x79)
MAC_ADDRESS(0x2304c8, 0xfc)
OD_ADDRESS(0x5fa520, 0x85)
void type_object::write(TAbstractFile* outfile, type_release_version version)
{
    write_char(outfile, m_position.m_x);
    write_char(outfile, m_position.m_y);
    write_char(outfile, m_position.m_z);
    write_long(outfile, m_properties->m_prototypeIndex);
    char reserved[kNumObjectReserved];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// A guard: a stack of one creature type.
//
// Evidence: Mac keeps the guard constructor out of line before its writer
// (0x2305c4); make_monster (0x243470) passes the count, disposition 3 and
// the post-incremented object id in r5..r7, stored in that order. Both
// Windows images expand it.
MAC_ADDRESS(0x2305c4, 0x68)
type_monster::type_monster(type_object_type_link* properties, int count,
    int disposition, int objectId)
    : type_object(properties)
{
    m_count = count;
    m_disposition = disposition;
    m_objectId = objectId;
}

// The guard's record: from AB on its object id, then the count (2 bytes),
// the disposition, no message, may flee, grows, and two zero bytes.
VA(0x005331F0, 0xFD)
MAC_ADDRESS(0x23062c, 0x144) // anchor-vtable 0x640a84+0x0c; thiscall, ret 8; MAC_ABSTRACTION_FROM(tokens1:a32690c943d9,86.4198): the braced staging scalars are the inline scalar writers (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
void type_monster::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        write_ulong(outfile, m_objectId);
    }
    write_short(outfile, m_count);
    write_char(outfile, m_disposition);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_short(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x2515d0, 0x60, IMPLICIT_DTOR, type_monster)

// A town, owned by a player or neutral (-1), with or without a fort.
//
// Evidence: Mac keeps the town constructor out of line before its writer
// (0x230770); both town placements (0x248cb8, 0x24903c) pass the player,
// fort byte and post-incremented object id in r5..r7, stored in that
// order. Both Windows images expand it.
MAC_ADDRESS(0x230770, 0x68)
type_town::type_town(type_object_type_link* properties, int player,
    bool hasFort, int objectId)
    : type_object(properties)
{
    m_player = player;
    m_hasFort = hasFort;
    m_objectId = objectId;
}

// The town's record: from AB on its object id, the owner, four zero bytes
// (no name, garrison or custom buildings), the fort, the spell masks (two
// from AB on, one before), no events, from SoD on the alignment byte -1,
// and three zero bytes.
//
// Evidence: SoD 3.1 /Od 0x5fa860 writes the object id and the SoD byte
// through the scalar writers; its only locals are the two zero-filled
// arrays.
VA(0x005332F0, 0x16A)
MAC_ADDRESS(0x2307d8, 0x20c)
void type_town::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        write_ulong(outfile, m_objectId);
    write_char(outfile, m_player);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, m_hasFort);
    char spells[(kNumSpells + 7) / 8];
    memset(spells, 0, sizeof(spells));
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        outfile->write(spells, sizeof(spells));
    outfile->write(spells, sizeof(spells));
    write_long(outfile, 0);
    if (version >= RMG_MAP_SHADOW_OF_DEATH)
        write_char(outfile, -1);
    char reserved[kNumTownReserved];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x251570, 0x60, IMPLICIT_DTOR, type_town)

// An object a player can flag: a mine, dwelling, lighthouse or shipyard.
// The generator leaves all of them unowned.
//
// Evidence: Mac keeps this constructor out of line just before the writer
// (0x2309e4), called by the flaggable generator, the shipyard and mine
// placement; both Windows images expand it.
MAC_ADDRESS(0x2309e4, 0x38)
type_flaggable::type_flaggable(type_object_type_link* properties)
    : type_object(properties)
{
}

// The record: owner -1 (nobody) and three zero bytes.
VA(0x00533460, 0xA0)
MAC_ADDRESS(0x230a1c, 0x78) // base serialization plus unowned player and reserved bytes
OD_ADDRESS(0x5faa80, 0x54)
void type_flaggable::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, -1);
    char reserved[kNumFlaggableObjectReserved];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// An artifact or a random artifact lying on the map.
//
// Evidence: Artifact vtable 0x640ab4 is the only change from the base
// constructor. Its factory at 0x5341f0 expands this ordinary constructor
// and the base body. Mac retains the constructor called by its factory at
// 0x231dac.
MAC_ADDRESS(0x230a94, 0x38)
type_random_artifact::type_random_artifact(type_object_type_link* properties)
    : type_object(properties)
{
}

// The record: one zero byte, no message and no guard.
VA(0x00533500, 0x8A)
MAC_ADDRESS(0x230acc, 0x50)
OD_ADDRESS(0x5fabb0, 0x33)
void type_random_artifact::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x230b54, 0x60, IMPLICIT_DTOR, type_random_artifact)

// A resource pile; the map file leaves its amount to the game (zero).
//
// Evidence: The base-sized default-payload classes retain separate
// serialization vtables. The factories 0x534870/0x534970/0x534a00/0x534a90
// allocate only the base's 0x1c bytes and install 0x640ac4/0x640b24/
// 0x640b34/0x640b54 respectively; writer slot 3 shows each payload role.
MAC_ADDRESS(0x230b1c, 0x38)
type_resource_lump::type_resource_lump(type_object_type_link* properties)
    : type_random_artifact(properties)
{
}

VA_COMPGEN(0x00533590, 0x21, SCALAR_DELETING_DTOR, type_flaggable)
MAC_COMPGEN_ADDRESS(0x249c2c, 0x60, SCALAR_DELETING_DTOR, type_flaggable)

// The record: the artifact's byte, an amount of zero and four zero bytes.
VA(0x005335C0, 0xB2)
MAC_ADDRESS(0x230bb4, 0x78) // anchor-vtable 0x640ac4 slot 3; thiscall ret 8
OD_ADDRESS(0x5facb0, 0x41)
void type_resource_lump::write(TAbstractFile* outfile, type_release_version version)
{
    // Evidence: Mac calls the base type_random_artifact::write (0x230acc)
    // here.
    type_random_artifact::write(outfile, version);
    write_long(outfile, 0);
    write_long(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x251504, 0x6c, IMPLICIT_DTOR, type_resource_lump)

// A Pandora's box holding one reward: creatures, experience, gold or
// spells.
//
// Evidence: The editor emits this constructor at 0x49bdfc, before both
// destructors and write; the game retains the same order for the two
// destructors. The reward factories expand it: retail 0x534380/0x534410/
// 0x534490 allocate 0x54 bytes, install 0x640ad4, clear vector words
// +0x48/+0x4c/+0x50, and set the defaults below. Dreamcast's BlackBoxData
// and NewfullMap::readBlackBox are the game's payload and reader, not these
// generator classes.
VA_AT(h3maped, 0x0049bdfc, 0x45)
MAC_ADDRESS(0x230c2c, 0x80)
type_black_box::type_black_box(type_object_type_link* properties)
    : type_object(properties)
{
    m_creatureType = eCreatureNone;
    m_creatureCount = 0;
    m_experience = 0;
    memset(m_resources, 0, sizeof(m_resources));
}

VA_COMPGEN(0x00533680, 0x21, SCALAR_DELETING_DTOR, type_black_box)

VA_COMPGEN(0x005336B0, 0x36, IMPLICIT_DTOR, type_black_box)
MAC_COMPGEN_ADDRESS(0x251488, 0x7c, IMPLICIT_DTOR, type_black_box)

// The box's record:
//
//   no message           0                1 byte
//   experience                            4
//   spell points, morale, luck  0, 0, 0   4, 1, 1
//   resources            seven amounts    28
//   primary skills       0                4
//   secondary skills, artifacts  none     1, 1
//   spells               count, then one byte each
//   creatures            0, or 1 and the stack (type 2 bytes from AB on,
//                        1 before; count 2 bytes)
//   eight zero bytes
//
// Evidence: SoD 3.1 /Od 0x5fae90 writes every field through the scalar
// writers.
VA(0x005336F0, 0x1E0)
MAC_ADDRESS(0x230cac, 0x32c)  // MAC_ABSTRACTION_FROM(tokens1:79803ada35cf,40.7635): SoD 3.1 /Od 0x5fae90 writes the spells and creature fields through scalar writers with no staging locals; CodeWarrior gives each expanded writer its own slot (37.56).
OD_ADDRESS(0x5fae90, 0x18e)
void type_black_box::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, 0);
    write_long(outfile, m_experience);
    write_long(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    outfile->write(m_resources, sizeof(m_resources));
    write_long(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, m_spells.size());
    for (unsigned int i = 0; i < m_spells.size(); ++i)
        write_char(outfile, m_spells[i]);
    if (m_creatureType == eCreatureNone) {
        write_char(outfile, 0);
    } else {
        write_char(outfile, 1);
        if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
            write_short(outfile, m_creatureType);
        else
            write_char(outfile, m_creatureType);
        write_short(outfile, m_creatureCount);
    }
    write_long(outfile, 0);
    write_long(outfile, 0);
}

// A keymaster's tent. Its value sets the treasure its border guard keeps.
MAC_ADDRESS(0x230fd8, 0x58)
type_key_tent::type_key_tent(type_object_type_link* properties,
    type_random_map_generator* generator, int value)
    : type_object(properties), m_generator(generator), m_value(value)
{
}

// Once the tent stands, a border guard of its colour is placed in front of
// a treasure group worth up to one and a half times the tent's value, in a
// zone chosen as for a seer hut (placeKeyTentGuard). If that fails, a
// treasure of the tent's value replaces the tent.
//
// Retail bug: the replaced tent is never deleted. Its prototype keeps the
// tent's use, so the map file's prototype table may list a tent that no
// object of the map uses.
//
// Evidence: 0x5338e0 calls placeKeyTentGuard (0x54b8c0), then
// remove_object (0x54bc50), createTreasureObject (0x546190) and the
// placement, and returns without a delete; save writes every prototype
// whose use count is positive.
VA(0x005338E0, 0xD4)
MAC_ADDRESS(0x231030, 0x68)
OD_ADDRESS(0x5fb160, 0x56)
bool type_key_tent::finalize()
{
    if (m_generator->placeKeyTentGuard(this, m_value * 3 / 2))
        return true;
    m_generator->replaceObjectWithTreasure(this, m_value);
#if defined(HOMM3_RMG_HOTFIX)
    // Removed from the map, so nothing else owns it.
    delete this;
#endif
    return false;
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x251428, 0x60, IMPLICIT_DTOR, type_key_tent)

// An artifact a seer hut asks for. It carries the hut (and the hut its
// reward) until create_quest finds a place for the hut.
MAC_ADDRESS(0x231098, 0x68)
t_quest_artifact::t_quest_artifact(type_object_type_link* properties,
    type_random_map_generator* generator, type_seer_hut* seerHut,
    const type_treasure_def* definition)
    : type_random_artifact(properties), m_generator(generator),
      m_seerHut(seerHut), m_definition(definition)
{
}

// Evidence: Vtable 0x640af4 owns a pending polymorphic seer-hut object. The
// retained destructor deletes it before the ordinary artifact/base property
// release.
VA_COMPGEN(0x005339C0, 0x21, SCALAR_DELETING_DTOR, t_quest_artifact)

VA(0x005339F0, 0x58)
MAC_ADDRESS(0x231100, 0x9c)
OD_ADDRESS(0x5fb280, 0x87)
t_quest_artifact::~t_quest_artifact()
{
    if (m_seerHut)
        delete m_seerHut;
}

// Once the artifact lies on the map, the generator looks for a place for
// its seer hut and takes the hut over. Without one the hut is deleted and
// a treasure of the artifact's value replaces the artifact.
//
// Retail bug: the replaced artifact is never deleted, so its prototype stays
// in use for the map file's prototype table, as with the keymaster's tent.
//
// Evidence: 0x533a50 calls create_quest (0x54b490), whose failure path
// removes the artifact through replaceObjectWithTreasure, then deletes only
// the hut through its virtual destructor.
VA(0x00533A50, 0x33)
MAC_ADDRESS(0x2311fc, 0x78) // vtable 0x640af4 slot 2 + retained callee 0x54b490
OD_ADDRESS(0x5fb330, 0x72)
bool t_quest_artifact::finalize()
{
    if (m_generator->create_quest(this)) {
        m_seerHut = NULL;
        return true;
    }
    delete m_seerHut;
    m_seerHut = NULL;
#if defined(HOMM3_RMG_HOTFIX)
    // Replaced by a treasure (not just short of artifacts): nothing owns it.
    std::vector<type_object*>& objects = m_generator->m_objects;
    if (std::find(objects.begin(), objects.end(), this) == objects.end())
        delete this;
#endif
    return false;
}

// A seer hut asking for one artifact, with one reward: experience,
// creatures or resources.
//
// Evidence: The editor retains this constructor at 0x49c0d3 immediately
// before write.
VA_AT(h3maped, 0x0049c0d3, 0x32)
MAC_ADDRESS(0x231274, 0x5c)
type_seer_hut::type_seer_hut(type_object_type_link* properties)
    : type_object(properties)
{
    m_experience = 0;
    m_artifact = eArtifactNone;
    m_resourceType = GOLD;
    m_resourceCount = 0;
    m_creatureType = eCreatureNone;
    m_creatureCount = 0;
}

// The hut's record. From AB on the quest is spelled out; RoE seer huts only
// ever ask for one artifact:
//
//   AB and later                         RoE
//   quest 5 (bring artifacts)  1 byte    artifact  1 byte
//   count 1                    1
//   artifact                   2
//   deadline -1 (none)         4
//   three empty texts          3 x 4
//
// The reward tag selects one payload, followed by two zero bytes.
//
//   tag             payload in bytes
//    1  experience  amount 4
//   10  creatures   type 2 (RoE 1), count 2
//    5  resources   type 1, amount 4
//
// Evidence: Vtable 0x640b04. SoD 3.1 /Od 0x5fb4d0 writes the RoE artifact
// and creature bytes through the scalar writers as well.
VA(0x00533A90, 0x1E0)
MAC_ADDRESS(0x2312d0, 0x31c)  // MAC_ABSTRACTION_FROM(tokens1:f1626baa7ad9,78.7688): the braced staging scalars are the inline scalar writers (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
void type_seer_hut::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        write_char(outfile, eQuestBringArtifacts);
        write_uchar(outfile, 1);
        write_short(outfile, m_artifact);
        write_long(outfile, QUEST_NO_DEADLINE);
        write_ulong(outfile, 0);
        write_ulong(outfile, 0);
        write_ulong(outfile, 0);
    } else {
        write_char(outfile, m_artifact);
    }
    if (m_experience > 0) {
        write_char(outfile, eRewardExperience);
        write_long(outfile, m_experience);
    } else if (m_creatureType != eCreatureNone) {
        write_char(outfile, eRewardCreature);
        if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
            write_short(outfile, m_creatureType);
        } else {
            write_char(outfile, m_creatureType);
        }
        write_short(outfile, m_creatureCount);
    } else {
        write_char(outfile, eRewardResource);
        write_char(outfile, m_resourceType);
        write_long(outfile, m_resourceCount);
    }
    write_short(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x23119c, 0x60, IMPLICIT_DTOR, type_seer_hut)

// A hero in a prison. The prison's factory reserves the hero; destroy
// gives the hero back when generation drops the prison.
//
// Evidence: The factory marks the selected index in disabledHeroes before
// construction. Vtable 0x640b14 slot 1 clears that byte.
MAC_ADDRESS(0x2315ec, 0x58)
type_hero::type_hero(type_object_type_link* properties,
    type_random_map_generator* generator, THeroID heroIndex, int experience,
    int objectId)
    : type_object(properties)
{
    m_generator = generator;
    m_heroIndex = heroIndex;
    m_experience = experience;
    m_objectId = objectId;
}

VA(0x00533C70, 0x0F)
MAC_ADDRESS(0x231644, 0x18)  // factory 0x5348d0; Complete-only RMG object
OD_ADDRESS(0x5fb7a0, 0x25)
void type_hero::destroy()
{
    m_generator->set_hero_available(m_heroIndex);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x2513c8, 0x60, IMPLICIT_DTOR, type_hero)

// A prisoner has no owner. The five zeros after experience select
// the default portrait, secondary skills and army, formation 0 and
// no custom artifacts. All three records end with 16 reserved bytes.
//
//                        RoE          AB          Shadow of Death
//   before owner         -            object ID   object ID
//   experience           amount       amount      flag [amount]
//   after patrol         -            bio, sex,   bio, sex,
//                                     spell ID    flags for spells and
//                                                 primary skills
//
// Evidence: SoD 3.1 /Od 0x5fb7d0 writes the object id, experience and spell
// through the scalar writers, with no staging locals.
VA(0x00533C80, 0x1E4)
MAC_ADDRESS(0x23165c, 0x318) // anchor-vtable + ordered versioned H3M writes; ret 8
void type_hero::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        write_ulong(outfile, m_objectId);
    write_char(outfile, -1);
    write_uchar(outfile, m_heroIndex);
    write_char(outfile, 0);
    if (version >= RMG_MAP_SHADOW_OF_DEATH) {
        write_char(outfile, m_experience != 0);
        if (m_experience)
            write_ulong(outfile, m_experience);
    } else {
        write_ulong(outfile, m_experience);
    }
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, 0);
    write_char(outfile, MAP_HERO_NO_PATROL);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        write_char(outfile, 0);
        write_char(outfile, MAP_HERO_DEFAULT_SEX);
        if (version >= RMG_MAP_SHADOW_OF_DEATH) {
            write_char(outfile, 0);
            write_char(outfile, 0);
        } else {
            write_char(outfile, MAP_HERO_DEFAULT_SPELL);
        }
    }
    char reserved[kNumHeroReserved];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// A scholar, shrine, spell scroll or witch hut. Their records leave the
// choice of skill or spell to the game, except the scroll's spell.
MAC_ADDRESS(0x231974, 0x38)
type_scholar::type_scholar(type_object_type_link* properties)
    : type_object(properties)
{
}

// The reward type and its value precede six reserved bytes.
VA(0x00533E70, 0xC3)
MAC_ADDRESS(0x2319ac, 0xbc) // anchor-vtable + default serialization bytes; ret 8; MAC_ABSTRACTION_FROM(tokens1:ebe164162046,91.4894): the braced staging scalars are the inline scalar writers (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
void type_scholar::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, MAP_SCHOLAR_RANDOM_REWARD);
    write_char(outfile, 0);
    write_long(outfile, 0);
    write_short(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x251368, 0x60, IMPLICIT_DTOR, type_scholar)

MAC_ADDRESS(0x231a68, 0x38)
type_shrine::type_shrine(type_object_type_link* properties)
    : type_object(properties)
{
}

// The game picks a random spell when the first byte is eSpellNone.
// The other three bytes are padding.
VA(0x00533F40, 0xAF)
MAC_ADDRESS(0x231aa0, 0x9c) // anchor-vtable + ordered write sizes; ret 8
void type_shrine::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, eSpellNone);
    write_short(outfile, 0);
    write_char(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x251308, 0x60, IMPLICIT_DTOR, type_shrine)

// Evidence: Assigned in the body: the map editor's expansion in
// type_spell_scroll_def::create_object stores the vtable before the spell,
// which a member initializer would precede (the game's /O2 copy is the same
// either way).
MAC_ADDRESS(0x231b3c, 0x48)
type_spell_scroll::type_spell_scroll(type_object_type_link* properties, SpellID spell)
    : type_object(properties)
{
    m_spell = spell;
}

// The record: no message, then the spell as four bytes.
VA(0x00533FF0, 0xC2)
MAC_ADDRESS(0x231b84, 0xc8)
void type_spell_scroll::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, 0);
    write_uchar(outfile, m_spell);
    write_short(outfile, 0);
    write_char(outfile, 0);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x2512a8, 0x60, IMPLICIT_DTOR, type_spell_scroll)

MAC_ADDRESS(0x231c4c, 0x38)
type_witch_hut::type_witch_hut(type_object_type_link* properties)
    : type_object(properties)
{
}

// The record: from AB on, the skills the hut may teach (4 bytes); RoE
// witch huts have none.
//
// Evidence: SoD 3.1 /Od 0x5fbe40 passes the skill mask to the scalar
// writer.
VA(0x005340C0, 0x93)
MAC_ADDRESS(0x231c84, 0x68) // anchor-vtable + version guard and mask 0xefdf; ret 8
OD_ADDRESS(0x5fbe40, 0x3c)
void type_witch_hut::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        write_ulong(outfile, RMG_WITCH_HUT_ALLOWED_SKILLS);
}

// Evidence: Mac-only body: the implicit destructor CodeWarrior emits, with
// the delete flag, for slot 0 of this class's RTTI-named Mac vtable.
// Windows has no separate body: its slot 0 shares another class's deleting
// wrapper.
MAC_COMPGEN_ADDRESS(0x251248, 0x60, IMPLICIT_DTOR, type_witch_hut)

// A treasure definition: one kind of treasure the generator may draw for a
// zone (initializeObjectGenerators builds the list). It names the object
// type and subtype, a value and a weight for the draw. The subclasses
// override:
//
//   get_value      what the treasure is worth in this zone now, or
//                  RMG_TREASURE_NOT_OFFERED
//   create_object  the object to put on the map
//   is_linked      whether the object needs a second placement elsewhere
//                  (seer hut quests and keymaster's tents)
//
// The definitions, their value and their weight in the draw:
//
//   artifact            ARTIFACT, RANDOM_ART...  given          150
//   creature box        BLACK_BOX   from its creatures            3
//   experience box      BLACK_BOX   experience * 12 / 10         20
//   gold box            BLACK_BOX   gold                          5
//   spells box          BLACK_BOX   given                         2
//   dwelling            CREATURE_GENERATOR_1  from its creatures 40
//   resource pile       given       given                     given
//   prison              PRISON      given                        30
//   scholar             SCHOLAR     1500                        100
//   shrine              given       given                       100
//   witch hut           WITCH_HUT   1500                         80
//   seer, creatures     SEER        (box value - 2000) * 2 / 3    3
//   seer, experience    SEER        (amount - 2000) * 2 / 3      10
//     or gold
//   spell scroll        SPELL_SCROLL  given                      30
//   keymaster's tent    BORDER_TENT   given                      10
//
// Evidence: Called by initializeObjectGenerators at 0x538b10. The four
// argument loads, five stores, vtable relocation and `ret 0x10` show this
// constructor and the shared 0x14-byte prefix.
VA(0x00534160, 0x27)
MAC_ADDRESS(0x231cec, 0x1c)
OD_ADDRESS(0x5fbe90, 0x45)
type_treasure_def::type_treasure_def(
    TAdventureObjectType newObjectType, int newSubtype, int newValue, int newWeight)
{
    m_objectType = newObjectType;
    m_subtype = newSubtype;
    m_value = newValue;
    m_weight = newWeight;
}

// Evidence: Vtable 0x640b64 slot 2 shares the false body at 0x484d50. The
// quest and key tent definitions override it with the true body at
// 0x484620. SoD 3.1 keeps the base ahead of get_value (0x5fbef0), each
// override behind it (0x5fcf10, 0x5fd130, 0x5fd340 and 0x5fd7d0).
bool type_treasure_def::is_linked() const { return false; }

VA(0x00534190, 0x06)
MAC_ADDRESS(0x231d10, 0x8)
OD_ADDRESS(0x5fbf10, 0x1b)
int type_treasure_def::get_value(type_map_zone*, type_random_map_generator&) const
{
    return m_value;
}

VA(0x005341A0, 0x4D)
MAC_ADDRESS(0x231d18, 0x50)
type_object* type_treasure_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_object(properties);
}

MAC_ADDRESS(0x231d68, 0x44)
type_artifact_def::type_artifact_def(TAdventureObjectType objectType, int value)
    : type_treasure_def(objectType, 0, value, 150)
{
}

VA(0x005341F0, 0x53)
MAC_ADDRESS(0x231dac, 0x50)
type_object* type_artifact_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_random_artifact(properties);
}

// A Pandora's box of creatures of one type: as many as the creature level's
// value buys at the creature's AI value, rounded to a round number (to tens
// above 50, to fives above 12, to twos above 5).
VA(0x00534250, 0xB5)
MAC_ADDRESS(0x231dfc, 0x108)
OD_ADDRESS(0x5fc0d0, 0xdd)
type_black_box_creature_def::type_black_box_creature_def(TCreatureType newCreatureType)
    : type_treasure_def(BLACK_BOX, 0, -1, 3)
{
    m_creatureType = newCreatureType;
    int value = g_rmgCreatureValueByLevel[akCreatureTypeTraits[m_creatureType].level];
    m_creatureCount = value / akCreatureTypeTraits[m_creatureType].AI_value;

    if (m_creatureCount > 50)
        m_creatureCount = ((m_creatureCount + 5) / 10) * 10;
    else if (m_creatureCount > 12)
        m_creatureCount = ((m_creatureCount + 2) / 5) * 5;
    else if (m_creatureCount > 5)
        m_creatureCount = ((m_creatureCount + 1) / 2) * 2;
}

// Offered only in zones whose creatures are the creature's town's (see
// choose_dwelling_type). The creatures' AI value grows with the share of
// main towns of their town type on the map:
//
//   value = AI value * count * (1 + towns of the type / all main towns)
//
// Evidence: Creature-definition vtable 0x640b7c slot 1. The zone test reads
// +8 (the zone's creature town), and the weighting uses the generator's
// main-town counts.
VA(0x00534310, 0x64)
MAC_ADDRESS(0x231f04, 0x6c)
OD_ADDRESS(0x5fc1f0, 0xa2)
int type_black_box_creature_def::get_value(
    type_map_zone* zone, type_random_map_generator& generator) const
{
    TTownType alignment = akCreatureTypeTraits[m_creatureType].townType;
    if (alignment != zone->get_dwelling_type())
        return RMG_TREASURE_NOT_OFFERED;
    int value = akCreatureTypeTraits[m_creatureType].AI_value * m_creatureCount;
    int zoneCount = 0;
    int alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator.get_castle_count(alignment);
    zoneCount = generator.get_castle_count();
    if (zoneCount > 0)
        value += value * alignmentCount / zoneCount;
    return value;
}

VA(0x00534380, 0x85)
MAC_ADDRESS(0x231f70, 0x6c)
OD_ADDRESS(0x5fc2c0, 0x92)
type_object* type_black_box_creature_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties);
    object->add_creatures(m_creatureType, m_creatureCount);
    return object;
}

// The experience, gold and spells boxes.
//
// Evidence: Mac 0x231fdc and its four callers show a one-argument
// constructor: the value is experience * 12 / 10 (mulli 12, then /10). The
// gold box, prison, and seer-hut experience/gold constructors below follow
// their Mac bodies and argument registers the same way.
MAC_ADDRESS(0x231fdc, 0x70)
type_black_box_experience_def::type_black_box_experience_def(int experience)
    : type_treasure_def(BLACK_BOX, 0, experience * 12 / 10, 20)
{
    this->m_experience = experience;
}

VA(0x00534410, 0x7F)
MAC_ADDRESS(0x23204c, 0x64)
OD_ADDRESS(0x5fc3e0, 0x8b)
type_object* type_black_box_experience_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties);
    object->add_experience(m_experience);
    return object;
}

MAC_ADDRESS(0x2320b0, 0x58)
type_black_box_gold_def::type_black_box_gold_def(int gold)
    : type_treasure_def(BLACK_BOX, 0, gold, 5)
{
    this->m_gold = gold;
}

VA(0x00534490, 0x84)
MAC_ADDRESS(0x232108, 0x6c)
OD_ADDRESS(0x5fc4e0, 0x8d)
type_object* type_black_box_gold_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties);
    object->addResource(GOLD, m_gold);
    return object;
}

MAC_ADDRESS(0x232174, 0x78)
type_black_box_spells_def::type_black_box_spells_def(int value, int minimumLevel, int maximumLevel, TSpellSchool schoolMask)
    : type_treasure_def(BLACK_BOX, 0, value, 2)
{
    this->m_minimumLevel = minimumLevel;
    this->m_maximumLevel = maximumLevel;
    this->m_schoolMask = schoolMask;
}

// The box holds every spell of its levels and schools that maps do not
// disable by default, highest level first.
//
// Evidence: SoD 3.1 at 0x5fc600 saves the current spell's traits and checks
// the exclusion flag, level and school separately before add_spell.
VA(0x00534520, 0x267)
MAC_ADDRESS(0x2321ec, 0xc0) // anchor-vtable 0x640ba0 slot 0; object vptr 0x640ad4; ret 0xc
OD_ADDRESS(0x5fc600, 0x107)
type_object* type_black_box_spells_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties);
    long spell;
    for (int level = m_maximumLevel; level >= m_minimumLevel; --level) {
        for (spell = 0; spell < kNumSpells; ++spell) {
            const TSpellTraits& traits = akSpellTraits[spell];
            if (traits.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
                continue;
            if (traits.m_level != level)
                continue;
            if (!(traits.m_school & m_schoolMask))
                continue;
            object->add_spell(static_cast<SpellID>(spell));
        }
    }
    return object;
}

// A flaggable treasure; the creature dwellings are the only kind.
//
// Evidence: Mac 0x2322ac forwards r4..r7 to the treasure constructor
// untouched; its only caller 0x232334 (the dwelling constructor) loads 17,
// subtype, -1, 40.
MAC_ADDRESS(0x2322ac, 0x38)
type_flaggable_def::type_flaggable_def(TAdventureObjectType objectType, int subtype, int value, int weight)
    : type_treasure_def(objectType, subtype, value, weight)
{
}

// Evidence: Both dwelling-definition tables share this flaggable-object
// factory.
VA(0x00534790, 0x53)
MAC_ADDRESS(0x2322e4, 0x50)
type_object* type_flaggable_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_flaggable(properties);
}

MAC_ADDRESS(0x232334, 0x48)
type_map_dwelling_def::type_map_dwelling_def(int subtype)
    : type_flaggable_def(CREATURE_GENERATOR_1, subtype, -1, 40)
{
}

// A creature dwelling is offered, like a creature box, only in zones of
// its creatures' town. Its value is a week's growth at the creatures' AI
// value, raised like the box's by the share of main towns of the type, plus
// half the AI value for each such town:
//
//   value = AI value * growth * (1 + towns of the type / all main towns)
//           + AI value * towns of the type / 2
//
// Evidence: SoD 3.1 (0x5fc8c1, 0x5fc8f8, 0x5fc903) reads the zone and both
// counts through the same methods as the creature valuation.
VA(0x005347F0, 0x79)
MAC_ADDRESS(0x23237c, 0x88)
OD_ADDRESS(0x5fc880, 0xc7)
int type_map_dwelling_def::get_value(type_map_zone* zone, type_random_map_generator& generator) const
{
    TCreatureType creatureType = gCreatureGenerator1Types[m_subtype];
    const TCreatureTypeTraits& creature = akCreatureTypeTraits[creatureType];
    int growth = creature.growthRate;
    TTownType alignment = creature.townType;
    if (alignment != zone->get_dwelling_type())
        return RMG_TREASURE_NOT_OFFERED;

    int value = creature.AI_value * growth;
    int zoneCount = 0;
    int alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator.get_castle_count(alignment);
    zoneCount = generator.get_castle_count();
    if (zoneCount > 0)
        value += value * alignmentCount / zoneCount;
    value += creature.AI_value * alignmentCount / 2;
    return value;
}

MAC_ADDRESS(0x232404, 0x38)
type_resource_lump_def::type_resource_lump_def(TAdventureObjectType objectType, int subtype, int value, int weight)
    : type_treasure_def(objectType, subtype, value, weight)
{
}

// Evidence: Resource-definition table 0x640bc4 constructs the base-sized
// resource object and replaces its vptr with 0x640ac4 after the base call.
VA(0x00534870, 0x53)
MAC_ADDRESS(0x23243c, 0x50) // anchor-definition table + allocated-object vptr; ret 0xc
type_object* type_resource_lump_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_resource_lump(properties);
}

MAC_ADDRESS(0x23248c, 0x58)
type_prison_def::type_prison_def(int experience, int value)
    : type_treasure_def(PRISON, 0, value, 30)
{
    this->m_experience = experience;
}

// A prison reserves a hero the map does not use yet (pick_hero); with none
// left there is no prison.
//
// Evidence: Prison-definition table 0x640bd0 selects this factory, which
// expands the 0x2c-byte object's constructor with the definition's
// experience and the next generator id. SoD 3.1 passes the result of
// getNextObjectId() by value as the last argument; the constructor at
// 0x5fb6b0 stores it after experience.
VA(0x005348D0, 0x93)
MAC_ADDRESS(0x2324e4, 0x84) // anchor-definition/object vtables + pick_hero
OD_ADDRESS(0x5fcac0, 0xa3)
type_object* type_prison_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    THeroID heroIndex = generator.pick_hero();
    if (heroIndex == eHeroNone)
        return NULL;
    return new type_hero(properties, &generator,
        heroIndex, m_experience, generator.getNextObjectId());
}

MAC_ADDRESS(0x232568, 0x48)
type_scholar_def::type_scholar_def()
    : type_treasure_def(SCHOLAR, 0, 1500, 100)
{
}

// Evidence: Scholar-definition table 0x640bdc selects object vtable
// 0x640b24.
VA(0x00534970, 0x53)
MAC_ADDRESS(0x2325b0, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_scholar_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_scholar(properties);
}

VA(0x005349D0, 0x29)
MAC_ADDRESS(0x232600, 0x44)
OD_ADDRESS(0x5fcc70, 0x35)
type_shrine_def::type_shrine_def(TAdventureObjectType newObjectType, int newValue)
    : type_treasure_def(newObjectType, 0, newValue, 100)
{
}

// Evidence: Shrine-definition table 0x640be8 selects object vtable
// 0x640b34.
VA(0x00534A00, 0x53)
MAC_ADDRESS(0x232644, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_shrine_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_shrine(properties);
}

VA(0x00534A60, 0x25)
MAC_ADDRESS(0x232694, 0x48)
OD_ADDRESS(0x5fcd60, 0x32)
type_witch_hut_def::type_witch_hut_def()
    : type_treasure_def(WITCH_HUT, 0, 1500, 80)
{
}

// Evidence: Witch-hut definition 0x640bf4 selects object vtable 0x640b54.
VA(0x00534A90, 0x53)
MAC_ADDRESS(0x2326dc, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_witch_hut_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_witch_hut(properties);
}

// The seer hut treasures: the hut stands for its reward of creatures,
// experience or gold, and the treasure drawn is the artifact it asks for
// (a random artifact carrying the hut). Each is tied to one seer hut
// prototype (questIndex) and offered only while that prototype is the
// generator's current one and enough quest artifacts are left. The value is
// the reward's less 2000, times two thirds.
MAC_ADDRESS(0x23272c, 0x50)
type_quest_creature_def::type_quest_creature_def(TCreatureType creatureType, int questIndex)
    : type_black_box_creature_def(creatureType)
{
    m_objectType = SEER;
    m_subtype = questIndex;
}

VA(0x00534AF0, 0x9E)
MAC_ADDRESS(0x23277c, 0x68)
OD_ADDRESS(0x5fce90, 0x65)
int type_quest_creature_def::get_value(type_map_zone* zone, type_random_map_generator& generator) const
{
    if (generator.get_seer_hut_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator.isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    int value = type_black_box_creature_def::get_value(zone, generator);
    return (value - 2000) * 2 / 3;
}

bool type_quest_creature_def::is_linked() const { return true; }

// Evidence: The hut's creature reward goes through its setter, as the /Od
// SoD 3.1 game has it (0x5fcf30 calls 0x602710), in place of a count local
// and two field stores. The last two loads also depend on the declarations
// visible in this unit: declaring the noise records and their helper (see
// subdivideRmgNoiseRegion) in rmg.h exchanges ECX and EDX at +0xcb in
// Complete. SoD emits the same factory either way.
VA(0x00534B90, 0xE7)
MAC_ADDRESS(0x2327ec, 0xa4) // anchor-vtable + canonical hut/wrapper allocations; ret 0xc
OD_ADDRESS(0x5fcf30, 0xf4)
type_object* type_quest_creature_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator.selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, &generator, seerHut, this);
    seerHut->add_creatures(m_creatureType, m_creatureCount);
    return object;
}

MAC_ADDRESS(0x232890, 0x70)
type_quest_experience_def::type_quest_experience_def(int experience, int questIndex)
    : type_treasure_def(SEER, questIndex, (experience - 2000) * 2 / 3, 10)
{
    this->m_experience = experience;
}

// Evidence: Seer-hut definition tables 0x640c0c and 0x640c18 share this
// ICF body. Both classes exist independently and use the same availability
// checks: current prototype at +0xf58, then the low-artifact flag at
// +0x10b4.
VA(0x00534C80, 0x34)
MAC_ADDRESS(0x232900, 0x34)
int type_quest_experience_def::get_value(type_map_zone*, type_random_map_generator& generator) const
{
    if (generator.get_seer_hut_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator.isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_quest_experience_def::is_linked() const { return true; }

VA(0x00534CC0, 0xE1)
MAC_ADDRESS(0x23293c, 0x9c)
OD_ADDRESS(0x5fd150, 0xed)
type_object* type_quest_experience_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator.selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, &generator, seerHut, this);
    seerHut->add_experience(m_experience);
    return object;
}

MAC_ADDRESS(0x2329d8, 0x70)
type_quest_gold_def::type_quest_gold_def(int gold, int questIndex)
    : type_treasure_def(SEER, questIndex, (gold - 2000) * 2 / 3, 10)
{
    this->m_gold = gold;
}

MAC_ADDRESS(0x232a48, 0x34)
int type_quest_gold_def::get_value(type_map_zone*, type_random_map_generator& generator) const
{
    if (generator.get_seer_hut_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator.isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_quest_gold_def::is_linked() const { return true; }

VA(0x00534DB0, 0xE8)
MAC_ADDRESS(0x232a84, 0xa4)
OD_ADDRESS(0x5fd360, 0xef)
type_object* type_quest_gold_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator.selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, &generator, seerHut, this);
    seerHut->setResourceReward(GOLD, m_gold);
    return object;
}

// A spell scroll of one level. create_object draws one of the level's
// spells that has a school and that maps do not disable by default; a level
// without such a spell would divide by zero.
VA(0x00534EA0, 0x30)
MAC_ADDRESS(0x232b28, 0x58)
OD_ADDRESS(0x5fd490, 0x3c)
type_spell_scroll_def::type_spell_scroll_def(int newSpellLevel, int newValue)
    : type_treasure_def(SPELL_SCROLL, 0, newValue, 30)
{
    m_spellLevel = newSpellLevel;
}

VA(0x00534ED0, 0xC3)
MAC_ADDRESS(0x232b80, 0x108)
OD_ADDRESS(0x5fd4e0, 0x15d)
type_object* type_spell_scroll_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    int count = 0;
    const TSpellTraits* traits;
    int spell;
    for (spell = 0; spell < kNumSpells; ++spell) {
        traits = &akSpellTraits[spell];
        if (traits->m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
            continue;
        if (traits->m_school == const_invalid_school)
            continue;
        if (traits->m_level != m_spellLevel)
            continue;
        ++count;
    }
    count = rand() % count;
    for (spell = 0; spell < kNumSpells; ++spell) {
        traits = &akSpellTraits[spell];
        if (traits->m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
            continue;
        if (traits->m_school == const_invalid_school)
            continue;
        if (traits->m_level != m_spellLevel)
            continue;
        if (count-- <= 0)
            break;
    }
    return new type_spell_scroll(properties, static_cast<SpellID>(spell));
}

// A keymaster's tent of one colour, offered only while that colour is the
// generator's next free one.
MAC_ADDRESS(0x232c88, 0x4c)
type_key_tent_def::type_key_tent_def(int subtype, int value)
    : type_treasure_def(BORDER_TENT, subtype, value, 10)
{
}

VA(0x00534FA0, 0x21)
MAC_ADDRESS(0x232cd4, 0x20)
OD_ADDRESS(0x5fd790, 0x30)
int type_key_tent_def::get_value(type_map_zone*, type_random_map_generator& generator) const
{
    if (generator.get_border_tent_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_key_tent_def::is_linked() const { return true; }

// Evidence: Definition vtable 0x640c30 slot 0 constructs the concrete
// 0x24-byte tent. The generator is the second factory argument; +0x20
// receives m_value, not the colour (that is already in its properties).
VA(0x00534FD0, 0x64)
MAC_ADDRESS(0x232cfc, 0x70)
OD_ADDRESS(0x5fd810, 0x81)
type_object* type_key_tent_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    return new type_key_tent(properties, &generator, m_value);
}

// A treasure group: a few objects and perhaps their guard, put together on
// a 16x16 scratch map of dirt before the group is placed on the real map in
// one piece. The first object goes in by place_object, each further one
// next to an entrance already there (place_treasure), and the guard last,
// in front of an entrance (place_monster).
//
//       x=0                 15
//   y=0  +-------------------+
//        |                   |
//        |      # # #        |   # footprints, E entrances, G the guard
//        |    # # E . # E    |
//        |      G . . . .    |
//        |                   |
//   y=15 +-------------------+
//
// Evidence: Mac 0x232d6c and editor 0x49ce04 are retained out-of-line bodies
// placed between the key-tent factory and clear, so this is an ordinary
// source definition there: Mac calls it from every group owner, the editor's
// /O1 callers call its copy, and the game expands it (its unreferenced copy
// is not linked).
MAC_ADDRESS(0x232d6c, 0x104)
type_treasure_block::type_treasure_block()
    : m_map(RMG_TREASURE_GROUP_MAP_SIZE, RMG_TREASURE_GROUP_MAP_SIZE, 1)
{
    m_hasGuard = false;
    m_ready = false;
    clear();
}

// Empties the group without deleting its objects: the scratch map is reset
// and every cell is plain dirt again.
//
// Evidence: The role and ownership show in 0x547360 and 0x5466e0.
// Reading the dimensions through get_width()/get_height() gives two more /Ob2
// sites that keep both _Destroy calls out of line here; their product
// without width/height locals costs 130, so destroy still expands this body
// in assembleTreasureGroup and place_treasures. The canonical
// two-coordinate lookup expands here but is called by retail clear copies at
// 0x547625/0x547717. Keep its one ordinary body in this TU. The cell count
// is height * width, outermost extent first, as in the game's
// levels * height * width map buffer sizes.
VA(0x00535040, 0xC6)
MAC_ADDRESS(0x232e70, 0xa8) // anchor-callee 0x5473d2; thiscall, ret 0; retail-only
OD_ADDRESS(0x5fda80, 0x91)
void type_treasure_block::clear()
{
    int count;
    type_map_square* item;

    m_objects.clear();
    m_outline.clear();
    m_map.clear();
    m_hasGuard = false;
    m_ready = false;
    item = m_map.get_square(0, 0);
    count = m_map.get_height() * m_map.get_width();
    while (count--) {
        item->set_terrain(eTerrainDirt, 0, false, false);
        ++item;
    }
}

// Gives up the group: each object undoes its reservation (a prison its
// hero) and is deleted, and the group is emptied.
//
// Evidence: Mac 0x232f18 follows clear and precedes the outline code. Its
// object loop calls destroy, reloads the object, then deletes it.
MAC_ADDRESS(0x232f18, 0xac)
void type_treasure_block::destroy()
{
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        m_objects[index]->destroy();
        delete m_objects[index];
    }
    clear();
}

// Dead in retail (never called; SoD 3.1 /Od 0x5fdc50, unconfirmed in Complete):
// The entry at 0x403b11 leads to an empty member. It saves this, takes
// no stack arguments and returns without setting a result. There are no
// other references. Its owner is inferred from the surrounding group
// methods (destroy, mark_perimeter and place_monster). The original
// name and purpose are unknown.
OD_ADDRESS(0x5fdc50, 0x13)
void type_treasure_block::unusedMember()
{
}

// Marks the group ready to place and flags its outline cells on the
// scratch map.
//
// Evidence: Mac 0x232fc4. Its callers are assembleTreasureGroup,
// create_quest and placeKeyTentGuard; Windows expands the loop in them.
// The map-item result is a named pointer: retail uses that complete address
// both in the editor's body and in the game's expansions.
MAC_ADDRESS(0x232fc4, 0x64)
void type_treasure_block::mark_perimeter()
{
    m_ready = true;
    for (unsigned int index = 0; index < m_outline.size(); ++index) {
        type_map_square* item = m_map.get_square(m_outline[index].m_x, m_outline[index].m_y);
        item->set_perimeter(true);
    }
}

// Puts the guard in front of the group. First every free cell from which
// an entrance can be entered becomes a request for the guard, and the
// cells around a request lose their path reservation:
//
//   any side         from below only     # footprint, E entrance,
//     r r r            # # #             r a request for the guard
//     r E r            # # E r
//     r r r              r r r
//
// The guard then goes on a random cell of the group's outline that is a
// request and where it fits, and the ground around its entrance is
// reserved again so that the guard can be reached: its eight neighbours
// (for a border guard only those that are not requests) and the cells
// beyond them that are not requests. Each cell shows the direction that
// opened it; north is up:
//
//   5 5 6 7 7
//   5 5 6 7 7
//   4 4 G 0 0
//   3 3 2 1 1
//   3 3 2 1 1
//
// Retail bug: the guard's entrance is found with the trigger offset of the
// group's last object, not the guard's own. When that object's entrance is
// not its bottom-right cell, the reserved ground is shifted from the guard
// by the difference, and a way to one of the treasures can stay open where
// the guard does not reach.
//
// Evidence: 0x535150 keeps the last object's prototype in ebx and 0x535405,
// after the guard's place_object, subtracts its trigger at +0x2c/+0x30.
// Written as the /Od SoD 3.1 game has it (0x5fdd10, byte-equal at /Od): the locals up front in its frame
// order (index, object, entrance, trigger cell, position, scan point,
// direction, prototype, one cell pointer, the guard's properties), the
// entrance and guard point translated by field subtractions, the outline
// filter through the two-coordinate lookup, the guard point and the
// neighbour default-constructed where they are first needed, both point
// additions as point + direction (operator+(type_2d_point, type_2d_vector): the
// direction table is a type_2d_vector array), the index reused as the fan
// count and the guard offset stored field by field. The game's final
// direction comparison names the adjacent shipyard table at the same
// physical address as g_rmgDirections+0x40.
VA(0x00535110, 0x4AB)
MAC_ADDRESS(0x233028, 0x6a8) // anchor-callee 0x546843; thiscall, ret 4
VA_AT(h3maped, 0x0049cf34, 0x393)
OD_ADDRESS(0x5fdd10, 0x591)
bool type_treasure_block::place_monster(type_object* guard)
{
    update_perimeter();

    unsigned int index;
    type_object* object;
    type_3d_point entrance;
    TTilePoint triggerCell;
    type_3d_point position;
    type_2d_point scanPosition;
    int direction;
    // The last object's prototype, read again for the guard (see above).
    TObjectType* prototype;
    type_map_square* item;
    type_object_type_link* guardProperties;

    for (index = 0; index < m_objects.size(); ++index) {
        object = m_objects[index];
        prototype = object->get_link()->m_prototype;
        entrance = object->get_location();
        // Retail bug: an object with two entrances, such as the magic
        // spring, is taken to have only the right one. The other can stay
        // open, and a hero then uses the spring without meeting the guard.
        triggerCell = prototype->getTriggerLoc();
        entrance.m_x -= triggerCell.x();
        entrance.m_y -= triggerCell.y();
        if (akAdvObjectTypeTraits[prototype->getType()].m_approachFromAnyDirection)
            direction = RMG_DIRECTION_COUNT;
        else
            direction = RMG_FIRST_NORTHERN_DIRECTION;
        while (direction--) {
            position = entrance + g_rmgDirections[direction];
            item = m_map.get_square(position);
            if (item->is_trigger() || !item->is_passable())
                continue;
            item->set_should_be_blocked(true);
            for (scanPosition.m_x = position.m_x - 1; scanPosition.m_x <= position.m_x + 1; ++scanPosition.m_x) {
                for (scanPosition.m_y = position.m_y - 1; scanPosition.m_y <= position.m_y + 1; ++scanPosition.m_y) {
                    item = m_map.get_square(scanPosition);
                    if (item->is_passable() && !item->is_trigger())
                        item->set_should_be_passable(false);
                }
            }
        }
    }

    guardProperties = guard->get_link();
    index = m_outline.size();
    position.m_z = 0;
    while (index--) {
        position.m_x = m_outline[index].m_x;
        position.m_y = m_outline[index].m_y;
        item = m_map.get_square(position.m_x, position.m_y);
        if (!item->get_should_be_blocked() || !object_fits(guardProperties, position))
            m_outline.erase(m_outline.begin() + index);
    }
    if (!m_outline.size())
        return false;

    type_2d_point guardPosition;
    index = rand() % m_outline.size();
    guardPosition.m_x = m_outline[index].m_x;
    guardPosition.m_y = m_outline[index].m_y;
    place_object(guard, guardPosition);
    triggerCell = prototype->getTriggerLoc();
    guardPosition.m_x -= triggerCell.x();
    guardPosition.m_y -= triggerCell.y();

    type_2d_point point;
    int guardType = guardProperties->m_prototype->getType();
    for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
        point = guardPosition + g_rmgDirections[direction];
        item = m_map.get_square(point);
        if (!item->is_passable())
            continue;
        if (guardType == BORDER_GUARD && item->get_should_be_blocked())
            continue;
        item->set_should_be_passable(true);
        int fanDirection;
        if (direction & 1) {
            fanDirection = (direction + RMG_DIRECTION_COUNT - 1) & TILE_DIRECTION_MASK;
            index = 3;
        } else {
            fanDirection = direction;
            index = 1;
        }
        while (index--) {
            scanPosition = point + g_rmgDirections[fanDirection];
            if (scanPosition.m_x >= 0 && scanPosition.m_x < m_map.get_width()
                && scanPosition.m_y >= 0 && scanPosition.m_y < m_map.get_height()) {
                item = m_map.get_square(scanPosition);
                if (!item->get_should_be_blocked() && !item->get_should_be_passable() && item->is_passable())
                    item->set_should_be_passable(true);
            }
            fanDirection = (fanDirection + 1) & TILE_DIRECTION_MASK;
        }
    }
    m_guardPosition.m_x = guardPosition.m_x;
    m_guardPosition.m_y = guardPosition.m_y;
    m_hasGuard = true;
    m_outline.clear();
    update_extents();
    update_perimeter();
    return true;
}

// Whether an object fits at position on the group's scratch map. Around its
// entrance E:
//
//     n n n     n  no other entrance, for an object approached from below
//     p E p     p  an entrance here must belong to a pickup (removed on
//     p p p        visit and open from every side)
//
// A guard's footprint must be free, and at least one of its eight
// neighbours must be open ground that is not a request for a guard; any
// other object's footprint must be free and its entrance not on a request.
//
// Evidence: Mac 0x233700..0x233734 copies the trigger before translating the shared
// origin. Its three point sums and surface queries retain the canonical
// point/map/accessor path. Scalar origins fall short in the game; the
// shared translated origin plus the surface overload recovers all 505 bytes.
// Mac 0x2338d0..0x233a28 handles MONSTER/BORDER_GUARD before other types and
// uses direct failure returns. That order also recovers all 401 editor bytes
// while keeping the game exact. The generic-first model
// needed a source goto to match the game and still misplaced the editor's
// merged failure block; no goto is needed with the native arm order.
// Both Windows builds reproduce the direct-return model. Keep direction<8
// and direction==8: retail's adjacent shipyard-table symbol in the final
// CMP is the same address as the one-past-end direction pointer.
// The neighbour's type is read through get_object(0)->get_link(), the
// chain the /Od canPlaceObject and canPlaceTreasureGroup spell at their
// entrance tests; Mac expands it here (its const vector data() call at
// +0x1b0) where it calls get_trigger_type out of line elsewhere.
// SoD 3.1 0x5fe885..0x5fe8ca constructs the trigger and two points,
// then subtracts the trigger's x() and y(). All three scans assign
// origin + direction to the same point and pass it to the point overload
// of get_square (0x5fe938, 0x5fe9af, 0x5feaba).
VA(0x005355E0, 0x1F9)
MAC_ADDRESS(0x2336d0, 0x374) // anchor-callee 0x535ab9; thiscall, ret 0x10
OD_ADDRESS(0x5fe860, 0x2e6)
bool type_treasure_block::object_fits(type_object_type_link* properties,
    type_3d_point position)
{
    TObjectType* prototype = properties->m_prototype;
    int objectType = prototype->getType();
    int direction;
    TTilePoint trigger;
    type_2d_point origin;
    type_2d_point nearby;
    type_object* neighbor;
    int neighborType;
    type_map_square* item;

    trigger = prototype->getTriggerLoc();
    origin.m_x = position.m_x - trigger.x();
    origin.m_y = position.m_y - trigger.y();
    if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection) {
        for (direction = RMG_FIRST_NORTHERN_DIRECTION; direction < RMG_DIRECTION_COUNT; ++direction) {
            nearby = origin + g_rmgDirections[direction];
            if (m_map.get_square(nearby)->is_trigger())
                return false;
        }
    }
    for (direction = 0; direction < RMG_FIRST_NORTHERN_DIRECTION; ++direction) {
        nearby = origin + g_rmgDirections[direction];
        item = m_map.get_square(nearby);
        if (!item->is_trigger())
            continue;
        neighbor = item->get_object(0);
        neighborType = neighbor->get_link()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[neighborType].m_clearedOnVisit
            || !akAdvObjectTypeTraits[neighborType].m_approachFromAnyDirection)
            return false;
    }
    if (objectType == MONSTER || objectType == BORDER_GUARD) {
        if (m_map.isPlacementBlocked(properties, position, RMG_NO_ZONE, RMG_ALLOW_OBSTACLE_ENTRANCES))
            return false;
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            nearby = origin + g_rmgDirections[direction];
            item = m_map.get_square(nearby);
            if (!item->is_trigger() && item->is_passable()
                && !item->get_should_be_blocked())
                break;
        }
        if (direction == RMG_DIRECTION_COUNT)
            return false;
    } else {
        if (m_map.isPlacementBlocked(properties, position, RMG_NO_ZONE, RMG_REJECT_OBSTACLE_ENTRANCES)) {
            return false;
        }
    }
    return true;
}

// Adds an object to the group with its entrance next to the entrance of an
// object already there: any neighbour of an entrance open from every side,
// the row below for one approached from below. The candidates keep a margin
// to the scratch map's edges; a cell next to two entrances is listed twice.
// One is drawn at random.
//
//   any side         from below only    o where the new entrance may go
//     o o o            # # #
//     o E o            # # E
//     o o o              o o o
//
// Evidence: Mac retains place_object at 0x233cf0 and reuses the candidate position for
// the final choice. Trigger snapshots at 0x233aa0 and 0x233b20 precede the
// coordinate conversion/subtraction; use the canonical getTriggerLoc/x/y
// helpers and retain both ordinary additions at 0x233b70..0x233c18.
// The direction initialized at 0x233b58/0x233b64 is itself post-decremented
// at 0x233c6c, so there is no separate end local; that matches the editor's
// full body. Mac also keeps a pointer to the same trigger snapshot Y at
// 0x233a70/0x233b34 across both phases; reusing triggerCell matches the
// game's loads and registers.
VA(0x00535970, 0x240)
MAC_ADDRESS(0x233a44, 0x2d4) // anchor-callee 0x546680; thiscall, ret 4
bool type_treasure_block::place_treasure(type_object* object)
{
    TRmgZoneBounds bounds;
    type_object_type_link* properties = object->get_link();
    TObjectType* prototype = properties->m_prototype;
    int objectType = prototype->getType();
    type_2d_vector trigger;
    TTilePoint triggerCell;
    unsigned index;
    type_object* existing;
    TObjectType* existingPrototype;
    int existingType;
    bounds.m_minimumX = prototype->getWidth() + 2;
    bounds.m_minimumY = prototype->getHeight() + 2;
    bounds.m_maximumX = m_map.get_width() - 3;
    bounds.m_maximumY = m_map.get_height() - 3;
    triggerCell = prototype->getTriggerLoc();
    trigger.m_x = triggerCell.x();
    trigger.m_y = triggerCell.y();
    type_3d_point entrance;
    type_3d_point position;
    int direction;
    int first;
    std::vector<type_3d_point> candidates;
    for (index = 0; index < m_objects.size(); ++index) {
        existing = m_objects[index];
        existingPrototype = existing->get_link()->m_prototype;
        existingType = existingPrototype->getType();
        entrance = existing->get_location();
        triggerCell = existingPrototype->getTriggerLoc();
        entrance.m_x -= triggerCell.x();
        entrance.m_y -= triggerCell.y();
        if (akAdvObjectTypeTraits[existingType].m_approachFromAnyDirection) {
            direction = RMG_DIRECTION_COUNT;
            first = RMG_DIRECTION_EAST;
        } else {
            direction = RMG_DIRECTION_WEST;
            first = RMG_DIRECTION_SOUTH_EAST;
        }
        while (direction-- > first) {
            position = entrance + g_rmgDirections[direction] + trigger;
            if (position.m_x < bounds.m_minimumX || position.m_x >= bounds.m_maximumX
                || position.m_y < bounds.m_minimumY || position.m_y >= bounds.m_maximumY)
                continue;
            if (!object_fits(properties, position))
                continue;
            candidates.push_back(position);
        }
    }
    if (!candidates.size())
        return false;
    index = rand() % candidates.size();
    position = candidates[index];
    place_object(object, position);
    return true;
}

// Whether every object of the group disappears when visited.
//
// Evidence: Mac 0x233d18 tests each object's trait before the caller checks
// the group's guard flag. The only retained caller is 0x24b22c.
MAC_ADDRESS(0x233d18, 0x60)
bool type_treasure_block::objectsAllowEntrances() const
{
    unsigned int index;
    int objectType;
    for (index = 0; index < m_objects.size(); ++index) {
        type_object* object = m_objects[index];
        objectType = object->get_link()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    return true;
}

// Adds an object to the group at a point of the scratch map.
//
// Evidence: Mac keeps this group insertion at 0x233d78. Its four callers
// pass one object and a two-dimensional point. SoD 0x5ff190 passes the
// temporary position by value.
MAC_ADDRESS(0x233d78, 0xd4)
void type_treasure_block::place_object(type_object* object, type_2d_point point)
{
    m_objects.push_back(object);
    m_map.place_object(object, type_3d_point(point.m_x, point.m_y, 0));
}

// The group's extent on its scratch map: every cell that is not open,
// reserved ground, so footprints, entrances and the ground kept clear of
// paths around guard requests.
VA(0x00535DF0, 0xEA)
MAC_ADDRESS(0x233e4c, 0x16c) // anchor-callee 0x5466c6/0x5355a4; thiscall, ret 0
OD_ADDRESS(0x5ff280, 0x14a)
void type_treasure_block::update_extents()
{
    m_bounds.m_minimumX = 32000;
    m_bounds.m_minimumY = 32000;
    m_bounds.m_maximumX = -32000;
    m_bounds.m_maximumY = -32000;
    type_2d_point point;
    type_map_square* item = m_map.get_square(0, 0);
    for (point.m_y = 0; point.m_y < m_map.get_height(); ++point.m_y) {
        for (point.m_x = 0; point.m_x < m_map.get_width(); ++point.m_x, ++item) {
            if (item->is_passable() && !item->is_trigger() && item->get_should_be_passable())
                continue;
            m_bounds.m_minimumX = min(m_bounds.m_minimumX, point.m_x);
            m_bounds.m_maximumX = max(m_bounds.m_maximumX, point.m_x + 1);
            m_bounds.m_minimumY = min(m_bounds.m_minimumY, point.m_y);
            m_bounds.m_maximumY = max(m_bounds.m_maximumY, point.m_y + 1);
        }
    }
}

// Builds, once, the group's outline on its scratch map: the ring of open,
// reserved cells around everything update_extents covers. The walk starts
// just above the topmost closed cell and goes round clockwise with the
// closed cells on its right, as type_object_type_link::update_perimeter
// does round a footprint:
//
//     o o o o o o       o outline, # footprint, E entrance,
//     o # # # # o       x ground withheld from paths
//     o # # E x o
//     o o x x x o
//       o o o o
//
// Evidence: The first loop tests the final column against the width even
// when the map has zero height. SoD 0x5ff480 tries four turns per step,
// like update_perimeter at 0x5f9bf0.
VA(0x00535EE0, 0x18F)
MAC_ADDRESS(0x233fb8, 0x274) // anchor-callee 0x5468ea/0x53511b; thiscall, ret 0
OD_ADDRESS(0x5ff480, 0x231)
void type_treasure_block::update_perimeter()
{
    if (m_outline.size() > 0)
        return;
    type_2d_vector position(0, 0);
    type_map_square* item;
    for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
        for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
            item = m_map.get_square(position.m_x, position.m_y);
            if (item->is_trigger() || !item->is_passable() || !item->get_should_be_passable())
                break;
        }
        if (position.m_x < m_map.get_width())
            break;
    }
    if (position.m_x == m_map.get_width())
        return;
    --position.m_y;
    // Dead in retail (redundant; SoD 3.1 /Od 0x5ff563, unconfirmed in Complete):
    // The initial direction is overwritten before the first turn.
    int direction = RMG_DIRECTION_EAST;
    type_2d_vector start = position;
    type_2d_vector nearby;
    direction = RMG_DIRECTION_SOUTH;
    do {
        m_outline.push_back(position);
        for (int attempts = 0; attempts < RMG_CARDINAL_DIRECTION_COUNT; ++attempts) {
            direction = (direction + RMG_TURN_LEFT) & TILE_DIRECTION_MASK;
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width()
                || nearby.m_y < 0 || nearby.m_y >= m_map.get_height())
                break;
            item = m_map.get_square(nearby.m_x, nearby.m_y);
            if (!item->is_trigger() && item->is_passable() && item->get_should_be_passable())
                break;
        }
        position = position + g_rmgDirections[direction];
        direction = (direction + RMG_TURN_AROUND) & TILE_DIRECTION_MASK;
    } while (start != position);
}

// The part of the generator the random map and the map editor's object
// placer share: the map, the object prototypes and the obstacle filler.
// The random numbers are seeded from the clock here, so no two maps come
// out alike; the progress bar's budget grows by the caller's steps and the
// prototype load's.
VA(0x00536070, 0xFB)
MAC_ADDRESS(0x23422c, 0xec)
OD_ADDRESS(0x5ff920, 0x120)
t_abstract_random_generator::t_abstract_random_generator(int width, int height, int levels,
    type_progress_bar* progress, int additionalSteps, type_release_version version)
    : m_map(width, height, levels)
{
    m_progress = progress;
    m_mapVersion = version;
    if (progress)
        progress->set_max_value(progress->get_max_value() + additionalSteps + RMG_PROTOTYPE_LOAD_PROGRESS);
    time(&m_randomSeed);
    srand(m_randomSeed);
    loadObjectPrototypes();
}

VA_COMPGEN(0x00536170, 0x21, SCALAR_DELETING_DTOR, t_abstract_random_generator)

VA_COMPGEN(0x005361B0, 0x23, SCALAR_DELETING_DTOR, TTerrainPlacementOp__TAbstractMap)

VA_COMPGEN(0x005361E0, 0x18, DEFAULT_CTOR_CLOSURE, type_object_type_link)

#if defined(HOMM3_RMG_HOTFIX)
// Prototypes the generator can place: the footprint fits the mask frame and
// has a cell in its bottom row, where the outline starts; a monster's
// subtype is a creature type.
static bool isUsableRmgPrototype(const TObjectType& prototype)
{
    if (prototype.getWidth() < 1 || prototype.getWidth() > OBJECT_MASK_WIDTH
        || prototype.getHeight() < 1 || prototype.getHeight() > OBJECT_MASK_HEIGHT)
        return false;
    // save serializes a hole in its reserved prototype slot; generation
    // never places it or walks its outline. Shipped holes have no footprint.
    if (prototype.getType() == TERRAIN_HOLE)
        return true;
    int column = 0;
    while (column < prototype.getWidth()
        && (prototype.getBCellPassable(column, 0) && !prototype.getBCellTrigger(column, 0)))
        ++column;
    if (column == prototype.getWidth())
        return false;
    int mappedType = akAdvObjectTypeTraits[prototype.getType()].m_baseType;
    return mappedType != MONSTER || (prototype.getExtra() >= 0
        && prototype.getExtra() < kNumCreatureTypes);
}
#endif

// Loads objects.txt and files each prototype under its type's base type
// (so AB's second set of terrain obstacles goes under the first set's
// types). Objects newer than the map's format are left out: before SoD the
// SoD types (222 on) and monoliths of subtype 3 and up, before AB every
// type from 165 on. Monsters are sorted by creature type. Then
// rand_trn.txt binds the obstacle placement rules.
//
// Evidence: h3maped retains the constructor below this caller (0x49db76
// after 0x49da08). Defining it first lets VC6 remove retail's allocation
// cleanup. The traits remap is an int load, also visible at Mac 0x234524; a
// scalar memcpy adds a retained call under the editor's compiler profile.
VA(0x00536200, 0x1AC)
MAC_ADDRESS(0x234440, 0x24c)
void t_abstract_random_generator::loadObjectPrototypes()
{
    m_objectsTxt.load("objects.txt");
    unsigned int index = 0;
    for (; index < m_objectsTxt.m_objectTypes.size(); ++index) {
        int type = m_objectsTxt.m_objectTypes[index].getType();
        if ((m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && type >= CLOVER_FIELD_2)
            || (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && type >= MAX_EVENT_TYPE))
            continue;
        if (m_mapVersion < RMG_MAP_SHADOW_OF_DEATH
            && (type == LITH_TWOWAY || type == LITH_ONEWAY_ENTRANCE || type == LITH_ONEWAY_EXIT)
            && m_objectsTxt.m_objectTypes[index].getExtra() >= PRE_SOD_MONOLITH_SUBTYPE_COUNT)
            continue;
        if (type >= 0 && type < ADVENTURE_OBJECT_TRAIT_COUNT) {
#if defined(HOMM3_RMG_HOTFIX)
            if (!isUsableRmgPrototype(m_objectsTxt.m_objectTypes[index]))
                continue;
#endif
            type_object_type_link* properties =
                new type_object_type_link(&m_objectsTxt.m_objectTypes[index]);
            type = akAdvObjectTypeTraits[type].m_baseType;
            m_objectPrototypes[type].push_back(properties);
        }
    }
#if defined(HOMM3_RMG_HOTFIX)
    // Without monsters, make_map fails before generation.
    if (m_objectPrototypes[MONSTER].size())
#endif
    // Exchange sort of the monsters by subtype; it swaps the prototypes the
    // links point to, not the links. Retail bug: with no monster prototype,
    // size() - 1 wraps to the largest unsigned value and the outer loop
    // makes four billion empty passes (0x53633f decrements the size and
    // compares unsigned).
    for (index = 0; index < m_objectPrototypes[MONSTER].size() - 1; ++index) {
        for (unsigned int second = index + 1; second < m_objectPrototypes[MONSTER].size(); ++second) {
            if (m_objectPrototypes[MONSTER][index]->m_prototype->getExtra() > m_objectPrototypes[MONSTER][second]->m_prototype->getExtra()) {
                std::swap(m_objectPrototypes[MONSTER][index]->m_prototype, m_objectPrototypes[MONSTER][second]->m_prototype);
            }
        }
    }
    read_weights();
    if (m_progress)
        m_progress->increment(RMG_PROTOTYPE_LOAD_PROGRESS);
}

VA(0x005363B0, 0x1A9)
MAC_ADDRESS(0x2346a0, 0x18c)
t_abstract_random_generator::~t_abstract_random_generator()
{
    int i;
    int j;
    for (i = 0; i < m_objects.size(); ++i)
        delete m_objects[i];
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i)
        for (j = 0; j < m_objectPrototypes[i].size(); ++j)
            delete m_objectPrototypes[i][j];
}

namespace {

// Whether a spreadsheet field holds something: not null, not empty and not
// starting with a space.
//
// Evidence: readRmgTemplateZones tests its fields this way again and again;
// Mac keeps the predicate out of line. Its original name is unknown.
MAC_ADDRESS(0x23482c, 0x40)
static bool isRmgTemplateFieldSet(const char* value)
{
    return value && value[0] && value[0] != ' ';
}

} // namespace

#if defined(HOMM3_RMG_HOTFIX)
// Table rows up to the first row whose first field is blank.
static int countRmgPlacementRuleRows(const TSpreadsheetResource* sheet)
{
    int row = RMG_FIRST_DATA_ROW;
    while (row < sheet->GetNumberOfRows()) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        if (!values.size() || !values[0] || values[0][0] == ' ' || !values[0][0])
            break;
        ++row;
    }
    return row - RMG_FIRST_DATA_ROW;
}

#endif

// Reads the obstacle placement rules of rand_trn.txt and binds each
// prototype to one. A row up to the first blank one is a rule:
//
//   column  3     4        6        7 .. 15        16 .. 16+n-1   16+n ..
//           type  subtype  terrain  score on each  score beside   score on
//                                   ground, dirt   an object of   an object of
//                                   to water       each rule      each rule
//
// with n rules. Grounds past water (rock) score RMG_PLACEMENT_INVALID. A
// prototype's rule is the last row with its base type, its subtype and its
// preferred terrain, the first of its recommended terrains; a prototype
// recommended for no terrain up to water gets none.
//
// Evidence: Mac 0x234998/0x2349a4 use separate object/terrain enum-vector families,
// distinct from the subtype integer/POD vector at 0x2348e4. The object list
// indexes the adventure-object traits/prototypes, establishing its domain.
// Loki's const getRecommendedTerrainMask accessor preserves the read-only
// bitset query retained by Mac 0x234db4 and expanded by editor 0x49dc9e.
// Written as the /Od SoD 3.1 game has it (0x600790, byte-equal at /Od):
// objectType, terrain and subtype declared in that order, the leftover
// terrain scores filled in a while loop, one index (declared with match
// after the rule count) for the score, table and prototype loops, the
// sheet disposed through ResourceManager::Dispose, the table entry pushed
// straight from m_placementRules, the prototype locals declared after the
// tables, a continue for an unrecommended prototype and for a missing
// subtype, and the subtype found by a plain indexed backward search; the
// reverse-iterator lookup and the sheet->dispose() spelling it replaced had
// been fitted to the inline budget.
VA(0x00536560, 0x5F2)
MAC_ADDRESS(0x23486c, 0x6a0) // anchor-string rand_trn.txt; thiscall, ret 0; retail-only
OD_ADDRESS(0x600790, 0x6bf)
void t_abstract_random_generator::read_weights()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006827F4, rmgPlacementRulesFilename, "rand_trn.txt"));
    int row = RMG_FIRST_DATA_ROW;
    std::vector<TAdventureObjectType> objectTypes;
    std::vector<TTerrainType> terrains;
    std::vector<int> subtypes;
    TAdventureObjectType objectType;
    TTerrainType terrain;
    int subtype;
#if defined(HOMM3_RMG_HOTFIX)
    int tableRows = countRmgPlacementRuleRows(sheet);
#endif
    for (; row < sheet->GetNumberOfRows();) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (row == RMG_FIRST_DATA_ROW + tableRows)
            break;
#else
        if (values[0][0] == ' ' || !values[0][0])
            break;
#endif
#if defined(HOMM3_RMG_HOTFIX)
        bool usable = values.size() >= static_cast<unsigned int>(RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES + 2 * tableRows);
        for (unsigned int column = 0; usable && column < values.size(); ++column)
            usable = values[column] != 0;
        if (!usable) {
            ++row;
            continue;
        }
#endif
        type_obstacle_weight rule;
        rule.m_index = row - RMG_FIRST_DATA_ROW;
        objectType = static_cast<TAdventureObjectType>(atoi(values[RMG_PLACEMENT_COLUMN_OBJECT_TYPE]));
        subtype = atoi(values[RMG_PLACEMENT_COLUMN_SUBTYPE]);
        terrain = static_cast<TTerrainType>(atoi(values[RMG_PLACEMENT_COLUMN_TERRAIN]));
#if defined(HOMM3_RMG_HOTFIX)
        if (objectType < NOTHING || objectType >= ADVENTURE_OBJECT_TRAIT_COUNT
            || terrain < eTerrainDirt || terrain >= kNumTerrainTypes) {
            ++row;
            continue;
        }
#endif
        objectTypes.push_back(objectType);
        terrains.push_back(terrain);
        subtypes.push_back(subtype);
        for (terrain = eTerrainDirt; terrain <= eTerrainWater;
             terrain = static_cast<TTerrainType>(terrain + 1))
            rule.m_terrainScores[terrain] = atoi(values[terrain + RMG_PLACEMENT_COLUMN_TERRAIN_SCORES]);
        while (terrain < kNumTerrainTypes) {
            rule.m_terrainScores[terrain] = RMG_PLACEMENT_INVALID;
            terrain = static_cast<TTerrainType>(terrain + 1);
        }
        m_placementRules.push_back(rule);
        ++row;
    }
    int ruleCount = m_placementRules.size();
    int index;
    int match;
#if defined(HOMM3_RMG_HOTFIX)
    // Score columns retain their source row indices, including skipped rows.
    for (index = 0; index < ruleCount; ++index) {
        type_obstacle_weight& rule = m_placementRules[index];
        const TSpreadsheetResource::TStringVector& values =
            sheet->GetRow(rule.m_index + RMG_FIRST_DATA_ROW);
        rule.m_adjacentScores.resize(tableRows, 0);
        rule.m_blockedScores.resize(tableRows, 0);
        for (int column = 0; column < tableRows; ++column) {
            rule.m_adjacentScores[column] = atoi(values[column + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
            rule.m_blockedScores[column] = atoi(values[column + tableRows + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
        }
    }
#else
    for (row = RMG_FIRST_DATA_ROW; row < ruleCount + RMG_FIRST_DATA_ROW; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        type_obstacle_weight& rule = m_placementRules[row - RMG_FIRST_DATA_ROW];
        rule.m_adjacentScores.resize(ruleCount, 0);
        for (index = 0; index < ruleCount; ++index)
            rule.m_adjacentScores[index] = atoi(values[index + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
        rule.m_blockedScores.resize(ruleCount, 0);
        for (index = 0; index < ruleCount; ++index)
            rule.m_blockedScores[index] = atoi(values[index + ruleCount + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
    }
#endif
    ResourceManager::Dispose(sheet);

#if defined(HOMM3_TARGET_MAC)
    // CodeWarrior's 32K frame limit: Mac 0x23486c news both tables in one 0xd980 block.
    struct TPlacementTables {
        std::vector<type_obstacle_weight*> m_rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
        std::vector<int> m_subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    };
    TPlacementTables* tables = new TPlacementTables;
    std::vector<type_obstacle_weight*> (&rulesByType)[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes] =
        tables->m_rulesByType;
    std::vector<int> (&subtypesByType)[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes] =
        tables->m_subtypesByType;
#else
    std::vector<type_obstacle_weight*> rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    std::vector<int> subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
#endif
    int mappedType;
    type_object_type_link* properties;
    TObjectType* prototype;
    for (index = 0; index < ruleCount; ++index) {
        rulesByType[objectTypes[index]][terrains[index]].push_back(&m_placementRules[index]);
        subtypesByType[objectTypes[index]][terrains[index]].push_back(subtypes[index]);
    }
    for (objectType = NOTHING; objectType < ADVENTURE_OBJECT_TRAIT_COUNT;
         objectType = static_cast<TAdventureObjectType>(objectType + 1)) {
        for (index = 0; index < m_objectPrototypes[objectType].size(); ++index) {
            properties = m_objectPrototypes[objectType][index];
            prototype = properties->m_prototype;
            properties->m_placementRule = NULL;
            for (terrain = eTerrainDirt; terrain < eTerrainRock;
                 terrain = static_cast<TTerrainType>(terrain + 1)) {
                if (prototype->getRecommendedTerrainMask()[terrain])
                    break;
            }
            properties->m_preferredTerrain = terrain;
            if (terrain == eTerrainRock)
                continue;
            subtype = prototype->getExtra();
            // The traits row remaps aliases to their objnames.txt row.
            mappedType = akAdvObjectTypeTraits[objectType].m_baseType;
            match = rulesByType[mappedType][terrain].size();
            while (match--) {
                if (subtypesByType[mappedType][terrain][match] == subtype)
                    break;
            }
            if (match < 0)
                continue;
            properties->m_placementRule = rulesByType[mappedType][terrain][match];
        }
    }
#if defined(HOMM3_TARGET_MAC)
    delete tables;
#endif
}

// Dead in retail (never called; SoD 3.1 /Od 0x6015c0, unconfirmed in Complete):
// An obstacle must cover at least one passable tile. Every impassable
// part of its footprint on the map must fit the terrain and spare paths.
//
// Evidence: The by-value position follows the prototype in the 16 argument
// bytes, as in obstacle_weight. The lookup at 0x6016a8 takes the cell by
// value, after checking against the map at +0xc. obstacle_fits with a
// mutable prototype fits the SoD 3.1 jump.
OD_ADDRESS(0x6015c0, 0x15a)
bool t_abstract_random_generator::obstacle_fits(
    TObjectType* prototype, type_3d_point position)
{
    unsigned int column = 0;
    unsigned int row = 0;
    type_3d_point cell;
    type_map_square* item;
    bool coversPassableTile = false;

    cell.m_z = position.m_z;
    for (row = 0; row < prototype->getHeight(); ++row) {
        cell.m_y = position.m_y - row;
        if (cell.m_y < 0 || cell.m_y >= m_map.get_height())
            continue;
        for (column = 0; column < prototype->getWidth(); ++column) {
            cell.m_x = position.m_x - column;
            if (cell.m_x < 0 || cell.m_x >= m_map.get_width())
                continue;
            if (prototype->getBCellPassable(column, row))
                continue;
            item = get_terrain_ptr(cell);
            if (!prototype->getTerrainMask()[item->get_terrain()])
                return false;
            if (item->get_should_be_passable())
                return false;
            if (!item->is_passable())
                continue;
            coversPassableTile = true;
        }
    }
    return coversPassableTile;
}

// Scores an obstacle at position from its rand_trn.txt rule; place_obstacle
// draws among the positive scores. Every impassable cell of the obstacle
// must lie on ground its prototype allows and off the reserved paths, or
// the place is RMG_PLACEMENT_INVALID. The score is the sum of the rule's
// scores for each kind of ground under those cells; below
// RMG_PLACEMENT_MINIMUM_TERRAIN_SCORE that sum is returned, and without
// any ground scoring above zero the place gets
// RMG_PLACEMENT_NO_TERRAIN_PREFERENCE. Then each object already on the map
// under the obstacle's picture or next to its impassable cells adds the
// rule's score for that object's rule: its blocked score when the obstacle
// stands on it, else its adjacent score. A place where the obstacle's
// picture would be drawn both in front of and behind one object (judged
// by the overlap depths of buildOverlapPriorities) is invalid, as is
// standing on an object without a rule. (Because of the retail bug below,
// no cell keeps its blocked mark, so the blocked scores never apply.)
//
// The marks cover the 8x6 mask and a one-cell border; footprint cell
// (column, row) is marks[column + 1][row + 1], and marks[c][r] lies at
// P + (1 - c, 1 - r): c grows west, r north. North is up; a 3x2 footprint
// #, its position P (marks[1][1]) and the border o:
//   c: 4 3 2 1 0
//      o o o o o  r = 3
//      o # # # o  r = 2
//      o # # P o  r = 1
//      o o o o o  r = 0
//
// Evidence: The caller at 0x5375ff keeps only positive scores. The method
// marks the objects it touches and clears all five marks before returning.
// Written as the /Od SoD 3.1 game has it (0x6017e0, byte-equal at /Od /ZI
// but for get_object's by-value return, see type_map_square, and the marks):
// every local declared up front in that frame order
// (the neighbour bounds as one rectangle, the neighbour cell a point), the
// marks indexed in place, the terrain test through Loki's const
// getTerrainMask and the bitset's const subscript, the object count and
// the five placement marks through accessors, and the touched test written
// out twice. The /Od frame opens with the three marks as local constants
// (1, 2, 4 at -0x14..-0x1c).
// Mac 0x2351c8..0x235208 keeps one cell position in memory for both scans
// (level stored once, row and column rewritten per iteration) and looks it
// up through the generator's by-value get_terrain_ptr; Mac 0x2352fc returns
// -5000 straight after destroying the vector, so the footprint scan is not
// an inlined helper.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the four off-map skips of the
// two scans are braced round their single `continue`, where every other
// skip of the function is unbraced. Only with the braces do the game's and
// the map editor's bodies match; SoD 3.1 /Od cannot show braces.
VA(0x00536BC0, 0x5F4)
MAC_ADDRESS(0x23515c, 0x7a0) // anchor-callee 0x5375ff; thiscall, ret 0x10; retail-only
VA_AT(h3maped, 0x0049e1bf, 0x50e)
OD_ADDRESS(0x6017e0, 0x8ef)
int t_abstract_random_generator::obstacle_weight(
    type_object_type_link* properties, type_3d_point position)
{
    const unsigned int adjacentMark = 1;
    const unsigned int overlapMark = 2;
    const unsigned int blockedMark = 4;
    TObjectType* prototype = properties->m_prototype;
    unsigned int column = 0;
    unsigned int row = 0;
    type_3d_point cell;
    type_map_square* item;
    std::vector<type_object*> affected;
    unsigned char terrainSeen[kNumTerrainTypes];
    type_2d_point nearCell;
    unsigned int marks[OBJECT_MASK_WIDTH + 2][OBJECT_MASK_HEIGHT + 2];
    TRmgZoneBounds nearBounds;
    int index;
    int score;
    int ruleIndex;
    bool hasPositiveTerrain;
    type_obstacle_weight* rule;
    type_object* object;
    bool wasTouched;
    int priority;
    int objectPriority;
    unsigned int mark;
    memset(terrainSeen, 0, sizeof(terrainSeen));
    memset(marks, 0, sizeof(marks));
    cell.m_z = position.m_z;
    for (row = 0; row < prototype->getHeight(); ++row) {
        cell.m_y = position.m_y - row;
        if (cell.m_y < 0 || cell.m_y >= m_map.get_height()) {
            continue;
        }
        for (column = 0; column < prototype->getWidth(); ++column) {
            cell.m_x = position.m_x - column;
            if (cell.m_x < 0 || cell.m_x >= m_map.get_width()) {
                continue;
            }
            if (!prototype->getBCellPlaced(column, row))
                continue;
            marks[column + 1][row + 1] |= overlapMark;
            if (prototype->getBCellPassable(column, row))
                continue;
            marks[column + 1][row + 1] |= blockedMark;
            item = get_terrain_ptr(cell);
            if (!prototype->getTerrainMask()[item->get_terrain()])
                return RMG_PLACEMENT_INVALID;
            if (item->get_should_be_passable())
                return RMG_PLACEMENT_INVALID;
            terrainSeen[item->get_terrain()] = 1;
            // Retail bug: the blocked cell's whole mark is overwritten with
            // the adjacent bit, dropping its overlap and blocked bits
            // (0x536d34 stores 1). An object under the obstacle's impassable
            // cells therefore counts only as a neighbour: the blocked
            // scores, the drawing order test there and the rejection of
            // objects without a rule never apply.
            marks[column + 1][row + 1] = adjacentMark;
            nearBounds.m_minimumY = position.m_y - min(cell.m_y + 1, m_map.get_height()) + 1;
            nearBounds.m_maximumY = position.m_y - max(cell.m_y - 2, 0) + 1;
            nearBounds.m_minimumX = position.m_x - min(cell.m_x + 1, m_map.get_width()) + 1;
            nearBounds.m_maximumX = position.m_x - max(cell.m_x - 2, 0) + 1;
            for (nearCell.m_x = nearBounds.m_minimumX; nearCell.m_x < nearBounds.m_maximumX; ++nearCell.m_x) {
                for (nearCell.m_y = nearBounds.m_minimumY; nearCell.m_y < nearBounds.m_maximumY; ++nearCell.m_y)
                    marks[nearCell.m_x][nearCell.m_y] |= adjacentMark;
            }
        }
    }

    score = 0;
    hasPositiveTerrain = false;
    rule = properties->m_placementRule;
    for (index = 0; index < kNumTerrainTypes; ++index) {
        if (terrainSeen[index]) {
            score += rule->m_terrainScores[index];
            if (rule->m_terrainScores[index] > 0)
                hasPositiveTerrain = true;
        }
    }
    if (score < RMG_PLACEMENT_MINIMUM_TERRAIN_SCORE)
        return score;
    if (!hasPositiveTerrain)
        return RMG_PLACEMENT_NO_TERRAIN_PREFERENCE;

    properties->buildOverlapPriorities();
    for (row = 0; row < prototype->getHeight() + 2; ++row) {
        cell.m_y = position.m_y - row + 1;
        if (cell.m_y < 0 || cell.m_y >= m_map.get_height()) {
            continue;
        }
        for (column = 0; column < prototype->getWidth() + 2; ++column) {
            cell.m_x = position.m_x - column + 1;
            if (cell.m_x < 0 || cell.m_x >= m_map.get_width()) {
                continue;
            }
            mark = marks[column][row];
            if (!mark)
                continue;
            item = get_terrain_ptr(cell);
            if (item->is_passable())
                continue;
            if (mark & overlapMark)
                priority = properties->m_overlapPriorities[column - 1][row - 1];
            for (index = 0; index < item->get_object_count(); ++index) {
                object = item->get_object(index);
                wasTouched = object->is_adjacent() || object->is_physically_overlapped()
                    || object->is_visually_overlapped();
                if (mark & overlapMark) {
                    object->get_link()->buildOverlapPriorities();
                    objectPriority = object->getOverlapPriority(cell.m_x, cell.m_y);
                    if (objectPriority <= priority)
                        object->set_drawn_before();
                    else
                        object->set_drawn_after();
                    object->set_visual_overlap();
                }
                if (mark & adjacentMark)
                    object->set_adjacent();
                if (mark & blockedMark)
                    object->set_physical_overlap();
                if (!wasTouched
                    && (object->is_adjacent() || object->is_physically_overlapped()
                        || object->is_visually_overlapped()))
                    affected.push_back(object);
                if (object->is_drawn_after() && object->is_drawn_before())
                    break;
            }
        }
    }

    for (index = 0; index < affected.size(); ++index) {
        object = affected[index];
        if (object->is_physically_overlapped()) {
            if (!object->get_link()->m_placementRule) {
                score = RMG_PLACEMENT_INVALID;
            } else {
                ruleIndex = object->get_link()->m_placementRule->m_index;
                score += rule->m_blockedScores[ruleIndex];
            }
        } else if (object->is_adjacent()) {
            if (object->get_link()->m_placementRule) {
                ruleIndex = object->get_link()->m_placementRule->m_index;
                score += rule->m_adjacentScores[ruleIndex];
            }
        }
        if (object->is_drawn_after() && object->is_drawn_before())
            score = RMG_PLACEMENT_INVALID;
        object->clearPlacementMarks();
    }
    return score;
}

// Puts an object on the map and into the generator's list, which owns it.
VA(0x005371C0, 0x1DA)
MAC_ADDRESS(0x2358fc, 0xb8)
OD_ADDRESS(0x602770, 0x4c)
void t_abstract_random_generator::place_object(type_object* object, type_3d_point position)
{
    m_map.place_object(object, position);
    m_objects.push_back(object);
}

// Fills a cell that asks for an obstacle, and then its neighbourhood. For
// each scenery prototype with a rule that allows the cell's ground (and
// that the map's format knows), try every anchor that puts an impassable
// part of the footprint on the cell S. For a solid 3 by 2 object, S and the
// five o's are possible anchors:
//     S o o
//     o o o
// One candidate is drawn with its obstacle_weight score as its weight.
// Every cell around the new obstacle that still asks for an obstacle is
// queued, its request cleared, and filled the same way; a cell no scenery
// fits stays open.
//
// Evidence: SoD 3.1 at 0x6027d0 reuses the bounds, position and weight
// across both passes. The unsigned comparisons at +0x159, +0x1a3 and
// +0x3c5 follow from sizeof and vector::size() even with int counters.
VA(0x005373A0, 0x53D)
MAC_ADDRESS(0x2359b4, 0x76c)
OD_ADDRESS(0x6027d0, 0x634)
void t_abstract_random_generator::place_obstacle(type_3d_point position, int progressSteps)
{
    std::vector<type_3d_point> pending;
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        if (m_progress)
            m_progress->increment(progressSteps);
        type_map_square* item = get_terrain_ptr(position);
        if (!item->is_passable())
            continue;
        TTerrainType terrain = item->get_terrain();
        std::vector<type_object_type_link*> candidates;
        std::vector<type_3d_point> positions;
        std::vector<int> weights;
        TAdventureObjectType type;
        // Dead in retail (never used; SoD 3.1 /Od 0x6028f3, confirmed in Complete):
        // All four vectors are destroyed even when the candidate list is empty.
        // Mac 0x235b84 uses the same vector constructor as read_weights.
        std::vector<TAdventureObjectType> objectTypes;
        type_object_type_link* properties;
        TObjectType* prototype;
        type_3d_point candidatePosition;
        int score;
        int totalWeight = 0;
        int index;
        int slot;
        TRmgZoneBounds bounds;
        type_object* object;
        for (index = 0;
            index < sizeof(g_rmgDecorationTypes) / sizeof(g_rmgDecorationTypes[0]); ++index) {
            type = g_rmgDecorationTypes[index];
            for (slot = 0; slot < m_objectPrototypes[type].size(); ++slot) {
                properties = m_objectPrototypes[type][slot];
                prototype = properties->m_prototype;
                if (!properties->m_placementRule)
                    continue;
                if (properties->m_placementRule->m_terrainScores[terrain] <= RMG_PLACEMENT_INVALID)
                    continue;
                if ((m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && prototype->getType() >= CLOVER_FIELD_2)
                    || (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && prototype->getType() >= MAX_EVENT_TYPE))
                    continue;
                bounds.m_minimumY = position.m_y;
                bounds.m_minimumX = position.m_x;
                bounds.m_maximumY = position.m_y + prototype->getHeight();
                bounds.m_maximumX = position.m_x + prototype->getWidth();
                candidatePosition.m_z = position.m_z;
                for (candidatePosition.m_y = bounds.m_minimumY;
                    candidatePosition.m_y < bounds.m_maximumY; ++candidatePosition.m_y) {
                    for (candidatePosition.m_x = bounds.m_minimumX;
                        candidatePosition.m_x < bounds.m_maximumX; ++candidatePosition.m_x) {
                        if (prototype->getBCellPassable(
                                candidatePosition.m_x - position.m_x, candidatePosition.m_y - position.m_y))
                            continue;
                        score = obstacle_weight(properties, candidatePosition);
                        if (score <= 0)
                            continue;
                        totalWeight += score;
                        candidates.push_back(properties);
                        positions.push_back(candidatePosition);
                        weights.push_back(score);
                    }
                }
            }
        }
        if (candidates.size() == 0)
            continue;
        totalWeight = rand() % totalWeight;
        for (index = 0; index < candidates.size(); ++index) {
            totalWeight -= weights[index];
            if (totalWeight < 0)
                break;
        }
        properties = candidates[index];
        candidatePosition = positions[index];
        prototype = properties->m_prototype;
        object = new type_object(properties);
        place_object(object, candidatePosition);
        bounds.m_minimumX = max(candidatePosition.m_x - static_cast<int>(prototype->getWidth()), 0);
        bounds.m_minimumY = max(candidatePosition.m_y - static_cast<int>(prototype->getHeight()), 0);
        bounds.m_maximumX = min(candidatePosition.m_x + 2, m_map.get_width());
        bounds.m_maximumY = min(candidatePosition.m_y + 2, m_map.get_height());
        candidatePosition.m_z = position.m_z;
        for (candidatePosition.m_y = bounds.m_minimumY;
            candidatePosition.m_y < bounds.m_maximumY; ++candidatePosition.m_y) {
            for (candidatePosition.m_x = bounds.m_minimumX;
                candidatePosition.m_x < bounds.m_maximumX; ++candidatePosition.m_x) {
                item = get_terrain_ptr(candidatePosition);
                if (!item->get_should_be_blocked() || !item->is_passable())
                    continue;
                item->set_should_be_blocked(false);
                pending.push_back(candidatePosition);
            }
        }
    }
}

// Fills every cell that asks for an obstacle with scenery (place_obstacle),
// sharing the progress bar's 276300 steps among them; then every cell left
// passable is marked open path again.
//
// Evidence: Retail 0x549c91 calls this pass after the coast marks. One
// shared position value serves all three scans. The ordinary is_passable
// predicate gives the progress/placement branch layout; in-caller field
// tests, flattened dispatch and a named eligibility value fall short.
VA(0x00537970, 0x199)
MAC_ADDRESS(0x236120, 0x2c4)
void t_abstract_random_generator::place_obstacles()
{
    type_3d_point position;
    int progressSteps;
    type_map_square* item = m_map.get_square(0, 0);
    int count = 0;
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (!item->get_should_be_blocked())
                    continue;
                ++count;
            }
        }
    }
    if (count == 0)
        return;
    progressSteps = 276300 / count;
    item = m_map.get_square(0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (!item->get_should_be_blocked())
                    continue;
                if (!item->is_passable()) {
                    if (m_progress)
                        m_progress->increment(progressSteps);
                    continue;
                }
                place_obstacle(position, progressSteps);
            }
        }
    }
    item = m_map.get_square(0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->get_should_be_passable() || !item->is_passable())
                    continue;
                item->set_should_be_passable(true);
            }
        }
    }
}

// The generator's state the treasure definitions read: main towns per
// town type, the next free keymaster's tent colour and seer hut prototype,
// object ids, whether quest artifacts run low, and the prison heroes.
//
// Evidence: Only this source uses these six helpers. SoD emits them
// together at 0x6033a0..0x6034a0, after place_obstacles and before the
// derived constructor; the total zone count at 0x603000 stays in the class.
// The definition placement is inferred from this order.
inline int type_random_map_generator::get_castle_count(TTownType town) const
{
    return m_primaryTownZoneCountsByAlignment[town];
}

inline int type_random_map_generator::get_border_tent_index() const
{
    return m_nextKeyTentColor;
}

// The next object id, for a prison, guard or town.
//
// Evidence: SoD 3.1 at 0x603400 returns the old id.
inline int type_random_map_generator::getNextObjectId()
{
    return m_nextObjectId++;
}

inline int type_random_map_generator::get_seer_hut_index() const
{
    return m_nextSeerHutPrototypeIndex;
}

inline bool type_random_map_generator::isQuestArtifactPoolLow() const
{
    return m_questArtifactPoolLow;
}

inline void type_random_map_generator::set_hero_available(THeroID hero)
{
    m_disabledHeroes[hero] = false;
}

// The random map generator for one request. It budgets the progress bar
// (one step per surface cell and 326900 more), resolves a random water
// setting, reads the templates that suit the request and, if there are
// any, builds the treasure definitions, bars the heroes the map's format
// cannot have in a prison (special heroes, and those of the other edition)
// and sets the object count limits.
//
// Retail bug: the next keymaster's tent colour is never set. type_map_
// generator::make_map builds the generator on its stack, so the first
// border guard takes its colour from whatever that memory held. A left-over
// value from 0 to 7 is a colour, and the same seed can give different ones.
// With any other value no tent matches, and the map gets no border guards
// and no tents at all (docs/reference/rmg-undefined-behavior.md).
//
// Evidence: Neither this constructor nor the base writes +0xf5c; the first
// read is placeBorderGuard's at 0x540d6d. Hero eligibility uses bytes
// within the attributes field: 0x537d11/+0x3a excludes special heroes,
// +0x38/+0x39 selects map-version availability. The two default-limit
// counted loops are ordinary loops: replacing either with fill_n keeps
// string::_Tidy out of line, replacing both leaves a nested budget of 134
// against its cost 152.
VA(0x00537B10, 0x2A8)
MAC_ADDRESS(0x2363e4, 0x2ec)
type_random_map_generator::type_random_map_generator(
    int width, int height, int levels, int humanPlayers, int humanTeams,
    int computerPlayers, int computerTeams, type_map_water waterContent,
    type_monster_level monsterStrength, type_progress_bar* progress, type_release_version mapVersion)
    : t_abstract_random_generator(width, height, levels, progress,
        width * height + 326900, mapVersion)
{
    m_nextObjectId = 1;
#if defined(HOMM3_RMG_HOTFIX)
    // Key tents start at the first colour, not stack residue.
    m_nextKeyTentColor = KEY_LIGHT_BLUE;
#endif
    m_questArtifactPoolLow = false;
    m_waterContent = waterContent;
    m_monsterStrength = monsterStrength;
    m_humanPlayerCount = humanPlayers;
    m_humanTeamCount = humanTeams;
    m_computerPlayerCount = computerPlayers;
    m_computerTeamCount = computerTeams;
    if (m_waterContent == RMG_WATER_RANDOM)
        m_waterContent = rand() % RMG_WATER_RANDOM;
    loadTemplates();
    if (m_templates.size() == 0)
        return;
    m_nextSeerHutPrototypeIndex = 0;
    memset(m_usedQuestArtifacts, 0, sizeof(m_usedQuestArtifacts));
    memset(m_disabledHeroes, 0, sizeof(m_disabledHeroes));
    memset(m_objectCountByType, 0, sizeof(m_objectCountByType));
    initializeObjectGenerators();
    int i;
    for (i = 0; i < kNumHeroes; ++i) {
        if (akHeroTraits[i].m_special)
            m_disabledHeroes[i] = true;
        else if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
            if (!akHeroTraits[i].m_availableInExpansion)
                m_disabledHeroes[i] = true;
        } else if (!akHeroTraits[i].m_availableInOriginal)
            m_disabledHeroes[i] = true;
    }
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i) {
        g_rmgMapCountLimits[i] = 32000;
        g_rmgZoneCountLimits[i] = 32000;
    }
    i = sizeof(g_rmgMapObjectLimitOverrides) / sizeof(g_rmgMapObjectLimitOverrides[0]);
    while (i--)
        g_rmgMapCountLimits[g_rmgMapObjectLimitOverrides[i].m_objectType]
            = g_rmgMapObjectLimitOverrides[i].m_limit;
    i = sizeof(g_rmgZoneObjectLimitOverrides) / sizeof(g_rmgZoneObjectLimitOverrides[0]);
    while (i--)
        g_rmgZoneCountLimits[g_rmgZoneObjectLimitOverrides[i].m_objectType]
            = g_rmgZoneObjectLimitOverrides[i].m_limit;
    memset(m_fixedHumanPlayers, 0, sizeof(m_fixedHumanPlayers));
}

VA_COMPGEN(0x00537DC0, 0x21, SCALAR_DELETING_DTOR, type_random_map_generator)

VA(0x00537DF0, 0x200)
MAC_ADDRESS(0x23685c, 0x1cc)
type_random_map_generator::~type_random_map_generator()
{
    int i;
    for (i = 0; i < m_zones.size(); ++i)
        delete m_zones[i];
    for (i = 0; i < m_templates.size(); ++i)
        delete m_templates[i];
    for (i = 0; i < m_objectGenerators.size(); ++i)
        delete m_objectGenerators[i];
}

#if defined(HOMM3_RMG_HOTFIX)
void type_map_def::getPlayerSlots(unsigned char* humanSlots, unsigned char* allSlots) const
{
    std::fill(humanSlots, humanSlots + kNumPlayers, false);
    std::fill(allSlots, allSlots + kNumPlayers, false);
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        const type_zone_def* zone = m_zones[index];
        if (zone->m_kind == RMG_TEMPLATE_HUMAN) {
            allSlots[zone->m_playerIndex] = true;
            humanSlots[zone->m_playerIndex] = true;
        } else if (zone->m_kind == RMG_TEMPLATE_COMPUTER) {
            allSlots[zone->m_playerIndex] = true;
        }
    }
}

bool type_map_def::hasPlayerSlots(int humanPlayers, int computerPlayers) const
{
    unsigned char humanSlots[kNumPlayers];
    unsigned char allSlots[kNumPlayers];
    getPlayerSlots(humanSlots, allSlots);
    int humans = 0;
    int players = 0;
    for (int seat = 0; seat < kNumPlayers; ++seat) {
        humans += humanSlots[seat] != 0;
        players += allSlots[seat] != 0;
    }
    return humans >= humanPlayers && players >= humanPlayers + computerPlayers;
}

void type_zone_def::getTownCategories(int* densities, int* counts) const
{
    static const ERmgTownPlacementParameter densitySlots[RMG_TOWN_CATEGORY_COUNT] = {
        RMG_TOWN_PLAYER_CASTLE_DENSITY, RMG_TOWN_PLAYER_BASIC_DENSITY,
        RMG_TOWN_NEUTRAL_CASTLE_DENSITY, RMG_TOWN_NEUTRAL_BASIC_DENSITY
    };
    static const ERmgTownPlacementParameter countSlots[RMG_TOWN_CATEGORY_COUNT] = {
        RMG_TOWN_PLAYER_CASTLE_COUNT, RMG_TOWN_PLAYER_BASIC_COUNT,
        RMG_TOWN_NEUTRAL_CASTLE_COUNT, RMG_TOWN_NEUTRAL_BASIC_COUNT
    };
    for (int category = 0; category < RMG_TOWN_CATEGORY_COUNT; ++category) {
        densities[category] = m_townPlacement[densitySlots[category]];
        counts[category] = m_townPlacement[countSlots[category]];
    }
}

// Nonpositive densities disable a category, as in retail.
static bool hasRepresentableRmgDensities(const int* densities, const int* counts,
    int categoryCount)
{
    int product = 1;
    int category;
    for (category = 0; category < categoryCount; ++category) {
        if (densities[category] <= 0)
            continue;
        if (densities[category] > RMG_MAXIMUM_DENSITY_PRODUCT / product)
            return false;
        product *= densities[category];
    }
    int countLimit = RMG_MAXIMUM_DENSITY_PRODUCT / product - 1;
    for (category = 0; category < categoryCount; ++category) {
        if (densities[category] > 0
            && (counts[category] < -countLimit || counts[category] > countLimit))
            return false;
    }
    return true;
}

// Sizes scale the layout and bound boundary roughness; player numbers are
// 1-8, or 0 (none) outside player zones; density arithmetic stays in range.
bool type_zone_def::isUsable() const
{
    if (m_size <= 0)
        return false;
    int lowestPlayer = m_kind == RMG_TEMPLATE_HUMAN
        || m_kind == RMG_TEMPLATE_COMPUTER ? 0 : -1;
    if (m_playerIndex < lowestPlayer || m_playerIndex >= kNumPlayers)
        return false;
    int townDensities[RMG_TOWN_CATEGORY_COUNT];
    int townCounts[RMG_TOWN_CATEGORY_COUNT];
    getTownCategories(townDensities, townCounts);
    if (!hasRepresentableRmgDensities(townDensities, townCounts, RMG_TOWN_CATEGORY_COUNT))
        return false;
    if (!hasRepresentableRmgDensities(m_mineDensities, m_mineCounts, NUM_RESOURCES))
        return false;
    // place_treasures skips bands with a maximum below 100.
    int treasureDensities[RMG_TREASURE_BAND_COUNT];
    int treasureCounts[RMG_TREASURE_BAND_COUNT] = {0};
    for (int band = 0; band < RMG_TREASURE_BAND_COUNT; ++band)
        treasureDensities[band] = m_treasure[band].isActive() ? m_treasure[band].m_density : 0;
    return hasRepresentableRmgDensities(treasureDensities, treasureCounts, RMG_TREASURE_BAND_COUNT);
}

// Templates are offered only with usable zones whose distinct player
// numbers seat the humans, then every player.
bool type_map_def::isUsable(int humanPlayers, int computerPlayers) const
{
    if (!m_zones.size())
        return false;
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        if (!m_zones[index]->isUsable())
            return false;
    }
    return hasPlayerSlots(humanPlayers, computerPlayers);
}
#endif

// Reads a template's zones from its rows of rmg.txt (see
// ERmgTemplateColumn). A row is a zone if it has a zone number and reaches
// the last treasure column; a zone whose player limits exclude the request
// is dropped. The zone's kind is the last kind column filled in, treasure
// by default. RoE maps allow no Conflux. An empty terrain list defaults to
// dirt. Monster strength is n, w, a or s (average otherwise).
//
// Evidence: Mac counts every fixed-field loop (mines, mine densities,
// terrain, monsters, treasure) in one register, r20 (0x236db0..0x23702c), as
// it does the town countdown: one shared index, which also gives the editor
// retail's operand order in the mine-count load; separate per-loop counters
// leave the editor at 99.98%.
VA(0x00538480, 0x687)
MAC_ADDRESS(0x236a28, 0x694)
OD_ADDRESS(0x604070, 0x6f4)
static void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, type_map_def* mapTemplate,
    int firstRow, int endRow, int humanPlayers, int computerPlayers,
    int mapVersion)
{
    int row;
    int index;
    bool anyTerrain;
    type_zone_def* slot;
    for (row = firstRow; row < endRow; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (values.size() <= RMG_TEMPLATE_COLUMN_ZONE_INDEX
#else
        // Retail bug: the test lets a row of exactly three fields through,
        // and the zone number is then read one past the row's end. The
        // game's own rmg.txt has no such row.
        //
        // Evidence: 0x5384bf compares the size with 3 and leaves only
        // below it.
        if (values.size() < RMG_TEMPLATE_COLUMN_ZONE_INDEX
#endif
            || !isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ZONE_INDEX]))
            continue;
        if (values.size() <= RMG_TEMPLATE_COLUMN_LAST_TREASURE_DENSITY)
            continue;

        slot = new type_zone_def;
        slot->m_zoneIndex = atoi(values[RMG_TEMPLATE_COLUMN_ZONE_INDEX]);
        slot->m_kind = RMG_TEMPLATE_TREASURE;
        if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_KIND_HUMAN]))
            slot->m_kind = RMG_TEMPLATE_HUMAN;
        if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_KIND_COMPUTER]))
            slot->m_kind = RMG_TEMPLATE_COMPUTER;
        if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_KIND_TREASURE]))
            slot->m_kind = RMG_TEMPLATE_TREASURE;
        if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_KIND_JUNCTION]))
            slot->m_kind = RMG_TEMPLATE_JUNCTION;
        slot->m_size = atoi(values[RMG_TEMPLATE_COLUMN_SIZE]);
        slot->m_minimumHumanPlayers = atoi(values[RMG_TEMPLATE_COLUMN_MINIMUM_HUMAN_PLAYERS]);
        slot->m_maximumHumanPlayers = atoi(values[RMG_TEMPLATE_COLUMN_MAXIMUM_HUMAN_PLAYERS]);
        slot->m_minimumPlayers = atoi(values[RMG_TEMPLATE_COLUMN_MINIMUM_PLAYERS]);
        slot->m_maximumPlayers = atoi(values[RMG_TEMPLATE_COLUMN_MAXIMUM_PLAYERS]);
        if (slot->m_minimumHumanPlayers > humanPlayers ||
            slot->m_maximumHumanPlayers < humanPlayers ||
            slot->m_minimumPlayers > computerPlayers + humanPlayers ||
            slot->m_maximumPlayers < computerPlayers + humanPlayers) {
            delete slot;
            continue;
        }

        slot->m_playerIndex = atoi(values[RMG_TEMPLATE_COLUMN_PLAYER_INDEX]) - 1;
        slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] =
            atoi(values[RMG_TEMPLATE_COLUMN_PLAYER_BASIC_COUNT]);
        slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] =
            atoi(values[RMG_TEMPLATE_COLUMN_PLAYER_CASTLE_COUNT]);
        slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_DENSITY] =
            atoi(values[RMG_TEMPLATE_COLUMN_PLAYER_BASIC_DENSITY]);
        slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_DENSITY] =
            atoi(values[RMG_TEMPLATE_COLUMN_PLAYER_CASTLE_DENSITY]);
        slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] =
            atoi(values[RMG_TEMPLATE_COLUMN_NEUTRAL_BASIC_COUNT]);
        slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] =
            atoi(values[RMG_TEMPLATE_COLUMN_NEUTRAL_CASTLE_COUNT]);
        slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_DENSITY] =
            atoi(values[RMG_TEMPLATE_COLUMN_NEUTRAL_BASIC_DENSITY]);
        slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_DENSITY] =
            atoi(values[RMG_TEMPLATE_COLUMN_NEUTRAL_CASTLE_DENSITY]);
        slot->m_neutralTownsMatchZone = false;
        if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_NEUTRAL_TOWNS_MATCH_ZONE]))
            slot->m_neutralTownsMatchZone = true;
        // RoE maps have no Conflux.
        if (mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
            index = kNumTownTypes;
        else {
            index = eTownConflux;
            slot->m_allowedTowns[eTownConflux] = 0;
        }
        while (index--) {
            if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ALLOWED_TOWNS + index]))
                slot->m_allowedTowns[index] = 1;
            else
                slot->m_allowedTowns[index] = 0;
        }
        for (index = 0; index < NUM_RESOURCES; ++index)
            slot->m_mineCounts[index] = atoi(values[RMG_TEMPLATE_COLUMN_MINE_COUNTS + index]);
        for (index = 0; index < NUM_RESOURCES; ++index)
            slot->m_mineDensities[index] = atoi(values[RMG_TEMPLATE_COLUMN_MINE_DENSITIES + index]);
        slot->m_useNativeTerrain = isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_USE_NATIVE_TERRAIN]);
        anyTerrain = false;
        for (index = 0; index < eTerrainWater; ++index) {
            slot->m_allowedTerrain[index] =
                isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ALLOWED_TERRAIN + index]);
            if (slot->m_allowedTerrain[index])
                anyTerrain = true;
        }
        if (!anyTerrain)
            slot->m_allowedTerrain[eTerrainDirt] = 1;
        switch (tolower(values[RMG_TEMPLATE_COLUMN_MONSTER_STRENGTH][0])) {
        case 'n': slot->m_monsterStrength = RMG_ZONE_MONSTERS_NONE; break;
        case 'w': slot->m_monsterStrength = RMG_ZONE_MONSTERS_WEAK; break;
        case 'a': slot->m_monsterStrength = RMG_ZONE_MONSTERS_AVERAGE; break;
        case 's': slot->m_monsterStrength = RMG_ZONE_MONSTERS_STRONG; break;
        default: slot->m_monsterStrength = RMG_ZONE_MONSTERS_AVERAGE; break;
        }
        slot->m_guardsMatchZone = isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_GUARDS_MATCH_ZONE]);
        // Neutral, then one slot per town type.
        for (index = 0; index < kNumTownTypes + 1; ++index)
            slot->m_allowedMonsters[index] =
                isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ALLOWED_MONSTERS + index]);
        // Retail bug: the monster flags start with neutral, so slot
        // eTownConflux is Fortress's: RoE maps lose their Fortress guards
        // instead (0x538889 clears +0x9d, m_allowedMonsters[8]).
        if (mapVersion < RMG_MAP_ARMAGEDDONS_BLADE)
            slot->m_allowedMonsters[eTownConflux] = 0;
        for (index = 0; index < RMG_TREASURE_BAND_COUNT; ++index) {
            slot->m_treasure[index].m_minimum = atoi(values[
                RMG_TEMPLATE_COLUMN_TREASURE_MINIMUM + RMG_TEMPLATE_TREASURE_COLUMN_COUNT * index]);
            slot->m_treasure[index].m_maximum = atoi(values[
                RMG_TEMPLATE_COLUMN_TREASURE_MAXIMUM + RMG_TEMPLATE_TREASURE_COLUMN_COUNT * index]);
            slot->m_treasure[index].m_density = atoi(values[
                RMG_TEMPLATE_COLUMN_TREASURE_DENSITY + RMG_TEMPLATE_TREASURE_COLUMN_COUNT * index]);
        }
        mapTemplate->m_zones.push_back(slot);
    }
}

// Reads a template's connections from the same rows: a row whose two zone
// columns name zones of the template, and whose player limits admit the
// request, connects them both ways with its value, its "wide" (unguarded)
// and border guard flags.
//
// Evidence: SoD emits the zone reader at 0x604070 and the connection reader
// at 0x604980. Mac keeps the same order ahead of loadTemplates.
// One connection record serves every row (Mac keeps it at 0x38(r1)): its
// address escapes to push_back on an earlier iteration, so each flag store
// invalidates the field-vector pointer and retail reloads it before every
// column, exact in the editor. A per-row record keeps the pointer live, and
// the zone-file field predicate adds null tests retail lacks. Mac 0x237144
// tests column 76 against ' ' again after column 77's nonempty test; VC6
// folds that repeated test.
MAC_ADDRESS(0x2370bc, 0x230)
static void readRmgTemplateConnections(const TSpreadsheetResource* sheet,
    type_map_def* mapTemplate, int firstRow, int endRow,
    int humanPlayers, int computerPlayers)
{
    int connectionRow;
    type_zone_def* first;
    type_zone_def* second;
    type_zone_connection connection;
    int firstZone;
    int secondZone;
    for (connectionRow = firstRow; connectionRow < endRow; ++connectionRow) {
        const TSpreadsheetResource::TStringVector& fields = sheet->GetRow(connectionRow);
        if (fields.size() <= RMG_TEMPLATE_COLUMN_CONNECTION_MAXIMUM_PLAYERS)
            continue;
        if (!fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0]
            || fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0] == ' ')
            continue;
        // Retail bug: the second zone's blank test reads the first zone's
        // column again, so a second zone given as spaces is not skipped
        // here: it reads as zone 0, which find_zone then rarely finds.
        // The game's own rmg.txt has no such row.
        if (!fields[RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE][0]
            || fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0] == ' ')
            continue;
        firstZone = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE]);
        secondZone = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE]);
        first = mapTemplate->find_zone(firstZone);
        second = mapTemplate->find_zone(secondZone);
        if (!first || !second)
            continue;
        connection.m_destination = second;
        connection.m_value = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_VALUE]);
        connection.m_unguarded = fields[RMG_TEMPLATE_COLUMN_CONNECTION_UNGUARDED][0]
            && fields[RMG_TEMPLATE_COLUMN_CONNECTION_UNGUARDED][0] != ' ';
        connection.m_placeBorderObjects = fields[RMG_TEMPLATE_COLUMN_CONNECTION_BORDER_GUARD][0]
            && fields[RMG_TEMPLATE_COLUMN_CONNECTION_BORDER_GUARD][0] != ' ';
        connection.m_minimumHumanPlayers = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_MINIMUM_HUMAN_PLAYERS]);
        connection.m_maximumHumanPlayers = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_MAXIMUM_HUMAN_PLAYERS]);
        connection.m_minimumPlayers = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_MINIMUM_PLAYERS]);
        connection.m_maximumPlayers = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_MAXIMUM_PLAYERS]);
        connection.m_connected = false;
        if (connection.m_minimumHumanPlayers > humanPlayers
            || connection.m_maximumHumanPlayers < humanPlayers
            || connection.m_minimumPlayers > computerPlayers + humanPlayers
            || connection.m_maximumPlayers < computerPlayers + humanPlayers)
            continue;
        first->m_connections.push_back(connection);
        connection.m_destination = first;
        second->m_connections.push_back(connection);
    }
}

// Reads rmg.txt and keeps the templates that suit the request. A template
// starts at a row with a name and its size range and runs until the next
// such row:
//
//   row   name  min  max  zone ...          connection ...
//   3     T1    1    4    zone 1  ...       1 2 ...
//   4                     zone 2  ...       2 3 ...
//   5                     zone 3  ...
//   6     T2    ...
//
// The map's size counts one for each 36x36 level (a small one-level map is
// 1, an extra large two-level map 32), halved with islands, but at least 1;
// a template is kept if the size is within its range, its zones and
// connections that admit the request are read, and it seats the players.
// The kept template's zones are then numbered from 0 in their row order.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x603c80, byte-equal at /Od /ZI):
// the row cursor, first and end rows and the template declared up front,
// the volume through the map's accessors, and a delete-and-continue at
// each rejection (size, then player slots), as Mac 0x2372ec also has them.
// The sheet is released through ResourceManager::Dispose, as every other
// spreadsheet loader does.
VA(0x00537FF0, 0x482)
MAC_ADDRESS(0x2372ec, 0x304)
OD_ADDRESS(0x603c80, 0x321)
void type_random_map_generator::loadTemplates()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00682804, rmgTemplatesFilename, "rmg.txt"));
    int row = RMG_FIRST_DATA_ROW;
    int firstRow;
    int endRow;
    type_map_def* mapTemplate;
    int mapSize = m_map.get_height() * m_map.get_width() * m_map.get_levels()
                / (MAP_DIMENSION_SMALL * MAP_DIMENSION_SMALL);
    if (m_waterContent == RMG_WATER_ISLANDS)
        mapSize = max(mapSize / 2, 1);
    while (row < sheet->GetNumberOfRows()) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (values.size() <= RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE)
#else
        // Retail bug: a row that ends at the minimum size passes this test
        // and the maximum size is read one past the row's end. The game's
        // own rmg.txt has no such row.
        //
        // Evidence: 0x5380ae goes on from a size of 2.
        if (values.size() < RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE)
#endif
        {
            ++row;
            continue;
        }
        mapTemplate = new type_map_def;
        mapTemplate->m_minimumSize = atoi(values[RMG_TEMPLATE_COLUMN_MINIMUM_SIZE]);
        mapTemplate->m_maximumSize = atoi(values[RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE]);
        mapTemplate->m_name = values[RMG_TEMPLATE_COLUMN_NAME];
        firstRow = row++;
        while (row < sheet->GetNumberOfRows()
            && (!sheet->GetRow(row)[0][0] || sheet->GetRow(row)[0][0] == ' '))
            ++row;
        endRow = row;
        if (mapSize < mapTemplate->m_minimumSize || mapSize > mapTemplate->m_maximumSize) {
            delete mapTemplate;
            continue;
        }
        readRmgTemplateZones(sheet, mapTemplate, firstRow, endRow,
            m_humanPlayerCount, m_computerPlayerCount, m_mapVersion);
        readRmgTemplateConnections(sheet, mapTemplate, firstRow, endRow,
            m_humanPlayerCount, m_computerPlayerCount);
#if defined(HOMM3_RMG_HOTFIX)
        if (!mapTemplate->isUsable(m_humanPlayerCount, m_computerPlayerCount))
#else
        if (!mapTemplate->hasPlayerSlots(m_humanPlayerCount, m_computerPlayerCount))
#endif
        {
            delete mapTemplate;
            continue;
        }
        for (unsigned int zone = 0; zone < mapTemplate->m_zones.size(); ++zone)
            mapTemplate->m_zones[zone]->m_zoneIndex = zone;
        m_templates.push_back(mapTemplate);
    }
    ResourceManager::Dispose(sheet);
}

// Builds the list of treasure definitions zones draw from (see
// type_treasure_def): plain objects with a fixed value and weight, the
// Pandora's boxes, the keymaster's tents of every colour, the creature
// dwellings, prisons, random artifacts and resources, the seer huts of every
// seer prototype, shrines, scrolls and the witch hut. RoE maps get only the
// RoE creatures and dwellings.
//
// Evidence: Retail shows construction followed by an append through all
// three stages of VC6's inline ladder: early sites retain
// vector::insert(pos, value), middle sites vector::insert(pos, 1, value),
// late sites vector::push_back, all from one push_back in the source. The
// four loops below are the only repeated structures in retail; every other
// registration is a statement of its own.
// The retained calls follow C2's budget rule exactly (inline replay): the
// nested insert(pos, value) expands while budget / remaining sites >= 64,
// and nothing expands once the running size reaches 35000 (the tail's
// push_back calls). These source facts set that budget in both images:
// - Mac 0x232334 loads 17, the subtype, -1 and 40 and calls 0x2322ac, which
//   forwards its four arguments unchanged: type_flaggable_def takes the
//   whole treasure tuple and type_map_dwelling_def supplies the constants
//   (callee costs 48 + 54 instead of 42 + 48).
// - Mac counts the first creature loop, the key tents and the dwellings in
//   r30 but the seer-hut creature loop in r27. CodeWarrior gives one shared
//   counter r27 in both loops (compiled) and r30/r27 for two declarations:
//   the seer-hut loop declares its own counter. The /Od SoD 3.1 game
//   (0x604c70) also keeps the first three in one slot ([ebp-0x14]), so they
//   share one counter `i` here. /Od reuses it for the seer-hut subtype
//   and skips negative levels with continue in both creature loops.
// - SoD 0x605615..0x605641 reads the tent count directly into i.
//   Both creature scans count down to zero (Mac 0x2377f0, 0x23a96c).
//   Naming a reference to the tents added a slot absent at /Od.
// Both creature loops assign the count with if/else straight into the loop
// counter: Mac branches to two separate count loads (unlike the dwelling
// loop's one-armed overwrite), and the retail loop entries (mov/dec/test)
// of both images reject a ternary-plus-copy local. m_disabledKeyTents is an
// MSL vector<bool> on Mac; VC6's std::vector<bool> is the byte vector with
// the same inline costs (compiled).
// Retail calls vector<type_treasure_def*>::insert(pos, n, value) at 0x54d120,
// the pointer-vector body recruit.cpp labels for widget; `homm3 delink`
// admits that fold once this caller matches.
VA(0x00538B10, 0x2241)
MAC_ADDRESS(0x2375f0, 0x4880)
void type_random_map_generator::initializeObjectGenerators()
{
    m_objectGenerators.push_back(new type_treasure_def(ALTAR_OF_SACRIFICE, 0, 100, 20));
    m_objectGenerators.push_back(new type_treasure_def(ARENA, 0, 3000, 50));

    int i;
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
        i = kNumCreatureTypes;
    else
        i = kNumRoECreatureTypes;
    while (i--) {
        if (akCreatureTypeTraits[i].level < 0)
            continue;
        m_objectGenerators.push_back(
            new type_black_box_creature_def(static_cast<TCreatureType>(i)));
    }

    m_objectGenerators.push_back(
        new type_black_box_experience_def(5000));
    m_objectGenerators.push_back(
        new type_black_box_experience_def(10000));
    m_objectGenerators.push_back(
        new type_black_box_experience_def(15000));
    m_objectGenerators.push_back(
        new type_black_box_experience_def(20000));

    m_objectGenerators.push_back(new type_black_box_gold_def(5000));
    m_objectGenerators.push_back(new type_black_box_gold_def(10000));
    m_objectGenerators.push_back(new type_black_box_gold_def(15000));
    m_objectGenerators.push_back(new type_black_box_gold_def(20000));

    m_objectGenerators.push_back(new type_black_box_spells_def(5000, 1, 1, eSchoolAll));
    m_objectGenerators.push_back(new type_black_box_spells_def(7500, 2, 2, eSchoolAll));
    m_objectGenerators.push_back(new type_black_box_spells_def(10000, 3, 3, eSchoolAll));
    m_objectGenerators.push_back(new type_black_box_spells_def(12500, 4, 4, eSchoolAll));
    m_objectGenerators.push_back(new type_black_box_spells_def(15000, 5, 5, eSchoolAll));
    m_objectGenerators.push_back(new type_black_box_spells_def(15000, 1, 5, eSchoolAir));
    m_objectGenerators.push_back(new type_black_box_spells_def(15000, 1, 5, eSchoolFire));
    m_objectGenerators.push_back(new type_black_box_spells_def(15000, 1, 5, eSchoolWater));
    m_objectGenerators.push_back(new type_black_box_spells_def(15000, 1, 5, eSchoolEarth));
    m_objectGenerators.push_back(new type_black_box_spells_def(30000, 1, 5, eSchoolAll));

    i = m_objectPrototypes[BORDER_TENT].size();
    m_disabledKeyTents.resize(i);
    while (i--) {
        m_disabledKeyTents[i] = false;
        m_objectGenerators.push_back(new type_key_tent_def(i, 5000));
        m_objectGenerators.push_back(new type_key_tent_def(i, 7500));
        m_objectGenerators.push_back(new type_key_tent_def(i, 10000));
        m_objectGenerators.push_back(new type_key_tent_def(i, 15000));
        m_objectGenerators.push_back(new type_key_tent_def(i, 20000));
    }

    m_objectGenerators.push_back(new type_treasure_def(BLACK_MARKET, 0, 8000, 20));
    m_objectGenerators.push_back(new type_treasure_def(BUOY, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(CAMPFIRE, 0, 2000, 500));
    m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, CARTOGRAPHER_WATER, 5000, 20));
    m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, CARTOGRAPHER_LAND, 10000, 20));
    m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, CARTOGRAPHER_UNDERGROUND, 7500, 20));
    m_objectGenerators.push_back(new type_treasure_def(CLOVER_FIELD, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_cyclops_bank, 3000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_dwarf_bank, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_griffin_bank, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_imp_bank, 5000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_medusa_bank, 1500, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_naga_bank, 3000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_dragonfly_bank, 9000, 100));

    i = CREATURE_GENERATOR_1_TYPE_COUNT;
    if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE)
        i = ROE_CREATURE_GENERATOR_1_TYPE_COUNT;
    while (i--)
        m_objectGenerators.push_back(new type_map_dwelling_def(i));

    m_objectGenerators.push_back(new type_treasure_def(DEAD_GUY, 0, 500, 100));
    m_objectGenerators.push_back(new type_treasure_def(DEFENSE_TOWER, 0, 1500, 100));
    m_objectGenerators.push_back(new type_treasure_def(DERELICT_SHIP, 0, 4000, 20));
    m_objectGenerators.push_back(new type_treasure_def(DRAGON_CITY, 0, 10000, 100));
    m_objectGenerators.push_back(new type_treasure_def(FAERIE_RING, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(FLOTSAM, 0, 500, 1000));
    m_objectGenerators.push_back(new type_treasure_def(FOUNTAIN_OF_FORTUNE, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(FOUNTAIN_OF_YOUTH, 0, 100, 50));
    m_objectGenerators.push_back(new type_treasure_def(GARDEN_OF_REVELATION, 0, 1500, 100));
    m_objectGenerators.push_back(new type_treasure_def(HILL_FORT, 0, 7000, 20));
    m_objectGenerators.push_back(new type_treasure_def(IDOL_OF_FORTUNE, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(LEAN_TO, 0, 500, 100));
    m_objectGenerators.push_back(new type_treasure_def(LIBRARY, 0, 12000, 20));
    m_objectGenerators.push_back(new type_treasure_def(MAGIC_SCHOOL, 0, 1000, 50));
    m_objectGenerators.push_back(new type_treasure_def(MAGIC_SPRING, 0, 500, 50));
    m_objectGenerators.push_back(new type_treasure_def(MAGIC_WELL, 0, 250, 100));
    m_objectGenerators.push_back(new type_treasure_def(MERC_CAMP, 0, 1500, 100));
    m_objectGenerators.push_back(new type_treasure_def(MERMAID, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(MYSTICAL_GARDEN, 0, 500, 50));
    m_objectGenerators.push_back(new type_treasure_def(OASIS, 0, 100, 50));
    m_objectGenerators.push_back(new type_treasure_def(OBELISK, 0, 3500, 200));
    m_objectGenerators.push_back(new type_treasure_def(OBSERVATORY, 0, 750, 100));
    m_objectGenerators.push_back(new type_treasure_def(PILLAR_OF_FIRE, 0, 750, 100));
    m_objectGenerators.push_back(new type_treasure_def(POWER_SCHOOL, 0, 1500, 100));

    m_objectGenerators.push_back(new type_prison_def(0, 2500));
    m_objectGenerators.push_back(new type_prison_def(5000, 5000));
    m_objectGenerators.push_back(new type_prison_def(15000, 10000));
    m_objectGenerators.push_back(new type_prison_def(90000, 20000));
    m_objectGenerators.push_back(new type_prison_def(500000, 30000));
    m_objectGenerators.push_back(new type_treasure_def(PYRAMID, 0, 5000, 20));
    m_objectGenerators.push_back(new type_treasure_def(RALLY_FLAG, 0, 100, 100));

    m_objectGenerators.push_back(new type_artifact_def(RANDOM_ARTIFACT_1, 2000));
    m_objectGenerators.push_back(new type_artifact_def(RANDOM_ARTIFACT_2, 5000));
    m_objectGenerators.push_back(new type_artifact_def(RANDOM_ARTIFACT_3, 10000));
    m_objectGenerators.push_back(new type_artifact_def(RANDOM_ARTIFACT_4, 20000));

    m_objectGenerators.push_back(new type_resource_lump_def(RANDOM_RESOURCE, 0, 1500, 2000));
    m_objectGenerators.push_back(new type_treasure_def(REFUGEE_CAMP, 0, 5000, 20));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, WOOD, 1400, 300));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, ORE, 1400, 300));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, MERCURY, 2000, 300));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, SULFUR, 2000, 300));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, CRYSTAL, 2000, 300));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, GEMS, 2000, 300));
    m_objectGenerators.push_back(new type_resource_lump_def(RESOURCE, GOLD, 750, 300));
    m_objectGenerators.push_back(new type_treasure_def(SANCTUARY, 0, 100, 50));
    m_objectGenerators.push_back(new type_scholar_def());
    m_objectGenerators.push_back(new type_treasure_def(SEA_CHEST, 0, 1500, 500));

    for (i = 0; i < m_objectPrototypes[SEER].size(); ++i) {
        int creature;
        if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
            creature = kNumCreatureTypes;
        else
            creature = kNumRoECreatureTypes;
        while (creature--) {
            if (akCreatureTypeTraits[creature].level < 0)
                continue;
            m_objectGenerators.push_back(
                new type_quest_creature_def(static_cast<TCreatureType>(creature), i));
        }

        m_objectGenerators.push_back(
            new type_quest_experience_def(5000, i));
        m_objectGenerators.push_back(
            new type_quest_experience_def(10000, i));
        m_objectGenerators.push_back(
            new type_quest_experience_def(15000, i));
        m_objectGenerators.push_back(
            new type_quest_experience_def(20000, i));
        m_objectGenerators.push_back(new type_quest_gold_def(5000, i));
        m_objectGenerators.push_back(new type_quest_gold_def(10000, i));
        m_objectGenerators.push_back(new type_quest_gold_def(15000, i));
        m_objectGenerators.push_back(new type_quest_gold_def(20000, i));
    }

    m_objectGenerators.push_back(new type_treasure_def(SEPULCHER, 0, 1000, 100));
    m_objectGenerators.push_back(new type_treasure_def(SHIPWRECK, 0, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(SHIPWRECK_SURVIVOR, 0, 1500, 50));
    m_objectGenerators.push_back(new type_shrine_def(SHRINE1, 500));
    m_objectGenerators.push_back(new type_shrine_def(SHRINE2, 2000));
    m_objectGenerators.push_back(new type_shrine_def(SHRINE3, 3000));
    m_objectGenerators.push_back(new type_treasure_def(SIREN, 0, 100, 20));
    m_objectGenerators.push_back(new type_spell_scroll_def(1, 500));
    m_objectGenerators.push_back(new type_spell_scroll_def(2, 2000));
    m_objectGenerators.push_back(new type_spell_scroll_def(3, 3000));
    m_objectGenerators.push_back(new type_spell_scroll_def(4, 4000));
    m_objectGenerators.push_back(new type_spell_scroll_def(5, 5000));
    m_objectGenerators.push_back(new type_treasure_def(STABLES, 0, 200, 40));
    m_objectGenerators.push_back(new type_treasure_def(TAVERN, 0, 100, 20));
    m_objectGenerators.push_back(new type_treasure_def(TEMPLE, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(THIEVES_DEN, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(TRADING_POST, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(TRAINING_GROUNDS, 0, 1500, 200));
    m_objectGenerators.push_back(new type_treasure_def(TREASURE_CHEST, 0, 1500, 1000));
    m_objectGenerators.push_back(new type_treasure_def(TREE_OF_KNOWLEDGE, 0, 2500, 50));
    m_objectGenerators.push_back(new type_treasure_def(UNIVERSITY, 0, 2500, 20));
    m_objectGenerators.push_back(new type_treasure_def(WAGON, 0, 500, 50));
    m_objectGenerators.push_back(new type_treasure_def(WAR_MACHINE_FACTORY, 0, 1500, 50));
    m_objectGenerators.push_back(new type_treasure_def(WAR_SCHOOL, 0, 1000, 50));
    m_objectGenerators.push_back(new type_treasure_def(WARRIOR_TOMB, 0, 6000, 20));
    m_objectGenerators.push_back(new type_treasure_def(WATER_WHEEL, 0, 750, 50));
    m_objectGenerators.push_back(new type_treasure_def(WATERING_HOLE, 0, 500, 50));
    m_objectGenerators.push_back(new type_treasure_def(WINDMILL, 0, 2500, 150));
    m_objectGenerators.push_back(new type_witch_hut_def());
}

// Whether a zone may take its current site in the layout: a human or
// computer zone goes underground only with an Inferno, Necropolis or
// Dungeon town, and on one level every other zone's site stays at least
// 0.8 times the sum of the two sizes away.
//
// Evidence: The candidate generators and create_zones call this predicate.
// Mac 0x23bf6c retains getRmgDistance on the XY bases of these owned
// positions. Restoring that shared call reproduces every Windows byte;
// its source partner type_map_zone::is_adjacent uses the same helper.
VA(0x0053AD60, 0x113)
MAC_ADDRESS(0x23be70, 0x14c) // anchor-callee 0x53e2ea/0x53af04; thiscall, ret 4
VA_AT(h3maped, 0x004a1701, 0xf4)
OD_ADDRESS(0x6098e0, 0x16c)
bool type_random_map_generator::canPlaceZone(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    type_3d_point position = zone->get_center();
    int size = zone->get_definition()->m_size;
    int other;
    const bool playerStart = slot->m_kind == RMG_TEMPLATE_HUMAN
                          || slot->m_kind == RMG_TEMPLATE_COMPUTER;
    if (playerStart
        && position.m_z == RMG_UNDERGROUND_LEVEL
        && zone->get_town() != eTownInferno
        && zone->get_town() != eTownNecropolis
        && zone->get_town() != eTownDungeon)
        return false;
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    for (other = 0; other < m_zones.size(); ++other) {
        type_map_zone* otherZone = m_zones[other];
        if (otherZone->get_center().m_z != position.m_z)
            continue;
        if (otherZone->get_definition()->m_zoneIndex == zoneIndex)
            continue;
        int distance = getRmgDistance(otherZone->get_center(), position);
        if (10 * distance < 8 * (size + otherZone->get_definition()->m_size))
            return false;
    }
    return true;
}

// Collects sites for a zone next to a placed zone C, sizes a and b: 32
// sites on a circle of radius a + b round C (one every 11.25 degrees, see
// g_rmgDirectionCosines), and on a two-level map the site straight above
// or below C and 32 sites of radius max(a, b) on the other level. Each
// site canPlaceZone accepts is kept.
//
//           . . . . .
//         .           .
//        .             .      . candidate sites on this level
//        .      C ---- .      ---- radius a + b
//        .             .
//         .           .
//           . . . . .
//
// Evidence: place_zone (0x53b970) passes an existing centre, the zone being
// placed and its 12-byte position vector. The name is role-derived.
// Each probe stores its coordinates straight into the zone: Mac 0x23c09c..
// 0x23c0a4 and 0x23c1ec..0x23c1f4 write the two converted values and the
// level to zone+0x10/0x14/0x18 with no constructed position between, as the
// opposite-level probe does (Mac 0x23c0f0..0x23c104, editor 0x4a18f7..
// 0x4a1913). Retail converts y before x (0x53aeda sines, 0x53aee9 cosines)
// and keeps y on the stack across the second conversion. SoD passes both
// products to the setter, with a const template lookup at 0x609d60 for
// the center and the mutable one at 0x602fc0 for the zone being placed.
// Each successful probe reads the position back from the zone.
VA(0x0053AE80, 0x36A)
MAC_ADDRESS(0x23bfbc, 0x28c) // anchor-callee 0x53bab9/0x53bb23; thiscall, ret 0xc
VA_AT(h3maped, 0x004a17f5, 0x172)
void type_random_map_generator::add_locations(const type_map_zone* center,
    type_map_zone* zone, std::vector<type_3d_point>& candidates)
{
    int direction;
    int radius = center->get_definition()->m_size + zone->get_definition()->m_size;
    type_3d_point position = center->get_center();
    for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; ++direction) {
        zone->set_location(position.m_x + g_rmgDirectionCosines[direction] * radius,
            position.m_y + g_rmgDirectionSines[direction] * radius, position.m_z);
        if (canPlaceZone(zone))
            candidates.push_back(zone->get_center());
    }
    if (m_map.get_levels() == 1)
        return;
    zone->set_location(position.m_x, position.m_y, 1 - position.m_z);
    if (canPlaceZone(zone))
        candidates.push_back(zone->get_center());
    radius = center->get_definition()->m_size;
    if (radius < zone->get_definition()->m_size)
        radius = zone->get_definition()->m_size;
    for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; ++direction) {
        zone->set_location(position.m_x + g_rmgDirectionCosines[direction] * radius,
            position.m_y + g_rmgDirectionSines[direction] * radius, 1 - position.m_z);
        if (canPlaceZone(zone))
            candidates.push_back(zone->get_center());
    }
}

// How many of the zone's template connections lead to an already placed
// zone close enough to touch it (type_map_zone::is_adjacent).
//
// Evidence: Both connection-count passes in filterZonePositions share this
// helper. The map editor retains it at 0x4a1967; the game expands both
// calls. The destination zone pointer lives through the size comparison:
// retail loads its index afterward. Snapshotting the index first lets VC6
// fold away the empty-vector path; this order matches all 134 retail bytes.
// Mac 0x23c274..0x23c28c likewise reads the vector count before the index.
// SoD 3.1 at 0x609dc0 reads the template through its const getter and
// uses the mutable subscript for the generator's own zone vector. The
// out-of-range arm at 0x609e2f jumps straight to the loop increment.
MAC_ADDRESS(0x23c248, 0x9c)
int type_random_map_generator::countPlacedZoneConnections(const type_map_zone* zone)
{
    const type_zone_def* slot = zone->get_definition();
    const type_zone_def* destination;
    int connection;
    int result = 0;
    for (connection = 0; connection < slot->m_connections.size(); ++connection) {
        destination = slot->m_connections[connection].m_destination;
        if (destination->m_zoneIndex >= m_zones.size())
            continue;
        if (m_zones[destination->m_zoneIndex]->is_adjacent(*zone))
            ++result;
    }
    return result;
}

// The rectangle the laid-out zones cover, each zone a square of its size
// round its site. It always holds the origin, where the first zone began.
//
// Evidence: The bounds come back top, left, bottom, right (minimum y,
// minimum x, maximum y, maximum x), the order of a QuickDraw Rect. The
// y-first order is the original's: type_2d_point keeps x at +0 and
// get_square indexes rows by y.
VA(0x0053B1F0, 0xFE)
MAC_ADDRESS(0x23c2e4, 0x170)
OD_ADDRESS(0x609ea0, 0x12c)
void type_random_map_generator::getInitialZoneBounds(int& minimumY, int& minimumX,
    int& maximumY, int& maximumX) const
{
    int zone;
    type_3d_point position;

    minimumY = 0;
    minimumX = 0;
    maximumY = 0;
    maximumX = 0;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        position = m_zones[zone]->get_center();
        int size = m_zones[zone]->get_definition()->m_size;
        minimumY = min(minimumY, position.m_y - size);
        minimumX = min(minimumX, position.m_x - size);
        maximumY = max(maximumY, position.m_y + size + 1);
        maximumX = max(maximumX, position.m_x + size + 1);
    }
}

// Narrows a zone's candidate sites in three steps:
//
//   1. On a two-level map with a level still empty, keep only the sites on
//      the empty level, if there are any.
//   2. Keep the sites that touch the most connected zones.
//   3. Keep the sites whose layout, all placed zones and this one, fits
//      the smallest square; squares below mapSize count as mapSize.
//
// Retail bug: step 1 tests the found index with `> 0`, so when the only
// site on the empty level is the first candidate, every candidate stays
// and the zone may still go to the occupied level.
//
// Evidence: 0x53b3ac tests the index with `test edx, edx; jle`. Called by
// place_zone at 0x53bb38 with the zone, its vector of 12-byte candidate
// coordinates and the requested size. The names are role-derived.
// The ordinary by-value position setter preserves three loads before the
// stores; direct field assignment interleaves them. Retail retains all four
// connection-vector size calls. Default construction followed by
// assignment of the bounds-pass position fixes the LEA operand order at
// +0x3e5. One function-scope index serves every pass, as Mac 0x23c454 keeps
// every loop counter in r27.
// Written as the /Od SoD 3.1 game has it (0x60a020, byte-equal at /Od):
// the locals up front in that frame order but the bounds-pass position,
// declared after the best size is reset, the second connection pass
// storing its count, the bounds pass skipping the zone with a continue and
// both sizes read through get_definition().
VA(0x0053B2F0, 0x678)
MAC_ADDRESS(0x23c454, 0x62c) // anchor-callee 0x53bb38; thiscall, ret 0xc
OD_ADDRESS(0x60a020, 0x552)
void type_random_map_generator::filterZonePositions(
    type_map_zone* zone, std::vector<type_3d_point>& candidates, int mapSize)
{
    int i;
    int bestConnections = 0;
    int connections;
    unsigned char occupiedLevels[RMG_MAP_LEVEL_COUNT];
    int size;
    int minimumY;
    int maximumY;
    int minimumX;
    int maximumX;
    int candidateMinimumY;
    int candidateMaximumY;
    int candidateMinimumX;
    int candidateMaximumX;
    int candidateSize;
    int bestSize;

    if (m_map.get_levels() > 1) {
        occupiedLevels[RMG_SURFACE_LEVEL] = 0;
        occupiedLevels[RMG_UNDERGROUND_LEVEL] = 0;
        for (i = 0; i < m_zones.size(); ++i) {
            if (m_zones[i] != zone)
                occupiedLevels[m_zones[i]->get_center().m_z] = 1;
        }
        if (!occupiedLevels[RMG_SURFACE_LEVEL] || !occupiedLevels[RMG_UNDERGROUND_LEVEL]) {
            i = candidates.size();
            while (i--) {
                if (!occupiedLevels[candidates[i].m_z])
                    break;
            }
            // `> 0`, not `>= 0`: see the retail bug above.
            if (i > 0) {
                i = candidates.size();
                while (i--) {
                    if (occupiedLevels[candidates[i].m_z])
                        candidates.erase(candidates.begin() + i);
                }
            }
        }
    }

    for (i = 0; i < candidates.size(); ++i) {
        zone->set_location(candidates[i]);
        connections = countPlacedZoneConnections(zone);
        if (connections > bestConnections)
            bestConnections = connections;
    }
    for (i = candidates.size() - 1; i >= 0; --i) {
        zone->set_location(candidates[i]);
        connections = countPlacedZoneConnections(zone);
        if (connections < bestConnections)
            candidates.erase(candidates.begin() + i);
    }

    bestSize = 32000;
    type_3d_point position;
    minimumY = 0;
    minimumX = 0;
    maximumY = 0;
    maximumX = 0;
    for (i = 0; i < m_zones.size(); ++i) {
        if (m_zones[i] == zone)
            continue;
        position = m_zones[i]->get_center();
        size = m_zones[i]->get_definition()->m_size;
        minimumY = min(minimumY, position.m_y - size);
        minimumX = min(minimumX, position.m_x - size);
        maximumY = max(maximumY, position.m_y + size + 1);
        maximumX = max(maximumX, position.m_x + size + 1);
    }
    size = zone->get_definition()->m_size;
    for (i = 0; i < candidates.size(); ++i) {
        candidateMinimumY = min(minimumY, candidates[i].m_y - size);
        candidateMinimumX = min(minimumX, candidates[i].m_x - size);
        candidateMaximumY = max(maximumY, candidates[i].m_y + size + 1);
        candidateMaximumX = max(maximumX, candidates[i].m_x + size + 1);
        candidateSize = max(mapSize, candidateMaximumY - candidateMinimumY);
        candidateSize = max(candidateSize, candidateMaximumX - candidateMinimumX);
        bestSize = min(bestSize, candidateSize);
    }
    for (i = candidates.size() - 1; i >= 0; --i) {
        candidateMinimumY = min(minimumY, candidates[i].m_y - size);
        candidateMinimumX = min(minimumX, candidates[i].m_x - size);
        candidateMaximumY = max(maximumY, candidates[i].m_y + size + 1);
        candidateMaximumX = max(maximumX, candidates[i].m_x + size + 1);
        candidateSize = max(mapSize, candidateMaximumY - candidateMinimumY);
        candidateSize = max(candidateSize, candidateMaximumX - candidateMinimumX);
        if (bestSize < candidateSize)
            candidates.erase(candidates.begin() + i);
    }
}

#if defined(HOMM3_RMG_HOTFIX)
// A layout can exhaust its candidates even after template validation.
struct TRmgZonePlacementFailure {};
#endif

// Chooses a site for one zone of the layout. The first zone starts at the
// origin, on either level where it may stand. Each later zone collects
// sites round the placed zones it connects to (add_locations), or round
// every placed zone if that gives none, narrows them (filterZonePositions)
// and takes one at random.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x60a710): one index
// for both loops and the random pick, the coordinate setter
// set_location(x, y, level) for the seeds (0x609d80), the slot through
// get_definition(), and a continue for a destination not yet placed.
VA(0x0053B970, 0x232)
MAC_ADDRESS(0x23ca80, 0x20c) // anchor-callee 0x53bde2/0x53be39; thiscall, ret 8
OD_ADDRESS(0x60a710, 0x20e)
void type_random_map_generator::place_zone(type_map_zone* zone, int mapSize)
{
    int index;
    std::vector<type_3d_point> candidates;
    type_zone_def* slot;
    type_zone_def* destination;
    if (m_zones.size() == 0) {
        zone->set_location(0, 0, RMG_SURFACE_LEVEL);
        candidates.push_back(zone->get_center());
        if (m_map.get_levels() > 1) {
            zone->set_location(0, 0, RMG_UNDERGROUND_LEVEL);
            if (canPlaceZone(zone))
                candidates.push_back(zone->get_center());
        }
    } else {
        slot = zone->get_definition();
        for (index = 0; index < slot->m_connections.size(); ++index) {
            destination = slot->m_connections[index].m_destination;
            if (destination->m_zoneIndex >= m_zones.size())
                continue;
            add_locations(m_zones[destination->m_zoneIndex], zone, candidates);
        }
        if (candidates.size() == 0) {
            for (index = 0; index < m_zones.size(); ++index)
                add_locations(m_zones[index], zone, candidates);
        }
        filterZonePositions(zone, candidates, mapSize);
    }
#if defined(HOMM3_RMG_HOTFIX)
    if (candidates.size() == 0)
        throw TRmgZonePlacementFailure();
#endif
    index = rand() % candidates.size();
    zone->set_location(candidates[index]);
}

// Measures each zone's bounding rectangle on the map from its cells.
VA(0x0053BBB0, 0xFD)
MAC_ADDRESS(0x23cc8c, 0xf8)
VA_AT(h3maped, 0x004a2105, 0x87)
void type_random_map_generator::calculateZoneBounds()
{
    type_3d_point position;
    type_map_square* item = m_map.get_square(0, 0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->get_zone_number() >= 0)
                    m_zones[item->get_zone_number()]->update_extent(position);
            }
        }
    }
}

// Lays the template's zones out on a plane, then fits the layout to the
// map. Each zone is a circle of its template size round a site:
//
//   1. Zones are placed one by one in template order (place_zone); a
//      seated player's chosen town type replaces the zone's own draw.
//   2. Two more passes place every zone again, now among all the others.
//   3. The layout's bounding square is centred and scaled to the map;
//      sites and sizes scale with it. Each zone then chooses its terrain
//      and the creatures of its dwellings.
//
//   layout plane                    map
//     +-----------+                 +-------------+
//     |  (1)  (2) |    scale to     | 1     2     |
//     |     (3)   |    -------->    |    3        |
//     +-----------+                 +-------------+
//
// While placing, any layout square smaller than mapSize counts as that
// size: the smallest zone size times the map's side, divided by 5, 6 or 7
// for no water, normal water and islands.
//
// Evidence: Called by make_map (0x549930). Direct table expressions keep
// the sentinel loop of choose_dwelling_type; caching one town entry lets
// VC6 fold it away. Named scaled-width/height locals are flat. The centred
// square's span is the larger of the horizontal and vertical extents,
// horizontal first. Mac counts the two placement passes from 1 to 3
// (0x23cfa4, 0x23cfe4) and keeps one index register (r28) for all four
// loops: the scaling loop reuses slotIndex, which also gives the editor's
// placement counters retail's parameter-home slot (exact in both images).
// A separate final index, a hoisted declaration and folding minimumSize into
// mapSize are flat for the editor.
VA(0x0053BCB0, 0x33B)
MAC_ADDRESS(0x23cd84, 0x458)
void type_random_map_generator::place_zones(const type_map_def& mapTemplate)
{
    m_zones.clear();
    int slotIndex;
    int minimumSize = 32000;
    int mapSize;
    for (slotIndex = 0; slotIndex < mapTemplate.m_zones.size(); ++slotIndex) {
        const type_zone_def* slot = mapTemplate.m_zones[slotIndex];
        minimumSize = min(minimumSize, slot->m_size);
    }
    mapSize = minimumSize * m_map.get_width();
    mapSize = min(mapSize, minimumSize * m_map.get_height());
    switch (m_waterContent) {
    case RMG_WATER_NONE: mapSize /= 5; break;
    case RMG_WATER_NORMAL: mapSize /= 6; break;
    default: mapSize /= 7; break;
    }
    for (slotIndex = 0; slotIndex < mapTemplate.m_zones.size(); ++slotIndex) {
        type_zone_def* slot = mapTemplate.m_zones[slotIndex];
        type_map_zone* zone = new type_map_zone(slot);
#if defined(HOMM3_RMG_HOTFIX)
        // The generator owns the zone only after successful placement.
        std::auto_ptr<type_map_zone> pendingZone(zone);
#endif
        if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]
                + slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0
            && slot->m_playerIndex >= 0) {
            int player = m_playerIndexMap[slot->m_playerIndex + 1];
            if (player >= 0 && m_townChoices[player] != eTownNeutral)
                zone->set_town_type(m_townChoices[player]);
        }
        place_zone(zone, mapSize);
        m_zones.push_back(zone);
#if defined(HOMM3_RMG_HOTFIX)
        pendingZone.release();
#endif
    }
    int pass;
    for (pass = 1; pass < 3; ++pass) {
        for (slotIndex = 0; slotIndex < mapTemplate.m_zones.size(); ++slotIndex)
            place_zone(m_zones[slotIndex], mapSize);
    }
    int minimumY, minimumX, maximumY, maximumX;
    int span;
    int size;
    type_3d_point position;
    getInitialZoneBounds(minimumY, minimumX, maximumY, maximumX);
    span = max(maximumX - minimumX, maximumY - minimumY);
    size = max(m_map.get_width(), m_map.get_height());
    minimumY = (minimumY + maximumY - span) / 2;
    minimumX = (minimumX + maximumX - span) / 2;
    for (slotIndex = 0; slotIndex < m_zones.size(); ++slotIndex) {
        position = m_zones[slotIndex]->get_center();
        position.m_x = (position.m_x - minimumX) * size / span;
        position.m_y = (position.m_y - minimumY) * size / span;
        m_zones[slotIndex]->set_location(position);
        m_zones[slotIndex]->set_size(
            m_zones[slotIndex]->get_definition()->m_size * size / span);
        m_zones[slotIndex]->choose_terrain();
        // Every map version is >= 0, so `expanded` is always set.
        m_zones[slotIndex]->choose_dwelling_type(m_mapVersion >= RMG_MAP_RESTORATION_OF_ERATHIA);
    }
}

// Draws a ragged boundary of a zone from one point to another by midpoint
// displacement. Each piece is split at its midpoint, moved sideways at
// random by up to half the roughness (and half the piece's length) either
// way, and both halves are split again until they are one cell long:
//
//              m
//            /   \          m the displaced midpoint of from-to;
//          /       \        the pieces from-m and m-to are split
//    from o         o to    the same way
//
// Each cell reached gets the zone, and is marked to take the zone's
// terrain, except on the surface of an islands map, where only the island
// inside the zone is land (insetIslandZone).
//
// Retail bug: nothing keeps the line from crossing itself, another line or
// the middle of a zone, or from running through a third zone. Ground it
// cuts off is not reached when the zone is filled: it belongs to no zone
// and stays water (rock underground), even on a map without water. A piece
// that leaves the map is pressed onto its edge, a strip of the zone one cell
// wide.
//
// Evidence: The long reference selectors reproduce both irregular boundary
// drawers. By-value wrappers add argument homes; int references omit
// conversion temporaries.
// Mac 0x23d778..0x23d7bc (and mark_island_edge 0x23e424..0x23e468)
// tests midpoint == from, then == to, and lays the clamp arm out first,
// as in connectJunctionEntrance; Windows-flat.
// The clamp arm builds a map position and clamps its coordinates in place
// (Mac 0x23d7c0..0x23d8a8 here, 0x23e468..0x23e54c in mark_island_edge),
// then looks the cell up by position: through the generator's forwarder
// here (two copies, 0x23d8ac..0x23d8cc), through the map there (one,
// 0x23e550..0x23e564). Both Windows images are exact with either spelling;
// connectJunctionEntrance keeps its scalars for the reason recorded there.
VA(0x0053BFF0, 0x22B)
MAC_ADDRESS(0x23d684, 0x408)
void type_random_map_generator::drawIrregularZoneBoundary(
    type_2d_point from, type_2d_point to, int zoneIndex, int level, int roughness)
{
    std::vector<type_2d_point> pending;
    type_2d_point midpoint;
    type_2d_vector perpendicular;
    int length;
    int displacement;
    type_map_square* item;
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_ISLANDS;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            type_3d_point position(from.m_x, from.m_y, level);
            position.m_x = max(position.m_x, 0);
            position.m_x = min(position.m_x, m_map.get_width() - 1);
            position.m_y = max(position.m_y, 0);
            position.m_y = min(position.m_y, m_map.get_height() - 1);
            item = get_terrain_ptr(position);
            item->set_zone(zoneIndex);
            if (markBoundary)
                item->set_should_fill(true);
            from = to;
            continue;
        }
        perpendicular = rotate_left(to - from);
        length = perpendicular.length();
        if (length > 1) {
            displacement = min(length, roughness);
#if defined(HOMM3_RMG_HOTFIX)
            // A zone scaled below one cell (two on island coasts) still draws,
            // but leaves the midpoint in place.
            if (displacement < 1)
                displacement = 1;
#endif
            displacement = rand() % displacement - displacement / 2;
            perpendicular = perpendicular * displacement / length;
            midpoint += perpendicular;
        }
        pending.push_back(to);
        pending.push_back(midpoint);
    }
}

// Draws a straight boundary of a zone, a line walked from its left end to
// its right with straight and diagonal steps. The cells get the zone and,
// as for the ragged boundary, the mark to take its terrain; the last cell
// gets only the zone.
//
// Retail bug: the last cell is left unmarked even where no other line
// starts on it. That is so in the bottom-right corner of the map (the
// top-right one for a zone that covers the whole map), which stays water,
// or rock underground.
//
// Evidence: The map editor calls abs at all three uses of the vertical
// distance; the game's intrinsic folds them.
// Mac 0x23dafc..0x23db30 copies both endpoints into the point difference,
// each step setup stores its own diagonal X (0x23db60, 0x23dbc4), the loop
// test is the materialized operator!= (0x23dcb8..0x23dce4) and each step
// passes a copied vector to operator+= (0x23dc50..0x23dc7c); all
// Windows-flat.
VA(0x0053C220, 0x16A)
MAC_ADDRESS(0x23da90, 0x2a4)
OD_ADDRESS(0x60b660, 0x1e9)
void type_random_map_generator::mark_line(
    type_2d_point from, type_2d_point to, int zoneIndex, int level)
{
    if (from.m_x > to.m_x)
        std::swap(from, to);
    type_2d_vector delta = to - from;
    type_2d_vector straight;
    type_2d_vector diagonal;
    int error;
    int minor;
    int major;
    type_map_square* item;
    if (delta.m_x > abs(delta.m_y)) {
        major = delta.m_x;
        minor = abs(delta.m_y);
        straight.m_x = 1;
        straight.m_y = 0;
        diagonal.m_x = 1;
        if (delta.m_y > 0)
            diagonal.m_y = 1;
        else
            diagonal.m_y = -1;
    } else {
        major = abs(delta.m_y);
        minor = delta.m_x;
        straight.m_x = 0;
        if (delta.m_y > 0)
            straight.m_y = 1;
        else
            straight.m_y = -1;
        diagonal = straight;
        diagonal.m_x = 1;
    }
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_ISLANDS;
    error = major / 2;
    while (from != to) {
        item = get_terrain_ptr(from.m_x, from.m_y, level);
        item->set_zone(zoneIndex);
        if (markBoundary)
            item->set_should_fill(true);
        error += minor;
        if (error < major)
            from += straight;
        else {
            error -= major;
            from += diagonal;
        }
    }
    get_terrain_ptr(from.m_x, from.m_y, level)->set_zone(zoneIndex);
}

// Evidence: All seven SoD calls go straight to 0x60c270 within this file,
// bypassing the incremental link table (first call at 0x60ba71).
static type_2d_point clipRmgBoundaryPoint(
    type_2d_point point, type_2d_point toward, const TRmgZoneBounds& bounds);

// Draws a zone's boundary on the map: its Voronoi cell, the points nearer
// to its site than to any other, cut to the map. The walk goes round the
// cell's edges from the first one that starts on the map. An edge leaving
// the map is cut where it leaves, and the boundary follows the map's
// border clockwise, through its corners, to where the next edge comes back
// in. A boundary shared with another zone is drawn once, by the zone of
// lower index, ragged when irregular, with the smaller of the two sizes as
// roughness; edges along the map border are drawn by the zone itself. The
// corners of the drawn polygon are kept as the zone's vertices. A cell
// with no edge on the map covers the whole map.
//
//     map corner o---------------x . . .      x where an edge leaves or
//                |     zone       \            comes back onto the map
//                |                 \           . the rest of the edge,
//                |      site        *          off the map
//                |                 /           * Voronoi vertex
//                x----------------*
//              .
//
// Evidence: create_zones (0x53e050) calls this with a vertex returned by
// the Voronoi lookup at 0x5fd6b0. The body records the polygon at
// zone+0x3f4. The names are provisional; Dreamcast has no RMG compiland.
// The found flag folds away, but its do/while plus post-search fallback
// recovers retail's backward jne, rectangle fall-through, and later success
// block; returning from inside the search sinks the rectangle to the end.
// SoD 0x60b970 calls add_vertex (0x60c180) seven times, passing
// the point by value. It follows the twin at 0x60bc58 and reads its zone
// at 0x60bc5f.
// Mac 0x23de80..0x23deec builds the two left corners, then assigns the
// existing from/to endpoints to the right corners. Mac 0x23e11c..0x23e1b4
// also resets the search flag and refreshes both endpoint snapshots before
// clipping. Retain that complete search phase.
// Both bounds tests are written out: Mac branches on each of the four
// comparisons (0x23ddf4..0x23de28, 0x23e16c..0x23e1a0), where CodeWarrior
// materializes an inline predicate's result as it does operator!= just
// below (0x23de30..0x23de4c). The corner loop reads the point fields: Mac
// compares from's coordinate with the bound (cmpw r4,r7 at 0x23e1c0) and
// loads from before to in the loop test (0x23e2d0), CodeWarrior's order for
// fields. getX()/getY() reverse both comparisons.
// SoD 0x60bd3a calls min(roughness, neighbour->get_size()) directly, with
// no ownRoughness/neighbourRoughness locals. That form matches all 1,645
// SoD bytes but leaves an extra _Ufill call and changes _Construct and
// _Destroy in Complete (97.10); naming the two inputs preserves the vector
// expansions at 0x53c390.
// The border is followed clockwise, one corner at a time.
// North is up:  upperLeft -> upperRight
//                   ^             v
//               lowerLeft <- lowerRight
VA(0x0053C390, 0x730)
MAC_ADDRESS(0x23dd34, 0x614) // caller 0x53e5f4/0x53e602, ret 8; retail-only
void type_random_map_generator::traceZoneBoundary(
    type_edge* first, bool irregular)
{
    type_edge* vertex = first;
    type_map_zone* zone = vertex->get_zone();
    const type_zone_def* templateZone = zone->get_definition();
    int zoneIndex = templateZone->m_zoneIndex;
    type_3d_point zonePosition = zone->get_center();
    int level = zonePosition.m_z;
    TRmgZoneBounds bounds;
    bounds.m_minimumY = 0;
    bounds.m_minimumX = 0;
    bounds.m_maximumY = m_map.get_height();
    bounds.m_maximumX = m_map.get_width();
    type_edge* next;
    type_2d_point originalFrom;
    type_2d_point originalTo;
    type_2d_point from;
    type_2d_point to;

    bool found = false;
    do {
        next = vertex->get_next();
        originalFrom = vertex->get_voronoi_vertex();
        originalTo = next->get_voronoi_vertex();
        from = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
        to = clipRmgBoundaryPoint(originalTo, originalFrom, bounds);
        if (from.m_x >= bounds.m_minimumX && from.m_x < bounds.m_maximumX
            && from.m_y >= bounds.m_minimumY && from.m_y < bounds.m_maximumY
            && from != to) {
            found = true;
            break;
        }
        vertex = next;
    } while (vertex != first);
    if (!found) {
        type_2d_point upperLeft(bounds.m_minimumX, bounds.m_minimumY);
        type_2d_point lowerLeft(bounds.m_minimumX, bounds.m_maximumY - 1);
        from = type_2d_point(bounds.m_maximumX - 1, bounds.m_maximumY - 1);
        to = type_2d_point(bounds.m_maximumX - 1, bounds.m_minimumY);
        mark_line(from, to, zoneIndex, level);
        mark_line(to, upperLeft, zoneIndex, level);
        mark_line(upperLeft, lowerLeft, zoneIndex, level);
        mark_line(lowerLeft, from, zoneIndex, level);
        zone->add_vertex(from);
        zone->add_vertex(to);
        zone->add_vertex(upperLeft);
        zone->add_vertex(lowerLeft);
        return;
    }

    type_map_zone* neighbour = NULL;
    first = vertex;
    do {
        next = vertex->get_next();
        neighbour = next->get_reverse_edge()->get_zone();
        originalFrom = vertex->get_voronoi_vertex();
        originalTo = next->get_voronoi_vertex();
        from = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
        to = clipRmgBoundaryPoint(originalTo, originalFrom, bounds);
        zone->add_vertex(from);

        if (!neighbour || neighbour->get_definition()->m_zoneIndex > zoneIndex) {
            int roughness = zone->get_size();
            if (neighbour) {
                // FLAGGED FOR CLEANUP (accepted for 100%): the two inputs
                // of min are named only for Complete's vector expansions;
                // SoD 3.1 passes roughness and get_size() directly.
                int ownRoughness = roughness;
                int neighbourRoughness = neighbour->get_size();
                roughness = min(ownRoughness, neighbourRoughness);
            }
            if (irregular)
                drawIrregularZoneBoundary(from, to, zoneIndex, level, roughness);
            else
                mark_line(from, to, zoneIndex, level);
        }

        vertex = next;
        if (to != originalTo) {
            from = to;
            found = false;
            do {
                next = vertex->get_next();
                originalFrom = vertex->get_voronoi_vertex();
                originalTo = next->get_voronoi_vertex();
                to = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
                if (to.m_x >= bounds.m_minimumX && to.m_x < bounds.m_maximumX
                    && to.m_y >= bounds.m_minimumY && to.m_y < bounds.m_maximumY)
                    found = true;
                else
                    vertex = next;
            } while (!found);
            type_2d_point corner;
            // Retail bug: when an edge leaves on one side of the map and
            // the next comes back on the opposite side in the same row (or
            // column), the walk ends at once. The border is drawn straight
            // across the map, and the part beyond it stays water (rock
            // underground) without a zone.
            while (from.m_x != to.m_x && from.m_y != to.m_y) {
                if (from.m_x == bounds.m_minimumX && from.m_y != bounds.m_minimumY)
                    corner = type_2d_point(bounds.m_minimumX, bounds.m_minimumY);
                else if (from.m_y == bounds.m_minimumY && from.m_x != bounds.m_maximumX - 1)
                    corner = type_2d_point(bounds.m_maximumX - 1, bounds.m_minimumY);
                else if (from.m_x == bounds.m_maximumX - 1 && from.m_y != bounds.m_maximumY - 1)
                    corner = type_2d_point(bounds.m_maximumX - 1, bounds.m_maximumY - 1);
                else
                    corner = type_2d_point(bounds.m_minimumX, bounds.m_maximumY - 1);
                mark_line(from, corner, zoneIndex, level);
                zone->add_vertex(from);
                from = corner;
            }
            mark_line(from, to, zoneIndex, level);
            zone->add_vertex(from);
        }
    } while (vertex != first);
}

// Cuts a point to the map along the line towards another point: against
// the left, top, right and bottom edges in turn. A point on the map comes
// back as it is, and so does one whose line misses the map.
//
//        point *
//               \                the line towards toward
//          +-----x---------+     x the point returned
//          |      \        |
//          |       * toward|
//          +---------------+
//
// Evidence: The bounds follow both by-value points: editor EBP+0x1c, and
// retail Mac 0x23d1dc receives point in r4/r5, toward in r6/r7 and bounds in r8.
// The game's fastcall passes the bounds in EDX with either source order.
// The containment test is written out: retail Mac branches on each of its
// four comparisons, where an inline predicate's result is materialized as a
// byte. Mac residual: CodeWarrior gives this leaf a frame.
VA(0x0053CAC0, 0x266)
MAC_ADDRESS(0x23d1dc, 0x4a8) // MAC_ABSTRACTION_FROM(tokens1:3cd178d8ffc7,19.3792): the bounds test is written out because retail Mac branches on each comparison (0x23d1f0..0x23d224), and CodeWarrior now emits those 19 instructions word for word; its frame (stwu) still shifts every later instruction, so the positional score falls to 12.8356.
VA_AT(h3maped, 0x004a2b33, 0x1a9)
OD_ADDRESS(0x60c270, 0x3a2)
static type_2d_point clipRmgBoundaryPoint(
    type_2d_point point, type_2d_point toward, const TRmgZoneBounds& bounds)
{
    if (point.m_x >= bounds.m_minimumX && point.m_x < bounds.m_maximumX
        && point.m_y >= bounds.m_minimumY && point.m_y < bounds.m_maximumY)
        return point;

    type_2d_vector delta = toward - point;
    type_2d_point clipped = point;
    if (point.m_x < bounds.m_minimumX && delta.m_x) {
        clipped = clipped + (bounds.m_minimumX - clipped.m_x) * delta / delta.m_x;
        if (point.m_y >= bounds.m_minimumY && clipped.m_y < bounds.m_minimumY)
            return point;
        if (point.m_y < bounds.m_maximumY && clipped.m_y >= bounds.m_maximumY)
            return point;
    }
    if (clipped.m_y < bounds.m_minimumY && delta.m_y) {
        clipped = clipped + (bounds.m_minimumY - clipped.m_y) * delta / delta.m_y;
        if (point.m_x >= bounds.m_minimumX && clipped.m_x < bounds.m_minimumX)
            return point;
        if (point.m_x < bounds.m_maximumX && clipped.m_x >= bounds.m_maximumX)
            return point;
    }
    if (clipped.m_x >= bounds.m_maximumX && delta.m_x) {
        clipped = clipped + (bounds.m_maximumX - 1 - clipped.m_x) * delta / delta.m_x;
        if (point.m_y >= bounds.m_minimumY && clipped.m_y < bounds.m_minimumY)
            return point;
        if (point.m_y < bounds.m_maximumY && clipped.m_y >= bounds.m_maximumY)
            return point;
    }
    if (clipped.m_y >= bounds.m_maximumY && delta.m_y) {
        clipped = clipped + (bounds.m_maximumY - 1 - clipped.m_y) * delta / delta.m_y;
        if (point.m_x >= bounds.m_minimumX && clipped.m_x < bounds.m_minimumX)
            return point;
        if (point.m_x < bounds.m_maximumX && clipped.m_x >= bounds.m_maximumX)
            return point;
    }
    return clipped;
}

// Draws an island's coast inside its zone, ragged as drawIrregularZoneBoundary
// draws, but a midpoint moves by up to half the roughness and a quarter of
// the piece's length either way. Each cell reached that belongs to the zone
// is marked as land.
VA(0x0053CD30, 0x212)
MAC_ADDRESS(0x23e348, 0x3f0) // anchor-callee 0x53d34e; thiscall, ret 0x1c
void type_random_map_generator::mark_island_edge(type_2d_point from, type_2d_point to,
    int zoneIndex, int level, int roughness)
{
    std::vector<type_2d_point> pending;
    type_2d_point midpoint;
    type_2d_vector perpendicular;
    int length;
    int displacement;
    type_map_square* item;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            type_3d_point position(from.m_x, from.m_y, level);
            position.m_x = max(position.m_x, 0);
            position.m_x = min(position.m_x, m_map.get_width() - 1);
            position.m_y = max(position.m_y, 0);
            position.m_y = min(position.m_y, m_map.get_height() - 1);
            item = m_map.get_square(position);
            if (item->get_zone_number() == zoneIndex)
                item->set_should_fill(true);
            from = to;
            continue;
        }
        perpendicular = rotate_left(to - from);
        length = perpendicular.length();
        if (length > 1) {
            displacement = min(length / 2, roughness);
#if defined(HOMM3_RMG_HOTFIX)
            // A zone scaled below one cell (two on island coasts) still draws,
            // but leaves the midpoint in place.
            if (displacement < 1)
                displacement = 1;
#endif
            displacement = rand() % displacement - displacement / 2;
            perpendicular = perpendicular * displacement / length;
            midpoint += perpendicular;
        }
        pending.push_back(to);
        pending.push_back(midpoint);
    }
}

// Marks the inside of an island's coast as land: a flood from the zone's
// centre over its cells, east, south, west and north, that stops at the
// coast already marked.
//
// Evidence: Mac 0x23e7ec..0x23e844 copies the offset and position as
// by-value operands of the shared position translation, then 0x23e878
// passes a copy of the result to get_square. Written as the /Od SoD 3.1
// game has it (0x60ca80): locals up front in that frame order, the bounds
// through the map's accessors, the cell through get_zone_number() and the
// paint flag's setter, two continue tests.
VA(0x0053CF50, 0x177)
MAC_ADDRESS(0x23e738, 0x1f0)
VA_AT(h3maped, 0x004a2ec3, 0x137)
OD_ADDRESS(0x60ca80, 0x1cf)
void type_random_map_generator::fillIslandInterior(type_map_zone* zone)
{
    std::vector<type_3d_point> pending;
    type_3d_point position;
    type_3d_point next;
    type_map_square* item;
    int direction;
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    position = zone->get_center();
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            next = position + g_rmgDirections[direction];
            if (next.m_x < 0 || next.m_x >= m_map.get_width()
                || next.m_y < 0 || next.m_y >= m_map.get_height())
                continue;
            item = m_map.get_square(next);
            if (item->get_should_fill())
                continue;
            if (item->get_zone_number() != zoneIndex)
                continue;
            item->set_should_fill(true);
            pending.push_back(next);
        }
    }
}

// Moves the zone's centre to the mean of its cells on its level.
//
// Evidence: The three-coordinate total preserves retail's 0x34 frame and scan/output
// homes; scalar/type_2d_point totals lose four frame bytes.
// Mac 0x23e97c..0x23e9c0 gives the total and a scan position the zone's
// level, zeroes the sums and passes the scan position by value to
// get_square; the map editor stores that level before the zeros.
// Declaring the existing position and zoneIndex before the zeroed total
// preserves their independent lifetimes and reproduces the retail entry.
// The SoD jump fits this spelling.
VA(0x0053D0D0, 0xE3)
MAC_ADDRESS(0x23e928, 0x184) // anchor-callee 0x53e6e8; thiscall, ret 4
VA_AT(h3maped, 0x004a2ffa, 0xc8)
void type_random_map_generator::compute_center(type_map_zone* zone)
{
    TRmgZoneBounds bounds = zone->getBounds();
    type_zone_def* slot = zone->get_definition();
    int zoneIndex = slot->m_zoneIndex;
    type_3d_point total;
    type_3d_point cell;
    int count = 0;
    type_map_square* item;
    total.m_z = zone->get_center().m_z;
    cell.m_z = total.m_z;
    total.m_x = 0;
    total.m_y = 0;
    for (cell.m_y = bounds.m_minimumY; cell.m_y < bounds.m_maximumY; ++cell.m_y) {
        for (cell.m_x = bounds.m_minimumX; cell.m_x < bounds.m_maximumX; ++cell.m_x) {
            item = m_map.get_square(cell);
            if (item->get_zone_number() != zoneIndex)
                continue;
            ++count;
            total.m_x += cell.m_x;
            total.m_y += cell.m_y;
        }
    }
    if (count == 0)
        return;
    total.m_x /= count;
    total.m_y /= count;
    zone->set_location(total);
}

// On the surface of an islands map, makes the zone an island: each corner
// of the zone's polygon moves towards the centre by a quarter of its
// distance (at least 4 cells, at most half the distance), the coast is
// drawn ragged between them with half the zone's size as roughness, and
// the inside becomes land. The rest of the zone stays water.
//
//     +------------------+       + zone polygon
//     |   o----------o   |       o moved corners, joined by the coast
//     |   |  island  |   |
//     |   |    c     |   |       c the zone's centre
//     |   o----------o   |
//     |      water       |
//     +------------------+
//
// Evidence: The clamp argument order is native. The clamp goes through the
// by-value includes.h max/min wrappers: their argument copies give the
// selector code, which the long reference selectors lose (editor 92.74).
// One displacement vector serves the first vertex and the loop, its fields
// stored x before the y load: Mac keeps both blocks in one 0x8c/0x90 slot
// with direct field stores (0x23eb08..0x23eb1c, 0x23ec24..0x23ec38), as do
// both Windows frames; a per-vertex offset vector or constructor-built
// vectors fall well short.
// SoD calls get_vertex at 0x60cf19 and 0x60cff7 and adds both
// displacements with the free operator+= at 0x60cfc4 and 0x60d092.
// The point, previous point, level and displacement span the loop.
VA(0x0053D1C0, 0x1B9)
MAC_ADDRESS(0x23eaac, 0x2b0) // anchor-callee 0x53e70f; thiscall, ret 4
VA_AT(h3maped, 0x004a30c2, 0x182)
OD_ADDRESS(0x60cec0, 0x228)
void type_random_map_generator::insetIslandZone(type_map_zone* zone)
{
    const type_zone_def* templateZone = zone->get_definition();
    int zoneIndex = templateZone->m_zoneIndex;
    type_3d_point center = zone->get_center();
    int level = center.m_z;
    int roughness;
    int count = zone->get_vertex_count();
    type_2d_point point = zone->get_vertex(0);
    type_2d_point previous;
    type_2d_vector delta;
    delta.m_x = center.m_x - point.m_x;
    delta.m_y = center.m_y - point.m_y;
    int length = delta.length();
    int displacement;
    if (length > 0) {
        displacement = max(4, length / 4);
        displacement = min(displacement, length / 2);
        delta = delta * displacement / length;
        point += delta;
    }
    while (count--) {
        previous = point;
        point = zone->get_vertex(count);
        delta.m_x = center.m_x - point.m_x;
        delta.m_y = center.m_y - point.m_y;
        length = delta.length();
        if (length > 0) {
            displacement = max(4, length / 4);
            displacement = min(displacement, length / 2);
            delta = delta * displacement / length;
            point += delta;
        }
        roughness = zone->get_size() / 2;
        mark_island_edge(point, previous, zoneIndex, level, roughness);
    }
    fillIslandInterior(zone);
}

// Fills a zone's cell inside its drawn boundary: every cell reached with no
// zone yet gets the zone and, except on the surface of an islands map, the
// mark to take its terrain. The fill starts at the zone's site; a site off
// the map is first moved onto the map's edge towards the corner of the
// zone's polygon that lies furthest inside the map (at least one cell in).
// It is a scanline fill: a seed runs left to its run's start, fills the run
// to the right, and queues the start of every open run above and below:
//
//     # # # # # # # # #      # boundary, already the zone's
//     # u . . # u . . #      s seed, = the run it fills
//     # = = s = = = = #      u, l queued seeds of the runs above and
//     # l . . . . # l #           below
//     # # # # # # # # #
//
// Evidence: Mac 0x23ef84..0x23efb8 copies back() and decrements the vector size with
// no erase call, the inline MSL pop_back; keep that call. Map extents come
// from type_random_map's inline get_width()/get_height() accessors. Under /Ob2
// they raise the caller cb while each inlined accessor (cb 24) stays below
// the budget-subtraction threshold; with direct m_mapWidth/m_mapHeight
// fields the final lower-span push_back's insert(n) is rejected and every
// insertion stays a call, while with the accessors it expands with retail's
// nested _Ucopy/_Ufill/size calls (retail's 20-call stream). Assign the
// initial position from the shared owned-result getter; direct
// copy-initialization changes the insertion/erasure expansion.
// The scan reads the cursor through the point accessors: three free /Ob2
// sites after the pop_back take erase's body budget under std::copy's cost,
// which retail calls; every call matches.
// Statement order follows both images' instruction order: the editor loads
// the first edge before it stores the -1 sentinel (0x4a32b2) and zeroes the
// two span flags together inside the row lookup (0x4a33de); both images
// store the clip bounds top, left, bottom, right (game 0x53d49d..0x53d4a9),
// the order getInitialZoneBounds returns them in, where an aggregate
// initializer stores left first. The clearance is narrowed one comparison
// per statement: the nested call gave the three by-value operand pairs
// different frame homes in the game and loaded y after the first result in
// the editor. The zone index is read through get_definition(), which puts
// the pending vector's allocator byte in dl ahead of it as retail has; a
// named slot pointer is equal.
// The /Od SoD 3.1 game (0x60d200) reaches the cells above and below by
// subscript: the row above negates the width before scaling it (neg, add).
VA(0x0053D380, 0x551)
MAC_ADDRESS(0x23ed74, 0x4a4) // anchor-caller 0x53e050; Complete-only, thiscall ret 8
VA_AT(h3maped, 0x004a325d, 0x2f7)
void type_random_map_generator::fillZoneArea(type_map_zone* zone, type_edge* first)
{
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    type_3d_point position;
    type_3d_point upper;
    bool upperSpan;
    type_3d_point lower;
    bool lowerSpan;
    std::vector<type_3d_point> pending;
    type_map_square* item;
    position = zone->get_center();
    if (position.m_x < 0 || position.m_x >= m_map.get_width()
        || position.m_y < 0 || position.m_y >= m_map.get_height()) {
        type_2d_point point;
        type_2d_point best;
        int clearance;
        int bestClearance = 0;
        type_edge* edge = first;
        best.m_x = RMG_NO_POSITION;
        do {
            edge = edge->get_next();
            point = edge->get_end_point();
            if (point.m_x < 1 || point.m_x >= m_map.get_width() - 1
                || point.m_y < 1 || point.m_y >= m_map.get_height() - 1)
                continue;
            clearance = min(point.m_x, m_map.get_width() - point.m_x - 1);
            clearance = min(clearance, point.m_y);
            clearance = min(clearance, m_map.get_height() - point.m_y - 1);
            if (clearance <= bestClearance)
                continue;
            bestClearance = clearance;
            best = point;
        } while (edge != first);
        if (best.m_x < 0)
            return;
        TRmgZoneBounds bounds;
        bounds.m_minimumY = 0;
        bounds.m_minimumX = 0;
        bounds.m_maximumY = m_map.get_height();
        bounds.m_maximumX = m_map.get_width();
        best = clipRmgBoundaryPoint(position, best, bounds);
        position.m_x = best.m_x;
        position.m_y = best.m_y;
    }
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        upperSpan = false;
        lowerSpan = false;
        item = get_terrain_ptr(position);
        while (position.m_x > 0 && (item - 1)->get_zone_number() == RMG_NO_ZONE) {
            --item;
            --position.m_x;
        }
        while (position.m_x < m_map.get_width() && item->get_zone_number() == RMG_NO_ZONE) {
            item->set_zone(zoneIndex);
            if (m_waterContent != RMG_WATER_ISLANDS || position.m_z == RMG_UNDERGROUND_LEVEL)
                item->set_should_fill(true);
            if (position.m_y > 0) {
                if (item[-m_map.get_width()].get_zone_number() == RMG_NO_ZONE) {
                    if (!upperSpan) {
                        upperSpan = true;
                        upper = position;
                        --upper.m_y;
                    }
                } else if (upperSpan) {
                    upperSpan = false;
                    pending.push_back(upper);
                }
            }
            if (position.m_y < m_map.get_height() - 1) {
                if (item[m_map.get_width()].get_zone_number() == RMG_NO_ZONE) {
                    if (!lowerSpan) {
                        lowerSpan = true;
                        lower = position;
                        ++lower.m_y;
                    }
                } else if (lowerSpan) {
                    lowerSpan = false;
                    pending.push_back(lower);
                }
            }
            ++item;
            ++position.m_x;
        }
        if (upperSpan)
            pending.push_back(upper);
        if (lowerSpan)
            pending.push_back(lower);
    }
}

// Spreads the zone's distances over the connection graph: for every
// template zone, each zone connected to this one is at most one connection
// further from it, and so on outward. The open zones are kept sorted by
// falling distance, the nearest taken from the back; the distance used is
// the zone's table entry, not the queued one.
//
//     template zone  A --- B --- C          distances to A:  A 0, B 1,
//                          |                                 C 2, D 2
//                          D
//
// Evidence: joinExtraZones initializes the short distance columns to
// 32000, zeros each original zone's own column, and calls this relaxation
// after adding graph edges.
// The sorted insertion is spelled here, not in a helper: both images expand
// its midpoint search (formed before the last <= first test, as Mac
// 0x23f41c..0x23f428 also orders it) and then call the count insert from
// expanded single-element inserts. Under /O1 a helper with this body is
// never expanded (it exceeds the 128-tuple candidate limit, and a split
// search helper is vetoed 44 against 24), so the editor would call it; at
// the root the two vector::insert(it, x) sites expand and leave their
// insert(it, 1, x) calls
// in both images, matching Mac's two word fill inserts. Count inserts in the
// caller instead expand the cost insertion in the game.
// The distance count and the popped zone's template slot go through
// type_map_zone's getZoneDistanceCount and get_definition. The count accessor's
// expanded site divides the caller budget before its nested
// vector<short>::size() is considered, so that entry size stays retail's
// call (0x54c3d0) while the later top-level size sites still inline; the
// replay needs that accessor plus one more top-level candidate, which the
// slot accessor supplies. Mac 0x23f218 keeps 21 calls and none at either
// read, as in-class accessors expand there. The connection subscripts, the
// generator's zone subscript and the queue size are direct: file-local
// wrappers around them are byte-flat here and add four Mac calls retail does
// not have. Native editor 0x4a35ce keeps the pending end in EAX through
// back() at 0x4a35e5; it does not reload that pointer.
// The loop locals are declared at function scope: the editor then gives
// the pushed zero a home of its own below the connection index and its
// scaled offset (0x40 frame), where block-scoped locals let it share the
// offset's slot.
VA(0x0053D8E0, 0x1EC)
MAC_ADDRESS(0x23f218, 0x2f0) // anchor-callee 0x53dcd2/0x53e020; Complete-only, ret 4
VA_AT(h3maped, 0x004a3554, 0x1bc)
void type_random_map_generator::update_zone_distances(type_map_zone* zone)
{
    std::vector<type_map_zone*> pending;
    std::vector<int> costs;
    int distanceCount = zone->getZoneDistanceCount();
    type_map_zone* current;
    type_zone_def* slot;
    type_map_zone* next;
    type_zone_def* destination;
    int column;
    unsigned int connection;
    int distance;
    int last;
    int first;
    int middle;
    for (column = 0; column < distanceCount; ++column) {
        pending.push_back(zone);
        costs.push_back(0);
        while (pending.size() > 0) {
            current = pending.back();
            pending.pop_back();
            slot = current->get_definition();
            costs.pop_back();
            distance = current->get_zone_distance(column) + 1;
            for (connection = 0; connection < slot->m_connections.size(); ++connection) {
                destination = slot->m_connections[connection].m_destination;
                next = m_zones[destination->m_zoneIndex];
                if (next->get_zone_distance(column) <= distance)
                    continue;
                next->set_zone_distance(column, distance);
                last = pending.size();
                first = 0;
                while (true) {
                    middle = (last + first) >> 1;
                    if (last <= first)
                        break;
                    if (distance < costs[middle])
                        first = middle + 1;
                    else
                        last = middle;
                }
                costs.insert(costs.begin() + middle, distance);
                pending.insert(pending.begin() + middle, next);
            }
        }
    }
}

VA_COMPGEN(0x0054C1E0, 0x1E9, VECTOR_RESIZE, Short)

// Evidence: The editor's 18-byte copy follows its resize<short> (0x4ae18f) unpadded;
// update_zone_distances' entry (0x4a3595) is its only retail caller, since
// the editor's resize expands both size() calls the game's keeps. Every
// editor object currently expands that entry call too, so no COFF symbol
// pairs this claim until the caller's budget decision is recovered.
VA_COMPGEN(0x0054C3D0, 0x12, VECTOR_SIZE, Short)
VA_COMPGEN_AT(h3maped, 0x004ae1eb, 0x12, VECTOR_SIZE, Short)

// Joins the water zones create_zones added to the zone graph, after the
// level's cells are filled:
//
//   1. Two added zones whose cells touch on the map are joined by an
//      unguarded connection that counts as already made.
//   2. The distance table is started (init_zone_distances) and spread
//      from every template zone (update_zone_distances).
//   3. An added zone and a template zone whose cells touch are joined by
//      an unguarded connection still to be made, unless that would bring
//      the template zone nearer to any other template zone; the new
//      distances are spread again.
//
//     A --- B --- C --- D     template zones and their connections;
//      \               x      w, an added water zone, touches A and D:
//       ------ w ------       it is joined to A, not to D, which would
//                             come nearer to A (three steps down to two)
//
// The new connections' player limits are left unset.
//
// Evidence: create_zones passes the zone count from before the radial sites
// were added and its live Voronoi diagram. Retail assigns only the
// destination, value and the three flag bytes of each record.
// The final direct single-element insert restores the retained
// _Construct<type_zone_connection> body; push_back calls instead inline two
// count-insert bodies and omit that construction symbol. Both retail images
// reread the destination's template slot after the first extra-to-extra
// insert (game 0x53dc1d, editor 0x4a3859), so no slot pointer outlives it;
// the record is declared per destination. Mac 0x23f714 and h3maped
// 0x4a389b call type_map_zone::init_zone_distances from a zone loop in this
// body, with no generator-level wrapper. Mac 23f5fc..23f62c and
// 23f810..23f840 explicitly track search success. Both native records
// assign destination, connected, value, border policy, then unguarded.
// Retail tests the clipped point against literal 0 minimums (test/jl) and
// the stored maximums. Both passes share their zone, first edge, inner
// index, destination, walk edge, found flag, clipped point, slot and
// column, declared at function scope: the editor then keeps retail's
// separate index + 1 home and its 0x70 frame.
VA(0x0053DAD0, 0x57F)
MAC_ADDRESS(0x23f518, 0x40c) // anchor-callee create_zones; Complete-only, ret 8
VA_AT(h3maped, 0x004a3710, 0x2f3)
OD_ADDRESS(0x60db40, 0x4e6)
void type_random_map_generator::joinExtraZones(
    int originalZones, type_triangle_map* diagram)
{
    int index;
    int other;
    int column;
    type_map_zone* zone;
    type_map_zone* destination;
    type_edge* edge;
    type_edge* first;
    TRmgZoneBounds bounds;
    type_2d_point vertex;
    type_2d_point previousVertex;
    type_2d_point clipped;
    bool found;
    bounds.m_minimumX = 0;
    bounds.m_minimumY = 0;
    bounds.m_maximumY = m_map.get_height();
    bounds.m_maximumX = m_map.get_width();
    for (index = originalZones; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        first = diagram->locate_edge(zone->get_center());
        for (other = index + 1; other < m_zones.size(); ++other) {
            type_zone_connection connection;
            destination = m_zones[other];
            if (destination->get_center().m_z != zone->get_center().m_z)
                continue;
            edge = first;
            found = false;
            do {
                edge = edge->get_next();
                if (edge->get_reverse_edge()->get_zone() == destination) {
                    found = true;
                    break;
                }
            } while (edge != first);
            if (!found)
                continue;
            vertex = edge->get_voronoi_vertex();
            previousVertex = edge->get_previous()->get_voronoi_vertex();
            clipped = clipRmgBoundaryPoint(vertex, previousVertex, bounds);
            if (clipped.m_x < 0 || clipped.m_x >= bounds.m_maximumX
                || clipped.m_y < 0 || clipped.m_y >= bounds.m_maximumY)
                continue;
            connection.m_destination = destination->get_definition();
            connection.m_connected = true;
            connection.m_value = 0;
            connection.m_placeBorderObjects = 0;
            connection.m_unguarded = true;
            zone->get_definition()->m_connections.push_back(connection);
            connection.m_destination = zone->get_definition();
            destination->get_definition()->m_connections.push_back(connection);
        }
    }
    for (index = 0; index < m_zones.size(); ++index)
        m_zones[index]->init_zone_distances(originalZones);
    for (index = 0; index < originalZones; ++index)
        update_zone_distances(m_zones[index]);

    for (index = originalZones; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        first = diagram->locate_edge(zone->get_center());
        for (other = 0; other < originalZones; ++other) {
            destination = m_zones[other];
            if (destination->get_center().m_z != zone->get_center().m_z)
                continue;
            edge = first;
            found = false;
            do {
                edge = edge->get_next();
                if (edge->get_reverse_edge()->get_zone() == destination) {
                    found = true;
                    break;
                }
            } while (edge != first);
            if (!found)
                continue;
            for (column = 0; column < originalZones; ++column) {
                if (column == other)
                    continue;
                if (destination->get_zone_distance(column) > zone->get_zone_distance(column) + 1)
                    break;
            }
            if (column < originalZones)
                continue;
            type_zone_connection connection;
            connection.m_destination = destination->get_definition();
            connection.m_connected = false;
            connection.m_value = 0;
            connection.m_placeBorderObjects = 0;
            connection.m_unguarded = true;
            zone->get_definition()->m_connections.push_back(connection);
            connection.m_destination = zone->get_definition();
            destination->get_definition()->m_connections.push_back(connection);
            update_zone_distances(destination);
        }
    }
}

VA_COMPGEN(0x0054DE90, 0x14, STD_CONSTRUCT, type_zone_connection)

// Cuts one level of the map into zones. Every zone site of the level goes
// into a Delaunay triangulation (type_triangle_map), whose dual is the
// Voronoi partition: each cell belongs to the nearest site.
//
// With water on the surface, or underground, more sites are tried round
// each zone, eight directions 45 degrees apart at twice the zone's size,
// where a test zone of that size fits (canPlaceZone) and the site is not
// too far off the map. On the surface each becomes a new water zone (a
// junction without monsters, with two small treasure bands); underground
// it stays a site without a zone, so its cell is left to rock.
//
//     . . . . . . . . . . . . .       A, B zone sites
//     .   w     .     w       .       w added sites: water zones on the
//     .      A  .  B      w   .         surface, rock underground
//     . . . . . . . . . . . . .       . cell boundaries
//     .   w     .     w       .
//     . . . . . . . . . . . . .
//
// Then each zone's boundary is drawn (ragged for template zones, except on
// the surface of an islands map), each zone's cell is filled, and the
// added zones are joined to the zone graph (joinExtraZones).
//
// The test zone's town flags and an added zone's are never set, though the
// zone constructor reads them (see type_map_zone::type_map_zone). An added
// zone's creature town is never set either. Drawing a treasure for the zone
// reads it, without effect: the rewards that ask for it, creatures in
// Pandora's boxes and from seers and the dwellings, never lie on water.
//
// Evidence: make_map calls this once per level with its selected
// template. Cleanup shows one triangulation lifetime and a nested
// temporary slot/zone pair.
// SoD 0x60e180 reuses one zone pointer and index across all four loops.
// The radial tests repeat the direction products and the width and height
// queries. The water assignment at 0x60e765 calls set_terrain (0x60ec00).
// Mac 0x23f990..0x23f9b8, 0x23ff80..0x23ffa4 and 0x24003c..0x240060 pass a
// fresh get_center() copy directly to insert or locate_edge.
VA(0x0053E050, 0x64D)
MAC_ADDRESS(0x23f924, 0x798) // anchor-callee 0x549af9; thiscall, ret 8
VA_AT(h3maped, 0x004a3a03, 0x524)
OD_ADDRESS(0x60e180, 0x85f)
void type_random_map_generator::create_zones(
    type_map_def* mapTemplate, int level)
{
    int zone;
    type_map_zone* current;
    type_triangle_map diagram;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->get_center().m_z != level)
            continue;
        diagram.insert(current->get_center(), current);
    }
    int originalZones = m_zones.size();
    if (level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_NONE) {
        int direction;
        int radius;
        type_zone_def testSlot;
        type_zone_def* slot;
        type_3d_point position;
        testSlot.m_zoneIndex = RMG_NO_ZONE;
        testSlot.m_kind = RMG_TEMPLATE_JUNCTION;
        testSlot.m_size = 0;
#if defined(HOMM3_RMG_HOTFIX)
        // The placement probe has no town.
        memset(testSlot.m_allowedTowns, false, sizeof(testSlot.m_allowedTowns));
#endif
        type_map_zone testZone(&testSlot);
        type_map_zone* addedZone = NULL;
        for (zone = 0; zone < originalZones; ++zone) {
            current = m_zones[zone];
            if (current->get_center().m_z != level)
                continue;
            radius = current->get_size();
            testSlot.m_size = radius;
            position = current->get_center();
            for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; direction += 4) {
                position.m_x = static_cast<int>(current->get_center().m_x
                    + g_rmgDirectionCosines[direction] * radius * 2);
                position.m_y = static_cast<int>(current->get_center().m_y
                    + g_rmgDirectionSines[direction] * radius * 2);
                if (position.m_x < 0 && position.m_x < g_rmgDirectionCosines[direction] * radius)
                    continue;
                if (position.m_x >= m_map.get_width()
                    && position.m_x >= m_map.get_width() + g_rmgDirectionCosines[direction] * radius)
                    continue;
                if (position.m_y < 0 && position.m_y < g_rmgDirectionSines[direction] * radius)
                    continue;
                if (position.m_y >= m_map.get_height()
                    && position.m_y >= m_map.get_height() + g_rmgDirectionSines[direction] * radius)
                    continue;
                testZone.set_location(position);
                if (canPlaceZone(&testZone)) {
                    if (position.m_z == RMG_SURFACE_LEVEL) {
                        // m_allowedTowns stays untouched before the zone
                        // constructor reads it (0x53e45c), so recycled heap
                        // contents decide whether it draws a random number.
                        slot = new type_zone_def;
#if defined(HOMM3_RMG_HOTFIX)
                        memset(slot->m_allowedTowns, false, sizeof(slot->m_allowedTowns));
                        slot->m_neutralTownsMatchZone = false;
                        slot->m_useNativeTerrain = false;
                        slot->m_guardsMatchZone = false;
#endif
                        slot->m_zoneIndex = mapTemplate->m_zones.size();
                        slot->m_size = radius;
                        memset(slot->m_allowedMonsters, 0, sizeof(slot->m_allowedMonsters));
                        memset(slot->m_allowedTerrain, 0, sizeof(slot->m_allowedTerrain));
                        memset(slot->m_mineCounts, 0, sizeof(slot->m_mineCounts));
                        memset(slot->m_mineDensities, 0, sizeof(slot->m_mineDensities));
                        slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] = 0;
                        slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] = 0;
                        slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_DENSITY] = 0;
                        slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_DENSITY] = 0;
                        slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] = 0;
                        slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] = 0;
                        slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_DENSITY] = 0;
                        slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_DENSITY] = 0;
                        slot->m_monsterStrength = RMG_ZONE_MONSTERS_NONE;
                        slot->m_playerIndex = -1;
                        memset(slot->m_treasure, 0, sizeof(slot->m_treasure));
                        slot->m_treasure[0].m_density = 5;
                        slot->m_treasure[0].m_maximum = 1000;
                        slot->m_treasure[0].m_minimum = 100;
                        slot->m_treasure[1].m_density = 1;
                        slot->m_treasure[1].m_maximum = 6000;
                        slot->m_treasure[1].m_minimum = 2000;
                        slot->m_kind = RMG_TEMPLATE_JUNCTION;
                        addedZone = new type_map_zone(slot);
#if defined(HOMM3_RMG_HOTFIX)
                        // choose_dwelling_type never runs for added zones.
                        addedZone->m_creatureTownType = eTownNeutral;
#endif
                        addedZone->set_terrain(eTerrainWater);
                        addedZone->set_location(position);
                        mapTemplate->m_zones.push_back(slot);
                        m_zones.push_back(addedZone);
                    }
                    diagram.insert(position, addedZone);
                }
            }
        }
    }
    diagram.compute_voronoi_vertices();
    type_edge* first;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->get_center().m_z != level)
            continue;
        first = diagram.locate_edge(current->get_center());
        traceZoneBoundary(first,
            zone < originalZones && (m_waterContent != RMG_WATER_ISLANDS || level == RMG_UNDERGROUND_LEVEL));
    }
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->get_center().m_z != level)
            continue;
        first = diagram.locate_edge(current->get_center());
        fillZoneArea(current, first);
    }
    joinExtraZones(originalZones, &diagram);
}

// Paints the zones' terrain. Each zone's bounds are measured and its centre
// moved to the middle of its cells; on an islands map each surface zone
// becomes an island (insetIslandZone). The underground is painted rock and
// the surface water, then each land zone paints the cells marked as its
// land with its terrain, one cell at a time through the terrain painter,
// which also draws the transitions between terrains.
//
// Evidence: Mac 0x24026c..0x240288 copies the returned zone position before
// taking its level for a distinct working position; 0x2402f4..0x240308
// copies that working position into the map lookup. Water is rejected
// before the level map and brush are constructed; that loop scope gives
// retail's terrain reload and coordinate register lifetimes. A nested
// painting scope preserves the frame but caches terrain across
// construction.
VA(0x0053E6A0, 0x337)
MAC_ADDRESS(0x2400bc, 0x354)
VA_AT(h3maped, 0x004a3f27, 0x28d)
OD_ADDRESS(0x60ec30, 0x3b2)
void type_random_map_generator::paintZoneTerrain()
{
    type_3d_point position;
    type_map_zone* zone;
    int zoneIndex;
    TRmgZoneBounds bounds;
    calculateZoneBounds();
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        compute_center(zone);
        // Dead in retail (redundant; SoD 3.1 /Od 0x60ecbb, unconfirmed in Complete):
        // The game checks for islands twice before shrinking the surface zone.
        if (m_waterContent == RMG_WATER_ISLANDS) {
            if (m_waterContent == RMG_WATER_ISLANDS && zone->get_center().m_z == RMG_SURFACE_LEVEL)
                insetIslandZone(zone);
        }
    }
    if (m_map.get_levels() > 1) {
        type_random_map levelMap(m_map.get_square(0, 0, RMG_UNDERGROUND_LEVEL),
            m_map.get_width(), m_map.get_height());
        TTerrainPlacementOp brush(&levelMap, eTerrainRock, RMG_BRUSH_STRENGTH);
        brush(0, 0, m_map.get_width(), m_map.get_height());
        if (m_progress)
            m_progress->increment(12500);
    }
    {
        TTerrainPlacementOp brush(&m_map, eTerrainWater, RMG_BRUSH_STRENGTH);
        brush(0, 0, m_map.get_width(), m_map.get_height());
    }
    int progressSteps = 15800 / m_zones.size();
    type_map_square* item;
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        bounds = zone->getBounds();
        position.m_z = zone->get_center().m_z;
        if (zone->get_terrain() == eTerrainWater)
            continue;
        type_random_map levelMap(get_terrain_ptr(0, 0, position.m_z),
            m_map.get_width(), m_map.get_height());
        TTerrainPlacementOp brush(&levelMap, zone->get_terrain(), RMG_BRUSH_STRENGTH);
        for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
            for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                item = m_map.get_square(position);
                if (item->get_zone_number() == zoneIndex && item->get_should_fill())
                    brush(position.m_x, position.m_y, 1, 1);
            }
        }
        if (m_progress)
            m_progress->increment(progressSteps);
    }
}

// One square of the island noise still to subdivide: its bounds, the noise
// values at its four corners and how far the next values may stray.
//
// Evidence: generateRmgIslandMask (0x53ed00) keeps a vector of nine-dword
// regions. Offsets +0..0xc are bounds; +0x10/+0x14/+0x18/+0x1c correspond to
// (minX,minY)/(minX,maxY)/(maxX,minY)/(maxX,maxY); +0x20 controls the random
// displacement range. The names are role-derived.
struct TRmgNoiseRegion {
    TRmgZoneBounds m_bounds;
    int m_corners[4];
    int m_variation;
};
SIZE(TRmgNoiseRegion, 0x24);

// The noise values at the middles of a square's four edges.
//
// Evidence: Passed as a four-dword value immediately after the region.
// 0x53ed00 passes averages of corners 0/2, 0/1, 1/3 and 2/3 in these four
// slots. Random displacements are drawn in minX/minY/maxX/maxY order before
// the center displacement; the field order preserves the by-value call ABI.
struct TRmgNoiseMidpoints {
    int m_minYValue;
    int m_minXValue;
    int m_maxYValue;
    int m_maxXValue;
};
SIZE(TRmgNoiseMidpoints, 0x10);

// Splits a noise square into its four quarters, which take the edge middles
// and the centre as their new corners; a quarter of no area is dropped.
// The quarters keep the square's variation (the caller halves it).
//
//   a ----- m1 ----- b
//   |       |        |      a, b, c, d the square's corners
//   m2 ---- C ------ m3     m1..m4 its edge middles, C its centre:
//   |       |        |      each quarter has one old corner, two edge
//   c ----- m4 ----- d      middles and the centre
//
// Evidence: generateRmgIslandMask passes its work vector in ECX, the centre
// in EDX, then the complete nine-dword region and four edge midpoints by
// value. The centre is last in the source signature; putting it before the
// records preserves this body but changes the caller's argument setup.
// A Y/X midpoint array restores all three scalar stack
// homes and preserves the Y-before-X evaluation; separate coordinates,
// type_2d_point and quadrant-lifetime alternatives fall short.
// Written as the /Od SoD 3.1 game has it (0x60f0d0): the midpoint is a
// default-constructed map type_2d_point, so its x is the noise column (bounds Y)
// and its y the noise row (bounds X), stored x first.
// All 32 blocks reproduce. The vector's empty _Destroy is folded with the
// artifact-vector representative at 0x404140; both retained bodies are ret 8.
VA(0x0053E9E0, 0x31E)
MAC_ADDRESS(0x240410, 0x2ac) // anchor-callee 0x53ed91; Complete-only, fastcall ret 0x34
void subdivideRmgNoiseRegion(std::vector<TRmgNoiseRegion>& pending,
    TRmgNoiseRegion region,
    TRmgNoiseMidpoints midpoints,
    int centerValue)
{
    type_2d_point middle;
    middle.m_x = (region.m_bounds.m_minimumY + region.m_bounds.m_maximumY) / 2;
    middle.m_y = (region.m_bounds.m_minimumX + region.m_bounds.m_maximumX) / 2;
    TRmgNoiseRegion part = region;
    part.m_bounds.m_minimumX = middle.m_y;
    part.m_bounds.m_minimumY = middle.m_x;
    part.m_corners[RMG_NOISE_MIN_X_MIN_Y] = centerValue;
    part.m_corners[RMG_NOISE_MIN_X_MAX_Y] = midpoints.m_maxYValue;
    part.m_corners[RMG_NOISE_MAX_X_MIN_Y] = midpoints.m_maxXValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);

    part = region;
    part.m_bounds.m_minimumX = middle.m_y;
    part.m_bounds.m_maximumY = middle.m_x;
    part.m_corners[RMG_NOISE_MIN_X_MIN_Y] = midpoints.m_minYValue;
    part.m_corners[RMG_NOISE_MIN_X_MAX_Y] = centerValue;
    part.m_corners[RMG_NOISE_MAX_X_MAX_Y] = midpoints.m_maxXValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);

    part = region;
    part.m_bounds.m_maximumX = middle.m_y;
    part.m_bounds.m_minimumY = middle.m_x;
    part.m_corners[RMG_NOISE_MIN_X_MIN_Y] = midpoints.m_minXValue;
    part.m_corners[RMG_NOISE_MAX_X_MIN_Y] = centerValue;
    part.m_corners[RMG_NOISE_MAX_X_MAX_Y] = midpoints.m_maxYValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);

    part = region;
    part.m_bounds.m_maximumX = middle.m_y;
    part.m_bounds.m_maximumY = middle.m_x;
    part.m_corners[RMG_NOISE_MIN_X_MAX_Y] = midpoints.m_minXValue;
    part.m_corners[RMG_NOISE_MAX_X_MIN_Y] = midpoints.m_minYValue;
    part.m_corners[RMG_NOISE_MAX_X_MAX_Y] = centerValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);
}

// Evidence: Retained by the subdivision helper's ordinary vector insertion
// paths. The nine-dword copy stride identifies the specialization
// independently of all other 36-byte structures.
VA_COMPGEN(0x0054C670, 0x21, VECTOR_SIZE, TRmgNoiseRegion)

VA_COMPGEN(0x0054D5C0, 0x2E4, VECTOR_INSERT_COUNT, TRmgNoiseRegion)

VA_COMPGEN(0x0054D960, 0x3B, VECTOR_UCOPY, TRmgNoiseRegion)

VA_COMPGEN(0x0054D9A0, 0x31, VECTOR_UFILL, TRmgNoiseRegion)

// Makes the noise for an island in a water zone: a width x height mask of
// values 0..255 by midpoint subdivision (the diamond-square idea). The
// whole mask starts with its corners at 0 and its centre at half the
// variation, a quarter of width plus height. Each square's edge middles
// are the means of their corners and its centre the mean of all four, each
// moved by a random amount below the variation; then the variation halves
// and the quarters are done the same way, down to single cells, whose
// value is clipped to 0..255. A cell above 0 is land.
//
// Evidence: Retail 0x53f048 passes the byte mask in ECX, width in EDX and
// height on the stack, the game's /Gr default.
// The subdivision's centre is the last source argument:
// fastcall still passes it in EDX, but VC6 prepares it before copying the two
// records and shares the complete argument-pack tail between both calls.
// Center-before-records loses that shared tail.
// Initializing the Y edge pair before X restores the last two zero-register
// choices. Each random displacement keeps its range / 2 expression: naming a
// shared half changes its register lifetime.
// Noise bounds use X for raster rows and Y for columns, unlike map XY.
// Therefore the bounds are height by width and the index is X * width + Y.
// The editor retains an unsigned size > 0 test (JBE), not a truth test (JE).
VA(0x0053ED00, 0x29B)
MAC_ADDRESS(0x2406bc, 0x484)
VA_AT(h3maped, 0x004a42d1, 0x251)
void generateRmgIslandMask(unsigned char* mask, int width, int height)
{
    std::vector<TRmgNoiseRegion> patches;
    TRmgNoiseRegion patch;
    TRmgNoiseMidpoints edges;
    int center;
    patch.m_bounds.m_minimumX = 0;
    patch.m_bounds.m_minimumY = 0;
    patch.m_bounds.m_maximumX = height;
    patch.m_bounds.m_maximumY = width;
    patch.m_variation = (width + height) / 4 + 1;
    patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] = 0;
    patch.m_corners[RMG_NOISE_MIN_X_MAX_Y] = 0;
    patch.m_corners[RMG_NOISE_MAX_X_MIN_Y] = 0;
    patch.m_corners[RMG_NOISE_MAX_X_MAX_Y] = 0;
    center = patch.m_variation / 2;
    edges.m_minYValue = 0;
    edges.m_maxYValue = 0;
    edges.m_minXValue = 0;
    edges.m_maxXValue = 0;
    subdivideRmgNoiseRegion(patches, patch, edges, center);
    while (patches.size() > 0) {
        patch = patches.back();
        patches.pop_back();
        if (patch.m_bounds.m_maximumY == patch.m_bounds.m_minimumY + 1
            && patch.m_bounds.m_maximumX == patch.m_bounds.m_minimumX + 1) {
            if (patch.m_bounds.m_minimumX >= 0 && patch.m_bounds.m_minimumX < height
                && patch.m_bounds.m_minimumY >= 0 && patch.m_bounds.m_minimumY < width) {
                patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] = max(patch.m_corners[RMG_NOISE_MIN_X_MIN_Y], 0);
                patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] = min(patch.m_corners[RMG_NOISE_MIN_X_MIN_Y], 255);
                mask[patch.m_bounds.m_minimumY + patch.m_bounds.m_minimumX * width] = patch.m_corners[RMG_NOISE_MIN_X_MIN_Y];
            }
            continue;
        }
        if (patch.m_bounds.m_maximumX < 0 || patch.m_bounds.m_maximumY < 0
            || patch.m_bounds.m_minimumX >= height || patch.m_bounds.m_minimumY >= width)
            continue;
        edges.m_minXValue = (patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] + patch.m_corners[RMG_NOISE_MIN_X_MAX_Y]) / 2;
        edges.m_minYValue = (patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] + patch.m_corners[RMG_NOISE_MAX_X_MIN_Y]) / 2;
        edges.m_maxXValue = (patch.m_corners[RMG_NOISE_MAX_X_MIN_Y] + patch.m_corners[RMG_NOISE_MAX_X_MAX_Y]) / 2;
        edges.m_maxYValue = (patch.m_corners[RMG_NOISE_MIN_X_MAX_Y] + patch.m_corners[RMG_NOISE_MAX_X_MAX_Y]) / 2;
        center = (patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] + patch.m_corners[RMG_NOISE_MIN_X_MAX_Y]
            + patch.m_corners[RMG_NOISE_MAX_X_MIN_Y] + patch.m_corners[RMG_NOISE_MAX_X_MAX_Y]) / 4;
        if (patch.m_variation > 1) {
            edges.m_minXValue += rand() % patch.m_variation - patch.m_variation / 2;
            edges.m_minYValue += rand() % patch.m_variation - patch.m_variation / 2;
            edges.m_maxXValue += rand() % patch.m_variation - patch.m_variation / 2;
            edges.m_maxYValue += rand() % patch.m_variation - patch.m_variation / 2;
            center += rand() % patch.m_variation - patch.m_variation / 2;
        }
        patch.m_variation = (patch.m_variation - 1) / 2 + 1;
        subdivideRmgNoiseRegion(patches, patch, edges, center);
    }
}

// Raises an island in a water zone within the given bounds: a random land
// terrain, dirt to rough, is painted where the noise mask is land, and every
// land cell of the bounds then asks for an obstacle, so the island is
// scenery.
//
// Evidence: Mac 0x240c54 initializes the shared point level before
// painting; 0x240d18..0x240d2c copies that complete point into the map
// query. The terrain value belongs to the painting scope: there it keeps the
// editor from reusing its stack slot for the brush and gives the native
// 0x34-byte frame.
VA(0x0053EFA0, 0x1F2)
MAC_ADDRESS(0x240ba8, 0x270)
VA_AT(h3maped, 0x004a4522, 0x172)
void type_random_map_generator::createWaterZoneIsland(const TRmgZoneBounds& bounds, int level)
{
    int width = bounds.m_maximumX - bounds.m_minimumX;
    int height = bounds.m_maximumY - bounds.m_minimumY;
    unsigned char* mask = new unsigned char[width * height];
    type_3d_point point;
    type_map_square* item;
    // Evidence: Mac 0x240cf0..0x240cfc destroys the painter and its level
    // map before the following pass changes obstacle flags.
    {
        TTerrainType terrain = static_cast<TTerrainType>(rand() % 6);
        type_random_map map(m_map.get_square(0, 0, level),
            m_map.get_width(), m_map.get_height(), 1);
        TTerrainPlacementOp brush(&map, terrain, RMG_BRUSH_STRENGTH);
        generateRmgIslandMask(mask, width, height);
        point.m_z = level;
        for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
            for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
                if (mask[point.m_x - bounds.m_minimumX + (point.m_y - bounds.m_minimumY) * width] > 0)
                    brush(point.m_x, point.m_y, 1, 1);
            }
        }
    }
    // Retail bug: the painter widens land that is too thin to draw and can
    // step outside the bounds. Those cells ask for no scenery, so an island
    // meant to be scenery throughout keeps some open ground.
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            item = m_map.get_square(point);
            if (item->get_terrain() != eTerrainWater)
                item->set_should_be_blocked(true);
        }
    }
    delete[] mask;
    if (m_progress)
        m_progress->increment(1000);
}

// Adds a cell to a search's open list, which is kept sorted by falling
// cost so that the cheapest cell is at the back:
//
//   costs      9  7  7  4  2         a cell of cost 5 goes in before the 4;
//   positions  a  b  c  d  e  <-     the searches pop from the back
//
// Evidence: mark_road_distances and the river searches both materialize a
// separate by-value position immediately before this descending binary
// search, with no retained standalone body in the game; the original
// spelling and linkage are provisional.
// The search uses one top test with two unconditional back edges in retail.
// VC6 rotates for (;;) and while (first < last) spellings; while (1) keeps
// this top test and restores that flow in CreateRiver.
// Mac retains this body at 0x240e18 (called by both river searches and the
// road cost flood): the same top-tested search, then one insert per vector.
MAC_ADDRESS(0x240e18, 0xcc)
static void insertRmgWorkItem(
    std::vector<type_3d_point>& positions,
    std::vector<int>& costs,
    type_3d_point position,
    int cost)
{
    int first = 0;
    int last = positions.size();
    int middle;
    while (1) {
        middle = (first + last) >> 1;
        if (first >= last)
            break;
        if (cost < costs[middle])
            first = middle + 1;
        else
            last = middle;
    }

    positions.insert(positions.begin() + middle, position);
    costs.insert(costs.begin() + middle, cost);
}

// Measures, inside a water zone, how far each cell is from a start cell,
// for spacing the zone's islands: a straight step costs 2 and a diagonal
// one 3, so 2 is one cell. The distance goes into the cell's border
// distance; terrain and objects do not matter.
//
//     3 2 3
//     2 . 2      the cost of each step from the centre
//     3 2 3
//
// Evidence: Explicit 2/3 cost branches and public pop_back restore the 0x50 frame and
// cost-addition order. Changing both costs to int is byte-identical, so
// retain the original unsigned declarations. Retail reads both direction
// components before the current-position values: operator+'s by-value
// offset is that copy. Mac 0x2410ec..0x241124 copies the table entry once,
// with the full position, before forming a distinct result; a named offset
// ahead of the sum added a second copy there (CodeWarrior 216 instructions
// against 212 without it; retail 214) and is byte-identical in both
// Windows images, so the sum takes the entry directly. The seed appends
// use push_back directly.
// Written as the /Od SoD 3.1 game has it (0x60f910, byte-equal at /Od):
// locals at function scope in its frame order, one cell pointer for the
// seed, the popped cell and the neighbours, the path cost through
// get_distance_to_border() and the zone through get_zone_number(), the
// neighbour bounds as field reads. VC6 gives insertRmgWorkItem's nested
// calls (budget - 145) / 3: with the setter's direct bitfields that leaves
// positions.insert its 64.
VA(0x0053F1A0, 0x2C6)
MAC_ADDRESS(0x240ee4, 0x358)
OD_ADDRESS(0x60f910, 0x275)
void type_random_map_generator::floodWaterZoneDistances(type_3d_point position, int zoneIndex)
{
    std::vector<type_3d_point> positions;
    std::vector<int> costs;
    unsigned int currentCost;
    unsigned int nextCost;
    type_map_square* item;
    type_3d_point next;
    int direction;
    positions.push_back(position);
    costs.push_back(0);
    item = m_map.get_square(position);
    item->set_distance_to_border(0, 0, 0);
    while (positions.size() > 0) {
        position = positions.back();
        costs.pop_back();
        positions.pop_back();
        item = m_map.get_square(position);
        currentCost = item->get_distance_to_border();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            next = position + g_rmgDirections[direction];
            if (next.m_x < 0 || next.m_x >= m_map.get_width()
                || next.m_y < 0 || next.m_y >= m_map.get_height())
                continue;
            item = m_map.get_square(next);
            if (item->get_zone_number() != zoneIndex)
                continue;
            if (direction & 1)
                nextCost = currentCost + 3;
            else
                nextCost = currentCost + 2;
            if (nextCost >= item->get_distance_to_border())
                continue;
            item->set_distance_to_border(nextCost, direction, 0);
            insertRmgWorkItem(positions, costs, next, nextCost);
        }
    }
}

// Scatters islands over a water zone. Each cell's distance from the zone's
// edge is measured first; then, while some cell at least 3 cells inside the
// map lies 10 cells or more from the edge and from every island so far,
// one is drawn at random and an island of radius 3 to 6 (larger where
// there is more room) is raised round it (createWaterZoneIsland). The
// island's centre then counts as edge for the next draw.
//
//   ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~       ~ water of the zone
//   ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~       c an island's centre, at least 10
//   ~ ~ ~ c ~ ~ ~ ~ ~ ~ ~ ~         cells from the edge and from any
//   ~ ~ ~ ~ ~ ~ ~ ~ ~ c ~ ~         other centre
//   ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~ ~
//
// Evidence: Mac 0x24125c..0x2412b4 snapshots the bounds, reads the zone index, then
// copies the whole level position into a temporary and keeps only its z:
// place_object's level-only get_center read. The editor's retail
// movsd/z-copy prologue now agrees. Mac's perimeter scan copies the position
// twice before the map formula (0x241438..0x241464), the generator lookup;
// its reset, scan and selection lookups copy once (m_map). Keep the reset and
// selected-cell pointers: dropping either lowers both images.
// The zone index is read through get_definition(), as fillZoneArea reads
// it: retail copies the bounds, then the index, then the position, in
// sequence, where the direct member chain interleaved the three and swapped
// EDX/ECX in the perimeter clamps (96.61 -> 99.94).
// One cell pointer serves the reset, the perimeter scan, the candidate scan
// and the selection, as in markRiverCoastTarget: with it the candidate
// scan multiplies level by height (mov eax,[level]; imul eax,[height], game
// 0x53f6c4, editor 0x4a4b1a) where the reset and selection lookups multiply
// height by level, and the editor adds the cell base to the scaled index
// before the cost read (0x4a4b31), as both retail images do. Mac copies the
// whole position once at each of these lookups (0x2415f0..0x241604), the
// by-value position overload.
VA(0x0053F470, 0x409)
MAC_ADDRESS(0x24123c, 0x638)
VA_AT(h3maped, 0x004a4913, 0x37b)
void type_random_map_generator::populateWaterZoneIslands(type_map_zone* zone)
{
    if (zone->get_terrain() != eTerrainWater)
        return;
    TRmgZoneBounds bounds = zone->getBounds();
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    type_map_square* item;
    type_3d_point position;
    position.m_z = zone->get_center().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.get_square(position);
            item->set_distance_to_border(RMG_UNREACHED_COST, 0, 0);
        }
    }
    TRmgZoneBounds surrounding;
    TRmgZoneBounds island;
    int radius;
    surrounding.m_minimumX = max(bounds.m_minimumX - 1, 0);
    surrounding.m_minimumY = max(bounds.m_minimumY - 1, 0);
    surrounding.m_maximumX = min(bounds.m_maximumX + 1, m_map.get_width());
    surrounding.m_maximumY = min(bounds.m_maximumY + 1, m_map.get_height());
    for (position.m_y = surrounding.m_minimumY; position.m_y < surrounding.m_maximumY; ++position.m_y) {
        for (position.m_x = surrounding.m_minimumX; position.m_x < surrounding.m_maximumX; ++position.m_x) {
            item = m_map.get_square(position);
            if (item->get_zone_number() == zoneIndex)
                continue;
            floodWaterZoneDistances(position, zoneIndex);
        }
    }
    bounds.m_minimumX = max(bounds.m_minimumX, 3);
    bounds.m_minimumY = max(bounds.m_minimumY, 3);
    bounds.m_maximumX = min(bounds.m_maximumX, m_map.get_width() - 4);
    bounds.m_maximumY = min(bounds.m_maximumY, m_map.get_height() - 4);
    while (true) {
        std::vector<type_3d_point> candidates;
        for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
            for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                item = m_map.get_square(position);
                if (item->get_distance_to_border() < RMG_ISLAND_CLEARANCE)
                    continue;
                candidates.push_back(position);
            }
        }
        if (candidates.size() == 0)
            break;
        position = candidates[rand() % candidates.size()];
        item = m_map.get_square(position);
        radius = item->get_distance_to_border() / 3 - 5;
        radius = rand() % radius + RMG_ISLAND_MINIMUM_RADIUS;
        if (radius > RMG_ISLAND_MAXIMUM_RADIUS)
            radius = RMG_ISLAND_MAXIMUM_RADIUS;
        island.m_minimumX = max(position.m_x - radius, 0);
        island.m_minimumY = max(position.m_y - radius, 0);
        island.m_maximumX = min(position.m_x + radius, m_map.get_width());
        island.m_maximumY = min(position.m_y + radius, m_map.get_height());
        createWaterZoneIsland(island, position.m_z);
        floodWaterZoneDistances(position, zoneIndex);
    }
}

// Walls the zones off from each other. A land cell of a zone next to water
// outside every zone, or next to another zone, asks for an obstacle unless
// the two zones share a wide (unguarded) connection on the surface; the
// cells around it lose their path reservation. Underground every border is
// walled. The crossings that connectZones cuts later are the way through.
//
//     zone A    zone B        # obstacle requests on both sides of the
//     . . . # | # . . .         border; a wide connection's border on
//     . . . # | # . . .         the surface stays open
//     . . . # | # . . .
//
// The separation radius is always 1.
//
// Evidence: Called from prepareZoneConnections (0x544932). The three
// clipped rectangles follow the pattern of repairWaterZoneBorders.
// Mac 0x2419ac keeps a separation radius of 1 (r27), reassigned to 1 when a
// dry cell of another zone is seen (0x241a54..0x241a68), and derives the
// cell rectangle (position - radius + 1 .. position + radius) and the
// clearance rectangle (position - radius .. position + radius + 1) from it.
// The zone's template is read through get_definition(): the editor passes
// the neighbour's zone in edx and keeps the second scan's row in ebx only
// with the accessor. One cell pointer serves the three scans: the editor's
// third scan then multiplies height by level as retail does at 0x4a4f34.
// Retail keeps the cell's zone index in ebx and the row width in edi; the
// radius reset (a constant 1 that VC6 folds) follows the connection checks
// in the other-zone branch, where placed before the lookup it lets the width
// take ebx and permutes the rectangle registers through all three scans.
// Mac 0x241874 resets radius (0x241a68) before its connection lookup call
// (0x241a70); the Windows bytes decide this order. The two connection
// tests are separate at 0x53fa3f..0x53fa58.
VA(0x0053F880, 0x429)
MAC_ADDRESS(0x241874, 0x628)
VA_AT(h3maped, 0x004a4c8e, 0x337)
void type_random_map_generator::markZoneBoundaryObstacles()
{
    type_3d_point position;
    type_3d_point nearby;
    TRmgZoneBounds bounds;
    type_map_square* current = m_map.get_square(0, 0, 0);
    type_map_square* item;
    type_map_zone* zone;
    type_zone_connection* connection;
    int zoneIndex;
    int radius;
    int otherZone;
    bool found;
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++current) {
                zoneIndex = current->get_zone_number();
                if (zoneIndex < 0)
                    continue;
                if (current->get_terrain() == eTerrainWater)
                    continue;
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
                nearby.m_z = position.m_z;
                found = false;
                zone = m_zones[zoneIndex];
                radius = 1;
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = get_terrain_ptr(nearby);
                        otherZone = item->get_zone_number();
                        if (otherZone < 0) {
                            if (item->get_terrain() == eTerrainWater)
                                found = true;
                            continue;
                        }
                        if (otherZone == zoneIndex)
                            continue;
                        if (item->get_terrain() != eTerrainWater)
                            radius = 1;
                        // Retail bug: this finds only the first of several
                        // connections between the two zones. If it is guarded
                        // the whole border is walled, and a wide one after it
                        // gets only the usual crossings through the wall. No
                        // template of the game joins two zones in both ways.
                        connection = zone->get_definition()->find_connection(otherZone);
                        if (!connection || position.m_z == RMG_UNDERGROUND_LEVEL)
                            found = true;
                        if (connection && !connection->m_unguarded)
                            found = true;
                    }
                }
                if (!found)
                    continue;
                current->set_should_be_blocked(true);
                bounds.m_minimumY = max(position.m_y - radius + 1, 0);
                bounds.m_minimumX = max(position.m_x - radius + 1, 0);
                bounds.m_maximumY = min(position.m_y + radius, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + radius, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = get_terrain_ptr(nearby);
                        if (item->get_terrain() == eTerrainWater)
                            continue;
                        if (item->get_object_count() > 0)
                            continue;
                        item->set_should_be_blocked(true);
                    }
                }
                bounds.m_minimumY = max(position.m_y - radius, 0);
                bounds.m_minimumX = max(position.m_x - radius, 0);
                bounds.m_maximumY = min(position.m_y + radius + 1, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + radius + 1, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = get_terrain_ptr(nearby);
                        if (item->get_object_count() > 0)
                            continue;
                        item->set_should_be_passable(false);
                    }
                }
            }
        }
    }
    if (m_progress)
        m_progress->increment(1600);
}

// Closes water passages between zones the template does not connect. A
// water cell of one zone that another zone's connection flood reached
// (floodConnectionCosts), next to open land, is filled in: the water of its
// 3x3 is painted with that land's terrain, the 3x3 asks for obstacles and
// the 5x5 loses its path reservation. Without this a boat could cross from
// one zone to another unconnected one.
//
//     ~ ~ ~ ~ ~        ~ water of zone B reached from zone A
//     ~ # # # ~        # turned into land asking for an obstacle
//     ~ # w # .        w the water cell, . open land beside it
//     ~ # # # .
//
// Evidence: Mac terrain push_back 0x251f80 has only this caller and
// placement-rule loading. That caller uses a distinct integer/POD vector
// for subtypes; the terrain vector retains clear 0x252374 with an
// element-destruction loop, so it keeps the terrain enum type.
// The enum count-insert body matches retail's folded 0x54d120, including
// both allocation relocations; vector<int>'s separate admitted body is 0x404200.
// The editor's jbe after the per-level position count proves an unsigned
// `> 0` test (the game's /O2 folds it to je either way).
// The first scan's last test is is_passable(): Mac 0x2420cc..0x2420e8
// materialises its byte (passable bit, land != rock, li 1) after the
// obstacle-fill test, and with the direct bit test both Windows images end
// the column loop `jl top; jmp exit` where retail has `jge exit; jmp top`.
// The three rectangles read the extents through get_height()/get_width():
// both images then keep retail's 0x84 frame with the four limits in their
// own slots (a per-axis helper or an out-reference rectangle helper packs
// them onto the min/max argument slots, 0x7c; the reference forms also leave
// a call in the editor). Each scan looks its cell up through the generator's
// by-value forwarder: Mac copies the position twice at 0x242034, 0x2421ec
// and 0x2423a8 (byte-neutral on Windows).
// The editor's code is retail's; its one difference is the unnamed target
// of terrains.clear() (0x4ae288), which is placed from this caller.
// One cell pointer serves the three scans, as in markRiverCoastTarget and
// populateWaterZoneIslands: the game's third scan then multiplies height by
// level as retail does at +0x3af. It was once recorded as C2's phase flag
// (docs/vc6/phase-flag.md); the shared pointer reaches the same bytes
// without it.
// Written as the /Od SoD 3.1 game has it (0x6107c0): every local declared
// first in that frame order, the find_connection result named, each skip
// its own continue and the map, cell and count reads through accessors.
VA(0x0053FCB0, 0x5EC)
MAC_ADDRESS(0x241e9c, 0x770)
void type_random_map_generator::repairWaterZoneBorders()
{
    type_3d_point position;
    type_3d_point nearby;
    TRmgZoneBounds bounds;
    type_map_square* current = m_map.get_square(0, 0, 0);
    type_map_square* item;
    type_map_zone* zone;
    type_zone_connection* connection;
    int zoneIndex;
    int destinationZone;
    bool found;
    std::vector<type_3d_point> positions;
    std::vector<TTerrainType> terrains;
    TTerrainType terrain;
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++current) {
                zoneIndex = current->get_zone_number();
                if (zoneIndex < 0)
                    continue;
                if (current->get_terrain() != eTerrainWater)
                    continue;
                destinationZone = current->getConnectionZone();
                if (destinationZone < 0)
                    continue;

                found = false;
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
                nearby.m_z = position.m_z;
                zone = m_zones[zoneIndex];
                for (nearby.m_y = bounds.m_minimumY;
                     nearby.m_y < bounds.m_maximumY && !found; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX;
                         nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = get_terrain_ptr(nearby);
                        if (item->get_terrain() != eTerrainWater
                            && item->get_terrain() != eTerrainRock
                            && !item->get_should_be_blocked()
                            && item->is_passable()) {
                            found = true;
                            terrain = item->get_terrain();
                            break;
                        }
                    }
                }
                if (!found)
                    continue;
                connection = zone->get_definition()->find_connection(destinationZone);
                if (connection)
                    continue;

                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = get_terrain_ptr(nearby);
                        item->set_should_be_blocked(true);
                        if (item->get_terrain() == eTerrainWater) {
                            positions.push_back(nearby);
                            terrains.push_back(terrain);
                        }
                    }
                }

                bounds.m_minimumY = max(position.m_y - 2, 0);
                bounds.m_minimumX = max(position.m_x - 2, 0);
                bounds.m_maximumY = min(position.m_y + 3, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + 3, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = get_terrain_ptr(nearby);
                        if (item->get_object_count() > 0)
                            continue;
                        item->set_should_be_passable(false);
                    }
                }
            }
            if (m_progress)
                m_progress->increment(20);
        }
        if (positions.size() > 0) {
            TTerrainType lastTerrain = terrains[0];
            type_random_map levelMap(m_map.get_square(0, 0, position.m_z),
                m_map.get_width(), m_map.get_height());
            TTerrainPlacementOp brush(&levelMap, lastTerrain, RMG_BRUSH_STRENGTH);
            for (unsigned int i = 0; i < positions.size(); ++i) {
                terrain = terrains[i];
                if (terrain != lastTerrain) {
                    brush.reset(terrain, RMG_BRUSH_STRENGTH);
                    lastTerrain = terrain;
                }
                position = positions[i];
                brush(position.m_x, position.m_y, 1, 1);
            }
            positions.clear();
            terrains.clear();
        }
    }
}

// Places an object of the random map: on the map and in the list, counted
// for the map's and its zone's limits by type, and, if it has an entrance,
// every cell's distance to the nearest entrance is brought up to date (2
// per straight step, 3 per diagonal one, as in floodWaterZoneDistances).
// The treasure, town and mine placements read that distance to keep their
// objects apart.
//
// Evidence: Derived generator vtable 0x640c44 slot 1; the base interface
// fixes the object/by-value-position signature (ret 0x10).
// The descending binary search is written in place, not a call of
// insertRmgWorkItem: Mac 0x242970..0x2429f8 expands it (middle from
// last + first, exit on last <= first) while the road and river floods call
// the helper's body at 0x240e18 (first + last, exit on first >= last), and
// the map editor likewise expands it here but calls its copy 0x4a489d from
// mark_road_distances and routeRiverBedTowardExit.
// Written as the /Od SoD 3.1 game has it (0x610f70, byte-equal at /Od /ZI):
// an early return without a trigger, the locals declared together in that
// frame order with one cell pointer for the seed, the popped cell and the
// neighbour, the position's and the neighbour's fields read directly, the
// cell's zone and object distance through type_map_square's accessors and the
// zone's count read into a local and stored back through its getter and
// setter (0x6114a0, 0x6114d0). That last pair gives the map editor's
// mov edx,[slot]; lea ecx,[slot]; inc edx; mov [ecx],edx (0x4a557f), and the
// whole shape reaches the game's inline split (costs' pop_back expanded,
// positions' erase called) with no budget pin. Mac's frame order (positions, costs, currentPosition,
// nextPosition, then the step cost) agrees. Mac compares the step cost with
// the cell's distance unsigned (cmplw, 0x242960) as get_distance_to_trigger's
// unsigned result does, and with costs[middle] signed (0x242998).
VA(0x005402A0, 0x32A)
MAC_ADDRESS(0x24260c, 0x434) // anchor-vtable + generator/map layouts; retail-only
OD_ADDRESS(0x610f70, 0x3c2)
void type_random_map_generator::place_object(type_object* object, type_3d_point position)
{
    t_abstract_random_generator::place_object(object, position);
    TObjectType* prototype = object->get_link()->m_prototype;
    TAdventureObjectType objectType = TAdventureObjectType(prototype->getType());
    ++m_objectCountByType[objectType];
    if (!prototype->hasTrigger())
        return;
    TTilePoint trigger = prototype->getTriggerLoc();
    std::vector<type_3d_point> positions;
    std::vector<int> costs;
    type_3d_point currentPosition;
    type_3d_point nextPosition;
    int direction;
    int cost;
    int nextCost;
    int last;
    int first;
    int middle;
    type_map_square* item;
    int zoneIndex;
    currentPosition.m_x = position.m_x - trigger.x();
    currentPosition.m_y = position.m_y - trigger.y();
    currentPosition.m_z = position.m_z;
    item = m_map.get_square(currentPosition);
    zoneIndex = item->get_zone_number();
    if (zoneIndex >= 0) {
        type_map_zone* zone = m_zones[zoneIndex];
        int count = zone->get_object_count(objectType);
        zone->set_object_count(objectType, count + 1);
    }
    item->set_distance_to_trigger(0);
    positions.push_back(currentPosition);
    costs.push_back(0);
    while (positions.size() > 0) {
        currentPosition = positions.back();
        positions.pop_back();
        costs.pop_back();
        item = m_map.get_square(currentPosition);
        cost = item->get_distance_to_trigger();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            nextCost = cost + 2;
            if (direction & 1)
                ++nextCost;
            nextPosition = currentPosition + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;
            item = m_map.get_square(nextPosition);
            if (nextCost >= item->get_distance_to_trigger())
                continue;
            item->set_distance_to_trigger(nextCost);
            last = positions.size();
            first = 0;
            while (1) {
                middle = (last + first) >> 1;
                if (last <= first)
                    break;
                if (nextCost < costs[middle])
                    first = middle + 1;
                else
                    last = middle;
            }
            positions.insert(positions.begin() + middle, nextPosition);
            costs.insert(costs.begin() + middle, nextCost);
        }
    }
}

// Joins every reserved cell of each zone into one path network. All costs
// and path predecessors are reset. Each zone starts from its first free
// cell (in row order, no object, land unless it is a water zone) that is
// on a reserved path, or else from the last free cell, which is reserved;
// floodConnectionCosts measures the zone from there. Every reserved land
// cell the flood did not reach at no cost is then joined to the network by
// a wide path (openConnectionPath), and the flood goes on from it.
//
//     . . . . . . .        S start, R a reserved cell (an entrance's
//     . S = = = . .          approach), = the network, - the new path
//     . . . . | . .
//     . . . . - - R
//
// Retail bug: the start is kept only inside the search, so a zone without
// a free cell starts from the previous zone's start (for the first zone,
// from whatever the stack held), measuring that zone again.
//
// Evidence: The start is stored only at 0x540731..0x54073f; a sampled
// 3,000-request run found earlier zones' starts reused in 53 maps and no
// read before the first store (docs/reference/rmg-undefined-behavior.md).
// The resetPosition lifetime inside the cell loop keeps separate cost
// writes and three predecessor registers; hoisting it merges the costs.
// Mac 0x242b28..0x242c78 scans a whole position (level from the zone's
// position), passes it by value to get_square, copies it to the seed and
// expands is_passable; the map editor calls is_passable (0x49a1d8) there.
// Comparing the field directly with Water (no sign-extended local) gives
// retail's six-bit mask. Together with the editor's out-of-line zone-path
// setter this matches both images.
// Written as the /Od SoD 3.1 game has it (0x611500).
VA(0x005405D0, 0x304)
MAC_ADDRESS(0x242a40, 0x448)
void type_random_map_generator::buildZoneConnectionPaths()
{
    int i;
    type_map_zone* zone;
    type_map_square* item;
    type_3d_point pathPosition;
    type_3d_point seed;
    bool found;
    TRmgZoneBounds bounds;
#if defined(HOMM3_RMG_HOTFIX)
    unsigned char foundSeed;
#endif

    i = m_map.get_width() * m_map.get_height() * m_map.get_levels();
    item = m_map.get_square(0, 0, 0);
    while (i--) {
        item->set_distance_to_border(RMG_UNREACHED_COST, 0, RMG_NO_ZONE);
        item->set_distance_to_center(RMG_UNREACHED_COST,
            type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
        ++item;
    }
    for (i = 0; i < m_zones.size(); ++i) {
        zone = m_zones[i];
        bounds = zone->getBounds();
        pathPosition.m_z = zone->get_center().m_z;
        found = false;
#if defined(HOMM3_RMG_HOTFIX)
        foundSeed = false;
#endif
        for (pathPosition.m_y = bounds.m_minimumY;
             pathPosition.m_y < bounds.m_maximumY && !found; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                item = m_map.get_square(pathPosition);
                if (item->get_zone_number() != i)
                    continue;
                if (item->get_terrain() == eTerrainWater && zone->get_terrain() != eTerrainWater)
                    continue;
                if (item->get_object_count() > 0)
                    continue;
                seed = pathPosition;
#if defined(HOMM3_RMG_HOTFIX)
                foundSeed = true;
#endif
                if (item->get_should_be_passable() && item->is_passable()) {
                    found = true;
                    break;
                }
            }
        }
#if defined(HOMM3_RMG_HOTFIX)
        // A zone with no eligible cell has no connection paths.
        if (!foundSeed)
            continue;
#endif
        if (!found) {
            item = m_map.get_square(seed);
            item->set_should_be_passable(true);
        }
        m_map.floodConnectionCosts(seed, zone->get_terrain() == eTerrainWater);
        pathPosition = zone->get_center();
        for (pathPosition.m_y = bounds.m_minimumY; pathPosition.m_y < bounds.m_maximumY; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                item = m_map.get_square(pathPosition.m_x, pathPosition.m_y, pathPosition.m_z);
                if (item->get_zone_number() != i)
                    continue;
                if (!item->get_should_be_passable() || !item->is_passable())
                    continue;
                if (!item->get_distance_to_center())
                    continue;
                if (item->get_terrain() == eTerrainWater)
                    continue;
                openConnectionPath(pathPosition, RMG_WIDE_CONNECTION_PATH);
                m_map.floodConnectionCosts(pathPosition, zone->get_terrain() == eTerrainWater);
            }
        }
    }
}

// Opens a path from a cell back along its predecessors (floodConnectionCosts)
// to the zone's network, where the cost is zero: each cell on the way is
// reserved, a wide path also takes the obstacle requests off the zone's
// cells next to it, and a cell marked for a border guard gets the guard of
// its colour. A cell the flood never reached is left alone.
//
//     . . . . . . .       = the network (cost 0)
//     . = = = ^ . .       ^ < the path back from S along the
//     . . . . ^ < S         predecessors
//
// Evidence: Mac 0x2430cc..0x243130 scans the neighbourhood with one map
// position (level stored first, then rows and columns) passed whole to
// get_square. Retail's one retained get_square call (the first lookup, both
// images) is a budget refusal inside the generator's by-value forwarder:
// the forwarder's nested lookup is refused once the root has six more
// candidate sites behind it (the cell's get_zone_number(), is_connected()
// and getGuardColor() and the two maximum bounds' position accessors).
// Written as the /Od SoD 3.1 game has it (0x6119a0): every local at
// function scope in its frame order (nearby, previous, bounds, item, two
// costs, zone); the costs through get_distance_to_center(), the
// predecessor through get_previous_point(), the guard colour through a
// named local, both marks cleared by setConnection(false, 0), the bounds
// from the position fields, one cell pointer for the walk and the scan. The
// /Od body reads the cell's cost before and after each step into two locals
// nothing reads; those reads give the second set_should_be_passable's tile
// load its register.
//
// Dead in retail (debug build only; SoD 3.1 /Od 0x611a20, unconfirmed in Complete):
// RMG_TRACE reports the unconnected cell before the shared early return.
VA(0x005408E0, 0x23F)
MAC_ADDRESS(0x242e88, 0x380) // anchor-callee createGroundConnection; thiscall, ret 0x10
VA_AT(h3maped, 0x004a5a23, 0x1e4)
OD_ADDRESS(0x6119a0, 0x2c4)
void type_random_map_generator::openConnectionPath(
    type_3d_point position, unsigned char narrow)
{
    type_3d_point nearby;
    type_3d_point previous;
    TRmgZoneBounds bounds;
    type_map_square* item;
    int cost;
    int nextCost;
    int zone;
    item = get_terrain_ptr(position);
    zone = item->get_zone_number();
    if (item->get_distance_to_center() >= RMG_REACHED_COST_LIMIT) {
        RMG_TRACE(("(%i,%i,%i) is unconnected.", position.m_x, position.m_y,
                   position.m_z));
        return;
    }
    while (item->get_distance_to_center() > 0) {
        if (item->is_connected()) {
            int guardColor = item->getGuardColor();
            type_object_type_link* properties = selectObjectPrototype(
                eTerrainDirt, BORDER_GUARD, guardColor);
            type_object* object = new type_object(properties);
            item->setConnection(false, 0);
            item->set_should_be_passable(true);
            place_object(object, position);
        }
        item->set_should_be_passable(true);
        // Dead in retail (never read; SoD 3.1 /Od 0x6119a0, confirmed in
        // Complete): the costs before and after each step.
        cost = item->get_distance_to_center();
        previous = item->get_previous_point();
        if (!narrow) {
            bounds.m_minimumX = max(position.m_x - 1, 0);
            bounds.m_minimumY = max(position.m_y - 1, 0);
            bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
            bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
            nearby.m_z = position.m_z;
            for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                    item = m_map.get_square(nearby);
                    if (item->get_zone_number() == zone)
                        item->set_should_be_blocked(false);
                }
            }
        }
        position = previous;
        item = get_terrain_ptr(position);
        nextCost = item->get_distance_to_center();
    }
}

// Makes a guard worth value for a zone. The creature is drawn among those
// the zone allows (its own town's when the template matches guards to the
// zone, else the zone's monster flags), whose average wandering stack
// costs no more than value and whose 100 creatures would cost at least
// value. The count is value over the creature's AI value, rounded, moved
// by a random amount of up to a quarter either way. Without a creature
// there is no guard.
//
// Retail bug: on maps before AB the exclusion loop clears the creatures
// from the Pixie on and the eligibility walk then starts one lower, so the
// Diamond Golem is never tested: it is not counted, yet stays drawable
// whatever the value and the zone's flags (0x540bcd clears 27 entries from
// 144, then 0x540bd2..0x540be3 starts the walk at 116).
//
// Retail bug: the count of eligible creatures does not ask for a loaded
// prototype, the draw does. If some eligible creature has no prototype, a
// high draw runs past the last one, and creature -1 indexes the prototype
// table out of bounds. In the game's own objects.txt only creatures 122,
// 124, 126 and 128 have none. Their AI value is 0, so they are never
// eligible.
//
// Evidence: Chinese SoD 0x612288 passes its value and the tile's zone to
// 0x611e20; both positions fit protected make_monster overloads (the zone
// signature hashes to 935 in 934..937 and the position signature to 3651
// in 3650..3651). The two variation draws are ordered; the first remainder
// is reduced by the second.
// SoD 3.1 (0x611e20) retrieves the object ID through 0x603400. Locals
// up front in that frame order, the slot through get_definition() and the
// alignment through get_town() (0x609af0), the filter's average and
// cost in locals with the rejection first, the drawn rank kept in
// eligibleCount and found by a continue/break walk, the prototype index in
// a local.
VA(0x00540B20, 0x240)
MAC_ADDRESS(0x243208, 0x290) // anchor-callee 0x54203b; thiscall, ret 8; retail-only
OD_ADDRESS(0x611e20, 0x333)
type_object* type_random_map_generator::make_monster(int value, type_map_zone* zone)
{
    type_zone_def* templateZone;
    int eligibleCount;
    unsigned char allowed[kNumTownTypes + 1];
    int creature;
    int averageCount;
    int cost;
    const TCreatureTypeTraits* traits;
    int prototypeIndices[kNumCreatureTypes];
    unsigned int index;
    int prototypeIndex;
    type_object_type_link* properties;
    int aiValue;
    int count;
    int variation;

    templateZone = zone->get_definition();
    if (templateZone->m_guardsMatchZone && zone->get_town() != eTownNeutral) {
        memset(allowed, 0, sizeof(allowed));
        allowed[zone->get_town() + 1] = 1;
    } else {
        memcpy(allowed, templateZone->m_allowedMonsters, sizeof(allowed));
    }
    memset(prototypeIndices, RMG_NO_GUARD_PROTOTYPE, sizeof(prototypeIndices));
    for (index = 0; index < m_objectPrototypes[MONSTER].size(); ++index)
        prototypeIndices[m_objectPrototypes[MONSTER][index]->m_prototype->getExtra()] = index;
    eligibleCount = 0;
    creature = kNumCreatureTypes;
    if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE) {
        while (--creature >= kNumRoECreatureTypes)
            prototypeIndices[creature] = RMG_NO_GUARD_PROTOTYPE;
    }
    while (--creature >= 0) {
        traits = &akCreatureTypeTraits[creature];
        averageCount = (traits->wanderingHigh + traits->wanderingLow) / 2;
        cost = averageCount * traits->AI_value;
        if (cost > value || value > traits->AI_value * RMG_GUARD_MAXIMUM_COUNT
            || traits->level < 0 || !allowed[traits->townType + 1]) {
            prototypeIndices[creature] = RMG_NO_GUARD_PROTOTYPE;
            continue;
        }
        ++eligibleCount;
    }
    if (!eligibleCount)
        return NULL;
    eligibleCount = rand() % eligibleCount;
    creature = kNumCreatureTypes;
    while (--creature >= 0) {
        if (prototypeIndices[creature] < 0)
            continue;
        if (--eligibleCount < 0)
            break;
    }
#if defined(HOMM3_RMG_HOTFIX)
    // A rank beyond the loaded prototypes selects no guard.
    if (creature < 0)
        return 0;
#else
    // If the counts disagree, creature can reach -1 (see above).
#endif
    prototypeIndex = prototypeIndices[creature];
    properties = m_objectPrototypes[MONSTER][prototypeIndex];
    aiValue = akCreatureTypeTraits[creature].AI_value;
    count = (value + aiValue / 2) / aiValue;
    variation = count / 4 + 1;
    if (variation > 1)
        count = count + rand() % variation - rand() % variation;
    return new type_monster(properties, count, RMG_GUARD_DISPOSITION, getNextObjectId());
}

// Puts a guard worth value on a free cell, for the zone the cell lies in.
//
// Evidence: Mac 0x243498 keeps this helper at all eight sites: ground
// twice, shipyard once, gate twice, monolith twice and mine once. The
// incoming value is r4 and the copied position is r5/r6/r7.
MAC_ADDRESS(0x243498, 0xd4)
void type_random_map_generator::make_monster(int value, type_3d_point position)
{
#if defined(HOMM3_RMG_HOTFIX)
    if (position.m_x < 0 || position.m_x >= m_map.m_mapWidth
        || position.m_y < 0 || position.m_y >= m_map.m_mapHeight)
        return;
#endif
    type_map_square* item = get_terrain_ptr(position);
#if defined(HOMM3_RMG_HOTFIX)
    if (item->get_zone_number() == RMG_NO_ZONE)
        return;
#endif
    int zoneIndex = item->get_zone_number();
    type_map_zone* zone = m_zones[zoneIndex];
    if (item->get_object_count() > 0)
        return;
    type_object* guard = make_monster(value, zone);
    if (!guard)
        return;
    place_object(guard, position);
}

// Places a border guard of the next free colour: its keymaster's tent
// somewhere in the zone given (where the player must fetch the key) and
// count border guards side by side eastward from the position. Returns the
// colour, which is then used up, or RMG_BORDER_GUARD_NOT_PLACED.
//
// Retail bug: without a border guard prototype of the colour it returns 0,
// itself a colour, having placed nothing; the callers then take the
// crossing as guarded, mark its cells for colour 0 and leave out the
// monster guard. The game's own objects.txt has a guard of every colour.
//
// Evidence: 0x540e1f clears eax where the other failures return -1.
VA(0x00540D60, 0x256)
MAC_ADDRESS(0x24356c, 0x2b8) // anchor-callee createShipyardConnection; thiscall, ret 0x14
int type_random_map_generator::placeBorderGuard(
    type_3d_point position, int count, type_map_zone* zone)
{
    int index;
    int color = m_nextKeyTentColor;
    for (index = 0; index < m_objectPrototypes[BORDER_TENT].size(); ++index) {
        if (m_objectPrototypes[BORDER_TENT][index]->m_prototype->getExtra() == color)
            break;
    }
    if (index == m_objectPrototypes[BORDER_TENT].size())
        return RMG_BORDER_GUARD_NOT_PLACED;
    type_object_type_link* tentProperties = m_objectPrototypes[BORDER_TENT][index];

    for (index = 0; index < m_objectPrototypes[BORDER_GUARD].size(); ++index) {
        if (m_objectPrototypes[BORDER_GUARD][index]->m_prototype->getExtra() == color)
            break;
    }
    // A missing guard prototype returns 0, also a colour (see above).
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return 0;
    type_object_type_link* guardProperties = m_objectPrototypes[BORDER_GUARD][index];
    type_object* tent = new type_object(tentProperties);
    if (!place_object(tent, zone)) {
        delete tent;
        return RMG_BORDER_GUARD_NOT_PLACED;
    }

    for (index = 0; index < count; ++index) {
        type_object* guard = new type_object(guardProperties);
        type_map_square* item = m_map.get_square(position);
        item->setConnection(false, 0);
        item->set_should_be_passable(true);
        place_object(guard, position);
        ++position.m_x;
    }

    m_disabledKeyTents[color] = true;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
         ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    return color;
}

// Fences a border guard in: the free cells round it ask for obstacles and
// carry the guard's colour, so that a path opened through one of them
// later (openConnectionPath) gets another guard of the colour. The cell
// the path came from stays open.
//
//     c c c       G the border guard, c fenced cells of its colour,
//     c G c       p the path's previous cell, left open
//     c p c
//
// Evidence: Mac 0x2438f0..0x243928 scans one position (level from the
// argument) and passes it by value to get_square. Mac
// 0x243a2c..0x243a40 then stores the predecessor tile into that same scan
// position (-0x2c/-0x28/-0x24) and the editor copies it into the scan slot
// at ebp-0x14, so the scan position is reused for the predecessor.
// Written as the /Od SoD 3.1 game has it (0x6126d0): the locals declared
// first, one cell pointer for both parts, the connection written through
// setConnection and an out-of-range predecessor returning early.
VA(0x00540FC0, 0x172)
MAC_ADDRESS(0x243824, 0x2d4) // MAC_ABSTRACTION_FROM(tokens1:0a8165f2912d,37.2928): retail Mac 0x243a2c..0x243a40 stores the predecessor tile into the scan position's own slots, which the candidate now does too; the token aligner scores the shifted tail lower (33.8398). Anchor-callee createGroundConnection; thiscall, ret 0x10.
VA_AT(h3maped, 0x004a606b, 0x151)
void type_random_map_generator::markBorderObjectArea(
    type_3d_point position, int color)
{
    TRmgZoneBounds bounds;
    type_3d_point cell;
    type_map_square* item;
    bounds.m_minimumX = max(position.m_x - 1, 0);
    bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
    bounds.m_minimumY = max(position.m_y - 1, 0);
    bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
    cell.m_z = position.m_z;
    for (cell.m_y = bounds.m_minimumY; cell.m_y < bounds.m_maximumY; ++cell.m_y) {
        for (cell.m_x = bounds.m_minimumX; cell.m_x < bounds.m_maximumX; ++cell.m_x) {
            item = m_map.get_square(cell);
            if (item->get_object_count() == 0) {
                item->set_should_be_blocked(true);
                item->setConnection(true, color);
            }
        }
    }
    item = m_map.get_square(position);
    cell = item->get_previous_point();
    if (cell.m_x < 0 || cell.m_x >= m_map.get_width()
        || cell.m_y < 0 || cell.m_y >= m_map.get_height())
        return;
    item = m_map.get_square(cell);
    item->setConnection(false, 0);
    item->set_should_be_passable(true);
}

// Cuts the crossings of a template connection between two land zones of
// one level. The candidates are the source zone's border cells that the
// destination's flood reached, free on both sides; only the cheapest are
// kept. If the zones already touch along open ground (cost 1) and nothing
// is to be placed, the connection needs no crossing. Otherwise there is
// one crossing for every 40 border cells (at least one, at most the
// candidates): a random candidate's paths are opened on both sides of the
// border (narrow when border guards go there), both ends are recorded as
// the zones' entrances, and the crossing gets either a border guard with
// its keymaster's tent on each side, or a guard of the connection's value
// on one side at random. A wide connection has no guard.
//
//     zone A        zone B
//     . . . . # | # . . . .      # the wall between the zones
//     . = = = s | o = = = .      s, o the crossing's two cells
//     . . . . # | # . . . .      = the opened paths
//
// Evidence: connectZones (0x543550) passes the paired border item and
// position vectors. Retail preserves coordinate copies before translation.
// The two size calls preserve retail's count reuse through min; the 39 and
// 40 stay literals (the constant spelled out pushed the early return's
// destructor out of line). Mac 0x243b88..0x243bb8 returns from each of the
// three entry guards separately. The guard value is assigned in each arm of
// an if/else: retail +0x245 stores zero straight into its home. Each
// crossing names its map item (retail +0x36a forms the item pointer before
// reading the direction). Written as the /Od SoD 3.1 game has it (0x6128f0,
// byte-equal at /Od): function-scope candidates, index, item, cost, other,
// count, selected, position and border colour in its frame order; one index
// for both loops, one item and one other position for the scan and the
// crossings; the cell reads through get_zone_number(), getConnectionZone(),
// get_object_count(), get_direction_to_border() and get_distance_to_border();
// the destination's template and terrain through their getters; the
// entrances sliced from the positions. Retail's early-return destructor
// expansion needs the /Od body of type_3d_point(x, y, z) (the base
// default-constructed, then three stores).
VA(0x00541140, 0x63A)
MAC_ADDRESS(0x243af8, 0x53c) // anchor-callee ConnectZones 0x543550; retail-only
OD_ADDRESS(0x6128f0, 0x592)
bool type_random_map_generator::createGroundConnection(
    type_map_zone* source,
    type_zone_connection* connection,
    std::vector<type_map_square*>* borderItems,
    std::vector<type_3d_point>* borderPositions)
{
    int sourceZone = source->get_definition()->m_zoneIndex;
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->get_definition()->m_zoneIndex;
    if (source->get_center().m_z != destination->get_center().m_z)
        return false;
    if (source->get_terrain() == eTerrainWater)
        return false;
    if (destination->get_terrain() == eTerrainWater)
        return false;

    std::vector<type_3d_point> candidates;
    int index;
    type_map_square* item;
    int cost;
    int eligibleCount = 0;
    int bestCost = RMG_MAXIMUM_CROSSING_COST;
    type_3d_point other;
    for (index = 0; index < borderItems->size(); ++index) {
        item = (*borderItems)[index];
        if (item->get_zone_number() != sourceZone)
            continue;
        if (item->getConnectionZone() != destinationZone)
            continue;
        if (item->get_object_count() > 0)
            continue;
        other = (*borderPositions)[index] + g_rmgDirections[item->get_direction_to_border()];
        if (m_map.get_square(other)->get_object_count() > 0)
            continue;
        ++eligibleCount;
        cost = item->get_distance_to_border();
        if (cost > bestCost)
            continue;
        if (cost < bestCost) {
            candidates.clear();
            bestCost = cost;
        }
        candidates.push_back((*borderPositions)[index]);
    }
    if (candidates.size() == 0)
        return false;

    int guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);
    if (bestCost == 1 && guardValue == 0 && !connection->m_placeBorderObjects)
        return true;

    int count = min((eligibleCount + 39) / 40, candidates.size());
    int selected;
    type_3d_point position;
    int borderColor;
    // Retail bug: a crossing is drawn without looking at those already cut.
    // Two can lie side by side and make one passage with two guards.
    for (index = 0; index < count; ++index) {
        selected = rand() % candidates.size();
        position = candidates[selected];
        item = get_terrain_ptr(position);
        other = position + g_rmgDirections[item->get_direction_to_border()];
        openConnectionPath(position, connection->m_placeBorderObjects);
        source->add_connection(position);
        openConnectionPath(other, connection->m_placeBorderObjects);
        destination->add_connection(other);
        candidates.erase(candidates.begin() + selected);
        if (connection->m_placeBorderObjects) {
            borderColor = placeBorderGuard(position, RMG_SINGLE_BORDER_GUARD, destination);
            if (borderColor >= 0) {
                markBorderObjectArea(position, borderColor);
                guardValue = 0;
            }
            borderColor = placeBorderGuard(other, RMG_SINGLE_BORDER_GUARD, source);
            if (borderColor >= 0) {
                markBorderObjectArea(other, borderColor);
                guardValue = 0;
            }
        }
        // Retail bug: a border guard on one crossing clears the guard value
        // for all that follow. If no border guard fits at a later crossing,
        // it stays open.
        if (guardValue > 0) {
            if (!(rand() & 1))
                make_monster(guardValue, position);
            else
                make_monster(guardValue, other);
        }
    }
    return true;
}

// Marks the water a shipyard reaches: a flood over the reserved water from
// a start cell, east, south, west and north. The shores it touches are
// marked too, but the flood goes on only over water.
//
// Evidence: Retail uses a LIFO vector of three-dword positions and the
// cardinal directions 0/2/4/6. It is exact with push_back, returned-position addition and integer land-kind
// accessors. Pass the seed position to get_square directly: the scalar
// wrapper retains an extra nested lookup call.
// Copy then += changes coordinate homes; byte terrain adds sign extensions.
// The empty _Destroy body is folded with vector<type_artifact> (ret 8).
// Written as the /Od SoD 3.1 game has it (0x613110): the locals declared
// first in that frame order, one cell pointer for the seed and the
// neighbours, the flags and land type tested in place.
VA(0x00541780, 0x18D)
MAC_ADDRESS(0x244034, 0x254) // anchor-callee 0x541f1f; thiscall, ret 0x0c
void type_random_map_generator::floodConnectionRegion(type_3d_point position)
{
    std::vector<type_3d_point> openPositions;
    type_map_square* item;
    int direction;
    type_3d_point nearby;
    openPositions.push_back(position);
    item = m_map.get_square(position);
    item->set_connected_to_shipyard(true);
    while (openPositions.size() > 0) {
        position = openPositions.back();
        openPositions.pop_back();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width()
                || nearby.m_y < 0 || nearby.m_y >= m_map.get_height())
                continue;
            item = m_map.get_square(nearby);
            if (item->is_connected_to_shipyard())
                continue;
            if (!item->get_should_be_passable() && item->get_terrain() == eTerrainWater)
                continue;
            item->set_connected_to_shipyard(true);
            if (item->get_terrain() == eTerrainWater)
                openPositions.push_back(nearby);
        }
    }
}

namespace {

// The water cells a shipyard may face. Shipyards are three tiles wide; the
// cells beside the left and right ends of the bottom footprint row and of
// the row below it are probed. North is up; digits are offset indices, P is
// the shipyard position, # the rest of its bottom row and . the row below.
//   0 # # P 1
//   2 . . . 3
//
// Evidence: Defined here: retail's initializer (0x541910) sits between
// floodConnectionRegion (0x541780) and canPlaceShipyard (0x541960).
DATA(0x0069CE00)
type_2d_vector g_rmgShipyardWaterOffsets[RMG_SHIPYARD_WATER_OFFSET_COUNT] = {
    type_2d_vector(-3, 0),
    type_2d_vector(1, 0),
    type_2d_vector(-3, 1),
    type_2d_vector(1, 1)
};

}  // namespace

// Whether a shipyard fits at position: its bottom row and the row below
// (x-2..x) are dry, passable and no entrance, one of the four cells of
// g_rmgShipyardWaterOffsets is reserved water, and the cell on the
// other side of the shipyard is on the map and dry.
//
// Evidence: The footprint's x range is the caller's to ensure: retail
// checks only y+1 here, and only x for the side offsets. Written as the /Od
// SoD 3.1 game has it (0x6134c0): the offset index, the probe position and
// the cell pointer declared first, each test its own early return, the
// water probes added with operator+ (0x5fdc00).
VA(0x00541960, 0x16C)
MAC_ADDRESS(0x244288, 0x2f4) // anchor-callee 0x541c94; thiscall, ret 0x0c
bool type_random_map_generator::canPlaceShipyard(type_3d_point position)
{
    int waterOffset;
    type_3d_point nearby;
    type_map_square* item;
    if (position.m_y + 1 >= m_map.get_height())
        return false;
    nearby = position;
    for (nearby.m_y = position.m_y; nearby.m_y <= position.m_y + 1; ++nearby.m_y) {
        for (nearby.m_x = position.m_x - 2; nearby.m_x <= position.m_x; ++nearby.m_x) {
            item = m_map.get_square(nearby);
            if (item->get_terrain() == eTerrainWater)
                return false;
            if (item->is_trigger())
                return false;
            if (!item->is_passable())
                return false;
        }
    }
    for (waterOffset = 0; waterOffset < RMG_SHIPYARD_WATER_OFFSET_COUNT; ++waterOffset) {
        nearby = position + g_rmgShipyardWaterOffsets[waterOffset];
        if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width())
            continue;
        item = m_map.get_square(nearby);
        if (item->get_terrain() == eTerrainWater && item->get_should_be_passable())
            break;
    }
    if (waterOffset == RMG_SHIPYARD_WATER_OFFSET_COUNT)
        return false;
    nearby = position;
    if (g_rmgShipyardWaterOffsets[waterOffset].m_x < 0)
        ++nearby.m_x;
    else
        nearby.m_x -= 3;
    if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width())
        return false;
    item = m_map.get_square(nearby);
    return item->get_terrain() != eTerrainWater;
}

// Marks the water a shipyard reaches: from the first water cell of
// g_rmgShipyardWaterOffsets beside it, floodConnectionRegion.
//
// Evidence: Mac 0x24457c owns the shipyard's water scan and the flood;
// both callers pass the shipyard object. The scan adds the offset directly:
// Windows expands the position addition two levels below connectZones and
// createShipyardConnection (retaining only the three-coordinate
// constructor), where a separate find helper or position forwarder keeps
// it out of line.
MAC_ADDRESS(0x24457c, 0x130)
void type_random_map_generator::mark_shipyard_connection(type_object* shipyard)
{
    type_3d_point shipyardPosition = shipyard->get_location();
    type_3d_point waterPosition;
    int waterOffset;
    type_map_square* item;
    for (waterOffset = 0; waterOffset < RMG_SHIPYARD_WATER_OFFSET_COUNT; ++waterOffset) {
        waterPosition = shipyardPosition + g_rmgShipyardWaterOffsets[waterOffset];
        if (waterPosition.m_x < 0 || waterPosition.m_x >= m_map.get_width())
            continue;
        item = m_map.get_square(waterPosition);
        if (item->get_terrain() == eTerrainWater)
            break;
    }
    if (waterOffset == RMG_SHIPYARD_WATER_OFFSET_COUNT)
        return;
    floodConnectionRegion(waterPosition);
}

// Connects two zones of one level by sea. If a cell of the source zone
// that the destination's flood reached already lies on water a shipyard
// reaches, the connection is made. Otherwise a shipyard of a random
// prototype goes on the coast of the source zone, where its bottom row
// covers a land cell reached from the destination and canPlaceObject and
// canPlaceShipyard hold. Its entrance becomes a road target, the row
// below it is reserved and recorded as the zone's entrances, and its water
// is marked. The guard stands below the entrance; with border guards there
// are three of them, one per cell of that row.
//
//     ~ # # E        # E the shipyard and its entrance, ~ water
//     ~ g G g        the row below: reserved, the zone's entrances;
//     ~ . . .        G the guard, or g G g three border guards
//
// Evidence: connectZones calls this at 0x54356a and 0x5437f8 after a failed
// ground connection. One nearby coordinate is kept across scanning and
// placement: retail reuses EBP-0x30, and the scan initializes only z. The
// prototype index is named before operator[] so the vector base reloads
// after rand. Mac 0x2449ec..0x244a24 loads the trigger cell once and
// subtracts its x and y from a copy of the chosen position for the road
// target; the border guard (0x244b54..0x244b74) and the entrance guard
// (0x244b9c..0x244bd0) subtract the same trigger x again from
// position-based coordinates. Mac 0x24488c tests the row below the scanned
// position; the row-below test reads the map height through get_height().
// Written as the /Od SoD 3.1 game has it (0x613900): locals up front in
// that frame order, one position for the scan and the pick, the cell's zone
// and connection zone through accessors, continue tests, the entrance
// passed as the position itself, both guard inputs passed straight from
// their fields.
VA(0x00541AD0, 0x5B0)
MAC_ADDRESS(0x2446ac, 0x55c) // anchor-callee connectZones; thiscall, ret 8; retail-only
OD_ADDRESS(0x613900, 0x574)
bool type_random_map_generator::createShipyardConnection(
    type_map_zone* source, type_zone_connection* connection)
{
    int sourceZone = source->get_definition()->m_zoneIndex;
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->get_definition()->m_zoneIndex;
    if (source->get_center().m_z != destination->get_center().m_z)
        return false;

    std::vector<type_3d_point> candidates;
    type_3d_point position;
    type_map_square* item;
    type_3d_point nearby;
    TRmgZoneBounds bounds;
    int prototypeIndex = rand() % m_objectPrototypes[SHIPYARD].size();
    type_object_type_link* properties = m_objectPrototypes[SHIPYARD][prototypeIndex];
    TObjectType* prototype = properties->m_prototype;
    type_flaggable* shipyard;
    bounds = source->getBounds();
    position.m_z = source->get_center().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.get_square(position);
            if (item->get_zone_number() != sourceZone)
                continue;
            if (item->getConnectionZone() != destinationZone)
                continue;
            if (item->is_connected_to_shipyard())
                return true;
            if (item->get_terrain() == eTerrainWater)
                continue;
            nearby = position;
            if (position.m_y + 1 >= m_map.get_height())
                continue;
            for (nearby.m_x = position.m_x; nearby.m_x <= position.m_x + 2; ++nearby.m_x) {
                if (m_map.canPlaceObject(properties, nearby, source) && canPlaceShipyard(nearby))
                    candidates.push_back(nearby);
            }
        }
    }
    if (candidates.size() == 0)
        return false;

    shipyard = new type_flaggable(properties);
    position = candidates[rand() % candidates.size()];
    place_object(shipyard, position);

    TTilePoint trigger = prototype->getTriggerLoc();
    nearby = position;
    nearby.m_x -= trigger.x();
    nearby.m_y -= trigger.y();
    m_roadTargets.push_back(nearby);

    nearby = position;
    ++nearby.m_y;
    for (nearby.m_x = position.m_x - prototype->getWidth() + 1; nearby.m_x <= position.m_x;
         ++nearby.m_x) {
        item = m_map.get_square(nearby);
        item->set_should_be_passable(true);
        source->add_connection(nearby);
    }

    mark_shipyard_connection(shipyard);

    int guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);

    if (connection->m_placeBorderObjects) {
        nearby.m_x = position.m_x - 1;
        nearby.m_x -= trigger.x();
        if (placeBorderGuard(nearby, RMG_SHIPYARD_BORDER_GUARDS, destination) >= 0)
            guardValue = 0;
    }
    if (guardValue > 0) {
        nearby = position;
        nearby.m_x -= trigger.x();
        ++nearby.m_y;
        make_monster(guardValue, nearby);
    }
    return true;
}

// Connects zones on the two levels by a pair of subterranean gates. Where
// the two zones' bounding rectangles overlap, every cell that belongs to
// the source zone on its level and to the destination on the other is
// scored by its distance to the nearest object entrance on both levels
// together; a gate goes where it fits on both, among the cells furthest
// from objects. The two entrances are
// recorded, the cells below them reserved, and each side gets a border
// guard (with the cells beside it fenced in its colour) or, failing that,
// a guard of the connection's value.
//
//     surface               underground
//     . . . . . .           . . . . . .
//     . . # E . .   <--->   . . # E . .     the same x and y on both
//     . . g G g .           . . g G g .     levels; G guard below the
//                                           entrance, g fenced cells
//
// One guard value serves both entrances: a border guard on either side
// leaves both without a monster.
//
// Evidence: connectZones calls this only for zones on different levels.
// Retail reloads the source level position after rand(). The map editor's
// /O1 copy (0x4a6cf2) clears the guard value in the second border arm too
// and falls into the shared guard test. Mac 244e08..244e24 initializes
// only the scan level from the returned value; at 244eb8..244ee0 and
// 245128..24515c it copies the whole position before replacing the
// destination level. Mac 0x245190..0x2452b8 stores both entrances through
// set_should_be_passable(true) and 0x245354..0x245398 marks each guard cell
// with set_should_be_blocked(true), then present, then colour. Mac
// 0x245100..0x245124 loads the gate's trigger x and y together before
// subtracting them field by field; both Windows images load both fields
// before either store. The template slots are read in place. Retail
// +0x2b..+0x33 forms the source zone index through one register and reloads
// the candidate base after rand() while keeping the count. The scan reads
// the source cell's score before copying the position (Mac 0x244eb4).
// Written as the /Od SoD 3.1 game has it: separate level and terrain tests,
// its locals, getBounds(), get_distance_to_trigger(), get_object_count() and
// setConnection(); with that shape and the direct-return get_center
// retail's out-of-line erase in clear() holds.
VA(0x00542080, 0x8AA)
MAC_ADDRESS(0x244c08, 0xa1c)
OD_ADDRESS(0x613fe0, 0x88a)
bool type_random_map_generator::createSubterraneanGate(
    type_map_zone* source, type_zone_connection* connection)
{
    int sourceZone = source->get_definition()->m_zoneIndex;
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->get_definition()->m_zoneIndex;
    if (source->get_center().m_z == destination->get_center().m_z)
        return false;
    // The source zone's terrain is tested twice and the destination's never.
    // The only caller, connectZones, has already skipped a water destination.
    if (source->get_terrain() == eTerrainWater || source->get_terrain() == eTerrainWater)
        return false;

    type_3d_point position;
    TRmgZoneBounds sourceBounds = source->getBounds();
    TRmgZoneBounds destinationBounds = destination->getBounds();
    sourceBounds.m_minimumX = max(sourceBounds.m_minimumX, destinationBounds.m_minimumX);
    sourceBounds.m_minimumY = max(sourceBounds.m_minimumY, destinationBounds.m_minimumY);
    sourceBounds.m_maximumX = min(sourceBounds.m_maximumX, destinationBounds.m_maximumX);
    sourceBounds.m_maximumY = min(sourceBounds.m_maximumY, destinationBounds.m_maximumY);
    if (sourceBounds.m_minimumX >= sourceBounds.m_maximumX
        || sourceBounds.m_minimumY >= sourceBounds.m_maximumY)
        return false;

    int gateIndex = rand() % m_objectPrototypes[UNDERGROUND_GATE].size();
    type_object_type_link* gateProperties = m_objectPrototypes[UNDERGROUND_GATE][gateIndex];
    TObjectType* gatePrototype = gateProperties->m_prototype;
    type_map_square* item;
    type_3d_point otherPosition;
    std::vector<type_3d_point> candidates;
    int score;
    int bestScore = 0;
    position.m_z = source->get_center().m_z;
    for (position.m_y = sourceBounds.m_minimumY; position.m_y < sourceBounds.m_maximumY; ++position.m_y) {
        for (position.m_x = sourceBounds.m_minimumX; position.m_x < sourceBounds.m_maximumX; ++position.m_x) {
            item = m_map.get_square(position);
            if (item->get_zone_number() != sourceZone)
                continue;
            score = item->get_distance_to_trigger();
            otherPosition = position;
            otherPosition.m_z = destination->get_center().m_z;
            item = m_map.get_square(otherPosition);
            if (item->get_zone_number() != destinationZone)
                continue;
            score += item->get_distance_to_trigger();
            if (score < bestScore)
                continue;
            if (!m_map.canPlaceObject(gateProperties, position, source))
                continue;
            if (!m_map.canPlaceObject(gateProperties, otherPosition, destination))
                continue;
            if (score > bestScore) {
                candidates.clear();
                bestScore = score;
            }
            candidates.push_back(position);
        }
    }

    if (candidates.size() == 0)
        return false;

    gateIndex = rand() % candidates.size();
    position = candidates[gateIndex];
    place_object(new type_object(gateProperties), position);
    otherPosition = position;
    otherPosition.m_z = destination->get_center().m_z;
    place_object(new type_object(gateProperties), otherPosition);

    TTilePoint trigger = gatePrototype->getTriggerLoc();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    otherPosition = position;
    otherPosition.m_z = destination->get_center().m_z;
    source->add_connection(position);
    destination->add_connection(otherPosition);

    int guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);

    ++position.m_y;
    ++otherPosition.m_y;
    item = m_map.get_square(position);
    item->set_should_be_passable(true);
    item = m_map.get_square(otherPosition);
    item->set_should_be_passable(true);

    if (connection->m_placeBorderObjects) {
        int color = placeBorderGuard(position, RMG_SINGLE_BORDER_GUARD, destination);
        if (color >= 0) {
            guardValue = 0;
            --position.m_x;
            item = m_map.get_square(position);
            if (item->get_object_count() == 0) {
                item->set_should_be_blocked(true);
                item->setConnection(true, color);
            }
            position.m_x += 2;
            item = m_map.get_square(position);
            if (item->get_object_count() == 0) {
                item->set_should_be_blocked(true);
                item->setConnection(true, color);
            }
        }
        color = placeBorderGuard(otherPosition, RMG_SINGLE_BORDER_GUARD, source);
        if (color >= 0) {
            guardValue = 0;
            --otherPosition.m_x;
            item = m_map.get_square(otherPosition);
            if (item->get_object_count() == 0) {
                item->set_should_be_blocked(true);
                item->setConnection(true, color);
            }
            otherPosition.m_x += 2;
            item = m_map.get_square(otherPosition);
            if (item->get_object_count() == 0) {
                item->set_should_be_blocked(true);
                item->setConnection(true, color);
            }
        }
    }

    // Retail quirk: one guard value serves both entrances, so a border guard
    // on either side leaves neither entrance guarded.
    if (guardValue > 0) {
        make_monster(guardValue, position);
        make_monster(guardValue, otherPosition);
    }
    return true;
}

// Puts an object somewhere in a zone: at a random cell of the zone where
// canPlaceObject holds.
//
// Evidence: Called by placeBorderGuard at 0x540e81 with a new tent and by
// the monolith connections. Retail copies the four bounds and the zone's
// level coordinate, offsets minimum x/y by the prototype footprint minus
// one, and walks y then x. A named unsigned random index restores the
// selected coordinate's duplicate homes and the final success block. The
// scan position consumes only the level coordinate of get_center. Mac
// 0x245670..0x24568c snapshots the bounds, and 0x2456c0..0x2456d4 copies the
// whole position before consuming its level. Written as the /Od SoD 3.1
// game has it (0x614a90): the scan position declared before the zone
// index, the properties, template zone and cell zone through their
// accessors, each rejected cell its own continue.
VA(0x00542930, 0x1C6)
MAC_ADDRESS(0x245624, 0x24c) // anchor-callee 0x540e81; thiscall, ret 8; retail-only
bool type_random_map_generator::place_object(type_object* object, type_map_zone* zone)
{
    type_object_type_link* properties = object->get_link();
    TObjectType* prototype = properties->m_prototype;
    std::vector<type_3d_point> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    type_3d_point position;
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    bounds.m_minimumY += prototype->getHeight() - 1;
    bounds.m_minimumX += prototype->getWidth() - 1;
    position.m_z = zone->get_center().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            if (get_terrain_ptr(position)->get_zone_number() != zoneIndex)
                continue;
            if (!m_map.canPlaceObject(properties, position, zone))
                continue;
            candidates.push_back(position);
        }
    }
    if (!candidates.size())
        return false;
    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    place_object(object, position);
    return true;
}

// Puts a border guard in front of a portal (monolith). The connection
// paths are rebuilt first. A portal reached at a cost gets the guard on the
// cell its path comes from; one on the network gets it on the first of
// the five cells round its entrance that lies in the zone on a reserved
// path, or else below it. If the guard stands, the five cells are fenced
// in its colour.
//
// North is up; digits are offset indices (probe order) around the
// portal's entrance P.
//   2 P 1
//   4 0 3
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x614d20, byte-equal
// at /Od): locals up front in that frame order, one direction counter and
// one cell pointer for both loops, the cell read through get_zone_number(),
// get_distance_to_center() (twice), get_previous_point() and the by-value map
// lookup, separate continue/break tests, the fallback from offsets[0] and
// the marking through set_should_be_blocked() and setConnection().
VA(0x00542B00, 0x1D2)
MAC_ADDRESS(0x245870, 0x364) // anchor-callers 0x542ec5/0x54304f; Complete-only, ret 0x10
OD_ADDRESS(0x614d20, 0x2e4)
bool type_random_map_generator::placeMonolithBorderGuard(
    type_3d_point position, type_map_zone* zone)
{
    type_2d_vector offsets[] = {
        type_2d_vector(0, 1),
        type_2d_vector(1, 0), type_2d_vector(-1, 0),
        type_2d_vector(1, 1), type_2d_vector(-1, 1)
    };
    const int offsetCount = sizeof(offsets) / sizeof(offsets[0]);
    int direction;
    type_map_square* item;
    type_3d_point borderPosition;
    type_3d_point nearby;
    int zoneIndex;
    int color;

    buildZoneConnectionPaths();
    item = m_map.get_square(position);
    zoneIndex = item->get_zone_number();
    if (item->get_distance_to_center() >= RMG_REACHED_COST_LIMIT)
        return false;
    if (item->get_distance_to_center() > 0) {
        borderPosition = item->get_previous_point();
    } else {
        for (direction = 0; direction < offsetCount; ++direction) {
            borderPosition = position + offsets[direction];
            item = m_map.get_square(borderPosition);
            if (item->get_zone_number() != zoneIndex)
                continue;
            if (item->get_should_be_passable())
                break;
        }
        if (direction == offsetCount)
            borderPosition = position + offsets[0];
    }
    color = placeBorderGuard(borderPosition, RMG_SINGLE_BORDER_GUARD, zone);
    if (color >= 0) {
        for (direction = 0; direction < offsetCount; ++direction) {
            nearby = position + offsets[direction];
            item = m_map.get_square(nearby);
            item->set_should_be_blocked(true);
            item->setConnection(true, color);
        }
    }
    return color >= 0;
}

// Connects two land zones by portals, the last resort. The prototype index
// runs through the two-way monoliths, then the one-way ones: a two-way
// monolith goes into each zone; a one-way entrance and its exit go into
// each zone, so both zones can leave and arrive. Each placed portal is
// recorded as an entrance of its zone and gets a border guard in front, or
// a guard of the connection's value below it. A portal that finds no place
// is dropped and the rest go on.
//
//   two-way:  A [<->]  ...........  [<->] B
//   one-way:  A [in] [out]  .....  [in] [out] B     in leads to the
//                                                    matching out
//
// Evidence: The map editor's copy 0x4a7605 clears the guard value after
// either border guard succeeds and then tests it separately. make_monster
// looks its cell up through the generator's by-value get_terrain_ptr
// forwarder (nested one level deeper), which keeps the map-position call
// out of line and expands the object-count test as retail does. Each
// registry push is an if/else on the exit prototype: Mac 0x245cf4..0x245dcc
// expands two push_backs in the first placement. The entrance goes through
// the zone's by-value add_connection and the position's planar reference:
// Mac copies the object's x and y into a temporary of its own at each of
// the four sites (0x245dd4, 0x245ff0, 0x246198, 0x246280), the copies of an
// expanded by-value parameter, and both Windows images load x and y before
// storing either (game 0x542e76, editor 0x4a772f). The names of the two
// accessors are not known.
VA(0x00542CE0, 0x554)
MAC_ADDRESS(0x245bd4, 0x6e8) // anchor-caller 0x543240; Complete-only, thiscall ret 0xc
OD_ADDRESS(0x6150c0, 0x634)
void type_random_map_generator::createMonolithConnection(
    type_map_zone* source, type_zone_connection* connection, int prototypeIndex)
{
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    type_object_type_link* properties;
    type_object* object;
    type_object_type_link* exitProperties = NULL;
    int guardValue;
    if (source->get_terrain() == eTerrainWater || destination->get_terrain() == eTerrainWater)
        return;
    if (prototypeIndex < m_objectPrototypes[LITH_TWOWAY].size()) {
        properties = m_objectPrototypes[LITH_TWOWAY][prototypeIndex];
    } else {
        prototypeIndex -= m_objectPrototypes[LITH_TWOWAY].size();
        properties = m_objectPrototypes[LITH_ONEWAY_ENTRANCE][prototypeIndex];
        exitProperties = m_objectPrototypes[LITH_ONEWAY_EXIT][prototypeIndex];
    }
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);

    object = new type_object(properties);
    if (!place_object(object, source)) {
        delete object;
    } else {
        if (!exitProperties)
            m_monolithsTwoWay.push_back(object);
        else
            m_monolithsOneWay.push_back(object);
        // Retail bug: the zone's entrance and the guard go by the portal's
        // bottom-right cell, not by the cell a hero enters. Where the two
        // differ the guard stands beside the way in, and if the ground
        // there belongs to no zone, make_monster reads before the zone list
        // and the game crashes.
        source->add_connection(object->get_location());
        if (connection->m_placeBorderObjects
            && placeMonolithBorderGuard(object->get_location(), destination))
            guardValue = 0;
        if (guardValue > 0)
            make_monster(guardValue, object->get_location() + type_2d_vector(0, 1));
    }
    object = new type_object(properties);
    if (!place_object(object, destination)) {
        delete object;
    } else {
        if (!exitProperties)
            m_monolithsTwoWay.push_back(object);
        else
            m_monolithsOneWay.push_back(object);
        destination->add_connection(object->get_location());
        if (connection->m_placeBorderObjects
            && placeMonolithBorderGuard(object->get_location(), source))
            guardValue = 0;
        if (guardValue > 0)
            make_monster(guardValue, object->get_location() + type_2d_vector(0, 1));
    }
    if (!exitProperties)
        return;
    object = new type_object(exitProperties);
    if (!place_object(object, source)) {
        delete object;
    } else {
        m_monolithsOneWay.push_back(object);
        source->add_connection(object->get_location());
    }
    object = new type_object(exitProperties);
    if (!place_object(object, destination)) {
        delete object;
    } else {
        m_monolithsOneWay.push_back(object);
        destination->add_connection(object->get_location());
    }
}

// Makes the template's connections. First the border cells are listed:
// land cells reached by another zone's flood whose step back leads onto
// land of another zone. Then every connection not yet made is tried, zone
// by zone:
//
//   ground crossing (createGroundConnection) .... made both ways
//     | no
//   shipyard (createShipyardConnection) ......... made from this side
//     | no, and the other zone is land
//   gate to the other level (createSubterraneanGate)  made both ways
//
// A second round takes what is left: with the water this zone's shipyards
// reach marked, a shipyard again, or else a pair of portals
// (createMonolithConnection), made both ways; the portal prototypes are
// used in turn. Water zones make no connections of their own.
//
// Evidence: Both zone passes reuse connectionIndex, including the second
// pass's first-unconnected scan; with separate indices mapItem and the
// allocator byte exchange stack homes despite identical control flow (see
// docs/vc6/regalloc.md for the compiler's equal-priority stack-bin sort).
// SoD 3.1 at 0x615890 calls find_connection twice and reads and writes
// m_connected directly (0x615b95, 0x615bfc). The two passes clear the
// map's visited bit through the same setter the flood uses to mark it.
// The cell count and object index share EBP - 0x80.
VA(0x00543240, 0x797)
MAC_ADDRESS(0x2462bc, 0x6f4)
OD_ADDRESS(0x615890, 0x761)
void type_random_map_generator::connectZones()
{
    std::vector<type_map_square*> borderItems;
    std::vector<type_3d_point> borderPositions;

    type_3d_point position;
    type_map_square* mapItem = m_map.get_square(0, 0);
    type_3d_point adjacent;
    type_map_square* otherMapItem;
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width();
                 ++position.m_x, ++mapItem) {
                if (mapItem->getConnectionZone() < 0)
                    continue;
                if (mapItem->get_terrain() == eTerrainWater)
                    continue;
                if (!mapItem->is_passable())
                    continue;

                adjacent = position + g_rmgDirections[mapItem->get_direction_to_border()];
                otherMapItem = m_map.get_square(adjacent);
                if (otherMapItem->get_terrain() == eTerrainWater)
                    continue;
                if (otherMapItem->get_zone_number() == mapItem->get_zone_number())
                    continue;
                borderItems.push_back(mapItem);
                borderPositions.push_back(position);
            }
        }
    }

    int zoneIndex;
    int prototypeIndex = 0;
    type_map_zone* zone;
    type_map_zone* destination;
    type_zone_def* zoneTemplate;
    int connectionIndex;

    // Retail constructs and destroys this empty work vector.  Its element
    // type and abandoned role are not recoverable from the optimized body.
    std::vector<type_3d_point> connectionPositionsScratch;
    type_zone_connection* oppositeConnection;
    int i;

    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        zoneTemplate = zone->get_definition();
        if (zone->get_terrain() == eTerrainWater)
            continue;

        mapItem = m_map.get_square(0, 0, zone->get_center().m_z);
        i = m_map.get_height() * m_map.get_width();
        while (i--) {
            mapItem->set_connected_to_shipyard(false);
            ++mapItem;
        }

        for (connectionIndex = 0;
             connectionIndex < zoneTemplate->m_connections.size();
             ++connectionIndex) {
            type_zone_connection* connection =
                &zoneTemplate->m_connections[connectionIndex];
            if (connection->m_connected)
                continue;

            destination =
                m_zones[connection->m_destination->m_zoneIndex];
            // Retail bug: for a second connection between the same two
            // zones this finds the first one again. The second stays open
            // on the other side and is made once more from there, as an
            // extra crossing.
            oppositeConnection =
                destination->get_definition()->find_connection(zoneIndex);

            if (createGroundConnection(
                    zone,
                    connection,
                    &borderItems,
                    &borderPositions)) {
                connection->m_connected = true;
                oppositeConnection->m_connected = true;
                continue;
            }

            if (createShipyardConnection(zone, connection)) {
                connection->m_connected = true;
                continue;
            }

            if (destination->get_terrain() == eTerrainWater)
                continue;

            if (createSubterraneanGate(zone, connection)) {
                connection->m_connected = true;
                oppositeConnection->m_connected = true;
            }
        }
    }

    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        zoneTemplate = zone->get_definition();
        if (zone->get_terrain() == eTerrainWater)
            continue;

        type_object* object;
        TObjectType* prototype;
        for (connectionIndex = 0; connectionIndex < zoneTemplate->m_connections.size();
             ++connectionIndex) {
            type_zone_connection* connection = &zoneTemplate->m_connections[connectionIndex];
            if (!connection->m_connected)
                break;
        }
        if (connectionIndex == zoneTemplate->m_connections.size())
            continue;

        mapItem = m_map.get_square(0, 0, zone->get_center().m_z);
        i = m_map.get_height() * m_map.get_width();
        while (i--) {
            mapItem->set_connected_to_shipyard(false);
            ++mapItem;
        }

        for (i = 0; i < m_objects.size(); ++i) {
            object = m_objects[i];
            prototype = object->get_link()->m_prototype;
            if (prototype->getType() != SHIPYARD)
                continue;
            position = object->get_location();
            if (m_map.get_square(position)->get_zone_number() != zoneIndex)
                continue;
            mark_shipyard_connection(object);
        }

        for (;
             connectionIndex < zoneTemplate->m_connections.size();
             ++connectionIndex) {
            type_zone_connection* connection =
                &zoneTemplate->m_connections[connectionIndex];
            if (connection->m_connected)
                continue;

            destination =
                m_zones[connection->m_destination->m_zoneIndex];
            oppositeConnection =
                destination->get_definition()->find_connection(zoneIndex);

            if (createShipyardConnection(zone, connection)) {
                connection->m_connected = true;
                continue;
            }

            if (destination->get_terrain() == eTerrainWater)
                continue;

            createMonolithConnection(
                zone, connection, prototypeIndex);
            connection->m_connected = true;
            oppositeConnection->m_connected = true;
            prototypeIndex = (prototypeIndex + 1)
                % (m_objectPrototypes[LITH_TWOWAY].size()
                   + m_objectPrototypes[LITH_ONEWAY_ENTRANCE].size());
        }
    }

    if (m_progress)
        m_progress->increment(6400);
}

// Turns the underground's unused ground to rock. Every passable cell that
// is no entrance and lies on no reserved path becomes rock; then each
// underground zone paints its terrain back on its rock cells that are paths
// or hold objects, which the rock's transitions may have reached.
//
// Evidence: make_map calls this at 0x549c82. The floor test spells its
// three cell predicates; one combined helper is lower. One borrowed
// level-one map and one brush span both scans. Both progress updates
// precede cleanup. Bounds-before-terrain fixes the second scan's registers.
// Reusing a full coordinate for the plane, the first scan and the zone
// position restores the first row's -0x28 home. The first scan's bounds
// read through the map's dimension accessors.
VA(0x005439E0, 0x283)
MAC_ADDRESS(0x246a34, 0x31c)
void type_random_map_generator::mark_rock()
{
    type_3d_point scan;
    TRmgZoneBounds bounds;
    type_map_square* item = m_map.get_square(0, 0, RMG_UNDERGROUND_LEVEL);
    type_random_map map(item, m_map.get_width(), m_map.get_height(), 1);
    TTerrainPlacementOp brush(&map, eTerrainRock, RMG_BRUSH_STRENGTH);
    scan.m_z = RMG_UNDERGROUND_LEVEL;
    for (scan.m_y = 0; scan.m_y < m_map.get_height(); ++scan.m_y) {
        for (scan.m_x = 0; scan.m_x < m_map.get_width(); ++scan.m_x, ++item) {
            if (item->get_should_be_passable() || !item->is_passable() || item->is_trigger())
                continue;
            brush(scan.m_x, scan.m_y, 1, 1);
        }
    }
    if (m_progress)
        m_progress->increment(1200);
    type_map_zone* zone;
    TTerrainType terrain;
    TTerrainType currentTerrain = eTerrainRock;
    unsigned int zoneIndex;
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        if (zone->get_center().m_z != RMG_UNDERGROUND_LEVEL)
            continue;
        bounds = zone->getBounds();
        terrain = zone->get_terrain();
        if (currentTerrain == eTerrainRock) {
            brush.reset(terrain, RMG_BRUSH_STRENGTH);
            currentTerrain = terrain;
        }
        for (scan.m_y = bounds.m_minimumY; scan.m_y < bounds.m_maximumY; ++scan.m_y) {
            for (scan.m_x = bounds.m_minimumX; scan.m_x < bounds.m_maximumX; ++scan.m_x) {
                item = m_map.get_square(scan);
                if (item->get_terrain() != eTerrainRock)
                    continue;
                if (item->get_zone_number() != zoneIndex)
                    continue;
                if (!item->get_should_be_passable() && !item->get_object_count())
                    continue;
                if (terrain != currentTerrain) {
                    brush.reset(terrain, RMG_BRUSH_STRENGTH);
                    currentTerrain = terrain;
                }
                brush(scan.m_x, scan.m_y, 1, 1);
            }
        }
    }
    if (m_progress)
        m_progress->increment(1200);
}

// Runs a straight line from one point through another and on, until it
// would leave the map (with a margin of one cell) or, after its first two
// steps, come next to a reserved path; returns the last point before that.
// carveBranchingPaths uses it to find where a side branch ends.
//
//     from o - - toward - - - - - - x | = = =     x the point returned:
//                                       path      the next step would
//                                                 touch the path
//
// Evidence: The axial step is copied before its diagonal component changes,
// with one mutable map-position value for the scan; the horizontal axial
// step stores X before Y (Mac 0x246df4/0x246e0c; the editor's /O1 schedule
// follows it); the previous point snapshot precedes the error/count updates.
VA(0x00543C70, 0x1A2)
MAC_ADDRESS(0x246d50, 0x30c) // anchor-callee 0x544226; Complete-only, hidden result, ret 0x18
type_2d_point type_random_map::traceBranchEnd(type_2d_point from, type_2d_point toward, int level)
{
    type_2d_vector delta = toward - from;
    type_2d_vector axial;
    type_2d_vector diagonal;
    type_3d_point nearby;
    int error;
    int minor;
    int major;
    int steps;
    if (abs(delta.m_x) > abs(delta.m_y)) {
        major = abs(delta.m_x);
        minor = abs(delta.m_y);
        if (delta.m_x > 0)
            axial.m_x = 1;
        else
            axial.m_x = -1;
        axial.m_y = 0;
        diagonal.m_x = axial.m_x;
        if (delta.m_y > 0)
            diagonal.m_y = 1;
        else
            diagonal.m_y = -1;
    } else {
        major = abs(delta.m_y);
        minor = abs(delta.m_x);
        axial.m_x = 0;
        if (delta.m_y > 0)
            axial.m_y = 1;
        else
            axial.m_y = -1;
        diagonal = axial;
        if (delta.m_x > 0)
            diagonal.m_x = 1;
        else
            diagonal.m_x = -1;
    }
    error = major / 2;
    steps = 0;
    while (true) {
        toward = from;
        error += minor;
        ++steps;
        if (error < major)
            from += axial;
        else {
            error -= major;
            from += diagonal;
        }
        if (from.m_x < 1 || from.m_x >= m_mapWidth - 1
            || from.m_y < 1 || from.m_y >= m_mapHeight - 1)
            return toward;
        if (steps > 2) {
            nearby.m_z = level;
            for (nearby.m_x = from.m_x - 1; nearby.m_x <= from.m_x + 1; ++nearby.m_x) {
                for (nearby.m_y = from.m_y - 1; nearby.m_y <= from.m_y + 1; ++nearby.m_y) {
                    if (get_square(nearby)->get_should_be_passable())
                        return toward;
                }
            }
        }
    }
    return from;
}

// Carves the branching paths that run through the zones, the open lanes
// between the obstacles. First every free cell asks for an obstacle. Then,
// per level, a seed line crosses the whole map (a diagonal, the middle
// column, the other diagonal or the middle row; see ERmgBranchSeedPattern)
// and is drawn ragged by midpoint displacement, a reserved 3x3 path at
// every cell (clear_point). Every displaced midpoint of a piece at least 8
// long sends a side branch out both ways along the perpendicular; when the
// pieces are done, each branch is run out to the nearest path or the map's
// edge (traceBranchEnd) and drawn the same way if its ends are at least
// 5 cells apart. At the end water and rock are paths, and every cell still
// asking for an obstacle takes the path reservation off its neighbours
// (mark_obstacle).
//
//     # # # # # # # # # # # # # #      # obstacle requests
//     # . . # # # # # # # . # # #      . the carved paths: the seed line
//     # # . . # # # # # . . # # #        from corner to corner and its
//     # # # . . . . . . . # # # #        side branches
//     # # # # # # . . # # # # # #
//     # # # # . . # . . # # # # #
//     # # # . . # # # . . # # # #
//
// Evidence: The eight-byte values are coordinate pairs: midpoint and
// perpendicular arithmetic show type_2d_point. Pending segments use a vector
// as a LIFO; deferred branches use a plain list as a FIFO: Mac constructs it
// with no queue copy of a default list and calls its push_back/pop_front
// bodies directly (0x252608, 0x252590). Mac 0x247098..0x2470f0 and
// 0x247708..0x247718 store each path mark in the setters' order. Written as
// the /Od SoD 3.1 game has it (0x6168e0, byte-equal at /Od): the cell
// pointer from get_square(0, 0), the dimensions and level count through the
// map accessors, the level declared ahead of its loop, the segment locals
// (end points, length, displacement, midpoint, the perpendicular) per
// level, the midpoint built field by field, both map bounds tests and the
// short-length test written out as continues, the perpendicular taken
// straight from last - first, the midpoint displaced through the free point
// += (0x60b4f0), the traced branch's squared length written out, the
// open-list test as size() == 0.
VA(0x00543E20, 0x574)
MAC_ADDRESS(0x24705c, 0x750) // anchor-callee 0x544920; Complete-only, thiscall, no arguments
VA_AT(h3maped, 0x004a8260, 0x4c2)
void type_random_map_generator::carveBranchingPaths()
{
    type_map_square* item = m_map.get_square(0, 0);
    int remaining = m_map.get_height() * m_map.get_width() * m_map.get_levels();
    while (remaining--) {
        if (!item->get_object_count())
            item->set_should_be_blocked(true);
        else
            item->set_should_be_passable(true);
        ++item;
    }
    int level;
    for (level = 0; level < m_map.get_levels(); ++level) {
        type_2d_point first;
        type_2d_point last;
        int length;
        int displacement;
        switch (rand() % RMG_BRANCH_SEED_PATTERN_COUNT) {
        case RMG_BRANCH_SEED_MAIN_DIAGONAL:
            first.m_x = 0;
            first.m_y = 0;
            last.m_x = m_map.get_width() - 1;
            last.m_y = m_map.get_height() - 1;
            break;
        case RMG_BRANCH_SEED_VERTICAL:
            first.m_x = m_map.get_width() / 2;
            first.m_y = 0;
            last.m_x = first.m_x;
            last.m_y = m_map.get_height() - 1;
            break;
        case RMG_BRANCH_SEED_ANTI_DIAGONAL:
            first.m_x = m_map.get_width() - 1;
            first.m_y = 0;
            last.m_x = 0;
            last.m_y = m_map.get_height() - 1;
            break;
        case RMG_BRANCH_SEED_HORIZONTAL:
            first.m_x = 0;
            first.m_y = m_map.get_height() / 2;
            last.m_x = m_map.get_width() - 1;
            last.m_y = first.m_y;
            break;
        }
        type_2d_point middle;
        type_2d_vector perpendicular;
        std::vector<type_2d_point> pending;
        std::list<type_2d_point> branches;
        pending.push_back(first);
        pending.push_back(last);
        while (pending.size() > 0) {
            while (pending.size() > 0) {
                last = pending.back();
                pending.pop_back();
                first = pending.back();
                pending.pop_back();
                middle.m_x = (first.m_x + last.m_x + 1) / 2;
                middle.m_y = (first.m_y + last.m_y + 1) / 2;
                if (middle == first || middle == last) {
                    if (first.m_x < 0 || first.m_x >= m_map.get_width()
                        || first.m_y < 0 || first.m_y >= m_map.get_height())
                        continue;
                    m_map.clear_point(first.m_x, first.m_y, level);
                    continue;
                }
                perpendicular = rotate_left(last - first);
                length = perpendicular.length();
                if (length > 1) {
                    displacement = rand() % length - length / 2;
                    middle += perpendicular * displacement / length;
                }
                pending.push_back(last);
                pending.push_back(middle);
                pending.push_back(middle);
                pending.push_back(first);
                if (length < 8)
                    continue;
                if (middle.m_x < 0 || middle.m_x >= m_map.get_width()
                    || middle.m_y < 0 || middle.m_y >= m_map.get_height())
                    continue;
                first = middle + perpendicular;
                branches.push_back(middle);
                branches.push_back(first);
                first.m_x = middle.m_x - perpendicular.m_x;
                first.m_y = middle.m_y - perpendicular.m_y;
                branches.push_back(middle);
                branches.push_back(first);
            }
            while (branches.size() > 0 && pending.size() == 0) {
                first = branches.front();
                branches.pop_front();
                last = branches.front();
                branches.pop_front();
                last = m_map.traceBranchEnd(first, last, level);
                if ((last.m_x - first.m_x) * (last.m_x - first.m_x)
                    + (last.m_y - first.m_y) * (last.m_y - first.m_y) < 5 * 5)
                    continue;
                pending.push_back(last);
                pending.push_back(first);
            }
        }
    }
    item = m_map.get_square(0, 0);
    type_3d_point position;
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->get_terrain() == eTerrainWater || item->get_terrain() == eTerrainRock)
                    item->set_should_be_passable(true);
                if (item->get_should_be_blocked())
                    m_map.mark_obstacle(position);
            }
        }
    }
}

// Draws a ragged path through a junction zone between two points, as
// drawIrregularZoneBoundary draws a boundary with the zone's size as
// roughness: each cell of the zone it reaches is reserved and the zone's
// cells round it give up their obstacle requests.
//
// Evidence: Mac 0x2478f8..0x247940 tests midpoint == from, then == to, each
// as a materialized operator== result, and lays the clamp arm out first.
// Mac 0x247954..0x247b78 clamps a separate cell position in place (x, y and
// the level stored first) and scans with it; that spelling costs the game
// two register choices in the clamps. The zone index is read through
// get_definition(), as fillZoneArea and the gate and water passes read it:
// the editor then keeps the prologue's zero in edx and the template
// pointer in ecx, as retail does.
VA(0x005443A0, 0x2F5)
MAC_ADDRESS(0x247800, 0x59c)
VA_AT(h3maped, 0x004a8722, 0x2b8)
void type_random_map_generator::connectJunctionEntrance(type_2d_point from, type_2d_point to,
    type_map_zone* zone)
{
    std::vector<type_2d_point> pending;
    type_2d_point midpoint;
    type_2d_vector perpendicular;
    int length;
    int displacement;
    int level = zone->get_center().m_z;
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    int roughness = zone->get_size();
    type_map_square* item;
    TRmgZoneBounds bounds;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            type_3d_point position(from.m_x, from.m_y, level);
            position.m_x = max(position.m_x, 0);
            position.m_x = min(position.m_x, m_map.get_width() - 1);
            position.m_y = max(position.m_y, 0);
            position.m_y = min(position.m_y, m_map.get_height() - 1);
            item = m_map.get_square(position);
            if (item->get_zone_number() == zoneIndex) {
                item->set_should_be_passable(true);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
                bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
                position.m_z = level;
                for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
                    for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                        item = m_map.get_square(position);
                        if (item->get_zone_number() == zoneIndex)
                            item->set_should_be_blocked(false);
                    }
                }
            }
            from = to;
            continue;
        }
        perpendicular = rotate_left(to - from);
        length = perpendicular.length();
        if (length > 1) {
            displacement = min(length, roughness);
#if defined(HOMM3_RMG_HOTFIX)
            // A zone scaled below one cell (two on island coasts) still draws,
            // but leaves the midpoint in place.
            if (displacement < 1)
                displacement = 1;
#endif
            displacement = rand() % displacement - displacement / 2;
            perpendicular = perpendicular * displacement / length;
            midpoint += perpendicular;
        }
        pending.push_back(to);
        pending.push_back(midpoint);
    }
}

// Fills a land junction zone with obstacles, leaving only winding paths
// between its entrances. Every free land cell asks for an obstacle. The
// costs are measured from the first entrance; each other entrance it
// reaches is walked back along its predecessors to where the path network
// begins, and a ragged path is drawn between the two (connectJunctionEntrance);
// then the costs are measured again.
//
//     # # # # # # # #      E entrances of the junction
//     E . . # # # # #      . the paths drawn between them
//     # # . . . # # #
//     # # # # . . . E
//
// Evidence: Retail retains both floodConnectionCosts calls and the separate
// point-pair helper. The seed's predecessor is the explicit (-1,-1,-1)
// sentinel; Mac 0x247fb0..0x248014 copies that value before storing the
// zero movement cost. Mac 0x247de0..0x247e30 separates the returned level
// position from the working position, reused for both the cell scan and
// entrance floods; each entrance is copied before that position is updated.
// Mac 0x247f5c..0x247f7c reads the first entrance once and stores X, Y and
// the level again, so the repeated Z store is native.
VA(0x005446A0, 0x27E)
MAC_ADDRESS(0x247d9c, 0x3e0)
VA_AT(h3maped, 0x004a89da, 0x222)
OD_ADDRESS(0x6175a0, 0x355)
void type_random_map_generator::fill_junction_zone(type_map_zone* zone)
{
    TRmgZoneBounds bounds = zone->getBounds();
    int zoneIndex = zone->get_definition()->m_zoneIndex;
    type_map_square* item;
    type_3d_point position;
    int level = zone->get_center().m_z;
    position.m_z = level;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.get_square(position);
            if (item->get_zone_number() != zoneIndex)
                continue;
            if (item->get_terrain() == eTerrainWater)
                continue;
            item->set_distance_to_center(RMG_UNREACHED_COST,
                type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
            if (item->get_object_count() > 0)
                continue;
            item->set_should_be_blocked(true);
        }
    }
    if (!zone->get_connection_count())
        return;
    type_3d_point previous;
    type_2d_point from = zone->get_connection(0);
    position.m_x = from.m_x;
    position.m_y = from.m_y;
    position.m_z = level;
    item = m_map.get_square(position);
    item->set_distance_to_center(0, type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    m_map.floodConnectionCosts(position, false);
    for (int entrance = 1; entrance < zone->get_connection_count(); ++entrance) {
        from = zone->get_connection(entrance);
        position.m_x = from.m_x;
        position.m_y = from.m_y;
        item = m_map.get_square(position);
        if (!item->get_distance_to_center())
            continue;
        if (item->get_distance_to_center() > RMG_REACHED_COST_LIMIT)
            continue;
        previous = position;
        while (item->get_distance_to_center() > 0) {
            previous = item->get_previous_point();
            item = m_map.get_square(previous);
        }
        connectJunctionEntrance(position, previous, zone);
        m_map.floodConnectionCosts(position, false);
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x617a50, unconfirmed in Complete):
// Counts the cells still marked for obstacle fill and discards the total.
//
// Evidence: The name is provisional. The body sits between type_map_zone::get_connection_count
// and prepareZoneConnections. It has one incremental jump (external
// linkage) and no caller.
OD_ADDRESS(0x617a50, 0xc8)
void type_random_map_generator::countObstacleFill()
{
    type_map_square* item = m_map.get_square(0, 0);
    int count = 0;
    type_3d_point position;
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (!item->get_should_be_blocked())
                    continue;
                ++count;
            }
        }
    }
}

// Prepares the zones for their connections: carves the branching paths,
// walls the zones off from each other (markZoneBoundaryObstacles), puts
// obstacle requests on the free land outside every zone (rock and water
// excepted), scatters the water zones' islands, measures the path network
// (buildZoneConnectionPaths), closes unconnected water passages and makes
// the template's connections (connectZones).
//
// Evidence: Mac 0x248238..0x248250 and the editor's retained is_passable call both
// preserve the final water/rock exclusions. The explicit rock check is
// separate from is_passable's own terrain check, even where VC6 expands
// that helper and eliminates the repeated test in the game.
VA(0x00544920, 0x124)
MAC_ADDRESS(0x24817c, 0x1ac)
VA_AT(h3maped, 0x004a8c15, 0x117)
void type_random_map_generator::prepareZoneConnections()
{
    carveBranchingPaths();
    markZoneBoundaryObstacles();
    type_3d_point position;
    type_map_square* item = m_map.get_square(0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->get_should_be_blocked() || !item->is_passable() || item->is_trigger()
                    || item->get_object_count() > 0)
                    continue;
                if (item->get_zone_number() < 0 && item->get_terrain() != eTerrainWater
                    && item->get_terrain() != eTerrainRock)
                    m_map.mark_obstacle(position);
            }
        }
    }
    unsigned int zone;
    for (zone = 0; zone < m_zones.size(); ++zone)
        populateWaterZoneIslands(m_zones[zone]);
    buildZoneConnectionPaths();
    repairWaterZoneBorders();
    connectZones();
}

// Places a zone's main town, of the zone's town type: the first category
// the template gives a count is used, in the order player town with a fort,
// player town without, neutral with, neutral without. A zone without a
// town type has no main town.
VA(0x00544A50, 0x90)
MAC_ADDRESS(0x248328, 0xf0)
OD_ADDRESS(0x617d70, 0xd7)
void type_random_map_generator::place_first_town(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    TTownType alignment = zone->get_town();
    int player = m_playerIndexMap[slot->m_playerIndex + 1];
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0
        && place_first_town(zone, alignment, player, true))
        return;
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] > 0
        && place_first_town(zone, alignment, player, false))
        return;
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] > 0
        && place_first_town(zone, alignment, RMG_NEUTRAL_PLAYER, true))
        return;
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] > 0)
        place_first_town(zone, alignment, RMG_NEUTRAL_PLAYER, false);
}

// Places a zone's other towns. First the fixed counts of each category,
// less the main town for the first category that has one. Then by density:
// the four densities share one spacing, the side of a square of
// RMG_TOWN_AND_MINE_DENSITY_AREA over their total, and the category whose
// running tally is lowest places next, its tally growing by the product of
// the other densities, until every category fails to place:
//
//   densities A 2 and B 1 give steps 1 and 2; ties go to the earlier
//   category, so the towns come A B A A B A A B ...
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x617e80, byte-equal at
// /Od): locals up front in that frame order with one counter for every
// loop, the slot through get_definition() and the alignment through
// get_town(), the first category's loop from 1, the others as while loops
// behind the skip test, each clearing skipPrimary, the arrays filled element
// by element, the selection storing the category before its count and a
// failed category marked through `selected`.
VA(0x00544AE0, 0x2B0)
MAC_ADDRESS(0x248418, 0x414)
VA_AT(h3maped, 0x004a8db2, 0x268)
OD_ADDRESS(0x617e80, 0x40c)
void type_random_map_generator::place_towns(type_map_zone* zone)
{
    type_zone_def* slot;
    TTownType alignment;
    int player;
    int i;
    bool skipPrimary;
    int totalDensity;
    int densities[RMG_TOWN_CATEGORY_COUNT];
    int counts[RMG_TOWN_CATEGORY_COUNT];
    int steps[RMG_TOWN_CATEGORY_COUNT];
    unsigned char finished[RMG_TOWN_CATEGORY_COUNT];
    int spacing;
    int product;
    int selected;
    int lowest;

    slot = zone->get_definition();
    alignment = zone->get_town();
    player = m_playerIndexMap[slot->m_playerIndex + 1];
    skipPrimary = true;
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0) {
        for (i = 1; i < slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT]; ++i)
            place_town(zone, alignment, player, true, RMG_NO_SPACING);
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] > 0) {
        i = 0;
        if (skipPrimary)
            i = 1;
        while (i < slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]) {
            place_town(zone, alignment, player, false, RMG_NO_SPACING);
            i++;
        }
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] > 0) {
        i = 0;
        if (skipPrimary)
            i = 1;
        while (i < slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT]) {
            place_town(zone, alignment, RMG_NEUTRAL_PLAYER, true, RMG_NO_SPACING);
            i++;
        }
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] > 0) {
        i = 0;
        if (skipPrimary)
            i = 1;
        while (i < slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT]) {
            place_town(zone, alignment, RMG_NEUTRAL_PLAYER, false, RMG_NO_SPACING);
            i++;
        }
        skipPrimary = false;
    }
    totalDensity = 0;
    product = 1;
    densities[RMG_TOWN_PLAYER_CASTLE] = slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_DENSITY];
    densities[RMG_TOWN_PLAYER_BASIC] = slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_DENSITY];
    densities[RMG_TOWN_NEUTRAL_CASTLE] = slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_DENSITY];
    densities[RMG_TOWN_NEUTRAL_BASIC] = slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_DENSITY];
    counts[RMG_TOWN_PLAYER_CASTLE] = slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT];
    counts[RMG_TOWN_PLAYER_BASIC] = slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT];
    counts[RMG_TOWN_NEUTRAL_CASTLE] = slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT];
    counts[RMG_TOWN_NEUTRAL_BASIC] = slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT];
    for (i = 0; i < RMG_TOWN_CATEGORY_COUNT; ++i) {
        if (densities[i] <= 0) {
            finished[i] = 1;
        } else {
            finished[i] = 0;
            totalDensity += densities[i];
            product *= densities[i];
        }
    }
    if (!totalDensity)
        return;
    spacing = static_cast<int>(sqrt(static_cast<double>(RMG_TOWN_AND_MINE_DENSITY_AREA / totalDensity)));
    for (i = 0; i < RMG_TOWN_CATEGORY_COUNT; ++i) {
        if (densities[i] > 0) {
            steps[i] = product / densities[i];
            counts[i] *= steps[i];
        }
    }
    while (1) {
        selected = RMG_NO_CATEGORY;
        lowest = 0;
        for (i = 0; i < RMG_TOWN_CATEGORY_COUNT; ++i) {
            if (!finished[i] && (selected == RMG_NO_CATEGORY || counts[i] < lowest)) {
                selected = i;
                lowest = counts[i];
            }
        }
        if (selected == RMG_NO_CATEGORY)
            break;
        counts[selected] += steps[selected];
        switch (selected) {
        case RMG_TOWN_PLAYER_CASTLE:
            if (!place_town(zone, alignment, player, true, spacing))
                finished[selected] = 1;
            break;
        case RMG_TOWN_PLAYER_BASIC:
            if (!place_town(zone, alignment, player, false, spacing))
                finished[selected] = 1;
            break;
        case RMG_TOWN_NEUTRAL_CASTLE:
            if (!place_town(zone, alignment, RMG_NEUTRAL_PLAYER, true, spacing))
                finished[selected] = 1;
            break;
        case RMG_TOWN_NEUTRAL_BASIC:
            if (!place_town(zone, alignment, RMG_NEUTRAL_PLAYER, false, spacing))
                finished[selected] = 1;
            break;
        }
    }
}

// Places one more town in a zone. Its town type is the zone's, or for a
// neutral town (unless the template matches neutral towns to the zone) or a
// zone without one, a draw from the zone's allowed towns, else from every
// town type the map's format knows. A zone still without a main town gets
// this one as its main town. Otherwise the town goes where its entrance is
// furthest from every other object's (but at least spacing away), with the
// entrance's eight neighbours all in the zone; ties are drawn at random.
// The entrance becomes a road target and the cell below it a path.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x618390): the slot
// through get_definition(), the fallback's town count assigned to
// alignment in an if/else and then reduced by rand() in place, the
// primary-town test through has_town() (0x618a20), locals up front in that
// frame order, the bounds through getBounds(), the cells through
// get_zone_number() and get_distance_to_trigger(), separate continue tests,
// the trigger through x() and y(). As in place_first_town, the new town
// takes the next object id from getNextObjectId() (SoD 3.1 at 0x618772).
VA(0x00544D90, 0x4B7)
MAC_ADDRESS(0x24882c, 0x5d4)
bool type_random_map_generator::place_town(type_map_zone* zone,
    TTownType alignment, int player, bool hasFort, int spacing)
{
    type_zone_def* slot = zone->get_definition();
    if ((player == RMG_NEUTRAL_PLAYER && !slot->m_neutralTownsMatchZone)
        || alignment == eTownNeutral) {
        alignment = slot->choose_town();
        if (alignment == eTownNeutral) {
            if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
                alignment = kNumTownTypes;
            else
                alignment = eTownConflux;
            alignment = TTownType(rand() % alignment);
        }
    }
    if (!zone->has_town())
        return place_first_town(zone, alignment, player, hasFort);

    type_3d_point position;
    type_3d_point entrance;
    TRmgZoneBounds bounds;
    TRmgZoneBounds nearby;
    std::vector<type_3d_point> candidates;
    int zoneIndex = slot->m_zoneIndex;
    type_object_type_link* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    TTilePoint trigger = prototype->getTriggerLoc();
    type_3d_point cell;
    type_map_square* item;
    type_map_square* nearbyItem;
    int otherZone;
    bool valid;
    int score;
    unsigned int selected;
    type_town* object;
    position.m_z = zone->get_center().m_z;
    bounds = zone->getBounds();
    bounds.m_minimumY += prototype->getHeight();
    bounds.m_minimumX += prototype->getWidth();
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            entrance = position;
            entrance.m_x -= trigger.x();
            entrance.m_y -= trigger.y();
            item = get_terrain_ptr(entrance);
            if (item->get_zone_number() != zoneIndex)
                continue;
            score = item->get_distance_to_trigger();
            if (score < spacing)
                continue;
            if (!m_map.canPlaceObject(properties, position, zone))
                continue;
            nearby.m_minimumY = max(entrance.m_y - 1, 0);
            nearby.m_minimumX = max(entrance.m_x - 1, 0);
            nearby.m_maximumY = min(entrance.m_y + 2, m_map.get_height());
            nearby.m_maximumX = min(entrance.m_x + 2, m_map.get_width());
            cell.m_z = entrance.m_z;
            valid = true;
            for (cell.m_y = nearby.m_minimumY; cell.m_y < nearby.m_maximumY; ++cell.m_y) {
                for (cell.m_x = nearby.m_minimumX; cell.m_x < nearby.m_maximumX; ++cell.m_x) {
                    nearbyItem = get_terrain_ptr(cell);
                    otherZone = nearbyItem->get_zone_number();
                    if (otherZone < 0 || otherZone != zoneIndex)
                        valid = false;
                }
            }
            if (!valid)
                continue;
            if (score > spacing) {
                spacing = score;
                candidates.clear();
            }
            candidates.push_back(position);
        }
    }
    if (candidates.size() == 0)
        return false;
    object = new type_town(properties, player, hasFort, getNextObjectId());
    selected = rand() % candidates.size();
    position = candidates[selected];
    place_object(object, position);
    entrance = position;
    entrance.m_x -= trigger.x();
    entrance.m_y -= trigger.y();
    m_roadTargets.push_back(entrance);
    ++entrance.m_y;
    m_map.get_square(entrance)->set_should_be_passable(true);
    return true;
}

// Places a zone's main town of the given type where it fits nearest to
// the zone's centre (ties drawn at random), records it as the zone's town,
// makes its entrance a road target and the cell below it a path.
//
// Evidence: The direct caller 0x544a50 shows four stack arguments and a
// byte result. Mac 0x2490a4..0x2490c4 subtracts the trigger cell's x and y
// from the chosen position. SoD reads the trigger once, subtracts x then
// y, and reuses the chosen position for the entrance and path clearance.
VA(0x00545250, 0x324)
MAC_ADDRESS(0x248e00, 0x3b4)
OD_ADDRESS(0x618a40, 0x373)
bool type_random_map_generator::place_first_town(
    type_map_zone* zone, TTownType alignment, int player, bool hasFort)
{
    if (alignment == eTownNeutral)
        return false;
    type_zone_def* slot = zone->get_definition();
    type_3d_point nearby;
    type_3d_point position = zone->get_center();
    TRmgZoneBounds bounds;
    std::vector<type_3d_point> candidates;
    int zoneIndex = slot->m_zoneIndex;
    type_object_type_link* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    int distance;
    int bestDistance = 32000;
    unsigned int selected;
    type_town* town;
    nearby.m_z = position.m_z;
    bounds = zone->getBounds();
    for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
        for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
            if (get_terrain_ptr(nearby)->get_zone_number() != zoneIndex)
                continue;
            distance = (nearby.m_x - position.m_x) * (nearby.m_x - position.m_x)
                + (nearby.m_y - position.m_y) * (nearby.m_y - position.m_y);
            if (distance > bestDistance)
                continue;
            if (!m_map.canPlaceObject(properties, nearby, zone))
                continue;
            if (distance < bestDistance) {
                bestDistance = distance;
                candidates.clear();
            }
            candidates.push_back(nearby);
        }
    }
    if (!candidates.size())
        return false;
    town = new type_town(properties, player, hasFort, getNextObjectId());
    selected = rand() % candidates.size();
    position = candidates[selected];
    place_object(town, position);
    TTilePoint trigger = prototype->getTriggerLoc();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    zone->set_town_location(position);
    m_roadTargets.push_back(position);
    ++position.m_y;
    m_map.get_square(position)->set_should_be_passable(true);
#if defined(HOMM3_RMG_HOTFIX)
    // An additional town can supply the first town of an unaligned zone.
    // The faction tally and map header must use its resolved town type.
    if (zone->m_alignment == eTownNeutral)
        zone->m_alignment = alignment;
#endif
    return true;
}

// The guard value of a treasure or mine of a zone: the map's strength
// shifted by the zone's (average leaves it), at most the strongest; a zone
// without monsters has no guards.
//
// Evidence: Mac 0x2491b4 precedes mine placement and is called by group
// assembly. The map editor (/O1) keeps both calls to its copy 0x4a960a; with
// the result named the substituted body weighs 16 against the 15 a
// three-argument call allows. The game inlines it either way. Written as
// the /Od SoD 3.1 game has it (0x618ed0): the zone is not const (it calls
// the non-const get_definition()) and the map's strength is the left
// operand of the sum (lea [map + zone - 3]).
MAC_ADDRESS(0x2491b4, 0x60)
int type_random_map_generator::get_guard_value(type_map_zone* zone, int value)
{
    int strength = zone->get_definition()->m_monsterStrength;
    if (strength == RMG_ZONE_MONSTERS_NONE)
        return 0;
    strength = m_monsterStrength + strength - RMG_ZONE_MONSTERS_AVERAGE;
    if (strength > RMG_STRONGEST_GUARD_STRENGTH) strength = RMG_STRONGEST_GUARD_STRENGTH;
    if (strength < 0) strength = 0;
    return getRmgGuardValue(value, strength);
}

// Chooses where a mine goes in its zone, among the places it fits:
//
//   1. A starting mine stays near the main town: the squared distance of
//      its anchor from the town's entrance (shifted by the mine's trigger)
//      must be at least 4 * 4 and at most 200 * 200, and the nearest
//      places win; within 12 cells they all count as 12.
//   2. Its entrance must be at least spacing from every other object's.
//   3. The places with the most obstacle requests on the outline round the
//      mine (counting its rows and those above, at most 5) win: mines
//      nestle into the scenery.
//   4. Then the places furthest from other objects win.
//
// One of the winners is drawn at random.
//
// Evidence: Called by tryPlaceMine at 0x545aee. clear() restores all three
// candidate-reset boundaries; the town translation, an outline-point
// snapshot and a named unsigned selection recover their value lifetimes.
// Y-before-X distance locals and bounds-before-ranking initialization
// restore the arithmetic and zero store. Mac 0x2492ec..0x249308 copies the
// zone's level position into a temporary and keeps only its level for the
// scan cursor, which also reproduces the editor's retained self-copy of the
// cursor level before update_perimeter. The trigger reads go through
// TPoint's x()/y(); with that helper expansion the editor's third clear()
// stays a call. Mac 0x249274..0x249298 copies the zone bounds and then reads
// the zone's template index; reading it there, through get_definition(),
// gives the editor retail's ebx zero register. The starting-mine anchor
// copies the trigger before translating by it, as the town placers do: the
// editor then loads the trigger's x before its y (0x4a969d). Written as the
// /Od SoD 3.1 game has it (0x618f60): locals up front in that frame order,
// the properties through get_link(), the bounds through getBounds(), the
// outline cells through the position-plus-offset operator, one distance
// local for the squared distance and the cell's score, one index for the
// outline and the pick. Mac's outline loop (0x249438..0x249518) translates
// through operator+(type_3d_point, type_2d_vector) and looks the cell up by
// position. The three _Destroy calls fold to the retail artifact-vector
// ret-8 body.
VA(0x00545580, 0x401)
MAC_ADDRESS(0x249214, 0x46c)
VA_AT(h3maped, 0x004a9641, 0x2d0)
OD_ADDRESS(0x618f60, 0x4a4)
bool type_random_map_generator::place_mine(type_object* object,
    type_map_zone* zone, bool startingMine, int spacing)
{
    type_object_type_link* properties = object->get_link();
    TObjectType* prototype = properties->m_prototype;
    std::vector<type_3d_point> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    type_3d_point position;
    type_3d_point nearby;
    type_map_square* item;
    type_zone_def* templateZone = zone->get_definition();
    int zoneIndex = templateZone->m_zoneIndex;
    int bestObstacleFillCount = 0;
    int obstacleFillCount = 0;
    unsigned int index;
    int bestDistance = RMG_STARTING_MINE_MAXIMUM_SQUARED_DISTANCE;
    // Candidate anchors are compared with the town entrance translated by
    // the mine trigger.
    type_3d_point targetAnchor;
    int distance;
    if (startingMine) {
        TTilePoint trigger = prototype->getTriggerLoc();
        targetAnchor = zone->get_town_location();
        targetAnchor.m_x += trigger.x();
        targetAnchor.m_y += trigger.y();
    }
    bounds.m_minimumY += prototype->getHeight() - 1;
    bounds.m_minimumX += prototype->getWidth() - 1;
    position.m_z = zone->get_center().m_z;
    properties->update_perimeter();
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = get_terrain_ptr(position);
            if (item->get_zone_number() != zoneIndex)
                continue;
            if (!m_map.canPlaceObject(properties, position, zone))
                continue;
            if (startingMine) {
                distance = (position.m_x - targetAnchor.m_x) * (position.m_x - targetAnchor.m_x)
                    + (position.m_y - targetAnchor.m_y) * (position.m_y - targetAnchor.m_y);
                if (distance > bestDistance)
                    continue;
                if (distance < RMG_STARTING_MINE_MINIMUM_SQUARED_DISTANCE)
                    continue;
                if (distance < RMG_STARTING_MINE_NEAR_SQUARED_DISTANCE)
                    distance = RMG_STARTING_MINE_NEAR_SQUARED_DISTANCE;
                if (distance < bestDistance) {
                    bestDistance = distance;
                    bestObstacleFillCount = 0;
                    spacing = RMG_NO_SPACING;
                    candidates.clear();
                }
            }
            distance = item->get_distance_to_trigger();
            if (distance < spacing)
                continue;
            obstacleFillCount = 0;
            for (index = 0; index < properties->m_outline.size(); ++index) {
                nearby = position + properties->m_outline[index];
                if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width()
                    || nearby.m_y < 0 || nearby.m_y >= m_map.get_height())
                    continue;
                if (nearby.m_y > position.m_y)
                    continue;
                item = m_map.get_square(nearby);
                if (item->is_passable() && item->get_should_be_blocked())
                    ++obstacleFillCount;
            }
            // From five outline cells on, spacing breaks the tie.
            if (obstacleFillCount > 5)
                obstacleFillCount = 5;
            if (obstacleFillCount < bestObstacleFillCount)
                continue;
            if (obstacleFillCount > bestObstacleFillCount) {
                candidates.clear();
                bestObstacleFillCount = obstacleFillCount;
            }
            if (distance > spacing) {
                spacing = distance;
                candidates.clear();
            }
            candidates.push_back(position);
        }
    }
    if (candidates.size() == 0)
        return false;
    index = rand() % candidates.size();
    position = candidates[index];
    place_object(object, position);
    return true;
}

// Places one mine of a resource in a zone: a random mine prototype of that
// resource allowed on the zone's terrain (or any of the resource), placed
// by place_mine. The cell below its entrance becomes a path and gets a guard
// worth 1500 for wood and ore, 7000 for gold and 3500 for the rest, through
// the zone's strength. Up to three piles of the resource may lie in the row
// below the mine, each free cell taken with even odds:
//
//     # # #           # E the mine and its entrance
//     # E #           G its guard on the cell below
//   r r G r r         r cells that may get a pile of the resource
//
// Retail bug: the entrance and the pile row use the trigger and width of
// the last prototype the scan looked at, not of the mine drawn. That is a
// sulfur mine three cells wide, so below a wider mine the row ends one or
// two cells short on the left. The entrance lies in the same cell of every
// mine in the game's objects.txt. With others the guard and path can miss it.
//
// Evidence: Retail stores the scanned prototype at 0x5459f5/0x545a5d and
// reloads it at 0x545b7e/0x545ca9. Mac 0x2498f8..0x24993c selects the
// resource value, then calls the shared zone-strength helper. The path
// reservation is the set_should_be_passable(true) call; that source keeps
// retail's first single-element vector insertion, where duplicating the
// path stores expands count-insertion. Mac's retained vector::reserve call
// shows push_back in both scans. Mac 0x249a5c..0x249a74 reloads the mine
// position into the entrance's own slot for the pile row bounds, and scans
// the row with a separate position whose level comes from it
// (0x249b34..0x249b40). Every retail make_monster expansion (ground x2,
// monolith x2, gate x2, here) keeps get_square(type_3d_point) out of line;
// place_obstacle, openConnectionPath and the seer-hut placement also retain
// one.
VA(0x00545990, 0x466)
MAC_ADDRESS(0x249680, 0x5ac)
bool type_random_map_generator::tryPlaceMine(type_map_zone* zone,
    int resource, bool startingMine, int spacing)
{
    type_object_type_link* properties;
    std::vector<type_object_type_link*> candidates;
    TObjectType* prototype;
    TTerrainType terrain = zone->get_terrain();
    unsigned int index;
    for (index = 0; index < m_objectPrototypes[MINE].size(); ++index) {
        properties = m_objectPrototypes[MINE][index];
        prototype = properties->m_prototype;
        if (prototype->getExtra() != resource)
            continue;
        if (!prototype->getRecommendedTerrainMask()[terrain])
            continue;
        candidates.push_back(properties);
    }
    if (candidates.size() == 0) {
        for (index = 0; index < m_objectPrototypes[MINE].size(); ++index) {
            properties = m_objectPrototypes[MINE][index];
            prototype = properties->m_prototype;
            if (prototype->getExtra() != resource)
                continue;
            candidates.push_back(properties);
        }
    }
    if (candidates.size() == 0)
        return false;
    index = rand() % candidates.size();
    properties = candidates[index];
    type_flaggable* mine = new type_flaggable(properties);
    if (!place_mine(mine, zone, startingMine, spacing)) {
        delete mine;
        return false;
    }
    int value;
    switch (resource) {
    case WOOD: case ORE: value = 1500; break;
    case GOLD: value = 7000; break;
    default: value = 3500; break;
    }
    value = get_guard_value(zone, value);
    type_3d_point entrance = mine->get_location();
    TTilePoint trigger = prototype->getTriggerLoc();
    entrance.m_x -= trigger.x();
    // The step to the cell below the entrance: none across, one down.
    entrance.m_x += 0;
    entrance.m_y = entrance.m_y + 1 - trigger.y();
    m_map.get_square(entrance)->set_should_be_passable(true);
    if (value > 0)
        make_monster(value, entrance);
    TRmgZoneBounds bounds;
    int placed = 0;
    type_3d_point position;
    type_object_type_link* resourceProperties = selectObjectPrototype(terrain, RESOURCE, resource);
    if (!resourceProperties)
        return true;
    entrance = mine->get_location();
    bounds.m_minimumY = max(entrance.m_y + 1, 0);
    bounds.m_maximumY = min(entrance.m_y + 2, m_map.get_height());
    bounds.m_minimumX = max(entrance.m_x - prototype->getWidth(), 0);
    bounds.m_maximumX = min(entrance.m_x + 2, m_map.get_width());
    position.m_z = entrance.m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            if (placed > 2)
                break;
            if (rand() % 2)
                continue;
            if (!m_map.canPlaceObject(resourceProperties, position, zone))
                continue;
            ++placed;
            place_object(new type_resource_lump(resourceProperties), position);
        }
    }
    return true;
}

// Places a zone's mines by density, as place_towns places its towns: one
// spacing for all from RMG_TOWN_AND_MINE_DENSITY_AREA over the densities'
// total, and the resource with the lowest running tally next, starting from
// its fixed count, until every resource fails to place.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x619c30): the locals declared
// first in that frame order, each density read in place.
VA(0x00545E60, 0xFA)
MAC_ADDRESS(0x249c8c, 0x1c4)
void type_random_map_generator::place_extra_mines(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    int resource;
    int total = 0;
    int score[NUM_RESOURCES];
    int increment[NUM_RESOURCES];
    unsigned char exhausted[NUM_RESOURCES];
    int spacing;
    int product = 1;
    int selected;
    int best;
    for (resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (slot->m_mineDensities[resource] <= 0) {
            exhausted[resource] = 1;
        } else {
            exhausted[resource] = 0;
            total += slot->m_mineDensities[resource];
            product *= slot->m_mineDensities[resource];
        }
    }
    if (!total)
        return;
    spacing = sqrt(static_cast<double>(RMG_TOWN_AND_MINE_DENSITY_AREA / total));
    for (resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (slot->m_mineDensities[resource] > 0) {
            increment[resource] = product / slot->m_mineDensities[resource];
            score[resource] = slot->m_mineCounts[resource] * increment[resource];
        }
    }
    while (1) {
        selected = RMG_NO_CATEGORY;
        best = 0;
        for (resource = 0; resource < NUM_RESOURCES; ++resource) {
            if (!exhausted[resource] && (selected == RMG_NO_CATEGORY || score[resource] < best)) {
                selected = resource;
                best = score[resource];
            }
        }
        if (selected == RMG_NO_CATEGORY)
            break;
        score[selected] += increment[selected];
        if (!tryPlaceMine(zone, selected, false, spacing))
            exhausted[selected] = 1;
    }
}

// Places every zone's mines: the fixed count of each resource, the first
// wood mine and the first ore mine of a player zone with a town near that
// town, then the mines by density.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x619e60): the locals declared
// first in that frame order.
VA(0x00545F60, 0xD6)
MAC_ADDRESS(0x249e50, 0x110)
void type_random_map_generator::place_mines()
{
    int resource;
    int mine;
    unsigned int index;
    type_map_zone* zone;
    type_zone_def* slot;
    bool startingMine;
    for (index = 0; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        slot = zone->get_definition();
        for (resource = 0; resource <= GOLD; ++resource) {
            startingMine = false;
            if ((resource == WOOD || resource == ORE)
                && (slot->m_kind == RMG_TEMPLATE_HUMAN || slot->m_kind == RMG_TEMPLATE_COMPUTER)
                && zone->has_town())
                startingMine = true;
            for (mine = 0; mine < slot->m_mineCounts[resource]; ++mine) {
                if (!tryPlaceMine(zone, resource, startingMine, RMG_NO_SPACING))
                    break;
                startingMine = false;
            }
        }
        place_extra_mines(zone);
    }
    if (m_progress)
        m_progress->increment(3900);
}

// Draws a prototype of an object type and subtype for a terrain: an
// artifact or a treasure may lie on any land, anything else needs the
// terrain among its recommended ones. Null if there is none.
//
// Evidence: Retail 0x546040 filters the object-type vector by subtype,
// admitting slot categories 4/5 on non-water terrain and other categories
// through the ten-terrain recommended mask; rand()%size selects a property
// reference. The original spelling is unavailable. openConnectionPath calls
// it with terrain 0 (dirt), object type 9 (BORDER_GUARD) and the cell's
// guard colour at retail 0x540954. The const terrain query expands to
// native bitset::test (0x24a004). SoD 3.1 calls getRecommendedTerrainMask at
// 0x61a0ae and the const subscript at 0x61a0b5. The editor's /O1 budget would
// keep a further isRecommendedTerrain wrapper out of line. Naming the
// selected pointer is neutral and named random indices/counts are lower.
VA(0x00546040, 0x141)
MAC_ADDRESS(0x249f60, 0x194) // anchor-callee openConnectionPath; thiscall, ret 0x0c
type_object_type_link* type_random_map_generator::selectObjectPrototype(
    int terrain, int objectType, int subtype)
{
    unsigned int index;
    std::vector<type_object_type_link*> candidates;
    for (index = 0; index < m_objectPrototypes[objectType].size(); ++index) {
        type_object_type_link* properties = m_objectPrototypes[objectType][index];
        const TObjectType* prototype = properties->m_prototype;
        if (prototype->getExtra() != subtype)
            continue;
        if (prototype->getSlotCategory() == eCategoryArtifact
            || prototype->getSlotCategory() == eCategoryTreasure) {
            if (terrain == eTerrainWater)
                continue;
        } else if (!prototype->getRecommendedTerrainMask()[terrain]) {
            continue;
        }
        candidates.push_back(properties);
    }
    if (!candidates.size())
        return NULL;
    return candidates[rand() % candidates.size()];
}

// How many cells an object's footprint occupies: its impassable and
// entrance cells.
//
// Evidence: Mac 0x24a0f4 immediately precedes createTreasureObject, its only
// direct caller; the original helper spelling is unknown.
MAC_ADDRESS(0x24a0f4, 0x9c)
static int countRmgOccupiedCells(const TObjectType* prototype)
{
    int occupied = 0;
    for (unsigned int x = 0; x < prototype->getWidth(); ++x) {
        for (unsigned int y = 0; y < prototype->getHeight(); ++y) {
            if (!prototype->getBCellPassable(x, y) || prototype->getBCellTrigger(x, y))
                ++occupied;
        }
    }
    return occupied;
}

// Draws one treasure for a zone, worth minimum to maximum, and makes its
// object; its value goes into *value. A definition takes part when:
//
//   - it is not an object that blocks the way, unless this is the group's
//     first (primary) object;
//   - it needs no second placement, unless that is allowed;
//   - the map and the zone hold fewer of its type than their limits
//     (g_rmgMapCountLimits);
//   - its value here (get_value) is within the range, and a prototype of it
//     suits the zone's terrain (and, if a position is given, fits there);
//   - when compact, its value per occupied cell is at least three
//     quarters of bestValuePerCell (rounded down). A value whose three
//     quarters (rounded down) beat bestValuePerCell starts the list over.
//
// One is drawn with its weight (see type_treasure_def).
//
// Evidence: ret 0x28 shows the full argument list; the last three dwords
// are the optional position. Mac 0x24a350 calls the footprint counter, then
// compares a separate value-per-cell quotient. One definition variable
// serves the scan and the final choice: Mac 0x24a238 and 0x24a508 store both
// into the same stack slot, as both Windows images do at [ebp-0x10]. Retail
// +0x117..+0x128 loads the definition's subtype and type and the zone's
// terrain before pushing any selectObjectPrototype argument, and +0x1b..+0x2a
// forms the zone index through one register (eax, eax, ecx): the inline
// accessor results get_terrain, get_type, getSubtype and get_definition.
// Direct field reads push each argument as it is read. Written as the /Od
// SoD 3.1 game has it (0x61a1a0): it keeps the template zone in a local,
// declares every scan local up front, uses one index for both loops, counts
// the weight down in totalWeight, and reads both counts and the footprint
// through get_type, get_object_count and a local.
VA(0x00546190, 0x385)
MAC_ADDRESS(0x24a190, 0x3f4) // anchor-callee 0x546572/0x546663; thiscall, ret 0x28
type_object* type_random_map_generator::createTreasureObject(type_map_zone* zone,
    int minimum, int maximum, int* value, bool primary,
    bool allowLinkedPlacement, bool compact,
    type_3d_point position)
{
    type_zone_def* templateZone = zone->get_definition();
    int zoneIndex = templateZone->m_zoneIndex;
    unsigned int index;
    int totalWeight = 0;
    type_treasure_def* definition;
    type_object_type_link* candidate;
    std::vector<type_treasure_def*> candidates;
    std::vector<type_object_type_link*> properties;
    int objectValue;
    TAdventureObjectType objectType;
    int bestValuePerCell = 0;
    int occupied;
    int valuePerCell;
    for (index = 0; index < m_objectGenerators.size(); ++index) {
        definition = m_objectGenerators[index];
        objectType = definition->get_type();
        if (!primary && akAdvObjectTypeTraits[objectType].m_stopOnTrigger
            && !akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            continue;
        if (!allowLinkedPlacement && definition->is_linked())
            continue;
        if (m_objectCountByType[objectType] >= g_rmgMapCountLimits[objectType])
            continue;
        if (zone->get_object_count(objectType)
            >= g_rmgZoneCountLimits[objectType])
            continue;
        objectValue = definition->get_value(zone, *this);
        if (objectValue < 0 || objectValue < minimum || objectValue > maximum)
            continue;
        candidate = selectObjectPrototype(
            zone->get_terrain(), definition->get_type(), definition->getSubtype());
        if (!candidate)
            continue;
        if (position.m_x >= 0
            && m_map.isPlacementBlocked(candidate, position, zoneIndex, RMG_REJECT_OBSTACLE_ENTRANCES))
            continue;
        if (compact) {
            // 120 beats 100 but leaves the cutoff at 75, so 80 still
            // qualifies. At 140 the old best falls short of 105 and
            // the list starts over.
            //
            //    valuePerCell       100   120    80   140
            //    bestValuePerCell   100   100   100   140
            //    choices left         1     2     3     1
            occupied = countRmgOccupiedCells(candidate->m_prototype);
            valuePerCell = objectValue / occupied;
            if (valuePerCell < 3 * bestValuePerCell / 4)
                continue;
            if (bestValuePerCell < 3 * valuePerCell / 4) {
                totalWeight = 0;
                candidates.clear();
                properties.clear();
                bestValuePerCell = valuePerCell;
            }
        }
        totalWeight += definition->get_weight();
        candidates.push_back(definition);
        properties.push_back(candidate);
    }
    if (!candidates.size())
        return NULL;
    totalWeight = rand() % totalWeight;
    for (index = 0; index < candidates.size(); ++index) {
        totalWeight -= candidates[index]->get_weight();
        if (totalWeight < 0)
            break;
    }
    definition = candidates[index];
    *value = definition->get_value(zone, *this);
    return definition->create_object(properties[index], *this, zone);
}

// Fills a treasure group worth value. The first object, worth a quarter of
// value to value, goes in the middle of the scratch map; further objects,
// worth a quarter to five quarters of what is still missing, go next to the
// entrances there (place_treasure), until the total reaches value or what
// is missing is below RMG_TREASURE_MINIMUM_REMAINDER and half the total.
// Each object is tried RMG_TREASURE_ATTEMPTS times, and each fit too; an
// object that does not fit is dropped. Returns the total placed.
//
// Evidence: Mac 0x24a5bc..0x24a5e4 stores the unspecified (-1, -1, -1)
// position at the top of every creation attempt, in a slot apart from the
// centered position (0x60), and 0x24a768 clears the selection after every
// failed fit, before the attempt count is tested; bounds are updated once
// after all attempts. One object pointer serves both phases (Mac keeps it
// in r31 throughout; attempts in r29 and the total in r30), and the
// centered anchor is a type_2d_point (no level store). Written as the /Od
// SoD 3.1 game has it (0x61a740): every attempt passes a constructed
// type_3d_point(-1, -1, -1) temporary, the anchor is declared once the first
// object exists, and the map size comes from its accessors.
VA(0x00546520, 0x1B6)
MAC_ADDRESS(0x24a584, 0x22c) // anchor-callee 0x54678a; thiscall, ret 0x10
VA_AT(h3maped, 0x004aa1db, 0x179)
int type_random_map_generator::fillTreasureGroup(type_map_zone* zone,
    type_treasure_block* group, bool compact, int value)
{
    type_object* object;
    int remainder;
    int objectValue = 0;
    int total = 0;
    int attempts;
    int creationAttempts;
    for (attempts = 0; attempts < RMG_TREASURE_ATTEMPTS; ++attempts) {
        object = createTreasureObject(zone, value / 4, value, &objectValue,
            true, true, compact,
            type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
        if (object)
            break;
    }
    if (!object)
        return 0;
    type_2d_point position;
    TObjectType* prototype = object->get_link()->m_prototype;
    position.m_x = (group->m_map.get_width() + prototype->getWidth()) / 2;
    position.m_y = (group->m_map.get_height() + prototype->getHeight()) / 2;
    group->place_object(object, position);
    total += objectValue;
    while (total < value) {
        remainder = value - total;
        if (remainder < RMG_TREASURE_MINIMUM_REMAINDER && remainder < total / 2)
            break;
        // Retail bug: objects count against the limits only once the
        // finished group is on the map. A group can hold two of a kind
        // allowed once per zone, such as two magic springs, and the last
        // group can go past the map's limit.
        for (attempts = 0; attempts < RMG_TREASURE_ATTEMPTS; ++attempts) {
            for (creationAttempts = 0; creationAttempts < RMG_TREASURE_ATTEMPTS;
                 ++creationAttempts) {
                object = createTreasureObject(zone, remainder / 4, 5 * remainder / 4,
                    &objectValue, false, true, compact,
                    type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
                if (object)
                    break;
            }
            if (!object)
                break;
            if (group->place_treasure(object))
                break;
            object->destroy();
            delete object;
            object = NULL;
        }
        if (!object)
            break;
        total += objectValue;
    }
    group->update_extents();
    return total;
}

// Builds one treasure group of a zone: a value drawn from minimum up to
// maximum, the group filled to it, and a guard for the total by the zone's
// strength put in front (place_monster). If the guard finds no place the
// group is given up. On success the group's outline is marked.
//
// Evidence: The retained Mac calls identify clear, zone guard scaling and
// failed-fit destroy as shared operations. Written as the /Od SoD 3.1 game
// has it (0x61aa30): one value slot holds the drawn target and then the
// filled total; the draw is an if/else.
VA(0x005466E0, 0x253)
MAC_ADDRESS(0x24a7b0, 0x110) // anchor-callee 0x547594/0x54768c; thiscall, ret 0x14
bool type_random_map_generator::assembleTreasureGroup(type_map_zone* zone,
    type_treasure_block* group, bool compact, int minimum, int maximum)
{
    group->clear();
    int value;
    if (maximum <= minimum)
        value = maximum;
    else
        value = rand() % (maximum - minimum) + minimum;
    value = fillTreasureGroup(zone, group, compact, value);
    if (!value)
        return false;
    int guardValue = get_guard_value(zone, value);
    if (guardValue > 0) {
        type_object* guard = make_monster(guardValue, zone);
        if (guard && !group->place_monster(guard)) {
            group->destroy();
            delete guard;
            return false;
        }
    }
    group->update_perimeter();
    group->mark_perimeter();
    return true;
}

VA_COMPGEN(0x00404200, 0x209, VECTOR_INSERT, Int)

// Evidence: The second overload returns an iterator (int*) rather than void.
VA_COMPGEN(0x00422F50, 0x1B1, VECTOR_INSERT_SINGLE, Int)

VA_COMPGEN(0x004347A0, 0x32E, VECTOR_INSERT, type_3d_point)

VA_COMPGEN(0x0054C3F0, 0x21C, VECTOR_INSERT_SINGLE, type_3d_point)

VA_COMPGEN(0x0054DD60, 0x15, STD_CONSTRUCT, type_3d_point)

VA_COMPGEN(0x0054C730, 0x1DD, VECTOR_INSERT_SINGLE, type_obstacle_weight)

VA_COMPGEN(0x0054C940, 0x23, VECTOR_DESTROY, type_obstacle_weight)

VA_COMPGEN(0x0054D8B0, 0x38, VECTOR_UCOPY, type_obstacle_weight)

VA_COMPGEN(0x0054D8F0, 0x29, VECTOR_UFILL, type_obstacle_weight)

VA_COMPGEN(0x0054DD80, 0x104, STD_CONSTRUCT, type_obstacle_weight)

// Evidence: The retained insertion calls these value-assignment loops. Both
// traverse 0x4c-byte rules with the two owned vectors at +0x2c and +0x3c.
VA_COMPGEN(0x0054DA20, 0x19F, STD_FILL, type_obstacle_weight)

VA_COMPGEN(0x0054DBC0, 0x1A0, STD_COPY_BACKWARD, type_obstacle_weight)

VA_COMPGEN(0x0054C970, 0x22F, VECTOR_INSERT_SINGLE, type_zone_connection)

VA_COMPGEN(0x005157D0, 0x1B, CLASS_CTOR, vector)

VA_COMPGEN(0x00536BA0, 0x18, DEFAULT_CTOR_CLOSURE, vector)

VA_COMPGEN(0x00536B60, 0x3D, IMPLICIT_DTOR, type_obstacle_weight)
MAC_COMPGEN_ADDRESS(0x235010, 0x84, IMPLICIT_DTOR, type_obstacle_weight)

// Evidence: The generator-base constructor's exception cleanup naturally
// retains the value-vector destructor. Its 0x4c-stride loop and calls to
// type_obstacle_weight::~type_obstacle_weight distinguish it from
// the separate pointer-vector destructor emitted by the rule loader.
VA_COMPGEN(0x0054C170, 0x38, VECTOR_DTOR, type_obstacle_weight)

VA_COMPGEN(0x0054C1B0, 0x23, VECTOR_SIZE, type_zone_connection)

VA_COMPGEN(0x0054CD70, 0x3D, VECTOR_ERASE, type_2d_point)

// Evidence: The neighbouring 12-byte position worklist retains the same
// single-element erase specialization with type_3d_point's three-dword copy
// loop.
VA_COMPGEN(0x0054C610, 0x53, VECTOR_ERASE, type_3d_point)

// Evidence: The reader's two resize shrink arms retain this int-vector erase.
// All 51 raw bytes agree; no calls or data relocations remain unresolved.
VA_COMPGEN(0x0054CDB0, 0x33, VECTOR_ERASE, Int)

VA_COMPGEN(0x0054CDF0, 0x1D3, VECTOR_INSERT, bool)

VA_COMPGEN(0x0054CFD0, 0x2F, VECTOR_ERASE, bool)

// Evidence: filterZonePositions erases 12-byte positions through this forward copy;
// the retained body copies three dwords and returns the end pointer.
VA_COMPGEN(0x0054D9E0, 0x39, STD_COPY, type_3d_point)

// Evidence: The int-copy overloads shared with mapcell's BlackBoxData paths.
// They expand there but remain naturally emitted by this TU's int vectors.
// Retail place_object (0x5402a0) calls the mutable form from its costs worklist;
// BlackBoxData assignment and the RMG helper cluster call the const form.
// Each native overload matches all 37 admitted bytes without relocations.
// Keep their distinct retained RVAs even though their machine code agrees.
VA_COMPGEN(0x005093c0, 0x25, STD_COPY, Int)

// Evidence: bitset<129>::set: the RMG's disabled-artifact copy emits it out of line
// and retail keeps it in the RMG's span (customcampaign expands its sets).
VA_COMPGEN(0x0054ded0, 0x63, BITSET_SET, Bitset129)

VA_COMPGEN(0x0054df40, 0x25, STD_COPY, const_int)

// Puts a treasure group on the map with its scratch map's origin at
// position: every object moves to its local place plus position, on the
// zone's level, and the ground the group withholds from paths (open cells
// of the scratch map that are not reserved, round its guard requests) is
// withheld on the map too, with its obstacle requests; water and the map's
// entrances and impassable cells are left alone. The scratch map keeps the
// map's earlier marks in exchange. Last, every object finishes its own
// placement (a seer hut's quest, a tent's border guard; see finalize).
//
//     scratch map            map
//     O . . . . .            . . . . . . . .
//     . . x # x .    --->    . . O . . . . .     O the scratch map's origin
//     . . x E x .            . . . . x # x .     lands on position; x the
//     . . . . . .            . . . . x E x .     withheld ground
//
// Evidence: Mac 0x24ab68..0x24abc4 expands two byte-valued land predicates.
// Mac 0x24aa6c..0x24aacc copies the full position and local point before
// translation. Both copy-backs store the saved byte (Mac 0x24ac28, retail
// +0x225). Written as the /Od SoD 3.1 game has it (0x61ab70, byte-equal at
// /Od): the locals up front in its frame order, one index and one object
// pointer for both object loops, the placed position written out (object
// position plus the offset, the offset's level) into a named position that
// the cell loop reuses for position + point, the extents through
// get_width() and get_height().
VA(0x005469B0, 0x2B4)
MAC_ADDRESS(0x24a8c0, 0x44c) // anchor-callee 0x547330; thiscall, ret 0x10
VA_AT(h3maped, 0x004aa3e9, 0x21a)
OD_ADDRESS(0x61ab70, 0x2ea)
void type_random_map_generator::commitTreasureGroup(type_treasure_block* group,
    type_3d_point position)
{
    unsigned int index;
    type_object* object;
    type_3d_point placedPosition;
    type_map_square* source;
    type_map_square* destination;

    group->m_position = position;
    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        placedPosition = object->get_location();
        placedPosition.m_x += position.m_x;
        placedPosition.m_y += position.m_y;
        placedPosition.m_z = position.m_z;
        place_object(object, placedPosition);
    }

    type_2d_vector point;
    TRmgZoneBounds bounds;
    bool obstacleFill;
    bool pathClearance;
    bounds.m_minimumX = max(0, -position.m_x);
    bounds.m_minimumY = max(0, -position.m_y);
    bounds.m_maximumX = min(group->m_map.get_width(), m_map.get_width() - position.m_x);
    bounds.m_maximumY = min(group->m_map.get_height(), m_map.get_height() - position.m_y);
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            placedPosition = position + point;
            destination = m_map.get_square(placedPosition);
            obstacleFill = destination->get_should_be_blocked();
            pathClearance = destination->get_should_be_passable();
            source = group->m_map.get_square(point.m_x, point.m_y);
            if (destination->get_terrain() != eTerrainWater
                && !source->get_should_be_passable() && source->is_passable()
                && !source->is_trigger()
                && destination->is_passable() && !destination->is_trigger()) {
                destination->set_should_be_passable(false);
                if (source->get_should_be_blocked())
                    destination->set_should_be_blocked(true);
            }
            // Copy the destination's earlier marks back to the group map.
            source->set_should_be_blocked(obstacleFill);
            source->set_should_be_passable(pathClearance);
        }
    }
    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        object->finalize();
    }
}

// Whether a treasure group fits with its scratch map's origin at position
// in a zone:
//
//   - every object's footprint is free there (isPlacementBlocked, an
//     entrance not on an obstacle request);
//   - a guard stands at least one cell inside the map and no monster's
//     entrance touches it;
//   - the group's last object (the guard, if any) can be approached: one of
//     the cells it is entered from is an outline cell of the scratch map,
//     open and reserved, and on the map open, reserved ground of the zone's
//     kind;
//   - the ground round the group stays in one piece (hasConnectedOutline on
//     reserved paths; the outline may touch entrances only if every object
//     is a pickup and there is no guard);
//   - none of the ground the group withholds from paths covers an entrance.
//
// Evidence: Mac 0x24b0c8/0x24b1cc preserves two land-predicate results;
// native 0x24ae00..0x24ae58 translates the copied position by the guard
// offset. Written as the /Od SoD 3.1 game has it (0x61af20, byte-equal at
// /Od): the locals in its frame order (the bounds copy and the scan vector
// up front, the scan position after the object loop, the trigger cell and
// the direction range after the guard block), each object's placed position
// written out, one object pointer reused for the last object, one source and
// one destination cell pointer, the water and walkable tests as separate
// continues, the outline's entrance policy passed as the expression
// itself.
VA(0x00546C70, 0x452)
MAC_ADDRESS(0x24ad0c, 0x6cc) // anchor-callee 0x54721c; thiscall, ret 0x14
VA_AT(h3maped, 0x004aa603, 0x3b4)
OD_ADDRESS(0x61af20, 0x617)
bool type_random_map_generator::canPlaceTreasureGroup(type_treasure_block* group,
    type_3d_point position, type_map_zone* zone)
{
    unsigned int index;
    type_object* object;
    type_3d_point workingPosition;
    TRmgZoneBounds bounds = group->m_bounds;
    type_map_square* source;
    type_map_square* destination;
    type_2d_vector point;
    int zoneIndex = zone->get_definition()->m_zoneIndex;

    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        workingPosition = object->get_location();
        workingPosition.m_x += position.m_x;
        workingPosition.m_y += position.m_y;
        workingPosition.m_z = position.m_z;
        if (m_map.isPlacementBlocked(object->get_link(), workingPosition, zoneIndex,
                RMG_REJECT_OBSTACLE_ENTRANCES))
            return false;
    }

    type_3d_point scanPosition;
    if (group->m_hasGuard) {
        workingPosition = position + group->m_guardPosition;
        if (workingPosition.m_x < 1 || workingPosition.m_x + 1 >= m_map.get_width()
            || workingPosition.m_y < 1 || workingPosition.m_y + 1 >= m_map.get_height())
            return false;
        scanPosition.m_z = workingPosition.m_z;
        for (scanPosition.m_x = workingPosition.m_x - 1; scanPosition.m_x <= workingPosition.m_x + 1; ++scanPosition.m_x) {
            for (scanPosition.m_y = workingPosition.m_y - 1; scanPosition.m_y <= workingPosition.m_y + 1; ++scanPosition.m_y) {
                destination = m_map.get_square(scanPosition);
                if (!destination->is_trigger())
                    continue;
                if (destination->get_object(0)->get_link()->m_prototype->getType() == MONSTER)
                    return false;
            }
        }
    }

    TTilePoint triggerCell;
    TObjectType* prototype;
    int objectType;
    int direction;
    int firstDirection = RMG_DIRECTION_EAST;
    int lastDirection = RMG_DIRECTION_COUNT;
    bool waterZone = zone->get_terrain() == eTerrainWater;
    object = group->m_objects.back();
    prototype = object->get_link()->m_prototype;
    objectType = prototype->getType();
    triggerCell = prototype->getTriggerLoc();
    workingPosition = object->get_location();
    workingPosition.m_x -= triggerCell.x();
    workingPosition.m_y -= triggerCell.y();
    workingPosition.m_z = position.m_z;
    if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection) {
        firstDirection = RMG_DIRECTION_SOUTH_EAST;
        lastDirection = RMG_DIRECTION_SOUTH_WEST + 1;
    }
    for (direction = firstDirection; direction < lastDirection; ++direction) {
        scanPosition = workingPosition + g_rmgDirections[direction];
        source = group->m_map.get_square(scanPosition.m_x, scanPosition.m_y);
        if (!source->get_should_be_passable() || !source->is_passable() || source->is_trigger()
            || !source->is_perimeter())
            continue;
        scanPosition.m_x += position.m_x;
        scanPosition.m_y += position.m_y;
        if (scanPosition.m_x < 0 || scanPosition.m_x >= m_map.get_width()
            || scanPosition.m_y < 0 || scanPosition.m_y >= m_map.get_height())
            continue;
        destination = m_map.get_square(scanPosition);
        if ((destination->get_terrain() == eTerrainWater) != waterZone)
            continue;
        if (destination->is_passable() && !destination->is_trigger()
            && destination->get_should_be_passable())
            break;
    }
    if (direction == lastDirection)
        return false;
    if (!m_map.hasConnectedOutline(group->m_outline, position,
            group->objectsAllowEntrances() && !group->m_hasGuard, zone,
            RMG_REQUIRE_PATH_CLEARANCE))
        return false;

    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            source = group->m_map.get_square(point.m_x, point.m_y);
            if (source->get_should_be_passable())
                continue;
            workingPosition = position + point;
            if (workingPosition.m_x >= m_map.get_width() || workingPosition.m_y >= m_map.get_height())
                continue;
            destination = m_map.get_square(workingPosition);
            if (destination->is_trigger())
                return false;
        }
    }
    return true;
}

// Places a treasure group in its zone: at an offset that keeps the group's
// extent inside the zone's bounds, where the cell under the group's centre
// is in the zone and at least spacing from every other object, and the
// group fits (canPlaceTreasureGroup). The offsets furthest from other
// objects win; one is drawn at random and the group committed.
//
// A candidate position is where the group map's origin O lands, so group
// cell g goes to position + g. Its occupied bounds (#) must fit the zone
// bounds, and the object distance under their centre c must reach the
// spacing. North is up:
//   O . . . . .
//   . . # # # .
//   . . # c # .
//   . . # # # .
//
// Evidence: Mac 0x24b488..0x24b500 adjusts the maximum X/Y bounds by
// (extent - 1), then the minimum X/Y, forms the centre as maximum + minimum
// halves, and only then starts the scan at the minimum Y. Mac adjusts
// minimum X (0xa0) before minimum Y (0xa4); Y-first lowers the editor.
// Native 0x24b514..0x24b590 copies a 3D position and the center point, then
// queries the translated position. Retail +0x20..+0x28 forms the zone index
// through one register, the get_definition() result. After rand() it keeps
// the count from the empty test but reloads the candidate base (+0x22f): a
// named unsigned selection, as in the town placers. The translated centre is
// a named position, which gives the lookup retail's height-times-level
// operand order (+0xf7). Written as the /Od SoD 3.1 game has it (0x61b6f0,
// byte-equal at /Od /ZI but for the centre's type, a type_2d_vector there):
// locals up front in that frame order (the template zone and the centre
// position named), the zone bounds through getBounds(), the cell through
// its accessors and three separate continue tests.
VA(0x005470D0, 0x286)
MAC_ADDRESS(0x24b3d8, 0x310) // anchor-callee 0x5475b2/0x5476aa; thiscall, ret 0xc
VA_AT(h3maped, 0x004aa9b7, 0x1c7)
OD_ADDRESS(0x61b6f0, 0x2d6)
bool type_random_map_generator::place_block(type_treasure_block& group,
    type_map_zone* zone, int spacing)
{
    type_zone_def* templateZone = zone->get_definition();
    int zoneIndex = templateZone->m_zoneIndex;
    std::vector<type_3d_point> candidates;
    unsigned int selected;
    TRmgZoneBounds bounds = zone->getBounds();
    TRmgZoneBounds groupBounds = group.m_bounds;
    type_2d_vector center;
    type_3d_point position;
    type_3d_point centerPosition;
    type_map_square* item;
    position.m_z = zone->get_center().m_z;
    bounds.m_maximumX -= groupBounds.m_maximumX - 1;
    bounds.m_maximumY -= groupBounds.m_maximumY - 1;
    bounds.m_minimumX -= groupBounds.m_minimumX;
    bounds.m_minimumY -= groupBounds.m_minimumY;
    center.m_x = (groupBounds.m_maximumX + groupBounds.m_minimumX) / 2;
    center.m_y = (groupBounds.m_maximumY + groupBounds.m_minimumY) / 2;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            centerPosition = position + center;
            item = m_map.get_square(centerPosition);
            if (item->get_zone_number() != zoneIndex)
                continue;
            if (item->get_distance_to_trigger() < spacing)
                continue;
            if (!canPlaceTreasureGroup(&group, position, zone))
                continue;
            if (item->get_distance_to_trigger() > spacing) {
                spacing = item->get_distance_to_trigger();
                candidates.clear();
            }
            candidates.push_back(position);
        }
    }
    if (candidates.size() == 0)
        return false;
    selected = rand() % candidates.size();
    position = candidates[selected];
    commitTreasureGroup(&group, position);
    return true;
}

// Places a zone's treasure groups. Each of the zone's three value bands
// with a density and a maximum of at least RMG_TREASURE_MINIMUM_VALUE takes
// part; the spacing is the side of a square of RMG_LAND_TREASURE_DENSITY_AREA
// (RMG_WATER_TREASURE_DENSITY_AREA in a water zone) over the densities'
// total, and the bands take turns by density as place_towns' categories do.
// A turn tries RMG_TREASURE_ATTEMPTS groups of the band, then as many
// compact ones (dense treasures, see createTreasureObject); a band whose
// every try fails is done.
//
// Evidence: SoD 0x61bb03 and 0x61bc47 test the two band limits directly.
// The band loops and both placement retries share the index at
// [ebp-0xa0]. get_terrain at 0x61bb9c selects the spacing formula. Mac
// 0x24b844 clears the counts with memset.
VA(0x00547360, 0x460)
MAC_ADDRESS(0x24b6e8, 0x358)
VA_AT(h3maped, 0x004aab7e, 0x210)
OD_ADDRESS(0x61ba80, 0x454)
void type_random_map_generator::place_treasures(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    type_treasure_block group;
    int density = 0;
    int count[RMG_TREASURE_BAND_COUNT];
    int step[RMG_TREASURE_BAND_COUNT];
    unsigned char finished[RMG_TREASURE_BAND_COUNT];
    int spacing;
    int index;
    int product = 1;
    for (index = 0; index < RMG_TREASURE_BAND_COUNT; ++index) {
        if (slot->m_treasure[index].m_maximum < RMG_TREASURE_MINIMUM_VALUE
            || slot->m_treasure[index].m_density <= 0) {
            finished[index] = 1;
        } else {
            finished[index] = 0;
            density += slot->m_treasure[index].m_density;
            product *= slot->m_treasure[index].m_density;
        }
    }
    if (density == 0)
        return;
    if (zone->get_terrain() == eTerrainWater)
        spacing = static_cast<int>(sqrt(static_cast<double>(RMG_WATER_TREASURE_DENSITY_AREA / density)));
    else
        spacing = static_cast<int>(sqrt(static_cast<double>(RMG_LAND_TREASURE_DENSITY_AREA / density)));
    memset(count, 0, sizeof(count));
    for (index = 0; index < RMG_TREASURE_BAND_COUNT; ++index) {
        if (slot->m_treasure[index].m_maximum >= RMG_TREASURE_MINIMUM_VALUE
            && slot->m_treasure[index].m_density > 0)
            step[index] = product / slot->m_treasure[index].m_density;
    }
    while (true) {
        int selected = RMG_NO_CATEGORY;
        int minimumCount = 0;
        for (index = 0; index < RMG_TREASURE_BAND_COUNT; ++index) {
            if (!finished[index] && (selected == RMG_NO_CATEGORY || count[index] < minimumCount)) {
                selected = index;
                minimumCount = count[index];
            }
        }
        if (selected == RMG_NO_CATEGORY)
            break;
        count[selected] += step[selected];
        for (index = 0; index < RMG_TREASURE_ATTEMPTS; ++index) {
            if (assembleTreasureGroup(zone, &group, false, slot->m_treasure[selected].m_minimum,
                    slot->m_treasure[selected].m_maximum)) {
                if (place_block(group, zone, spacing))
                    break;
                group.destroy();
            }
        }
        if (index < RMG_TREASURE_ATTEMPTS)
            continue;
        for (index = 0; index < RMG_TREASURE_ATTEMPTS; ++index) {
            if (assembleTreasureGroup(zone, &group, true, slot->m_treasure[selected].m_minimum,
                    slot->m_treasure[selected].m_maximum)) {
                if (place_block(group, zone, spacing))
                    break;
                group.destroy();
            }
        }
        if (index == RMG_TREASURE_ATTEMPTS)
            finished[selected] = 1;
    }
}

VA_COMPGEN(0x005477C0, 0xB3, IMPLICIT_DTOR, type_treasure_block)
MAC_COMPGEN_ADDRESS(0x24ba40, 0x90, IMPLICIT_DTOR, type_treasure_block)

// Tallies the zones holding a main town, overall and by town type, for the
// creature treasures' values.
//
// Evidence: Mac 0x24bad0 and h3maped 0x4aadd2 retain this body out of line
// (bzero/memset, then the count loop) as the one call between place_mines
// and buildZoneConnectionPaths in make_map; the game expands it there.
MAC_ADDRESS(0x24bad0, 0x98)
VA_AT(h3maped, 0x004aadd2, 0x5d)
void type_random_map_generator::count_castles()
{
    memset(m_primaryTownZoneCountsByAlignment, 0, sizeof(m_primaryTownZoneCountsByAlignment));
    m_primaryTownZoneCount = 0;
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        type_map_zone* zone = m_zones[index];
        if (zone->has_town()) {
            ++m_primaryTownZoneCountsByAlignment[zone->get_town()];
            ++m_primaryTownZoneCount;
        }
    }
}

// Forgets every cell's movement cost and predecessor before a road or
// river search.
//
// Evidence: The river and road callers share the invalid-predecessor
// constructor, get_square(0, 0) and the whole-map cost reset; retail
// expands both in createRoads but retains them at createRiverToJoin
// +0x2f/+0x3d. Written as the /Od SoD 3.1 game has it (0x61c160,
// byte-equal at /Od): the count declared first, the product of the three
// map accessors (Mac 0x24bb78..0x24bb8c multiplies width by height, then by
// the level count) and each cell reset through
// set_distance_to_center(32000, position).
MAC_ADDRESS(0x24bb68, 0x78)
void type_random_map_generator::resetMovementCosts()
{
    int mapItemCount;
    type_3d_point resetPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION);
    type_map_square* mapItem = m_map.get_square(0, 0);
    mapItemCount = m_map.get_width() * m_map.get_height() * m_map.get_levels();
    while (mapItemCount--) {
        mapItem->set_distance_to_center(RMG_UNREACHED_COST, resetPosition);
        ++mapItem;
    }
}

// Measures the road cost of every cell from one road target, a Dijkstra
// search over land. A step along an existing road costs
// RMG_ROAD_ALONG_ROAD_COST, any other RMG_ROAD_OFF_ROAD_COST, and three
// times that diagonally:
//
//      60 20 60        the step costs off road; from road onto road
//      20  . 20        they are 6 and 2
//      60 20 60
//
// Water and impassable cells are not entered, an entrance that blocks the
// way neither; an entrance approached from below is entered and left only
// below and beside it (as in floodConnectionCosts). A monolith leads to
// every monolith of its kind and subtype for RMG_ROAD_MONOLITH_COST, a
// subterranean gate to the cell on the other level for RMG_ROAD_GATE_COST.
// Each cell keeps its cost and the cell it was reached from.
//
// Evidence: createRoads (0x548290) runs this flood for each source. Written
// as the /Od SoD 3.1 game has it (0x61c230, byte-equal at /Od): every local
// at function scope in its frame order except the two entrance blocks' type
// and traits; one cell pointer for the current cell, the monolith
// destinations and the neighbours; the monolith tests as nested ifs reading
// the table entry each time; the water and passability tests as separate
// continues; the off-road cost first; the diagonal factor as `stepCost +=
// stepCost * 2` (lea, where `*= 3` is an imul). Retail's last insertion
// expands its count insert: with the cost words as bitfields of the cell
// set_distance_to_center costs 39, a free site, and the plain body (1106)
// fits.
VA(0x00547880, 0x7B1)
MAC_ADDRESS(0x24bbe0, 0x7e4)  // roadTargets caller + monolith vectors; retail-only
OD_ADDRESS(0x61c230, 0x73a)
void type_random_map_generator::mark_road_distances(type_3d_point position)
{
    std::vector<type_3d_point> openPositions;
    std::vector<int> openCosts;
    int positionCost;
    int nextCost;
    int stepCost;
    type_map_square* mapItem;
    type_3d_point nextPosition;
    int direction;
    bool currentHasRoad;
    unsigned int i;
    type_object* object;
    int subtype;

    openPositions.push_back(position);
    openCosts.push_back(0);
    mapItem = m_map.get_square(position);
    mapItem->set_distance_to_center(0, type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();
        mapItem = m_map.get_square(position);
        positionCost = mapItem->get_distance_to_center();
        currentHasRoad = mapItem->get_road_type() != eRoadNone;
        direction = RMG_DIRECTION_COUNT;
        if (mapItem->is_trigger()) {
            TAdventureObjectType objectType = mapItem->get_trigger_type();
            const TAdvObjectTypeTraits& traits = akAdvObjectTypeTraits[objectType];
            if (!traits.m_approachFromAnyDirection && !traits.m_clearedOnVisit)
                direction = RMG_FIRST_NORTHERN_DIRECTION;
            switch (objectType) {
            case LITH_ONEWAY_ENTRANCE:
            case LITH_ONEWAY_EXIT:
                // Retail bug: the ways in and out of one colour are treated
                // alike. A road can lead to a way out, which no hero can
                // enter, as if it went on from there.
                object = mapItem->get_object(0);
                subtype = object->get_link()->m_prototype->getExtra();
                for (i = 0; i < m_monolithsOneWay.size(); ++i) {
                    if (m_monolithsOneWay[i]->get_link()->m_prototype->getExtra() == subtype) {
                        nextPosition = m_monolithsOneWay[i]->get_location();
                        nextCost = positionCost + RMG_ROAD_MONOLITH_COST;
                        mapItem = m_map.get_square(nextPosition);
                        if (mapItem->get_distance_to_center() > nextCost) {
                            mapItem->set_distance_to_center(nextCost, position);
                            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
                        }
                    }
                }
                break;
            case LITH_TWOWAY:
                object = mapItem->get_object(0);
                subtype = object->get_link()->m_prototype->getExtra();
                for (i = 0; i < m_monolithsTwoWay.size(); ++i) {
                    if (m_monolithsTwoWay[i]->get_link()->m_prototype->getExtra() == subtype) {
                        // Retail bug: this is the bottom right cell. Four
                        // of the eight two-way kinds have their entrance
                        // one cell to the left of it.
                        //
                        // Evidence: the trigger masks of subtypes 4 to 7 in
                        // objects.txt.
                        nextPosition = m_monolithsTwoWay[i]->get_location();
                        nextCost = positionCost + RMG_ROAD_MONOLITH_COST;
                        mapItem = m_map.get_square(nextPosition);
                        if (mapItem->get_distance_to_center() > nextCost) {
                            mapItem->set_distance_to_center(nextCost, position);
                            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
                        }
                    }
                }
                break;
            case UNDERGROUND_GATE:
                nextPosition = position;
                nextPosition.m_z = 1 - position.m_z;
                mapItem = m_map.get_square(nextPosition);
                nextCost = positionCost + RMG_ROAD_GATE_COST;
                if (nextCost < mapItem->get_distance_to_center()) {
                    mapItem->set_distance_to_center(nextCost, position);
                    insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
                }
                break;
            }
        }
        while (direction--) {
            nextPosition = position + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;
            mapItem = m_map.get_square(nextPosition);
            if (mapItem->get_terrain() == eTerrainWater)
                continue;
            if (!mapItem->is_passable())
                continue;
            if (mapItem->is_trigger()) {
                TAdventureObjectType objectType = mapItem->get_trigger_type();
                const TAdvObjectTypeTraits& traits = akAdvObjectTypeTraits[objectType];
                if (traits.m_stopOnTrigger && !traits.m_clearedOnVisit)
                    continue;
                if (!traits.m_approachFromAnyDirection && !traits.m_clearedOnVisit
                    && direction > RMG_DIRECTION_EAST && direction < RMG_DIRECTION_WEST)
                    continue;
            }
            if (!currentHasRoad || mapItem->get_road_type() == eRoadNone)
                stepCost = RMG_ROAD_OFF_ROAD_COST;
            else
                stepCost = RMG_ROAD_ALONG_ROAD_COST;
            if (direction & 1)
                stepCost += stepCost * 2;
            nextCost = positionCost + stepCost;
            if (nextCost >= mapItem->get_distance_to_center())
                continue;
            mapItem->set_distance_to_center(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
        }
    }
}

// Draws a road from a target back along the predecessors of the last
// mark_road_distances to its source. Cells that already have this road are
// passed over; each straight run of new road is one stroke of the road
// painter, and a diagonal step or a gate to the other level starts a new
// one. Returns whether any road was drawn.
//
//     T . . . . . . .        T the target, S the search's source
//     = = = = . . . .        = the road drawn back along the
//     . . . . = = = .          predecessors: three strokes here,
//     . . . . . . . = S        each diagonal step starts the next
//
// Evidence: createRoads passes a position by value followed by the road
// kind (0x5483ed..0x548408). The stack adapter at 0x548120 is the natural
// construction site for its concrete vtable and deleting wrapper; both
// cleanup exits restore 0x640a20. The map editor's /O1 copy (exact) shows
// the source shape: the existing-road walk tests its looked-up cell at the
// top of a while (1) loop, which VC6 does not rotate, and the run test
// compares previous against position. SoD 0x61cb40 reads movement costs and
// previous tiles through the item accessors. Both TTilePoints take the
// coordinates directly.
VA(0x00548040, 0x244)
MAC_ADDRESS(0x24c3c4, 0x2bc) // anchor-callee 0x548408 + adapter/painter vtables; retail-only
OD_ADDRESS(0x61cb40, 0x2e3)
bool type_random_map_generator::make_road(type_3d_point position, TRoadType roadType)
{
    type_map_square* item;
    type_3d_point previous;
    bool painted = false;
    while (1) {
        int level = position.m_z;
        type_random_map levelMap(m_map.get_square(0, 0, level),
            m_map.get_width(), m_map.get_height());
        previous = position;
        while (1) {
            item = m_map.get_square(position);
            if (item->get_road_type() != roadType)
                break;
            if (item->get_distance_to_center() == 0)
                return painted;
            previous = position;
            position = item->get_previous_point();
        }
        if (position.m_z == level) {
            position = previous;
            type_road_map adapter(&levelMap);
            TRoadPlacementOp painter(
                &adapter, roadType, TTilePoint(position.m_x, position.m_y));
            painted = true;
            while (1) {
                item = m_map.get_square(position);
                if (item->get_distance_to_center() == 0)
                    return painted;
                position = item->get_previous_point();
                if (position.m_z != level)
                    break;
                // Retail bug: only a diagonal step ends the stroke here.
                // When the way goes through two portals in the same row or
                // column of this level, a road is painted straight across
                // the map from one to the other.
                if (previous.m_x != position.m_x && previous.m_y != position.m_y)
                    break;
                painted = true;
                painter(TTilePoint(position.m_x, position.m_y));
                previous = position;
            }
        }
    }
    return painted;
}

// Draws the roads. One road kind, drawn at random (dirt, gravel or
// cobblestone), serves the whole map. The road targets (town and shipyard
// entrances) are joined in order: from each target the road costs are
// measured, and a road is drawn to every later target it reaches. After
// each road drawn the costs are measured again, so later roads follow the
// new ones.
//
// Retail bug: with no road target, size() - 1 wraps to the largest
// unsigned value and the loop reads targets from the empty list (0x5482dd
// decrements the size and compares unsigned).
//
// Evidence: make_map calls this at 0x549c98. The destination is a copy; a
// reference leaves different register homes.
VA(0x00548290, 0x26E)
MAC_ADDRESS(0x24c6d4, 0x1d8)
void type_random_map_generator::createRoads()
{
    unsigned int first;
    unsigned int second;
    type_3d_point source;
    type_3d_point destination;
    type_map_square* item;
    TRoadType roadType = static_cast<TRoadType>(rand() % RMG_ROAD_TYPE_COUNT + eRoadDirt);
#if defined(HOMM3_RMG_HOTFIX)
    for (first = 0; first + 1 < m_roadTargets.size(); ++first)
#else
    // Retail bug: with no road target, size() - 1 wraps.
    for (first = 0; first < m_roadTargets.size() - 1; ++first)
#endif
    {
        source = m_roadTargets[first];
        item = m_map.get_square(source);
        resetMovementCosts();
        mark_road_distances(source);
        for (second = first + 1; second < m_roadTargets.size(); ++second) {
            destination = m_roadTargets[second];
            item = m_map.get_square(destination);
            if (item->get_distance_to_center() > RMG_REACHED_COST_LIMIT)
                continue;
            if (make_road(destination, roadType)
                && second < m_roadTargets.size() - 1) {
                resetMovementCosts();
                mark_road_distances(source);
                if (m_progress)
                    m_progress->increment(1000);
            }
        }
        if (m_progress)
            m_progress->increment(1000);
    }
}

// Draws a river from a water wheel's entrance to the nearest place a river
// may join: an existing river, a lake, a mountain or a gem mine
// (mark_water_sources). The search goes east, south, west and north over
// land other than rock, staying on snow for an icy river from snow and off
// it otherwise; each step costs a random 1 to 32, 30 more onto a road, so
// rivers wander and avoid roads. It stops at the first join target it
// reaches, and the river is drawn from there back to the wheel.
//
// Retail bug: when the search runs out without reaching a join target, the
// last cell it looked at is tested instead. If that cell is a join target
// the search never reached, the drawing follows its unset predecessor
// (-1, -1, -1) off the map, as in routeRiverBedTowardExit.
//
// Evidence: make_map's river pass calls this at 0x5498de. Mac
// 0x24c99c..0x24c9c8 and 0x24cd84..0x24cda8 copy complete positions into the
// by-value map query, as do the two intermediate flood queries. At
// 0x24c9cc..0x24ca28 an invalid position is constructed and then copied to
// a separate formal before the cost/predecessor writes:
// set_distance_to_center. The open-list test is size() > 0: the map
// editor's /O1 copies of both river searches branch on it with an unsigned
// jbe, where empty() emits je. Written as the /Od SoD 3.1 game has it
// (0x61d1b0, byte-equal at /Od), as routeRiverBedTowardExit is: the locals up
// front in its frame order, the cell read through the routing accessors,
// the bounds and painter points from the position fields, the water/rock
// and snow tests as separate continues, the painter through its
// forwarder.
VA(0x00548500, 0x533)
MAC_ADDRESS(0x24c8ac, 0x588)
OD_ADDRESS(0x61d1b0, 0x4c5)
void type_random_map_generator::createRiverToJoin(type_3d_point source)
{
    resetMovementCosts();

    type_3d_point position;
    std::vector<type_3d_point> openPositions;
    std::vector<int> openCosts;
    int positionCost;
    int nextCost;
    type_map_square* mapItem;
    type_3d_point nextPosition;
    int direction;
    bool sourceIsSnow;
    TRiverType riverType;

    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.get_square(source);
    mapItem->set_distance_to_center(0, type_3d_point(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));

    if (mapItem->get_terrain() == eTerrainSnow) {
        sourceIsSnow = true;
        riverType = eRiverIcy;
    } else {
        sourceIsSnow = false;
        riverType = eRiverClear;
    }

    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();

        mapItem = m_map.get_square(position);
        positionCost = mapItem->get_distance_to_center();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nextPosition = position + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;

            mapItem = m_map.get_square(nextPosition);
            if (mapItem->get_terrain() == eTerrainWater || mapItem->get_terrain() == eTerrainRock)
                continue;
            if ((mapItem->get_terrain() == eTerrainSnow) != sourceIsSnow)
                continue;

            nextCost = positionCost + (rand() & 31) + 1;
            if (mapItem->get_road_type() != eRoadNone)
                nextCost += 30;
            if (nextCost >= mapItem->get_distance_to_center())
                continue;

            mapItem->set_distance_to_center(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);

            if (mapItem->is_water_source()) {
                openPositions.clear();
                break;
            }
        }
    }

#if defined(HOMM3_RMG_HOTFIX)
    // Draw only to a join target the search reached.
    if (!mapItem->is_water_source() || mapItem->get_distance_to_center() >= RMG_UNREACHED_COST)
        return;
#else
    // Retail bug: tests the last inspected tile, as in routeRiverBedTowardExit.
    if (!mapItem->is_water_source())
        return;
#endif

    position = nextPosition;
    type_random_map levelMap(m_map.get_square(0, 0, position.m_z),
        m_map.get_width(), m_map.get_height());
    type_river_map mapAdapter(&levelMap);
    TRiverPlacementOp riverPainter(
        &mapAdapter, riverType, TTilePoint(position.m_x, position.m_y));

    while (mapItem->get_distance_to_center() > 0) {
        position = mapItem->get_previous_point();
        mapItem = m_map.get_square(position);
        riverPainter(TTilePoint(position.m_x, position.m_y));
    }
}

// Makes a river mouth target on a coast, if the shore suits: for a water
// cell w and a cardinal direction (east here), w and its two neighbours
// across must be water, the three cells beside them dry and without an
// entrance, and the four cells inland too. The fourth inland cell becomes an
// outlet target for routeRiverBedTowardExit, closed on its coast side, so
// that a river reaches it from inland and its delta can face the sea.
//
//     ~ d
//     w d . . M        ~ water, d dry, . dry and inland,
//     ~ d              M the mouth target, closed towards w
//
// Retail bug: the x test rejects only x > width (y >= height is right), so
// a strip ending one past the map's east edge reads the first cell of the
// next row, or past the map on the last row of the last level.
//
// Evidence: Retail compares x with jg (0x548ab4) and y with jge (0x548ac7).
// The last inland cell gains the outlet mark and an approach-direction bit.
// SoD uses one counter for all three walks. Its two operator+ calls
// construct new positions, while each step updates the position in place
// through the free operator+= at 0x61dc30. Mac 0x24d114..0x24d138 reloads the
// step from the inland direction before the last translation.
VA(0x00548A40, 0x222)
MAC_ADDRESS(0x24ce88, 0x404)
OD_ADDRESS(0x61d810, 0x344)
void type_random_map_generator::markRiverCoastTarget(type_3d_point position, int direction)
{
    type_3d_point point;
    type_map_square* item;
    type_2d_vector step;
    int i;

    // Scan both coastal strips from bottom to top in the example above.
    point = position + g_rmgDirections[(direction + RMG_TURN_RIGHT) & TILE_DIRECTION_MASK];
    step = g_rmgDirections[(direction + RMG_TURN_LEFT) & TILE_DIRECTION_MASK];
    for (i = 0; i < 3; ++i) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.m_x < 0 || point.m_x >= m_map.get_width()
#else
        if (point.m_x < 0 || point.m_x > m_map.get_width()
#endif
            || point.m_y < 0 || point.m_y >= m_map.get_height())
            return;
        item = m_map.get_square(point);
        if (item->get_terrain() != eTerrainWater)
            return;
        point += step;
    }
    point = position + g_rmgDirections[(direction + 1) & TILE_DIRECTION_MASK];
    for (i = 0; i < 3; ++i) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.m_x < 0 || point.m_x >= m_map.get_width()
#else
        if (point.m_x < 0 || point.m_x > m_map.get_width()
#endif
            || point.m_y < 0 || point.m_y >= m_map.get_height())
            return;
        item = m_map.get_square(point);
        if (item->get_terrain() == eTerrainWater)
            return;
        if (item->is_trigger())
            return;
        point += step;
    }
    step = g_rmgDirections[direction];
    point = position + step;
    for (i = 0; i < 4; ++i) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.m_x < 0 || point.m_x >= m_map.get_width()
#else
        if (point.m_x < 0 || point.m_x > m_map.get_width()
#endif
            || point.m_y < 0 || point.m_y >= m_map.get_height())
            return;
        item = m_map.get_square(point);
        if (item->get_terrain() == eTerrainWater)
            return;
        if (item->is_trigger())
            return;
        point += step;
    }
    item->blockDirection(((direction + RMG_TURN_AROUND) & TILE_DIRECTION_MASK) >> 1);
    item->set_water_sink(true);
}

// Marks where rivers may end: river mouths on suitable coasts
// (markRiverCoastTarget) and every cell of the map's edge.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x61dcd0): the first cell and the
// extents through the map's accessors, a non-water cell skipped by continue.
VA(0x00548C70, 0x17D)
MAC_ADDRESS(0x24d28c, 0x264)
void type_random_map_generator::mark_river_sinks()
{
    type_3d_point position;
    type_map_square* item = m_map.get_square(0, 0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->get_terrain() != eTerrainWater)
                    continue;
                for (int direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP)
                    markRiverCoastTarget(position, direction);
            }
        }
    }
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            item = m_map.get_square(0, position.m_y, position.m_z);
            item->set_water_sink(true);
            item = m_map.get_square(m_map.get_width() - 1, position.m_y, position.m_z);
            item->set_water_sink(true);
        }
        for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
            item = m_map.get_square(position.m_x, 0, position.m_z);
            item->set_water_sink(true);
            item = m_map.get_square(position.m_x, m_map.get_height() - 1, position.m_z);
            item->set_water_sink(true);
        }
    }
    if (m_progress)
        m_progress->increment(1000);
}

// Draws the river bed from beside a water wheel to an outlet: a river
// mouth on the coast or the map's edge (mark_river_sinks), or a river
// drawn before. The search starts from three cells (the source, the cell
// above it and the one above and right) and goes as createRiverToJoin's does, but
// keeps a cell's width away from other rivers and does not enter a cell
// from a closed side. At a mouth the river delta of the approach side is
// placed (g_rmgLandRiverDeltaIndex) and the river runs on into the coast
// cell; every cell of the new river becomes an outlet for later rivers.
//
//     W . . . .          W the water wheel, s the start beside it
//     s = = . .          = the river bed, M the mouth, D its delta
//     . . = = = M D ~ ~  ~ the sea
//
// Retail bug: when the search runs out without reaching an outlet, the last
// cell it looked at is tested instead. If that cell is an outlet the search
// never reached, the drawing follows its unset predecessor (-1, -1, -1) and
// reads the map out of bounds: sampled maps crashed in
// type_river_map::getTileRiverType at 0x53284f
// (docs/reference/rmg-undefined-behavior.md).
//
// Evidence: 0x5492a7..0x5492b2 tests the last cell's outlet flag with no
// separate success state. The view-map constructor takes the fourth
// level-count argument retained by Mac 0x24db6c/0x24dba8. The river delta is
// placed at a translated outlet: Mac 0x24dd44..0x24ddac copies the outlet
// and an 8-byte offset entry as operator+'s by-value operands, so the offset
// table is a type_2d_vector array (VC6 registers the bare-`ret` atexit
// callback 0x549790). Written as the /Od SoD 3.1 game has it (0x61dfa0,
// byte-equal at /Od /ZI): the locals declared up front in that frame order,
// one index for the opposite side and the delta choice, the bounds tested in
// place, the cell read through type_map_square's routing accessors, the
// delta prototype through getRecommendedTerrainMask's const subscript, the
// painter through its forwarder, the step's direction doubled by a shift.
// Retail calls the position constructor inside both operator+ sites with
// the /Od constructor (0x5fd6f0). Retail 0x630000 has seven unwind actions
// in the same destructor order as the reconstructed object.
VA(0x00548DF0, 0x99F)
MAC_ADDRESS(0x24d4f0, 0xb00)  // water-wheel caller + river-delta object; retail-only
void type_random_map_generator::routeRiverBedTowardExit(type_3d_point source)
{
    resetMovementCosts();

    type_3d_point position(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION);
    std::vector<type_3d_point> openPositions;
    std::vector<int> openCosts;
    int positionCost;
    int nextCost;
    type_map_square* mapItem;
    type_3d_point nextPosition;
    int direction;
    int index;
    bool sourceIsSnow;
    TRiverType riverType;

    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.get_square(source);
    mapItem->set_distance_to_center(0, position);

    if (mapItem->get_terrain() == eTerrainSnow) {
        sourceIsSnow = true;
        riverType = eRiverIcy;
    } else {
        sourceIsSnow = false;
        riverType = eRiverClear;
    }

    --source.m_y;
    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.get_square(source);
    mapItem->set_distance_to_center(0, position);

    ++source.m_x;
    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.get_square(source);
    mapItem->set_distance_to_center(0, position);

    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();

        mapItem = m_map.get_square(position);
        positionCost = mapItem->get_distance_to_center();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nextPosition = position + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;

            mapItem = m_map.get_square(nextPosition);
            if (mapItem->get_terrain() == eTerrainWater || mapItem->get_terrain() == eTerrainRock)
                continue;
            if (mapItem->river_is_adjacent())
                continue;
            if ((mapItem->get_terrain() == eTerrainSnow) != sourceIsSnow)
                continue;

            nextCost = positionCost + (rand() & 31) + 1;
            if (mapItem->get_road_type() != eRoadNone)
                nextCost += 30;
            if (nextCost >= mapItem->get_distance_to_center())
                continue;

            // The side of the next cell facing this one (cardinal steps).
            index = (direction + RMG_TURN_AROUND) & TILE_DIRECTION_MASK;
            index >>= 1;
            if ((1 << index) & mapItem->getBlockedDirections())
                continue;

            mapItem->set_distance_to_center(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);

            if (mapItem->is_water_sink()) {
                openPositions.clear();
                break;
            }
        }
    }

#if defined(HOMM3_RMG_HOTFIX)
    // Draw only to an outlet target the search reached.
    if (!mapItem->is_water_sink() || mapItem->get_distance_to_center() >= RMG_UNREACHED_COST)
        return;
#else
    // Retail bug: tests the last inspected tile, even an unreached one.
    if (!mapItem->is_water_sink())
        return;
#endif

    position = nextPosition;
    mapItem->set_water_sink(true);

    type_random_map levelMap(m_map.get_square(0, 0, position.m_z),
        m_map.get_width(), m_map.get_height(), 1);
    type_river_map mapAdapter(&levelMap);
    TRiverPlacementOp riverPainter(
        &mapAdapter, riverType, TTilePoint(position.m_x, position.m_y));

    if (mapItem->getBlockedDirections()) {
        int prototypeIndex;
        TObjectType* prototype;
        type_object* riverDelta;
        TTerrainType landType;
        for (direction = 0; direction < RMG_CARDINAL_DIRECTION_COUNT; ++direction) {
            if (mapItem->getBlockedDirections() & (1 << direction))
                break;
        }

        // Each cardinal approach places the delta at a fixed offset from
        // the outlet. Mac 0x24dc20 stores the same four points. Only the
        // initializer writes them. The method and table names are provisional
        // (docs/vc6/anonymous-namespace-names.md, random_map.cpp).
        DATA_COMPGEN_GUARD(0x0069d59c, deltaObjectOffsetsGuard, deltaObjectOffsets)

        VA_COMPGEN(0x00549790, 0x1, STATIC_DTOR, deltaObjectOffsets)
        DATA(0x0069ce28)
        static const type_2d_vector deltaObjectOffsets[RMG_CARDINAL_DIRECTION_COUNT] = {
            type_2d_vector(4, 1),
            type_2d_vector(1, 4),
            type_2d_vector(-2, 1),
            type_2d_vector(1, -2)
        };

        if (sourceIsSnow)
            index = g_rmgSnowRiverDeltaIndex[direction];
        else
            index = g_rmgLandRiverDeltaIndex[direction];
        landType = mapItem->get_terrain();
        for (prototypeIndex = 0; prototypeIndex < m_objectPrototypes[TERRAIN_RIVER_DELTA].size();
             ++prototypeIndex) {
            prototype = m_objectPrototypes[TERRAIN_RIVER_DELTA][prototypeIndex]->m_prototype;
            if (!prototype->getRecommendedTerrainMask()[landType])
                continue;
            if (!index--)
                break;
        }

        if (prototypeIndex == m_objectPrototypes[TERRAIN_RIVER_DELTA].size())
            return;

        riverDelta = new type_object(m_objectPrototypes[TERRAIN_RIVER_DELTA][prototypeIndex]);
        nextPosition = position + deltaObjectOffsets[direction];
        place_object(riverDelta, nextPosition);

        direction <<= 1;
        nextPosition = position + g_rmgDirections[direction];
        riverPainter(TTilePoint(nextPosition.m_x, nextPosition.m_y));
        mapItem = m_map.get_square(nextPosition);
        mapItem->set_water_sink(true);

        riverPainter(TTilePoint(position.m_x, position.m_y));
        mapItem = m_map.get_square(position);
    }

    while (mapItem->get_distance_to_center() > 0) {
        position = mapItem->get_previous_point();
        mapItem = m_map.get_square(position);
        mapItem->set_water_sink(true);
        riverPainter(TTilePoint(position.m_x, position.m_y));
    }
}

// Marks the places rivers may join: every mountain, lake and gem mine, at
// its entrance or the middle of its footprint.
VA(0x005497A0, 0xCE)
MAC_ADDRESS(0x24dff0, 0x18c)
void type_random_map_generator::mark_water_sources()
{
    unsigned int index;
    type_object* object;
    TObjectType* prototype;
    type_3d_point position;
    TTilePoint offset;
    type_map_square* item;
    for (index = 0; index < m_objects.size(); ++index) {
        object = m_objects[index];
        prototype = object->get_link()->m_prototype;
        if (prototype->getType() != TERRAIN_MOUNTAIN
            && prototype->getType() != TERRAIN_LAKE
            && (prototype->getType() != MINE || prototype->getExtra() != GEMS))
            continue;
        position = object->get_location();
        if (prototype->hasTrigger()) {
            offset = prototype->getTriggerLoc();
        } else {
            offset.x(prototype->getWidth() / 2);
            offset.y(prototype->getHeight() / 2);
        }
        position.m_x -= offset.x();
        position.m_y -= offset.y();
        if (position.m_x < 0 || position.m_x >= m_map.get_width()
            || position.m_y < 0 || position.m_y >= m_map.get_height())
            continue;
        item = m_map.get_square(position);
        item->set_water_source(true);
    }
    if (m_progress)
        m_progress->increment(1000);
}

// Draws the rivers: after the join and outlet marks, every water wheel
// gets a river from its entrance to the nearest join, and a river bed from
// two cells west of its entrance to an outlet.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x61ef20): the locals declared
// first in that frame order, other objects skipped by continue.
VA(0x00549870, 0xB1)
MAC_ADDRESS(0x24e17c, 0x118)  // MAC_ABSTRACTION_FROM(tokens1:f7c5a79a55c8,82.1429): the trigger cell is Loki's TPoint<unsigned int> (queue item 36); CodeWarrior keeps the class copy in registers where retail Mac stores it to the stack (accessor and constructor spellings score the same); Windows stays exact
void type_random_map_generator::createRivers()
{
    unsigned int index;
    type_object* object;
    TObjectType* prototype;
    type_3d_point position;
    TTilePoint trigger;
    mark_water_sources();
    mark_river_sinks();
    for (index = 0; index < m_objects.size(); ++index) {
        object = m_objects[index];
        prototype = object->get_link()->m_prototype;
        if (prototype->getType() != WATER_WHEEL)
            continue;
        trigger = prototype->getTriggerLoc();
        position = object->get_location();
        position.m_x -= trigger.x();
        position.m_y -= trigger.y();
        createRiverToJoin(position);
        position.m_x -= 2;
        routeRiverBedTowardExit(position);
        if (m_progress)
            m_progress->increment(1000);
    }
}

#if defined(HOMM3_RMG_HOTFIX)
// A template seat is not a playable start until a town actually fits there.
bool type_random_map_generator::hasPlayerTowns() const
{
    unsigned char humanTowns[kNumPlayers];
    unsigned char playerTowns[kNumPlayers];
    memset(humanTowns, 0, sizeof(humanTowns));
    memset(playerTowns, 0, sizeof(playerTowns));
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        const type_map_zone* zone = m_zones[index];
        const type_zone_def* templateZone = zone->m_templateZone;
        if (!zone->m_hasPrimaryTown || templateZone->m_playerIndex < 0)
            continue;
        if (templateZone->m_kind != RMG_TEMPLATE_HUMAN
            && templateZone->m_kind != RMG_TEMPLATE_COMPUTER)
            continue;
        int player = m_playerIndexMap[templateZone->m_playerIndex + 1];
        if (player < 0)
            continue;
        // A neutral town must not become the player's serialized main town.
        bool ownsMainTown = false;
        type_3d_point primaryTownEntrance = zone->get_town_location();
        for (unsigned int objectIndex = 0; objectIndex < m_objects.size(); ++objectIndex) {
            const type_object* object = m_objects[objectIndex];
            if (object->m_properties->m_prototype->getType() != TOWN)
                continue;
            const type_town* town = static_cast<const type_town*>(object);
            type_3d_point entrance = town->getEntrance();
            if (town->m_player == player && entrance == primaryTownEntrance
                && entrance.m_z == primaryTownEntrance.m_z) {
                ownsMainTown = true;
                break;
            }
        }
        if (!ownsMainTown)
            return false;
        if (templateZone->m_kind == RMG_TEMPLATE_HUMAN) {
            playerTowns[player] = true;
            humanTowns[player] = true;
        } else if (templateZone->m_kind == RMG_TEMPLATE_COMPUTER) {
            playerTowns[player] = true;
        }
    }
    int humans = 0;
    int players = 0;
    for (int player = 0; player < kNumPlayers; ++player) {
        humans += humanTowns[player] != 0;
        players += playerTowns[player] != 0;
    }
    return humans >= m_humanPlayerCount
        && players >= m_humanPlayerCount + m_computerPlayerCount;
}
#endif

// Generates the map. A template that suits the request is drawn at random
// and the players are seated in its player zones: the fixed human seats
// first, then the other colours, humans in the human zones in order and
// everyone else in the player zones still free.
//
//   template player number - 1    0     1     2     3
//   zone kind                     H     H     C     C
//   request: 1 human (blue fixed), 2 computers
//   players, fixed humans first   blue  red   tan   green ...
//   humans to human zones         blue
//   the rest to the free zones          red   tan
//
// Then the stages run in this order:
//
//   place_zones            lay the zones out and fit them to the map
//   create_zones           per level: the Voronoi partition, water zones,
//                          boundaries, the zone graph
//   paintZoneTerrain       islands, rock, water and each zone's terrain
//   place_first_town       each zone's main town,
//   place_towns            then its other towns
//   prepareZoneConnections branching paths, zone walls, water islands,
//                          the path network and the connections with
//                          their crossings, shipyards, gates, portals and
//                          guards
//   fill_junction_zone     land junctions become corridors
//   place_mines            mines, their guards and piles
//   count_castles          main towns per town type
//   buildZoneConnectionPaths  the path network again
//   place_treasures        each zone's guarded treasure groups, seer huts
//                          and keymaster's tents
//   mark_rock, mark_beach  the underground's rock, the coast flags
//   place_obstacles        scenery wherever an obstacle was asked for
//   createRoads            roads between the towns and shipyards
//   createRivers           rivers from the water wheels
//
// Evidence: type_map_generator::make_map (0x54bf60) calls this. Mac
// 0x24e37c reloads the selected template through m_templates on each loop
// test; 0x24e320 consumes that same indexed receiver for the town slot.
// Those indexed accesses (rather than a cached template pointer) recover
// the selected-index lifetime across string assignment. The slot arrays
// are memset calls in h3maped (/O1 has no intrinsic) and bzero on Mac; the
// index map is a counted loop there (rep stos, Mac's stw loop) whose index
// is the player counter, as Mac reuses r29. The primary-town tally is its
// own helper (Mac 0x24bad0, h3maped 0x4aadd2). Written as the /Od SoD 3.1
// game has it (0x61f0c0): one index for every loop and one counter for the
// player list and both slot scans.
VA(0x00549930, 0x37B)
MAC_ADDRESS(0x24e294, 0x41c)
bool type_random_map_generator::make_map()
{
    int i;
    unsigned int selected;
    type_zone_def* slot;
    unsigned char humanSlots[kNumPlayers];
    unsigned char allSlots[kNumPlayers];
    int j;
    int players[kNumPlayers];
    type_map_zone* currentZone;

    if (!m_templates.size())
        return false;
    selected = rand() % m_templates.size();
    m_templateName = m_templates[selected]->m_name;
    memset(humanSlots, 0, sizeof(humanSlots));
    memset(allSlots, 0, sizeof(allSlots));
    // Retail bug: a starting zone without a player number has index -1 and
    // writes in front of both arrays. The game's own templates 2SM2i(2) and
    // 2SM0k have such zones.
    for (i = 0; i < m_templates[selected]->m_zones.size(); ++i) {
        slot = m_templates[selected]->m_zones[i];
        if (slot->m_kind == RMG_TEMPLATE_HUMAN) {
            humanSlots[slot->m_playerIndex] = 1;
            allSlots[slot->m_playerIndex] = 1;
            continue;
        }
        if (slot->m_kind == RMG_TEMPLATE_COMPUTER)
            allSlots[slot->m_playerIndex] = 1;
    }
    j = 0;
    MEMSET(m_playerIndexMap, -1, sizeof(m_playerIndexMap), i);
    for (i = 0; i < kNumPlayers; ++i)
        if (m_fixedHumanPlayers[i])
            players[j++] = i;
    for (i = 0; i < kNumPlayers; ++i)
        if (!m_fixedHumanPlayers[i])
            players[j++] = i;
    j = 0;
    for (i = 0; i < m_humanPlayerCount; ++i) {
        while (j < kNumPlayers && !humanSlots[j])
            ++j;
        allSlots[j] = 0;
        m_playerIndexMap[++j] = players[i];
    }
    j = 0;
    while (i < m_humanPlayerCount + m_computerPlayerCount) {
        while (j < kNumPlayers && !allSlots[j])
            ++j;
        m_playerIndexMap[++j] = players[i];
        ++i;
    }
#if defined(HOMM3_RMG_HOTFIX)
    try {
        place_zones(*m_templates[selected]);
    } catch (const TRmgZonePlacementFailure&) {
        return false;
    }
#else
    place_zones(*m_templates[selected]);
#endif
    for (i = 0; i < m_map.get_levels(); ++i)
        create_zones(m_templates[selected], i);
    paintZoneTerrain();
    for (i = 0; i < m_zones.size(); ++i)
        place_first_town(m_zones[i]);
    for (i = 0; i < m_zones.size(); ++i)
        place_towns(m_zones[i]);
#if defined(HOMM3_RMG_HOTFIX)
    if (!hasPlayerTowns())
        return false;
#endif
    prepareZoneConnections();
    for (i = 0; i < m_zones.size(); ++i) {
        currentZone = m_zones[i];
        RMG_TRACE(("zone %i (%i,%i,%i) size %i",
                   currentZone->get_definition()->m_zoneIndex,
                   currentZone->get_center().m_x,
                   currentZone->get_center().m_y,
                   currentZone->get_center().m_z,
                   currentZone->get_size()));
        if (currentZone->get_definition()->m_kind == RMG_TEMPLATE_JUNCTION
            && currentZone->get_terrain() != eTerrainWater)
            fill_junction_zone(currentZone);
    }
    place_mines();
    count_castles();
    buildZoneConnectionPaths();
    for (i = 0; i < m_zones.size(); ++i) {
        place_treasures(m_zones[i]);
        if (m_progress)
            m_progress->increment(6900 / m_zones.size());
    }
    if (m_map.get_levels() > 1)
        mark_rock();
    m_map.mark_beach();
    place_obstacles();
    createRoads();
    createRivers();
    return true;
}

// The generator writes these fields in order at the start of the map.
//
//   format number      EMapFormatVersion for the requested edition
//   map layout         1, size, underground flag
//   name               "Random Map"
//   description        template, seed, size, levels, players, water and
//                      monsters, the edition, who is human and their towns
//   difficulty         normal, followed from AB onward by a level cap of 0
//   8 players          who may be human and who may play at all, the town
//                      types allowed (two bytes from AB), the main town if
//                      any, and the hero fields left empty
//   -1, -1             the standard victory and loss conditions
//   teams              0, or their number and each player's team
//   heroes             one bit per hero (fewer in RoE), then extra zero
//                      bytes (4 in AB, 5 in Shadow of Death)
//   reserved           31 zero bytes in every edition
//   artifacts          from AB onward, a mask disables combination
//                      artifacts and their parts, Armageddon's Blade and
//                      the Vial of Dragon Blood
//   Shadow of Death    no spells or skills disabled, no hero customized
//
// A player may be human if a human zone with a main town is theirs and the
// request has room: human seats beyond the requested humans become computer
// seats, from the last colour down, fixed humans excepted. The players are
// then counted again from what is written; with no team count given each
// player is a team, and with no computers there are at least two human
// teams.
//
// Evidence: The format switch, description fragments, player records, team
// assignment, and packed availability masks follow retail's stream-write
// CFG. Typed scalar/string writes, shared bit encoding and dimension queries
// restore the pre-c_str width/level loads. The hero-flag inversion is an
// std::transform in this body, as Mac 0x24f2c8 expands it here. The name and
// description are written as a length prefix and payload in line: h3maped's
// /O1 veto (limit 12 for two arguments) refuses a two-statement string
// writer, yet retail expands both, as Mac does with its repeated strlen.
// Mac 0x24f588..0x24f5c8 builds a bitset reference temporary for bits 128
// and 127, as for the loop's assignments; Mac 0x24f694..0x24f6a4 forms the
// legacy copy's end by adding 129 to a fresh zero-offset iterator, which
// also restores retail's memory-held end owner in the copy loop. The seven
// multibyte scalar writes use the little-endian writer. Mac 0x24e840 and
// 0x24edd8 stage the version and alignment with reversed stores. VC6 then
// expands the artifact proxy's range error and emits retail's five string
// cleanups, including state 1 at 0x54a81d. SoD 0x61f764..0x61f7ae sets a
// local format number before the by-value write. SoD uses iterator addition
// by const reference for the legacy end (0x62ba60). Keeping the zone skips
// and team count updates in compound statements lets VC6 expand the range
// check at 0x54a81d. The empty spell and skill masks are temporaries:
// h3maped retail homes the 28-bit mask where a named local takes a fresh
// slot. Mac 0x24eafc..0x24eb34 and h3maped 0x4acabf clear five player
// arrays in this order (five bzero or memset calls); the game's /O2 drops
// the dead one's fill. SoD reuses [ebp-0x21c] for the description, zones,
// reverse scan and player records (0x61f923, 0x61fb00, 0x61fcb3, 0x61fd63).
// The editor keeps the index at -0x14 and generatedHumanTowns at -0x24. The
// artifact loop has its own counter.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the three zone skips, the human
// and computer counts, the three team-count defaults and the hero-flag loop
// are braced round single statements only so that VC6 expands the range
// check at 0x54a81d; SoD 3.1 /Od cannot show braces.
VA(0x00549CB0, 0xE90)
MAC_ADDRESS(0x24e7d4, 0x11ac)  // GenerateRandomMap caller chain; retail-only RMG
void type_random_map_generator::write_header(TAbstractFile* outfile)
{
    // A map version other than the three would leave the format number
    // unset. The game and the editor only ask for these three.
    EMapFormatVersion version;
    switch (m_mapVersion) {
    case RMG_MAP_RESTORATION_OF_ERATHIA:
        version = MAP_FORMAT_RESTORATION_OF_ERATHIA;
        break;
    case RMG_MAP_ARMAGEDDONS_BLADE:
        version = MAP_FORMAT_ARMAGEDDONS_BLADE;
        break;
    case RMG_MAP_SHADOW_OF_DEATH:
#if defined(HOMM3_RMG_HOTFIX)
    default:
#endif
        version = MAP_FORMAT_SHADOW_OF_DEATH;
        break;
    }
    write_long(outfile, static_cast<long>(version));

    write_char(outfile, 1);

    write_long(outfile, m_map.get_width());

    write_char(outfile, m_map.get_levels() > 1);

    std::string mapName(
        DATA_COMPGEN(0x00682900, rmgMapName, "Random Map"));
    write_long(outfile, mapName.length());
    outfile->write(mapName.c_str(), mapName.length());

    // Evidence: Retail places description at [ebp-0x324] and mainTowns at
    // [ebp-0x130]; their 0x1f4-byte separation shows the 500-byte extent.
#if defined(HOMM3_RMG_HOTFIX)
    // With the name capped at 255 characters, a description fits in 1024.
    char description[1024];
    const unsigned int maxTemplateNameLength = 255;
    if (m_templateName.size() > maxTemplateNameLength)
        m_templateName.resize(maxTemplateNameLength);
#else
    // Retail bug: nothing bounds the description: a long template name, or
    // eight human seats each with a chosen town, writes past these 500
    // bytes on the stack (sprintf at 0x549df6, then unbounded appends).
    char description[500];
#endif
    sprintf(
        description,
        DATA_COMPGEN(
            0x0068286C,
            rmgDescriptionFormat,
            "Map created by the Random Map Generator.  Template was %s, "
            "Random seed was %i, size %i, levels %i, humans %i, "
            "computers %i, water %s, monsters %i"),
        m_templateName.c_str(),
        m_randomSeed,
        m_map.get_width(),
        m_map.get_levels(),
        m_humanPlayerCount,
        m_computerPlayerCount,
        g_rmgWaterNames[m_waterContent],
        m_monsterStrength);

    switch (m_mapVersion) {
    case RMG_MAP_RESTORATION_OF_ERATHIA:
        strcat(
            description,
            DATA_COMPGEN(0x0068282C, rmgOriginalMap, ", original map"));
        break;
    case RMG_MAP_ARMAGEDDONS_BLADE:
        strcat(
            description,
            DATA_COMPGEN(
                0x0068283C, rmgFirstExpansionMap, ", first expansion map"));
        break;
    case RMG_MAP_SHADOW_OF_DEATH:
        strcat(
            description,
            DATA_COMPGEN(
                0x00682854,
                rmgSecondExpansionMap,
                ", second expansion map"));
        break;
    }

    int index;
    for (index = 0; index < kNumPlayers; ++index) {
        if (m_fixedHumanPlayers[index]) {
            strcat(
                description,
                DATA_COMPGEN(0x0066032C, rmgListSeparator, ", "));
            strcat(description, g_rmgPlayerNames[index]);
            strcat(
                description,
                DATA_COMPGEN(0x00682820, rmgIsHuman, " is human"));
        }

        if (m_townChoices[index] != eTownNeutral) {
            strcat(
                description,
                DATA_COMPGEN(0x0066032C, rmgListSeparator, ", "));
            strcat(description, g_rmgPlayerNames[index]);
            strcat(
                description,
                DATA_COMPGEN(
                    0x0068280C, rmgTownChoiceIs, " town choice is "));
            strcat(
                description,
                // Retail bug: the town named is the one numbered like the
                // player (red castle, blue rampart, ...), not the town
                // chosen; 0x549fba indexes g_rmgTownNames by the player.
                g_rmgTownNames[index]);
        }
    }

    write_long(outfile, strlen(description));
    outfile->write(description, strlen(description));

    write_char(outfile, GAME_DIFFICULTY_NORMAL);
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
        write_char(outfile, MAP_NO_HERO_LEVEL_LIMIT);
    }

    unsigned char canBeHuman[kNumPlayers];
    unsigned char canBeComputer[kNumPlayers];
    // Dead in retail (never read; confirmed in Complete): a fifth player
    // array, cleared by the map editor and Mac and by nothing in the game.
    unsigned char unusedPlayerFlags[kNumPlayers];
    int legalAlignments[kNumPlayers];
    type_3d_point mainTowns[kNumPlayers];
    memset(canBeHuman, 0, sizeof(canBeHuman));
    memset(canBeComputer, 0, sizeof(canBeComputer));
    memset(legalAlignments, 0, sizeof(legalAlignments));
    memset(unusedPlayerFlags, 0, sizeof(unusedPlayerFlags));
    memset(mainTowns, 0, sizeof(mainTowns));
    type_map_zone* zone;
    type_zone_def* templateZone;
    int player;
    int generatedHumanTowns = 0;
    for (index = 0; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        templateZone = zone->get_definition();
        if (templateZone->m_playerIndex < 0) {
            continue;
        }
        player = m_playerIndexMap[templateZone->m_playerIndex + 1];
        if (player < 0) {
            continue;
        }
        if (!zone->has_town()) {
            continue;
        }

        if (templateZone->m_kind == RMG_TEMPLATE_HUMAN
            && !canBeHuman[player]) {
            ++generatedHumanTowns;
            canBeHuman[player] = 1;
            mainTowns[player] = zone->get_town_location();
        }

        if (templateZone->m_kind == RMG_TEMPLATE_COMPUTER
            && !canBeComputer[player]) {
            canBeComputer[player] = 1;
            mainTowns[player] = zone->get_town_location();
        }

        legalAlignments[player] |= 1 << zone->get_town();
    }

    index = kNumPlayers;
    generatedHumanTowns -= m_humanPlayerCount;
    while (index--) {
        if (canBeHuman[index]
            && !m_fixedHumanPlayers[index]
            && generatedHumanTowns > 0) {
            canBeComputer[index] = 1;
            canBeHuman[index] = 0;
            --generatedHumanTowns;
        }
    }

    m_humanPlayerCount = 0;
    m_computerPlayerCount = 0;
    // Retail bug: a seat with both flags counts only as human but enters
    // both team draws. When teams are assigned, the computer draw can run
    // out of places and take rand() % 0. This needs a template that gives
    // one player a human and a computer zone. The game has none.
#if defined(HOMM3_RMG_HOTFIX)
    // A player with both kinds of starting zone belongs to the human team
    // pool. The computer-only mask must agree with the counts below.
    for (index = 0; index < kNumPlayers; ++index) {
        if (canBeHuman[index])
            canBeComputer[index] = false;
    }
#endif

    for (index = 0; index < kNumPlayers; ++index) {
        write_char(outfile, canBeHuman[index]);

        write_char(outfile, canBeHuman[index] || canBeComputer[index]);

        write_char(outfile, 0);

        if (m_mapVersion >= RMG_MAP_SHADOW_OF_DEATH) {
            write_char(outfile, 0);
        }

        if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
            write_ushort(outfile, legalAlignments[index]);
        } else {
            write_uchar(outfile, legalAlignments[index]);
        }

        write_char(outfile, 0);

        if (!canBeHuman[index]
            && !canBeComputer[index]) {
            write_char(outfile, 0);
        } else {
            if (canBeHuman[index]) {
                ++m_humanPlayerCount;
            } else {
                ++m_computerPlayerCount;
            }

            write_char(outfile, 1);

            if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
                write_char(outfile, 1);
                write_char(outfile, eTownNeutral);
            }

            write_char(outfile, mainTowns[index].m_x);
            write_char(outfile, mainTowns[index].m_y);
            write_char(outfile, mainTowns[index].m_z);
        }

        write_char(outfile, 0);
        write_char(outfile, eHeroNone);

        if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
            write_char(outfile, 0);
            write_long(outfile, 0);
        }
    }

    write_char(outfile, eVCNone);
    write_char(outfile, eLCNone);

    if (!m_computerTeamCount) {
        m_computerTeamCount = m_computerPlayerCount;
    }
    if (!m_humanTeamCount) {
        m_humanTeamCount = m_humanPlayerCount;
    }
    if (!m_computerPlayerCount) {
        m_humanTeamCount = max(m_humanTeamCount, 2);
    }

    if (m_humanTeamCount >= m_humanPlayerCount
        && m_computerTeamCount >= m_computerPlayerCount) {
        write_char(outfile, 0);
    } else {
        char teams[kNumPlayers];
        memset(teams, 0, sizeof(teams));

        m_humanTeamCount = max(m_humanTeamCount, 1);
        m_computerTeamCount = max(m_computerTeamCount, 1);
        m_humanTeamCount = min(m_humanTeamCount, m_humanPlayerCount);
        m_computerTeamCount = min(m_computerTeamCount, m_computerPlayerCount);

        assignRmgTeams(
            m_humanTeamCount,
            m_humanPlayerCount,
            0,
            canBeHuman,
            teams);
        assignRmgTeams(
            m_computerTeamCount,
            m_computerPlayerCount,
            m_humanTeamCount,
            canBeComputer,
            teams);

        write_char(outfile, m_humanTeamCount + m_computerTeamCount);
        outfile->write(teams, sizeof(teams));
    }

    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
        std::bitset<kNumHeroes> availableHeroes;
        std::transform(m_disabledHeroes, m_disabledHeroes + kNumHeroes,
            begin(availableHeroes),
            std::logical_not<bool>());

        write_bitset(outfile, availableHeroes);
    } else {
        std::bitset<kNumRoEHeroes> availableHeroes;
        std::transform(m_disabledHeroes, m_disabledHeroes + kNumRoEHeroes,
            begin(availableHeroes),
            std::logical_not<bool>());

        write_bitset(outfile, availableHeroes);
    }

    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
        write_ulong(outfile, 0);
    }
    if (m_mapVersion >= RMG_MAP_SHADOW_OF_DEATH) {
        write_uchar(outfile, 0);
    }

    char reserved[kNumMapReserved];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));

    std::bitset<kNumArtifacts> disabledArtifacts;
    for (int artifactIndex = 0; artifactIndex < kNumArtifacts; ++artifactIndex) {
        disabledArtifacts[artifactIndex] =
            akArtifactTraits[artifactIndex].m_comboType != NO_ARTIFACT_COMBINATION;
    }
    // Evidence: Retail 0x54a78d/0x54a790 sets bit 0 of word 4 and bit 31 of
    // word 3, relative to the bitset base at [ebp-0x64]: IDs 128 and 127.
    disabledArtifacts[eArtifactArmageddonsBlade] = true;
    disabledArtifacts[eArtifactVialOfDragonBlood] = true;

    if (m_mapVersion >= RMG_MAP_SHADOW_OF_DEATH) {
        write_bitset(outfile, disabledArtifacts);
    } else if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
        std::bitset<kNumABArtifacts> legacyDisabledArtifacts;
        std::copy(
            begin(disabledArtifacts),
            begin(disabledArtifacts) + kNumABArtifacts,
            begin(legacyDisabledArtifacts));

        write_bitset(outfile, legacyDisabledArtifacts);
    }

    if (m_mapVersion >= RMG_MAP_SHADOW_OF_DEATH) {
        write_bitset(outfile, std::bitset<kNumSpells>());

        write_bitset(outfile, std::bitset<kNumSecSkills>());

        for (int hero = 0; hero < kNumHeroes; ++hero) {
            write_char(outfile, 0);
        }
    }
}

// Shares the players among teamCount teams, numbered from firstTeam, as
// evenly as possible: the teams' sizes are fixed first (the first teams
// take the extra players), then each player in colour order joins a random
// team that still has room.
//
//   5 players, 2 teams:   sizes 3 and 2
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x620830): one index for the team
// sizes and the players, one count for the non-empty teams and the pick.
VA(0x0054AB40, 0xAD)
MAC_ADDRESS(0x24e6b0, 0x124)
VA_AT(h3maped, 0x004ad140, 0xa3)
static void assignRmgTeams(
    int teamCount,
    int playerCount,
    int firstTeam,
    const unsigned char* players,
    char* teams)
{
    int index;
    int team;
    int count;
    int playersPerTeam[kNumPlayers];

    for (index = 0; index < teamCount; ++index) {
        playersPerTeam[index] =
            playerCount / teamCount + (playerCount % teamCount > index);
    }

    for (index = 0; index < kNumPlayers; ++index) {
        if (!players[index])
            continue;

        count = 0;
        for (team = 0; team < teamCount; ++team) {
            if (playersPerTeam[team] > 0)
                ++count;
        }

        count = rand() % count;
        for (team = 0; team < teamCount; ++team) {
            if (playersPerTeam[team] > 0 && --count < 0)
                break;
        }

        teams[index] = static_cast<char>(team + firstTeam);
        --playersPerTeam[team];
    }
}

// Writes one prototype into the map file's table: its picture's name, the
// passability and entrance masks (6 bytes each), the allowed and
// recommended terrains (2 bytes each, a bit per terrain), the object type
// and subtype (4 bytes each), its category, whether it is an underlay, and
// 16 zero bytes.
//
// H3M stores each fixed 8x6 footprint in reverse row/column order, packed
// least-significant bit first. On the map that is reading order: North is up,
// numbers are bit indices, byte k holds row k and P is the object's position.
//    0  1 ..  6  7
//    8  9 .. 14 15
//   ..
//   40 41 .. 46  P   (bit 47)
// Both footprint passes restart the bit counter.
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x620e40, byte-equal
// at /Od /ZI): the name's length(), the locals in that frame order, the
// terrain scans reusing x through Loki's getTerrainMask and the masks'
// const subscripts.
VA(0x0054AE30, 0x2C5)
MAC_ADDRESS(0x24f980, 0x398) // MAC_ABSTRACTION_FROM(tokens1:faace9822d6e,22.7371): retail Mac 0x24fa14..0x24fa24 maps each cell as subfic 6-y, slwi 3, subf x, addi -1, the (height - y) * width - x - 1 form of Loki's TObjectType::_getBitPos now in objecttype.h; the candidate emits that sequence with permuted bit/x/y registers. Mac comparison scores 20.5128.
VA_AT(h3maped, 0x004ad3eb, 0x255)
OD_ADDRESS(0x620e40, 0x348)
static void writeRmgObjectPrototype(TAbstractFile* outfile, TObjectType* prototype)
{
    int nameLength = prototype->getImageName().length();
    write_long(outfile, nameLength);
    outfile->write(prototype->getImageName().c_str(), nameLength);
    unsigned char mask[OBJECT_MASK_HEIGHT];
    int x;
    int y;
    int bit;
    memset(mask, 0, sizeof(mask));
    bit = 0;
    for (y = OBJECT_MASK_HEIGHT; y--;)
        for (x = OBJECT_MASK_WIDTH - 1; x >= 0; --x) {
            if (prototype->getBCellPassable(x, y))
                mask[bit / 8] |= 1 << (bit % 8);
            ++bit;
        }
    outfile->write(mask, sizeof(mask));
    memset(mask, 0, sizeof(mask));
    bit = 0;
    for (y = OBJECT_MASK_HEIGHT; y--;)
        for (x = OBJECT_MASK_WIDTH - 1; x >= 0; --x) {
            if (prototype->getBCellTrigger(x, y))
                mask[bit / 8] |= 1 << (bit % 8);
            ++bit;
        }
    outfile->write(mask, sizeof(mask));
    unsigned char terrainMask[2];
    terrainMask[0] = 0;
    terrainMask[1] = 0;
    for (x = 0; x < kNumTerrainTypes; ++x)
        if (prototype->getTerrainMask()[x])
            terrainMask[x / 8] |= 1 << (x % 8);
    outfile->write(terrainMask, sizeof(terrainMask));
    terrainMask[0] = 0;
    terrainMask[1] = 0;
    for (x = 0; x < kNumTerrainTypes; ++x)
        if (prototype->getRecommendedTerrainMask()[x])
            terrainMask[x / 8] |= 1 << (x % 8);
    outfile->write(terrainMask, sizeof(terrainMask));
    write_long(outfile, prototype->getType());
    write_long(outfile, prototype->getExtra());
    write_char(outfile, static_cast<char>(prototype->getSlotCategory()));
    write_char(outfile, prototype->getBUnderlay());
    int reserved[kNumObjectTypeReserved / sizeof(int)];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// Writes the generated map:
//
//   header             write_header
//   0                  a zero count
//   cells              every cell of every level, row by row (type_map_square::save)
//   prototypes         their number, the random monster and the terrain
//                      hole in slots 0 and 1, then every prototype an object
//                      uses, numbered from 2 in the order of the type lists
//   objects            their number, the decorations first, then the rest
//   0                  a closing zero count
//
// Returns whether the last write succeeded.
//
// Evidence: +0x4a8/+0x7f8 are objectPrototypes[71/124]. The final
// four-byte field goes through a separate encoded slot (Mac 0x250028), then
// the write count is tested before returning a byte. The per-iteration
// size queries stay live. write_long for the three counts (Mac
// 0x24fd40/0x24fe5c byte-swap them as typed scalar writes). Written as the
// /Od SoD 3.1 game has it (0x620990): the cells walked from get_square(0, 0)
// through the size accessors, one type and one index for all four loops,
// the object loops skipping with continue.
VA(0x0054ABF0, 0x235)
MAC_ADDRESS(0x24fd18, 0x350) // anchor-callee 0x54c05b + WriteMapHeader and map loops; retail-only
bool type_random_map_generator::save(TAbstractFile* outfile)
{
    write_header(outfile);
    write_long(outfile, 0);
    type_3d_point position;
    type_map_square* item = m_map.get_square(0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z)
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y)
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
                item->save(outfile);
                ++item;
            }
    int type;
    unsigned int index;
    int prototypeCount = 2;
    for (type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (index = 0; index < m_objectPrototypes[type].size(); ++index) {
            if (static_cast<int>(m_objectPrototypes[type][index]->m_refCount) > 0)
                m_objectPrototypes[type][index]->m_prototypeIndex = prototypeCount++;
        }
    write_long(outfile, prototypeCount);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[RANDOM_MONSTER][0]->m_prototype);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[TERRAIN_HOLE][0]->m_prototype);
    for (type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (index = 0; index < m_objectPrototypes[type].size(); ++index) {
            if (static_cast<int>(m_objectPrototypes[type][index]->m_refCount) > 0)
                writeRmgObjectPrototype(outfile, m_objectPrototypes[type][index]->m_prototype);
        }
    write_long(outfile, m_objects.size());
    int objectType;
    for (type = 0; type < m_objects.size(); ++type) {
        objectType = m_objects[type]->get_link()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_isDecoration)
            continue;
        m_objects[type]->write(outfile, m_mapVersion);
    }
    for (type = 0; type < m_objects.size(); ++type) {
        objectType = m_objects[type]->get_link()->m_prototype->getType();
        if (akAdvObjectTypeTraits[objectType].m_isDecoration)
            continue;
        m_objects[type]->write(outfile, m_mapVersion);
    }
    if (m_progress)
        m_progress->increment(2000);
    return write_long(outfile, 0);
}

// Draws a hero for a prison among those the map does not use yet: the
// first RMG_PRISON_HERO_COUNT heroes from AB on, the RoE heroes before.
// The hero is then taken; with none left there is no hero.
//
// Retail bug: the lobby does not tell the generator which starting heroes
// the players chose. One of them can be drawn for a prison; the hero then
// starts with that player and the prison turns out to be empty.
VA(0x0054B100, 0x71)
MAC_ADDRESS(0x250068, 0xd4)
OD_ADDRESS(0x621260, 0xd3)
THeroID type_random_map_generator::pick_hero()
{
    int hero;
    int available = 0;
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
        hero = RMG_PRISON_HERO_COUNT;
    else
        hero = kNumRoEHeroes;
    while (--hero >= 0) {
        if (!m_disabledHeroes[hero])
            ++available;
    }
    if (!available)
        return eHeroNone;

    available = rand() % available;
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
        hero = RMG_PRISON_HERO_COUNT;
    else
        hero = kNumRoEHeroes;
    while (--hero >= 0) {
        if (!m_disabledHeroes[hero]) {
            --available;
            if (available < 0)
                break;
        }
    }
    m_disabledHeroes[hero] = true;
    return THeroID(hero);
}

// Measures how many connections each zone is from origin, over the
// template's connection graph; unreached zones stay at
// RMG_QUEST_UNREACHED_DISTANCE.
//
// Evidence: placeQuestGroup calls this at 0x54b33a. The template connection
// vector has 0x1c-byte records; each destination's leading index selects the
// generated zone. +0x40 is the relaxed distance. The search compares the
// live relaxed distance and is spelled here, as in update_zone_distances:
// both images expand it before one single-element insert. The score goes
// through type_map_zone's accessors: their four candidate sites after the
// pop leave the seed insert and pop erase as retail's calls in the game and
// let the editor's seed push_back escape its veto. Mac 0x250284..0x250298
// keeps the queued zone's score address for its test and store. Written as
// the /Od SoD 3.1 game has it (0x621370): all locals up front, the
// connection's destination in its own local, and a continue for a zone
// already as close.
VA(0x0054B180, 0x174)
MAC_ADDRESS(0x25013c, 0x210) // anchor-callee + zone/template layouts; retail-only
VA_AT(h3maped, 0x004ad6a8, 0x14f)
void type_random_map_generator::calculateQuestZoneDistances(type_map_zone* origin)
{
    unsigned int index;
    std::vector<type_map_zone*> pending;
    type_map_zone* current;
    type_map_zone* next;
    type_zone_def* slot;
    type_zone_def* destination;
    int last;
    int first;
    int middle;
    int distance;
    for (index = 0; index < m_zones.size(); ++index)
        m_zones[index]->set_zone_distance(RMG_QUEST_UNREACHED_DISTANCE);
    origin->set_zone_distance(0);
    pending.push_back(origin);
    while (pending.size() > 0) {
        current = pending.back();
        pending.pop_back();
        slot = current->get_definition();
        distance = current->get_zone_distance() + 1;
        for (index = 0; index < slot->m_connections.size(); ++index) {
            destination = slot->m_connections[index].m_destination;
            next = m_zones[destination->m_zoneIndex];
            if (next->get_zone_distance() <= distance)
                continue;
            next->set_zone_distance(distance);
            last = pending.size();
            first = 0;
            while (1) {
                middle = (last + first) >> 1;
                if (last <= first)
                    break;
                if (distance < pending[middle]->get_zone_distance())
                    first = middle + 1;
                else
                    last = middle;
            }
            pending.insert(pending.begin() + middle, next);
        }
    }
}

// Places a quest group (a seer hut, or a border guard and its treasure)
// away from the zone it belongs to. The zones are ranked by their distance
// from origin with a random tie-break, and tried from the lowest score up:
//
//   connections from origin   2       3       ...   1 (a neighbour)
//   score                     20..29  30..39  ...   1000..1009
//
// so the hut goes two connections away if it can, its neighbours come
// last, and the origin, junctions, water zones and zones beyond
// RMG_QUEST_MAXIMUM_SCORE (the unreachable ones) never take it. The group
// keeps only RMG_QUEST_GROUP_SPACING from other objects.
//
// Evidence: create_quest calls this at 0x54b6f4 (ret 8). Single-element
// source insertion expands to retail's retained count-insert call. Sharing
// one zone pointer across the three phases recovers the game's bytes; the
// score accessors shared with the distance relaxation give the editor's.
// Written as the /Od SoD 3.1 game has it (0x621620): the score is read
// again for each use (no distance or priority locals), each exclusion is
// its own test through get_definition()/get_terrain(), and the insertion
// search is a for loop that breaks at the first higher score.
VA(0x0054B300, 0x18B)
MAC_ADDRESS(0x25034c, 0x23c) // anchor-callee + placement call + zone fields; retail-only
VA_AT(h3maped, 0x004ad7f7, 0x150)
bool type_random_map_generator::placeQuestGroup(
    type_treasure_block* group, type_map_zone* origin)
{
    std::vector<type_map_zone*> candidates;
    type_map_zone* sharedZone;
    unsigned int index;
    calculateQuestZoneDistances(origin);
    for (index = 0; index < m_zones.size(); ++index) {
        sharedZone = m_zones[index];
        if (sharedZone->get_zone_distance() == 1)
            sharedZone->set_zone_distance(RMG_QUEST_ADJACENT_ZONE_SCORE + rand() % RMG_QUEST_DISTANCE_SCALE);
        else
            sharedZone->set_zone_distance(sharedZone->get_zone_distance()
                * RMG_QUEST_DISTANCE_SCALE + rand() % RMG_QUEST_DISTANCE_SCALE);
    }
    for (index = 0; index < m_zones.size(); ++index) {
        sharedZone = m_zones[index];
        if (sharedZone == origin)
            continue;
        if (sharedZone->get_definition()->m_kind == RMG_TEMPLATE_JUNCTION)
            continue;
        if (sharedZone->get_zone_distance() > RMG_QUEST_MAXIMUM_SCORE)
            continue;
        if (sharedZone->get_terrain() == eTerrainWater)
            continue;
        unsigned int insertion;
        for (insertion = 0; insertion < candidates.size(); ++insertion) {
            if (sharedZone->get_zone_distance() < candidates[insertion]->get_zone_distance())
                break;
        }
        candidates.insert(candidates.begin() + insertion, sharedZone);
    }
    for (index = 0; index < candidates.size(); ++index) {
        sharedZone = candidates[index];
        if (place_block(*group, sharedZone, RMG_QUEST_GROUP_SPACING))
            return true;
    }
    return false;
}

// Gives a quest artifact its seer hut. The artifact the hut asks for is
// drawn among the treasure-class artifacts not disabled and not yet asked
// for; below RMG_LOW_QUEST_ARTIFACT_COUNT left, no further seer hut
// treasures are offered, and with none left the object stays a random
// artifact and the hut is not placed. The object becomes that artifact,
// and the hut, alone in a treasure group, goes to another zone
// (placeQuestGroup). If no zone takes it, a treasure of the hut's value
// replaces the artifact (see t_quest_artifact::finalize). Otherwise the
// artifact is used up and the next seer hut prototype takes its turn.
//
//   zone of the artifact          zone two connections away
//     [artifact]   ...........>     [seer hut]  "bring me the artifact"
//
// Evidence: Retail keeps one type_random_map::get_square call inside the
// expanded replaceObjectWithTreasure fallback, a budget decision of the
// caller's front-end size. Mac 0x2507c4..0x2507dc retains place_object and
// all three outline operations. On failure, 0x250824 delegates removal and
// treasure replacement to the same helper used by the key-tent fallback.
// Mac 0x25067c saves the chosen artifact before reusing the scan index for
// prototypes; 0x2506f8..0x250730 preserves the get_location/lookup copies.
// The origin binds its map cell first, so the zone table loads after the
// cell address as in retail and the refcount temporary takes ecx. SoD
// 0x6218f0 counts eligible artifacts, reuses the count for the random
// selection and saves the artifact before scanning prototypes. The setter at
// 0x621d70 takes TArtifact; with that type the empty-pool test as !available
// also retains Complete's final group destruction. x and y are computed
// separately: with constructor arguments VC6 evaluates the height first.
VA(0x0054B490, 0x42E)
MAC_ADDRESS(0x250588, 0x360) // anchor-caller + artifact/group/generator fields; retail-only
OD_ADDRESS(0x6218f0, 0x393)
bool type_random_map_generator::create_quest(t_quest_artifact* object)
{
    int available = 0;
    int index;
    type_seer_hut* seerHut = object->get_seer();
    // Only treasure-class artifacts.
    //
    // Evidence: retail tests bit 2 at 0x54b4db and 0x54b536.
    for (index = 0; index < kNumArtifacts; ++index) {
        if (akArtifactTraits[index].m_disabled)
            continue;
        if (!m_usedQuestArtifacts[index] && (akArtifactTraits[index].m_class & ArtifactClassTreasure))
            ++available;
    }
    if (available < RMG_LOW_QUEST_ARTIFACT_COUNT)
        m_questArtifactPoolLow = true;
    if (!available)
        return false;
    available = rand() % available;
    for (index = 0; index < kNumArtifacts; ++index) {
        if (akArtifactTraits[index].m_disabled)
            continue;
        if (!m_usedQuestArtifacts[index] && (akArtifactTraits[index].m_class & ArtifactClassTreasure)
            && available-- <= 0)
            break;
    }
    TArtifact artifact = static_cast<TArtifact>(index);
    seerHut->set_artifact(artifact);
    for (index = 0; index < m_objectPrototypes[ARTIFACT].size(); ++index) {
        if (m_objectPrototypes[ARTIFACT][index]->m_prototype->getExtra() == artifact)
            break;
    }
    type_object_type_link* properties = m_objectPrototypes[ARTIFACT][index];
    object->set_type(properties);
    type_map_square* item = get_terrain_ptr(object->get_location());
    int zone = item->get_zone_number();
    type_map_zone* origin = m_zones[zone];
    type_treasure_block group;
    type_2d_point point;
    TObjectType* prototype = seerHut->get_link()->m_prototype;
    point.m_x = (group.m_map.get_width() + prototype->getWidth()) / 2;
    point.m_y = (group.m_map.get_height() + prototype->getHeight()) / 2;
    group.place_object(seerHut, point);
    group.update_extents();
    group.update_perimeter();
    group.mark_perimeter();
    if (!placeQuestGroup(&group, origin)) {
        type_treasure_def* definition = object->get_treasure_ptr();
        int value = definition->get_value(origin, *this);
        replaceObjectWithTreasure(object, value);
        return false;
    }
    m_usedQuestArtifacts[artifact] = 1;
    m_nextSeerHutPrototypeIndex = (m_nextSeerHutPrototypeIndex + 1)
        % m_objectPrototypes[SEER].size();
    return true;
}

// Places a keymaster's tent's border guard: a border guard of the tent's
// colour in front of a treasure group worth up to maxValue, placed as a
// quest group away from the tent's zone (placeQuestGroup). The colour is
// taken while the group is built and given back if it fails.
//
// Evidence: Called by type_key_tent::finalize at 0x5338e0. The placement
// result is a local cleared before the fill: Mac 0x250a90 zeroes r27 and
// stores placeQuestGroup's result into it at 0x250b04, and the map editor's
// copy keeps it in a byte home tested after the guard delete. Mac
// 0x250910..0x250944 and 0x250a3c..0x250a7c test the colour loops' bound at
// the bottom and leave on a match: for loops with break, not while (a &&
// b). The origin cell is read through the object's position getter (Mac
// 0x250958..0x250998 copies the returned position into both nested by-value
// lookups). Written as the /Od SoD 3.1 game has it (0x621e40): the index
// declared before the colour, the properties through get_link(), the cell's
// zone through get_zone_number() into a named index, and the rejection arm
// (delete the guard) ahead of the placement arm. m_disabledKeyTents as the
// Mac's std::vector<bool> compiles the same.
VA(0x0054B8C0, 0x385)
MAC_ADDRESS(0x2508e8, 0x334) // anchor-callee 0x5338e0; retail-only
OD_ADDRESS(0x621e40, 0x382)
bool type_random_map_generator::placeKeyTentGuard(type_object* object, int maxValue)
{
    unsigned int index;
    int color = object->get_link()->m_prototype->getExtra();
    for (index = 0; index < m_objectPrototypes[BORDER_GUARD].size(); ++index) {
        if (m_objectPrototypes[BORDER_GUARD][index]->m_prototype->getExtra() == color)
            break;
    }
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return false;
    type_map_square* item = get_terrain_ptr(object->get_location());
    int zoneIndex = item->get_zone_number();
    type_map_zone* origin = m_zones[zoneIndex];
    type_object_type_link* properties = m_objectPrototypes[BORDER_GUARD][index];
    type_treasure_block group;
    type_object* guard = new type_object(properties);
    m_disabledKeyTents[color] = true;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
        ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    bool placed = false;
    if (!fillTreasureGroup(origin, &group, false, maxValue) || !group.place_monster(guard)) {
        delete guard;
    } else {
        group.update_extents();
        group.update_perimeter();
        group.mark_perimeter();
        placed = placeQuestGroup(&group, origin);
    }
    if (placed)
        return true;
    group.destroy();
    m_disabledKeyTents[color] = false;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
        ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    return false;
}

// Takes an object off the map: out of the generator's list and the counts,
// off every cell of its footprint, and, for a border guard, its colour is
// free again. The object is not deleted; the caller keeps it.
//
// The search in the generator's list is tested against null and not against
// end(), as in type_map_square::remove. Here it does no harm, because the
// object passed is always in the list.
//
// Evidence: The list's test is at 0x54bc95, the cells' at 0x54be6d. SoD 3.1
// reads the count at 0x6223e3, subtracts one and calls the same setter as
// place_object at 0x6223f9; VC6 expands both calls. SoD
// constructs the vector and two positions before fetching the properties and
// position at 0x6222da and 0x6222e7. With the full sequence VC6 also expands
// std::copy in the pointer vector erase.
VA(0x0054BC50, 0x2AE)
MAC_ADDRESS(0x250c1c, 0x2ac) // anchor-callee 0x5338e0/0x54b490; retail-only
OD_ADDRESS(0x6222b0, 0x2db)
void type_random_map_generator::remove_object(type_object* object)
{
    TObjectType* prototype;
    type_2d_vector cell;
    type_3d_point position;
    type_3d_point mapPosition;
    type_map_square* item;
    std::vector<type_object*>::iterator found;

    prototype = object->get_link()->m_prototype;
    position = object->get_location();
    found = std::find(m_objects.begin(), m_objects.end(), object);
#if defined(HOMM3_RMG_HOTFIX)
    if (found != m_objects.end())
#else
    if (found)
#endif
    {
        m_objects.erase(found);
        --m_objectCountByType[prototype->getType()];
        TTilePoint trigger = prototype->getTriggerLoc();
        type_map_zone* zone;
        int zoneIndex;
        int count;
        TAdventureObjectType objectType = TAdventureObjectType(prototype->getType());
        item = m_map.get_square(position.m_x - trigger.x(),
            position.m_y - trigger.y(), position.m_z);
        zoneIndex = item->get_zone_number();
        if (zoneIndex >= 0) {
            zone = m_zones[zoneIndex];
            count = zone->get_object_count(objectType);
            zone->set_object_count(objectType, count - 1);
        }
    }
    if (prototype->getType() == BORDER_GUARD) {
        m_disabledKeyTents[prototype->getExtra()] = false;
        for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
            ++m_nextKeyTentColor) {
            if (!m_disabledKeyTents[m_nextKeyTentColor])
                break;
        }
    }
    mapPosition.m_z = position.m_z;
    for (cell.m_y = 0; cell.m_y < prototype->getHeight(); ++cell.m_y) {
        mapPosition.m_y = position.m_y - cell.m_y;
        if (mapPosition.m_y < 0 || mapPosition.m_y >= m_map.get_height())
            continue;
        for (cell.m_x = 0; cell.m_x < prototype->getWidth(); ++cell.m_x) {
            mapPosition.m_x = position.m_x - cell.m_x;
            if (mapPosition.m_x < 0 || mapPosition.m_x >= m_map.get_width())
                continue;
            if (prototype->getBCellPassable(cell.m_x, cell.m_y)
                && !prototype->getBCellTrigger(cell.m_x, cell.m_y))
                continue;
            item = m_map.get_square(mapPosition);
            item->remove(object);
        }
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x622650, unconfirmed in Complete):
// Undo a placement using the tile flags saved by commitTreasureGroup.
//
// Evidence: The name is provisional. The group has its objects at +0x28 and
// the placement offset at +0x54. As in remove_object, the first three calls
// construct a vector and two positions. The vector goes unused here.
OD_ADDRESS(0x622650, 0x1e1)
void type_random_map_generator::remove_block(type_treasure_block* group)
{
    unsigned int index;
    type_object* object;
    type_2d_vector cell;
    type_3d_point position;
    type_3d_point mapPosition;
    type_map_square* item;
    TRmgZoneBounds bounds;
    type_map_square* source;

    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        remove_object(object);
    }

    bounds = group->m_bounds;
    position = group->m_position;
    bounds.m_minimumY = max(position.m_y + bounds.m_minimumY, 0);
    bounds.m_maximumY = min(position.m_y + bounds.m_maximumY, m_map.get_height());
    bounds.m_minimumX = max(position.m_x + bounds.m_minimumX, 0);
    bounds.m_maximumX = min(position.m_x + bounds.m_maximumX, m_map.get_width());
    mapPosition.m_z = position.m_z;
    for (mapPosition.m_y = bounds.m_minimumY; mapPosition.m_y < bounds.m_maximumY;
        ++mapPosition.m_y) {
        for (mapPosition.m_x = bounds.m_minimumX; mapPosition.m_x < bounds.m_maximumX;
            ++mapPosition.m_x) {
            item = m_map.get_square(mapPosition);
            if (!item->is_passable() || item->is_trigger())
                continue;
            source = group->m_map.get_square(mapPosition.m_x - position.m_x,
                mapPosition.m_y - position.m_y);
            item->set_should_be_blocked(source->get_should_be_blocked());
            item->set_should_be_passable(source->get_should_be_passable());
        }
    }
    group->destroy();
}

// Replaces an object with a treasure worth value to one and a half times
// value at the same place (the object itself is only taken off the map).
//
// Retail bug: only the footprint of the new treasure is checked, not the
// ground round it. If it is bigger than the old object it can block a path
// or shut in the other treasures of its group.
//
// Evidence: Mac 0x250ec8 snapshots position before removing the object. The
// retained callers are the key-tent fallback (0x23107c) and the quest
// fallback (0x250824); both game callers expand it. The map editor's copy
// 0x4adef7 is a generator member: the callers pass the generator in ECX,
// push object and value, and it returns with ret 8. The zone index is read
// through type_map_square::get_zone_number(): the quest fallback's
// expansion needs that inline site (see create_quest).
MAC_ADDRESS(0x250ec8, 0x118)
void type_random_map_generator::replaceObjectWithTreasure(type_object* object, int value)
{
    type_3d_point position = object->get_location();
    int actualValue;
    remove_object(object);
    type_map_square* item = get_terrain_ptr(position);
    int zoneIndex = item->get_zone_number();
    type_map_zone* zone = m_zones[zoneIndex];
    type_object* replacement = createTreasureObject(
        zone, value, value * 3 / 2, &actualValue, false, false, false, position);
    if (replacement)
        place_object(replacement, position);
}

// A request for a random map of a size: by default two humans, no
// computers, SoD format, average monsters, random water, no fixed human
// seats and no town chosen. The scenario lobby and the map editor set the
// rest before make_map.
//
// Evidence: Mac 0x251014..0x251054 records computer defaults before human
// defaults, then an indexed eight-town initialization: the scalar
// assignments are in the body with the town loop, which the game lowers to
// memset while the editor uses rep stosd.
VA(0x0054BF00, 0x57)
MAC_ADDRESS(0x250fe0, 0x90) // anchor-callee 0x5862e8; Complete-only, thiscall ret 0xc
OD_ADDRESS(0x6229d0, 0xb1)
type_map_generator::type_map_generator(int width, int height, int levels)
    : m_width(width), m_height(height), m_levels(levels)
{
    m_computerPlayerCount = 0;
    m_computerTeamCount = kNumPlayers;
    m_humanPlayerCount = 2;
    m_humanTeamCount = 2;
    m_mapVersion = RMG_MAP_SHADOW_OF_DEATH;
    m_monsterStrength = 0;
    m_waterContent = RMG_WATER_RANDOM;
    memset(m_isHumanSeat, 0, sizeof(m_isHumanSeat));
    for (int player = 0; player < kNumPlayers; ++player)
        m_townChoices[player] = eTownNeutral;
}

#if defined(HOMM3_RMG_HOTFIX)
static int getRmgTownTypeCount(int mapVersion)
{
    return mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE ? kNumTownTypes : eTownConflux;
}

static bool isRmgSelectablePrototype(const TObjectType& prototype,
    int subtype, TTerrainType terrain)
{
    if (prototype.getExtra() != subtype)
        return false;
    if (prototype.getSlotCategory() == eCategoryArtifact
        || prototype.getSlotCategory() == eCategoryTreasure)
        return terrain != eTerrainWater;
    return prototype.getRecommendedTerrainMask()[terrain];
}

static inline unsigned int findRmgPrototypeSubtypeIndex(
    const std::vector<type_object_type_link*>& prototypes, int subtype)
{
    unsigned int index = 0;
    while (index < prototypes.size()
        && prototypes[index]->m_prototype->getExtra() != subtype)
        ++index;
    return index;
}

static bool isRmgQuestArtifactEligible(int artifact)
{
    return !akArtifactTraits[artifact].m_disabled
        && (akArtifactTraits[artifact].m_class & ArtifactClassTreasure);
}

// The request settings the lobby can produce. The generator relies on them:
// map arithmetic, the eight player slots and the enum-indexed tables.
bool type_map_generator::isSupported() const
{
    if (m_width != m_height)
        return false;
    switch (m_width) {
    case MAP_DIMENSION_SMALL:
    case MAP_DIMENSION_MEDIUM:
    case MAP_DIMENSION_LARGE:
    case MAP_DIMENSION_EXTRA_LARGE:
        break;
    default:
        return false;
    }
    if (m_levels < 1 || m_levels > RMG_MAP_LEVEL_COUNT)
        return false;
    // Totals below two are repaired after this check.
    if (m_humanPlayerCount < 0 || m_computerPlayerCount < 0
        || m_humanPlayerCount > kNumPlayers
        || m_computerPlayerCount > kNumPlayers - m_humanPlayerCount)
        return false;
    int fixedHumans = 0;
    for (int player = 0; player < kNumPlayers; ++player)
        fixedHumans += m_isHumanSeat[player] != 0;
    int repairedHumans = m_humanPlayerCount + m_computerPlayerCount < 2
        ? 1 : m_humanPlayerCount;
    if (fixedHumans > repairedHumans)
        return false;
    // The lobby may pass more teams than players (or 0, one per player);
    // write_header clamps them to the players it writes.
    if (m_humanTeamCount < 0 || m_humanTeamCount > kNumPlayers
        || m_computerTeamCount < 0 || m_computerTeamCount > kNumPlayers)
        return false;
    if (m_waterContent < RMG_WATER_NONE || m_waterContent > RMG_WATER_RANDOM)
        return false;
    // Strengths the entry's clamp would change are outside the lobby's range.
    if (m_monsterStrength < 1 - RMG_ZONE_MONSTERS_AVERAGE
        || m_monsterStrength > RMG_STRONGEST_GUARD_STRENGTH - RMG_ZONE_MONSTERS_AVERAGE)
        return false;
    if (m_mapVersion < RMG_MAP_RESTORATION_OF_ERATHIA
        || m_mapVersion > RMG_MAP_SHADOW_OF_DEATH)
        return false;
    for (int seat = 0; seat < kNumPlayers; ++seat) {
        if (m_townChoices[seat] < eTownNeutral
            || m_townChoices[seat] >= getRmgTownTypeCount(m_mapVersion))
            return false;
    }
    return true;
}

// selectObjectPrototype's filter, without its random draw.
static bool hasRmgSelectablePrototype(
    const std::vector<type_object_type_link*>& prototypes, int subtype, TTerrainType terrain)
{
    for (unsigned int index = 0; index < prototypes.size(); ++index) {
        const TObjectType* prototype = prototypes[index]->m_prototype;
        if (isRmgSelectablePrototype(*prototype, subtype, terrain))
            return true;
    }
    return false;
}

// The objects.txt families that generation indexes without checking.
bool type_random_map_generator::hasRequiredPrototypes() const
{
    const std::vector<type_object_type_link*>* prototypes = m_objectPrototypes;
    // Guards, save's two fixed prototype slots and shipyard connections.
    if (!prototypes[MONSTER].size() || !prototypes[RANDOM_MONSTER].size()
        || !prototypes[TERRAIN_HOLE].size() || !prototypes[SHIPYARD].size())
        return false;
    if (m_map.m_numberLevels > 1 && !prototypes[UNDERGROUND_GATE].size())
        return false;
    // Towns are indexed by town type.
    if (prototypes[TOWN].size() < getRmgTownTypeCount(m_mapVersion))
        return false;
    for (int town = 0; town < getRmgTownTypeCount(m_mapVersion); ++town) {
        const TObjectType* prototype = prototypes[TOWN][town]->m_prototype;
        if (prototype->getExtra() != town || !prototype->hasTrigger())
            return false;
    }
    // Portals cycle through two-way monoliths, then entrance/exit pairs.
    if (!(prototypes[LITH_TWOWAY].size() + prototypes[LITH_ONEWAY_ENTRANCE].size())
        || prototypes[LITH_ONEWAY_EXIT].size() < prototypes[LITH_ONEWAY_ENTRANCE].size())
        return false;
    for (unsigned int portal = 0; portal < prototypes[LITH_ONEWAY_ENTRANCE].size(); ++portal) {
        if (prototypes[LITH_ONEWAY_ENTRANCE][portal]->m_prototype->getExtra()
            != prototypes[LITH_ONEWAY_EXIT][portal]->m_prototype->getExtra())
            return false;
    }
    // A placed tent's border-connection cells take a guard of its colour,
    // selected on dirt.
    for (unsigned int tent = 0; tent < prototypes[BORDER_TENT].size(); ++tent) {
        if (!hasRmgSelectablePrototype(prototypes[BORDER_GUARD],
                prototypes[BORDER_TENT][tent]->m_prototype->getExtra(), eTerrainDirt))
            return false;
    }
    // Seer huts carry a random artifact, later replaced by the prototype of
    // a quest artifact.
    if (prototypes[SEER].size()) {
        if (!hasRmgSelectablePrototype(prototypes[RANDOM_ARTIFACT], 0, eTerrainDirt))
            return false;
        for (int artifact = eArtifactSpellbook; artifact < kNumArtifacts; ++artifact) {
            if (isRmgQuestArtifactEligible(artifact)
                && findRmgPrototypeSubtypeIndex(prototypes[ARTIFACT], artifact)
                    == prototypes[ARTIFACT].size())
                return false;
        }
    }
    return true;
}
#endif

// Generates a map into an open file. The monster strength moves the
// zones' average to the lobby's setting (clamped to 1..5), fewer than two
// players become one human and one computer, the generator is built (which
// draws the water, reads the templates and seeds the random numbers from
// the clock), the fixed human seats and chosen towns are handed over, and
// the map is generated and written.
VA(0x0054BF60, 0x130)
MAC_ADDRESS(0x251070, 0x140)
OD_ADDRESS(0x622ab0, 0x1d0)
type_map_generator_error type_map_generator::make_map(TAbstractFile* outfile, type_progress_bar* progress)
{
#if defined(HOMM3_RMG_HOTFIX)
    if (!isSupported())
        return RANDOM_MAP_GENERATION_FAILED;
#endif
    int strength = m_monsterStrength + RMG_ZONE_MONSTERS_AVERAGE;
    if (strength < 1)
        strength = 1;
    if (strength > RMG_STRONGEST_GUARD_STRENGTH)
        strength = RMG_STRONGEST_GUARD_STRENGTH;
    if (m_humanPlayerCount + m_computerPlayerCount < 2) {
        m_humanPlayerCount = 1;
        m_computerPlayerCount = 1;
    }
    type_random_map_generator generator(m_width, m_height, m_levels,
        m_humanPlayerCount, m_humanTeamCount, m_computerPlayerCount,
        m_computerTeamCount, m_waterContent, static_cast<type_monster_level>(strength),
        progress, m_mapVersion);
#if defined(HOMM3_RMG_HOTFIX)
    if (!generator.hasRequiredPrototypes())
        return RANDOM_MAP_GENERATION_FAILED;
#endif
    for (int seat = 0; seat < kNumPlayers; ++seat) {
        if (m_isHumanSeat[seat])
            generator.set_human(seat);
        generator.set_town(seat, m_townChoices[seat]);
    }
    if (!generator.make_map())
        return RANDOM_MAP_GENERATION_FAILED;
    type_map_generator_error result = RANDOM_MAP_OK;
    if (!generator.save(outfile))
        result = RANDOM_MAP_WRITE_FAILED;
    return result;
}

// Generates a map into a new gzip file (compression level 6).
//
// Evidence: Written as the /Od SoD 3.1 game has it (0x622d60): the result
// is a function-scope local returned after the try block.
VA(0x0054C090, 0x8C)
MAC_ADDRESS(0x2511b0, 0x98)
type_map_generator_error type_map_generator::make_map(const char* fileName, type_progress_bar* progress)
{
    type_map_generator_error result;
    try {
        TGzFile outfile(fileName, "wb6");
        result = make_map(&outfile, progress);
    } catch (const TGzFile::TOpenFailure&) {
        return RANDOM_MAP_OPEN_FAILED;
    }
    return result;
}

// Evidence: Retail carveBranchingPaths' unwind thunk 0x62fdb8 passes its
// branch list at EBP-0x68 to 0x54c6a0: the list destructor itself (77
// bytes, delete relocations at +0x23/+0x3a), as the plain std::list emits
// it. Eight-byte coordinate values and 16-byte linked nodes identify
// list<type_2d_point>; erase's iterator result is returned through a hidden
// stack pointer.
VA_COMPGEN(0x0054C6A0, 0x4D, LIST_DTOR, type_2d_point)

VA_COMPGEN(0x0054D000, 0x5E, LIST_INSERT_SINGLE, type_2d_point)

VA_COMPGEN(0x0054D060, 0x36, LIST_ERASE_ITERATOR, type_2d_point)

// Evidence: The per-level branch list cleanup emits all 69 retail bytes,
// including delete.
VA_COMPGEN(0x0054D0A0, 0x45, LIST_ERASE_RANGE, type_2d_point)

VA_COMPGEN(0x0054D0F0, 0x2D, LIST_BUYNODE, type_2d_point)

// Evidence: Mine's non-const terrain query retains the checked ten-bit
// test; all 52 bytes and the _Xran call agree with retail 0x5166e0.
VA_COMPGEN(0x005166E0, 0x34, BITSET_TEST, Bitset10)

// Evidence: Retail's 129-bit setter is claimed from its identical COMDAT in
// customcampaign.cpp; this TU expands it after removing the reference pin.
