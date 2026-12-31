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
#include <math.h>
#include <bitset>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>
#include <vector>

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
#include "messages.h"
#include "resourcemanager.h"
#include "bitset_iterator.h"
#include "rmg.h"
#include "rmg_random.h"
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
#include "Platform/Clock.h"
#include "Platform/Notice.h"
#include "Platform/Random.h"
#include "Platform/Time.h"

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

i32 (PLATFORM_CALL *g_rmgDraw)() = platform::msvcRand;
void (PLATFORM_CALL *g_rmgSeed)(u32) = platform::msvcSrand;
bool g_rmgOfPlugins;
const TRmgNames* g_rmgNames;

// isPlacementBlocked's rejectObstacleFill argument.
enum ERmgObstacleEntrancePolicy {
    RMG_ALLOW_OBSTACLE_ENTRANCES = false,
    RMG_REJECT_OBSTACLE_ENTRANCES = true
};

// Witch hut skill mask: the first 16 secondary skills except Navigation and
// Necromancy.
enum ERmgWitchHutSkills {
    RMG_WITCH_HUT_ALLOWED_SKILLS = 0xffff
        & ~((1 << eSecSkillNavigation) | (1 << eSecSkillNecromancy)),
    // "game bug fixes extended.dll" (0x534624): all but Leadership and Necromancy.
    RMG_WITCH_HUT_PLUGIN_SKILLS = 0x0fffefbf
};

// HD+'s neutral creatures: one time in so many a zone whose terrain has
// towns gets them all the same.
enum ERmgHdPlusNeutralCreatures {
    RMG_HD_PLUS_NEUTRAL_ONE_IN = 10
};

// The seed in the description of HD+'s maps lies so far below the real one.
enum ERmgShownSeedDistance {
    RMG_SHOWN_SEED_NEAREST = 0x1000,
    RMG_SHOWN_SEED_FARTHEST = 0x8000
};

// The real seed is written after the description, a nibble in each byte.
enum ERmgHiddenSeed {
    RMG_HIDDEN_SEED_NIBBLES = 8,
    RMG_NIBBLE_BITS = 4,
    RMG_NIBBLE_MASK = 15
};

// A request for fewer players is one for two.
enum ERmgPlayerCountLimit {
    RMG_MINIMUM_PLAYER_COUNT = 2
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

// Progress steps of the generator's own stages, but for one step per cell
// of the surface.
enum ERmgStagesProgress {
    RMG_STAGES_PROGRESS = 326900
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
const TRmgExtension* g_rmgExtension = NULL;
TRmgExtension::TreasureObserver TRmgExtension::s_observeTreasure = NULL;
i32 g_rmgMapCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
i32 g_rmgZoneCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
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

void TRmgObjectLimit::defaults(i32 type, i32& map, i32& zone)
{
    map = zone = 32000;
    i32 i = sizeof(g_rmgMapObjectLimitOverrides) / sizeof(g_rmgMapObjectLimitOverrides[0]);
    while (i--)
        if (g_rmgMapObjectLimitOverrides[i].m_objectType == type)
            map = g_rmgMapObjectLimitOverrides[i].m_limit;
    i = sizeof(g_rmgZoneObjectLimitOverrides) / sizeof(g_rmgZoneObjectLimitOverrides[0]);
    while (i--)
        if (g_rmgZoneObjectLimitOverrides[i].m_objectType == type)
            zone = g_rmgZoneObjectLimitOverrides[i].m_limit;
}

// Debug only. The release build compiles the trace and its calls out.
// The generator's own debugger trace, DebugOut's body (game.cpp): it
// reports each zone's site and an unconnected cell.
#ifdef _DEBUG
namespace {
void rmgTrace(const char* format, ...)
{
    va_list args;
    char buffer[4096];
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    platform::debugOutput(buffer);
    platform::debugOutput("\n");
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

type_progress_bar::type_progress_bar(i32 totalSteps)
{
    m_steps = totalSteps;
    m_done = 0;
}

type_progress_bar::~type_progress_bar()
{
}

// Changes the number of steps the bar counts to.
void type_progress_bar::set_max_value(i32 totalSteps)
{
    m_steps = totalSteps;
}

namespace {
// The town types whose creatures suit a neutral zone of each terrain
// (type_map_zone::choose_dwelling_type). A row ends at eTownNeutral and the
// rest is zero fill; the draw takes any of the four entries (see there).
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
// town's terrain (type_map_zone::choose_terrain). Dungeon zones on the
// surface are dirt; the underground turns every zone but lava into
// subterranean anyway.
static const TTerrainType g_rmgTownNativeTerrains[kNumTownTypes] = {
    eTerrainGrass, eTerrainGrass, eTerrainSnow, eTerrainLava, eTerrainDirt,
    eTerrainDirt, eTerrainRough, eTerrainSwamp, eTerrainGrass
};
// The scenery families place_obstacle draws from: every terrain obstacle
// but holes, rivers and roads. The six types after the reef are expansion
// scenery.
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
static const i32 g_rmgLandRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {2, 0, 3, 1};
static const i32 g_rmgSnowRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {7, 5, 4, 6};
}  // namespace

TRmgWaterContent TRmgWaterContent::resolve(type_map_water request)
{
    switch (request) {
    case RMG_WATER_RANDOM:
        return TRmgWaterContent(static_cast<Level>(g_rmgDraw() % kLevelCount));
    case RMG_WATER_NORMAL:
        return TRmgWaterContent(eNormal);
    case RMG_WATER_ISLANDS:
        return TRmgWaterContent(eIslands);
    case RMG_WATER_NONE:
        break;
    }
    return TRmgWaterContent(eNone);
}

i32 TRmgWaterContent::zoneSpacingDivisor() const
{
    static const i32 divisors[kLevelCount] = { 5, 6, 7 };
    return divisors[m_level];
}

const char* TRmgWaterContent::description() const
{
    static const char* const names[kLevelCount] = {
        HOMM3_CODE("random_map.water.none"), HOMM3_CODE("random_map.water.normal"),
        HOMM3_CODE("random_map.water.islands")
    };
    return language::Tr(names[m_level]);
}

// The lobby and editor have already drawn any random adjustment.
TRmgMonsterStrength TRmgMonsterStrength::fromAdjustment(i32 adjustment)
{
    if (adjustment < 1 - RMG_ZONE_MONSTERS_AVERAGE)
        return TRmgMonsterStrength(1);
    if (adjustment > RMG_STRONGEST_GUARD_STRENGTH - RMG_ZONE_MONSTERS_AVERAGE)
        return TRmgMonsterStrength(RMG_STRONGEST_GUARD_STRENGTH);
    return TRmgMonsterStrength(RMG_ZONE_MONSTERS_AVERAGE + adjustment);
}

// A connection uses the map level. A mine or treasure adjusts it for its
// own zone. Each threshold adds its scale per four points of excess value.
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
i32 TRmgMonsterStrength::guardValue(i32 value, type_monster_level zone) const
{
    static const i32 low[RMG_GUARD_STRENGTH_COUNT] = { 50000, 2500, 1500, 1000, 500, 0 };
    static const i32 high[RMG_GUARD_STRENGTH_COUNT] = { 50000, 7500, 7500, 7500, 5000, 5000 };
    static const i32 lowScale[RMG_GUARD_STRENGTH_COUNT] = { 0, 2, 3, 4, 6, 6 };
    static const i32 highScale[RMG_GUARD_STRENGTH_COUNT] = { 0, 2, 3, 4, 4, 6 };

    if (zone == RMG_ZONE_MONSTERS_NONE)
        return 0;
    i32 strength = m_level + zone - RMG_ZONE_MONSTERS_AVERAGE;
    if (strength > RMG_STRONGEST_GUARD_STRENGTH)
        strength = RMG_STRONGEST_GUARD_STRENGTH;
    if (strength < 0)
        strength = 0;

    i32 guard = 0;
    if (value > low[strength])
        guard = (value - low[strength]) * lowScale[strength] / 4;
    if (value > high[strength])
        guard += (value - high[strength]) * highScale[strength] / 4;
    if (guard < RMG_MINIMUM_GUARD_VALUE)
        return 0;
    return guard;
}

// The straight-line distance between two points, rounded down.
static i32 getRmgDistance(type_2d_point first, type_2d_point second)
{
    return static_cast<i32>(sqrt(static_cast<double>(
        (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y))));
}

// The value of one creature reward per creature level, the base of the
// Pandora's box creature treasures, indexed by the 0-based level i. The
// steps between entries are 2000, 2000, 3000, 4000, 5000 and 6000: from
// i = 1 on, entry i is 6000 + 500 * i * (i + 1). Entry 0 is 1000 below
// that.
i32 g_rmgCreatureValueByLevel[kNumCreatureLevels] = {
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
double g_rmgDirectionCosines[RMG_RADIAL_DIRECTION_COUNT] = {
    1.0, 0.9807, 0.9239, 0.8315, 0.7071, 0.5556, 0.3827, 0.1951,
    0.0, -0.1951, -0.3827, -0.5556, -0.7071, -0.8315, -0.9239, -0.9807,
    -1.0, -0.9807, -0.9239, -0.8315, -0.7071, -0.5556, -0.3827, -0.1951,
    0.0, 0.1951, 0.3827, 0.5556, 0.7071, 0.8315, 0.9239, 0.9807
};
double g_rmgDirectionSines[RMG_RADIAL_DIRECTION_COUNT] = {
    0.0, 0.1951, 0.3827, 0.5556, 0.7071, 0.8315, 0.9239, 0.9807,
    1.0, 0.9807, 0.9239, 0.8315, 0.7071, 0.5556, 0.3827, 0.1951,
    0.0, -0.1951, -0.3827, -0.5556, -0.7071, -0.8315, -0.9239, -0.9807,
    -1.0, -0.9807, -0.9239, -0.8315, -0.7071, -0.5556, -0.3827, -0.1951
};

static const char* g_rmgPlayerNames[kNumPlayers] = {
    HOMM3_CODE("random_map.color.red"),
    HOMM3_CODE("random_map.color.blue"),
    HOMM3_CODE("random_map.color.tan"),
    HOMM3_CODE("random_map.color.green"),
    HOMM3_CODE("random_map.color.orange"),
    HOMM3_CODE("random_map.color.purple"),
    HOMM3_CODE("random_map.color.teal"),
    HOMM3_CODE("random_map.color.pink")
};

static const char* g_rmgTownNames[kNumTownTypes] = {
    HOMM3_CODE("random_map.town.castle"),
    HOMM3_CODE("random_map.town.rampart"),
    HOMM3_CODE("random_map.town.tower"),
    HOMM3_CODE("random_map.town.inferno"),
    HOMM3_CODE("random_map.town.necropolis"),
    HOMM3_CODE("random_map.town.dungeon"),
    HOMM3_CODE("random_map.town.stronghold"),
    HOMM3_CODE("random_map.town.fortress"),
    HOMM3_CODE("random_map.town.conflux")
};
} // namespace

static void assignRmgTeams(
    i32 teamCount,
    i32 playerCount,
    i32 firstTeam,
    const u8* players,
    char* teams);

type_map_square::type_map_square()
{
    clear();
}

type_map_square::~type_map_square()
{
}

// Resets a cell to the state generation starts from: water with no
// objects, outside every zone, passable, with a reserved path, no road or
// river, and every cost and distance at RMG_CLEARED_CELL_COST.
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
// they are all alike. The pointer is null only while the vector has never
// had storage. The test below says the same and also works where an iterator
// is not a pointer.
void type_map_square::remove(type_object* object)
{
    std::vector<type_object*>::iterator entry = std::find(m_objects.begin(), m_objects.end(), object);
    if (m_objects.capacity() != 0)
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
TAdventureObjectType type_map_square::get_trigger_type() const
{
    TObjectType* prototype = m_objects[0]->get_link()->m_prototype;
    return TAdventureObjectType(prototype->getType());
}

// A view of one level of the generator's map, for the passes that paint a
// single plane: zone terrain, islands, rock, roads and rivers.
type_random_map::type_random_map(type_map_square* items, i32 width, i32 height, i32 levels)
{
    m_mapItems = items;
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = false;
}

type_random_map::type_random_map(i32 width, i32 height, i32 levels)
{
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = true;
    m_mapItems = new type_map_square[m_mapWidth * m_mapHeight * m_numberLevels];
}

type_random_map::~type_random_map()
{
    if (m_ownsMapItems)
        delete[] m_mapItems;
}

void type_random_map::clear()
{
    type_map_square* mapItem = m_mapItems;
    i32 mapItemCount = m_mapHeight * m_mapWidth * m_numberLevels;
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
bool type_random_map::hasConnectedOutline(
    const std::vector<type_2d_vector>& outline, type_3d_point position,
    u8 allowEntrances, type_map_zone* zone, u8 requirePathClearance)
{
    u32 index;
    bool blocked = true;
    bool previouslyBlocked;
    bool foundBoundary = false;
    bool waterZone = zone->get_terrain() == eTerrainWater;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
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

// Marks the coast: every cell of land other than rock next to water
// (diagonals included) is flagged coastal, a flag the map file keeps.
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

// Measures how far each cell is from a start cell, for the connection paths
// of the start's zone. An entrance whose object blocks the way is not
// entered.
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
void type_random_map::floodConnectionCosts(type_3d_point position, bool waterZone)
{
    std::vector<i32> costs;
    std::vector<type_3d_point> positions;
    type_map_square* item = get_square(position);
    i32 zone = item->get_zone_number();
    i32 currentZone;
    type_3d_point currentPosition;
    type_3d_point nextPosition;
    i32 cost;
    i32 direction;
    i32 last;
    i32 currentCost;
    i32 first;
    i32 middle;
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
bool type_random_map::isPlacementBlocked(
    type_object_type_link* properties, type_3d_point position,
    i32 zoneIndex, u8 rejectObstacleFill)
{
    TObjectType& prototype = *properties->m_prototype;
    if (position.m_x < static_cast<i32>(prototype.getWidth()) - 1 || position.m_x >= m_mapWidth
        || position.m_y < static_cast<i32>(prototype.getHeight()) - 1 || position.m_y >= m_mapHeight)
        return true;
    u32 x = 0;
    u32 y = 0;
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
void type_random_map::clear_point(i32 x, i32 y, i32 level)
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
bool type_random_map::canPlaceObject(
    type_object_type_link* properties, type_3d_point position, type_map_zone* zone)
{
    type_3d_point entrance;
    type_map_square* item;
    TObjectType* prototype = properties->m_prototype;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
    if (isPlacementBlocked(properties, position, zoneIndex, RMG_ALLOW_OBSTACLE_ENTRANCES))
        return false;
    i32 objectType = prototype->getType();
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
void type_random_map::place_object(type_object* object, type_3d_point position)
{
    type_3d_point nearby;
    type_map_square* item;
    u32 x, y;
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
void type_random_map::setTileInfo(const TTilePoint& point, const TTileInfo& tile)
{
    type_map_square* item = get_square(point.x(), point.y());
    item->set_terrain(tile.m_terrain, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

// Changes only the terrain frame.
void type_random_map::setTileNum(const TTilePoint& point, u32 value)
{
    get_square(point.x(), point.y())->set_tile(value);
}

TTilePoint type_random_map::getDimensions() const
{
    return TTilePoint(m_mapWidth, m_mapHeight);
}

// The cell's terrain, frame and both flips.
TTerrainPlacementOp::TAbstractMap::TTileInfo type_random_map::getTileInfo(const TTilePoint& point) const
{
    type_map_square* item = get_square(point.x(), point.y());
    return TTileInfo(item->get_terrain(), item->get_tile_number(),
                           item->is_flipped_horizontal(), item->is_flipped_vertical());
}

TTerrainType type_random_map::getTileTerrainType(const TTilePoint& point) const
{
    type_map_square* item = get_square(point.x(), point.y());
    return item->get_terrain();
}

u32 type_random_map::getTileNum(const TTilePoint& point) const
{
    return get_square(point.x(), point.y())->get_tile_number();
}

// The road painter's view of the map (TRoadOp::TAbstractMap): each cell's
// road kind, frame and flips, and the terrain under it.

type_road_map::type_road_map(type_random_map* map)
{
    m_map = map;
}

void type_road_map::setTileRoadInfo(
    const TTilePoint& point, const TTileInfo& tile)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_road_tile(tile.m_type, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

void type_road_map::setTileRoadType(const TTilePoint& point, TRoadType value)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_road_type(value);
}

TTilePoint type_road_map::getDimensions() const
{
    return m_map->getDimensions();
}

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

TRoadType type_road_map::getTileRoadType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_road_type();
}

TTerrainType type_road_map::getTileTerrainType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_terrain();
}

// The river painter's view of the map (TRiverOp::TAbstractMap), as the
// road painter's, with the river marks that later rivers read.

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
void type_river_map::setTileRiverInfo(const TTilePoint& point, const TTileInfo& tile)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_river_tile(tile.m_type, tile.m_frame, tile.m_flipX, tile.m_flipY);
    item->set_water_source(tile.m_type != eRiverNone);
    if (tile.m_type != eRiverNone) {
        TRmgZoneBounds bounds;
        type_2d_point nearby;
        bounds.m_minimumX = max(static_cast<i32>(point.x()) - 1, 0);
        bounds.m_minimumY = max(static_cast<i32>(point.y()) - 1, 0);
        bounds.m_maximumX = min(static_cast<i32>(point.x()) + 2, m_map->get_width());
        bounds.m_maximumY = min(static_cast<i32>(point.y()) + 2, m_map->get_height());
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                item = m_map->get_square(nearby);
                item->set_river_adjacent(true);
            }
        }
        bounds.m_minimumX = max(static_cast<i32>(point.x()) - 2, 0);
        bounds.m_minimumY = max(static_cast<i32>(point.y()) - 2, 0);
        bounds.m_maximumX = min(static_cast<i32>(point.x()) + 3, m_map->get_width());
        bounds.m_maximumY = min(static_cast<i32>(point.y()) + 3, m_map->get_height());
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
void type_river_map::setTileRiverType(const TTilePoint& point, TRiverType value)
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    item->set_river_type(value);
    item->set_water_source(value != eRiverNone);
}

TTilePoint type_river_map::getDimensions() const
{
    return m_map->getDimensions();
}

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

TRiverType type_river_map::getTileRiverType(const TTilePoint& point) const
{
    type_map_square* item = m_map->get_square(point.x(), point.y());
    return item->get_river_type();
}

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
type_zone_def::type_zone_def()
{
}

type_zone_def::~type_zone_def()
{
}

// Draws one of the zone's allowed town types, each equally likely; with
// none allowed, the zone is neutral and nothing is drawn.
TTownType type_zone_def::choose_town()
{
    i32 available = 0;
    i32 town;
    for (town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town])
            ++available;
    }
    if (!available)
        return eTownNeutral;
    available = g_rmgDraw() % available;
    for (town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town] && --available < 0)
            return TTownType(town);
    }
    return eTownNeutral;
}

// Never called. The read-only search precedes the mutable one. They call the
// const and mutable subscripts respectively. Only the latter search has known
// callers.
const type_zone_connection* type_zone_def::find_connection(i32 destinationZone) const
{
    for (u32 i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination
            && m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

// The zone's connection to another template zone, or null.
type_zone_connection* type_zone_def::find_connection(i32 destinationZone)
{
    for (u32 i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination
            && m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

// A zone of the map being generated, made from a template zone. Its town
// type is drawn at once from the template's allowed towns; its size starts
// at the template's and its bounds are empty until calculateZoneBounds.
//
// Every call draws a random number when any town is allowed. For the zones
// create_zones makes itself the request says whether they do.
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
// HD+'s rules end the row at its eTownNeutral, so the draw is among the
// terrain's towns alone, and first give neutral creatures one time in
// ten (a number more from the sequence).
void type_map_zone::choose_dwelling_type(bool expanded, bool hdPlusRules)
{
    if (m_alignment != eTownNeutral) {
        m_creatureTownType = m_alignment;
    } else {
        i32 count;
        for (count = 0; count < RMG_TERRAIN_TOWN_CHOICE_COUNT; ++count) {
            if (hdPlusRules && g_rmgTerrainTownChoices[m_terrain][count] == eTownNeutral)
                break;
            // No entry can be both neutral and Conflux (see above).
            if (g_rmgTerrainTownChoices[m_terrain][count] == eTownNeutral && !expanded
                && g_rmgTerrainTownChoices[m_terrain][count] == eTownConflux)
                break;
        }
        if (!count)
            m_creatureTownType = eTownNeutral;
        else if (hdPlusRules
                 && g_rmgDraw() % RMG_HD_PLUS_NEUTRAL_ONE_IN
                     == RMG_HD_PLUS_NEUTRAL_ONE_IN - 1)
            m_creatureTownType = eTownNeutral;
        else
            m_creatureTownType = g_rmgTerrainTownChoices[m_terrain][g_rmgDraw() % count];
    }
}

// Chooses the zone's terrain: its town's terrain when the template asks for
// it and the zone has a town type, otherwise one of the template's allowed
// land terrains at random (subterranean only underground), and dirt when
// none is allowed. Underground, everything but lava becomes subterranean.
void type_map_zone::choose_terrain()
{
    if (m_templateZone->m_useNativeTerrain && m_alignment != eTownNeutral) {
        m_terrain = g_rmgTownNativeTerrains[m_alignment];
    } else {
        i32 count = 0;
        i32 terrain;
        for (terrain = 0; terrain < eTerrainWater; ++terrain) {
            if (m_templateZone->m_allowedTerrain[terrain]
                && (terrain != eTerrainSubterranean || m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL))
                ++count;
        }
        if (!count) {
            m_terrain = eTerrainDirt;
        } else {
            count = g_rmgDraw() % count;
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

type_map_zone::~type_map_zone()
{
}

// Starts the zone's row of the zone distance table: every template zone
// unreached, the zone itself at zero. Added zones (index past the template
// zones) have no column of their own.
void type_map_zone::init_zone_distances(i32 originalZones)
{
    m_zoneDistances.resize(originalZones);
    for (i32 column = originalZones; column--;)
        m_zoneDistances[column] = RMG_UNREACHED_COST;
    if (m_templateZone->m_zoneIndex >= originalZones)
        return;
    m_zoneDistances[m_templateZone->m_zoneIndex] = 0;
}

// Grows the zone's bounding rectangle over one map cell; the maximum
// edges are exclusive.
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
bool type_map_zone::is_adjacent(const type_map_zone& other) const
{
    i32 distance = getRmgDistance(m_levelPosition, other.m_levelPosition);
    i32 combinedSize = m_templateZone->m_size + other.m_templateZone->m_size;
    if (other.m_levelPosition.m_z != m_levelPosition.m_z) {
        if (combinedSize < distance)
            return false;
        i32 minimumSize = m_templateZone->m_size;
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
void type_object_type_link::update_perimeter()
{
    if (m_outline.size() > 0)
        return;
    type_2d_vector position(0, 0);
    for (position.m_x = 0; static_cast<u32>(-position.m_x) < m_prototype->getWidth(); --position.m_x) {
        if (!m_prototype->getBCellPassable(-position.m_x, 0) || m_prototype->getBCellTrigger(-position.m_x, 0))
            break;
    }
    if (position.m_x == -m_prototype->getWidth())
        return;
    position.m_y = 1;
    // Redundant.
    // The initial direction is overwritten before the first turn.
    i32 direction = RMG_DIRECTION_EAST;
    type_2d_vector start = position;
    type_2d_vector nearby;
    direction = RMG_DIRECTION_NORTH;
    do {
        m_outline.push_back(position);
        for (i32 attempts = 0; attempts < RMG_CARDINAL_DIRECTION_COUNT; ++attempts) {
            direction = (direction + RMG_TURN_LEFT) & TILE_DIRECTION_MASK;
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x > 0 || static_cast<u32>(-nearby.m_x) >= m_prototype->getWidth()
                || nearby.m_y > 0 || static_cast<u32>(-nearby.m_y) >= m_prototype->getHeight())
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
void type_object_type_link::buildOverlapPriorities()
{
    if (m_prioritiesInitialized)
        return;
    m_prioritiesInitialized = true;
    for (u32 x = 0; x < m_prototype->getWidth(); ++x) {
        i32 priority = !m_prototype->getBUnderlay();
        u32 y = 0;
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
type_map_def::type_map_def()
{
}

type_map_def::~type_map_def()
{
    for (i32 zone = 0; zone < m_zones.size(); ++zone)
        delete m_zones[zone];
}

// The template's zone with an rmg.txt zone number, or null.
type_zone_def* type_map_def::find_zone(i32 zoneIndex)
{
    for (i32 zone = 0; zone < m_zones.size(); ++zone) {
        if (m_zones[zone]->m_zoneIndex == zoneIndex)
            return m_zones[zone];
    }
    return NULL;
}

// Whether the template seats the players: enough human zones for the
// humans, then enough human and computer zones for everyone.
//
// Retail bug: two starting zones for the same player, or for none, count
// twice here but occupy one position in make_map, which can run out of
// positions.
bool type_map_def::hasPlayerSlots(i32 humanPlayers, i32 computerPlayers)
{
    u32 slot;
    i32 playerSlots = 0;
#if HOMM3_FIX_BUGS
    // Count each player once, and no zone without a player.
    bool counted[kNumPlayers];
    memset(counted, 0, sizeof(counted));
    const ERmgTemplateZoneKind kinds[2] = { RMG_TEMPLATE_HUMAN, RMG_TEMPLATE_COMPUTER };
    for (i32 kind = 0; kind < 2; ++kind) {
        for (slot = 0; slot < m_zones.size(); ++slot) {
            const i32 player = m_zones[slot]->m_playerIndex;
            if (m_zones[slot]->m_kind != kinds[kind] || player < 0 || counted[player])
                continue;
            counted[player] = true;
            ++playerSlots;
        }
        if (playerSlots < humanPlayers)
            return false;
    }
    return playerSlots >= humanPlayers + computerPlayers;
#else
    for (slot = 0; slot < m_zones.size(); ++slot)
        if (m_zones[slot]->m_kind == RMG_TEMPLATE_HUMAN)
            ++playerSlots;
    if (playerSlots < humanPlayers)
        return false;
    for (slot = 0; slot < m_zones.size(); ++slot)
        if (m_zones[slot]->m_kind == RMG_TEMPLATE_COMPUTER)
            ++playerSlots;
    return playerSlots >= humanPlayers + computerPlayers;
#endif
}

// An object the generator places. It counts as a use of its prototype, so
// save writes the prototype into the map's table, until the object is
// destroyed.
type_object::type_object(type_object_type_link* newProperties)
{
    m_properties = newProperties;
    ++m_properties->m_refCount;
    m_position.m_x = RMG_NO_POSITION;
    m_position.m_y = RMG_NO_POSITION;
    m_position.m_z = RMG_NO_POSITION;
    clearPlacementMarks();
}

type_object::~type_object()
{
    --m_properties->m_refCount;
}

// The trading post for snow has a type of its own in objects.txt and counts as the other one.
TRmgKind type_object::get_kind() const
{
    const TObjectType* prototype = m_properties->m_prototype;
    return TRmgKind(prototype->getType() == TRADING_POST_2 ? TRADING_POST : prototype->getType(),
        prototype->getExtra());
}

// Forgets how the object relates to the obstacle candidate the filler is
// scoring (see obstacle_weight).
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
void type_object::destroy() {}
bool type_object::finalize() { return true; }

// Writes the object record every object of the map file starts with:
//
//   x  y  level  prototype index (4 bytes)  5 zero bytes
//
// The subclasses follow it with their own fields.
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

void type_object::mirror()
{
    m_position.m_z = RMG_UNDERGROUND_LEVEL;
}

// A guard: a stack of one creature type.
type_monster::type_monster(type_object_type_link* properties, i32 count,
    i32 disposition, i32 objectId)
    : type_object(properties)
{
    m_count = count;
    m_disposition = disposition;
    m_objectId = objectId;
}

// The guard's record: from AB on its object id, then the count (2 bytes),
// the disposition, no message, may flee, grows, and two zero bytes.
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

// A town, owned by a player or neutral (-1), with or without a fort.
type_town::type_town(type_object_type_link* properties, i32 player,
    bool hasFort, i32 objectId)
    : type_object(properties)
{
    m_player = player;
    m_hasFort = hasFort;
    m_objectId = objectId;
}

void type_town::mirror()
{
    type_object::mirror();
    if (m_player >= 0)
        ++m_player;
}

// The town's record: from AB on its object id, the owner, four zero
// bytes, the fort, the spell masks (two from AB on, one before), no
// events.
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

// An object a player can flag: a mine, dwelling, lighthouse or shipyard.
// The generator leaves all of them unowned.
type_flaggable::type_flaggable(type_object_type_link* properties)
    : type_object(properties)
{
}

// The record: owner -1 (nobody) and three zero bytes.
void type_flaggable::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, -1);
    char reserved[kNumFlaggableObjectReserved];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// An artifact or a random artifact lying on the map.
type_random_artifact::type_random_artifact(type_object_type_link* properties)
    : type_object(properties)
{
}

// The record: one zero byte, no message and no guard.
void type_random_artifact::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, 0);
}

// A resource pile; the map file leaves its amount to the game (zero).
type_resource_lump::type_resource_lump(type_object_type_link* properties)
    : type_random_artifact(properties)
{
}

// The record: the artifact's byte, an amount of zero and four zero bytes.
void type_resource_lump::write(TAbstractFile* outfile, type_release_version version)
{
    type_random_artifact::write(outfile, version);
    write_long(outfile, 0);
    write_long(outfile, 0);
}

// A Pandora's box holding one reward: creatures, experience, gold or
// spells.
type_black_box::type_black_box(type_object_type_link* properties, const type_treasure_def& definition)
    : type_object(properties), m_variant(definition.get_kind().m_variant)
{
    m_creatureType = eCreatureNone;
    m_creatureCount = 0;
    m_experience = 0;
    memset(m_resources, 0, sizeof(m_resources));
}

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
    for (u32 i = 0; i < m_spells.size(); ++i)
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
type_key_tent::type_key_tent(type_object_type_link* properties,
    type_random_map_generator* generator, i32 value)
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
bool type_key_tent::finalize()
{
    if (m_generator->placeKeyTentGuard(this, m_value * 3 / 2))
        return true;
    m_generator->replaceObjectWithTreasure(this, m_value);
    return false;
}

// An artifact a seer hut asks for. It carries the hut (and the hut its
// reward) until create_quest finds a place for the hut.
t_quest_artifact::t_quest_artifact(type_object_type_link* properties,
    type_random_map_generator* generator, type_seer_hut* seerHut,
    const type_treasure_def* definition)
    : type_random_artifact(properties), m_generator(generator),
      m_seerHut(seerHut), m_definition(definition)
{
}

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
bool t_quest_artifact::finalize()
{
    if (m_generator->create_quest(this)) {
        m_seerHut = NULL;
        return true;
    }
    delete m_seerHut;
    m_seerHut = NULL;
    return false;
}

// A seer hut asking for one artifact, with one reward: experience,
// creatures or resources.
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

// A hero in a prison. The prison's factory reserves the hero; destroy
// gives the hero back when generation drops the prison.
type_hero::type_hero(type_object_type_link* properties,
    type_random_map_generator* generator, THeroID heroIndex, i32 experience,
    i32 objectId)
    : type_object(properties)
{
    m_generator = generator;
    m_heroIndex = heroIndex;
    m_experience = experience;
    m_objectId = objectId;
}

void type_hero::destroy()
{
    m_generator->set_hero_available(m_heroIndex);
}

void type_hero::mirror()
{
    type_object::mirror();
    m_heroIndex = m_generator->m_mirrorPrisoners.TwinOf(m_heroIndex);
}

// The obstacle filler takes the portal for one it has marked already
// (obstacle_weight), so scenery stands next to it as if it were not there.
type_mirror_portal::type_mirror_portal(type_object_type_link* properties,
    type_object_type_link* twinProperties)
    : type_object(properties)
{
    m_twinProperties = twinProperties;
    ++m_twinProperties->m_refCount;
    set_physical_overlap();
}

type_mirror_portal::~type_mirror_portal()
{
    --m_twinProperties->m_refCount;
}

void type_mirror_portal::mirror()
{
    type_object::mirror();
    std::swap(m_properties, m_twinProperties);
}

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
type_scholar::type_scholar(type_object_type_link* properties)
    : type_object(properties)
{
}

// The reward type and its value precede six reserved bytes.
void type_scholar::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, MAP_SCHOLAR_RANDOM_REWARD);
    write_char(outfile, 0);
    write_long(outfile, 0);
    write_short(outfile, 0);
}

type_shrine::type_shrine(type_object_type_link* properties)
    : type_object(properties)
{
}

// The game picks a random spell when the first byte is eSpellNone.
// The other three bytes are padding.
void type_shrine::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, eSpellNone);
    write_short(outfile, 0);
    write_char(outfile, 0);
}

type_spell_scroll::type_spell_scroll(type_object_type_link* properties, SpellID spell, i32 level)
    : type_object(properties)
{
    m_spell = spell;
    m_spellLevel = level;
}

TRmgKind type_spell_scroll::get_kind() const
{
    return TRmgKind(SPELL_SCROLL, m_spellLevel);
}

// The record: no message, then the spell as four bytes.
void type_spell_scroll::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    write_char(outfile, 0);
    write_uchar(outfile, m_spell);
    write_short(outfile, 0);
    write_char(outfile, 0);
}

type_witch_hut::type_witch_hut(type_object_type_link* properties,
                               u32 allowedSkills)
    : type_object(properties), m_allowedSkills(allowedSkills)
{
}

// The record: from AB on, the skills the hut may teach (4 bytes); RoE
// witch huts have none.
void type_witch_hut::write(TAbstractFile* outfile, type_release_version version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        write_ulong(outfile, m_allowedSkills);
}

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
type_treasure_def::type_treasure_def(
    TAdventureObjectType newObjectType, i32 newSubtype, i32 newValue, i32 newWeight)
{
    m_objectType = newObjectType;
    m_subtype = newSubtype;
    m_value = newValue;
    m_weight = newWeight;
}

bool type_treasure_def::is_linked() const { return false; }

i32 type_treasure_def::get_value(type_map_zone*, type_random_map_generator&) const
{
    return m_value;
}

type_object* type_treasure_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_object(properties);
}

type_artifact_def::type_artifact_def(TAdventureObjectType objectType, i32 value)
    : type_treasure_def(objectType, 0, value, 150)
{
}

type_object* type_artifact_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_random_artifact(properties);
}

// A Pandora's box of creatures of one type: as many as the creature level's
// value buys at the creature's AI value, rounded to a round number (to tens
// above 50, to fives above 12, to twos above 5).
type_black_box_creature_def::type_black_box_creature_def(TCreatureType newCreatureType, i32 level)
    : type_treasure_def(BLACK_BOX, 0, -1, 3)
{
    m_creatureType = newCreatureType;
    i32 value = g_rmgCreatureValueByLevel[level];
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
i32 type_black_box_creature_def::get_value(
    type_map_zone* zone, type_random_map_generator& generator) const
{
    TTownType alignment = akCreatureTypeTraits[m_creatureType].townType;
    if (alignment != zone->get_dwelling_type())
        return RMG_TREASURE_NOT_OFFERED;
    i32 value = akCreatureTypeTraits[m_creatureType].AI_value * m_creatureCount;
    i32 zoneCount = 0;
    i32 alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator.get_castle_count(alignment);
    zoneCount = generator.get_castle_count();
    if (zoneCount > 0)
        value += value * alignmentCount / zoneCount;
    return value;
}

type_object* type_black_box_creature_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties, *this);
    object->add_creatures(m_creatureType, m_creatureCount);
    return object;
}

// The experience, gold and spells boxes.
type_black_box_experience_def::type_black_box_experience_def(i32 experience)
    : type_treasure_def(BLACK_BOX, 0, experience * 12 / 10, 20)
{
    this->m_experience = experience;
}

type_object* type_black_box_experience_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties, *this);
    object->add_experience(m_experience);
    return object;
}

type_black_box_gold_def::type_black_box_gold_def(i32 gold)
    : type_treasure_def(BLACK_BOX, 0, gold, 5)
{
    this->m_gold = gold;
}

type_object* type_black_box_gold_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties, *this);
    object->addResource(GOLD, m_gold);
    return object;
}

type_black_box_spells_def::type_black_box_spells_def(i32 value, i32 minimumLevel, i32 maximumLevel, TSpellSchool schoolMask)
    : type_treasure_def(BLACK_BOX, 0, value, 2)
{
    this->m_minimumLevel = minimumLevel;
    this->m_maximumLevel = maximumLevel;
    this->m_schoolMask = schoolMask;
}

// The box holds every spell of its levels and schools that maps do not
// disable by default, highest level first.
type_object* type_black_box_spells_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    type_black_box* object = new type_black_box(properties, *this);
    const TRmgExtension::SpellPool* pool = generator.spellPool();
    i32 spell;
    for (i32 level = m_maximumLevel; level >= m_minimumLevel; --level) {
        for (spell = 0; spell < kNumSpells; ++spell) {
            const TSpellTraits& traits = akSpellTraits[spell];
            if (pool ? !pool->boxes[spell] : (traits.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0)
                continue;
            if (generator.spellLevel(static_cast<SpellID>(spell)) != level)
                continue;
            if (!(traits.m_school & m_schoolMask))
                continue;
            object->add_spell(static_cast<SpellID>(spell));
        }
    }
    return object;
}

// A flaggable treasure; the creature dwellings are the only kind.
type_flaggable_def::type_flaggable_def(TAdventureObjectType objectType, i32 subtype, i32 value, i32 weight)
    : type_treasure_def(objectType, subtype, value, weight)
{
}

type_object* type_flaggable_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_flaggable(properties);
}

type_map_dwelling_def::type_map_dwelling_def(i32 subtype, TAdventureObjectType objectType)
    : type_flaggable_def(objectType, subtype, -1, objectType == CREATURE_GENERATOR_4 ? 20 : 40)
{
    std::fill(m_prices, m_prices + kNumTownTypes + 1, RMG_TREASURE_NOT_OFFERED);
}

static const TCreatureType* dwellingRow(i32 type, i32 subtype)
{
    if (type == CREATURE_GENERATOR_1 && u32(subtype) < ERA_CREATURE_GENERATOR_1_TYPE_COUNT)
        return &gCreatureGenerator1Types[subtype];
    if (type == CREATURE_GENERATOR_4 && u32(subtype) < CREATURE_GENERATOR_4_TYPE_COUNT)
        return gCreatureGenerator4Types[subtype];
    if (!g_rmgExtension)
        return NULL;
    const TRmgExtension::Dwellings& rows = g_rmgExtension->m_extraDwellings;
    const TRmgExtension::Dwellings::const_iterator at = rows.find(TRmgKind(type, subtype));
    return at == rows.end() ? NULL : at->second;
}

void type_map_dwelling_def::preparePrices(const type_random_map_generator& generator)
{
    std::fill(m_prices, m_prices + kNumTownTypes + 1, RMG_TREASURE_NOT_OFFERED);
    const TRmgExtension* mods = generator.extension();
    const TCreatureType* row = dwellingRow(m_objectType, m_subtype);
    if (row && mods && mods->m_priceDwelling)
        mods->m_priceDwelling(get_kind(), m_value, row, generator, m_prices);
}

// A creature dwelling is offered, like a creature box, only in zones of
// its creatures' town. Its value is a week's growth at the creatures' AI
// value, raised like the box's by the share of main towns of the type, plus
// half the AI value for each such town:
//
//   value = AI value * growth * (1 + towns of the type / all main towns)
//           + AI value * towns of the type / 2
i32 type_map_dwelling_def::get_value(type_map_zone* zone, type_random_map_generator& generator) const
{
    if (generator.extension()) {
        const i32 index = zone->get_dwelling_type() + 1;
        return u32(index) <= kNumTownTypes ? m_prices[index] : RMG_TREASURE_NOT_OFFERED;
    }
    const TCreatureType* row = dwellingRow(m_objectType, m_subtype);
    if (!row || u32(row[0]) >= kNumCreatureAndSiegeWeaponTypes)
        return RMG_TREASURE_NOT_OFFERED;
    const TCreatureType creatureType = row[0];
    const TCreatureTypeTraits& creature = akCreatureTypeTraits[creatureType];
    i32 growth = creature.growthRate;
    TTownType alignment = creature.townType;
    if (alignment != zone->get_dwelling_type())
        return RMG_TREASURE_NOT_OFFERED;

    const i32 ai = creature.AI_value;
    i32 value = ai * growth;
    i32 zoneCount = 0;
    i32 alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator.get_castle_count(alignment);
    zoneCount = generator.get_castle_count();
    if (zoneCount > 0)
        value += value * alignmentCount / zoneCount;
    value += ai * alignmentCount / 2;
    return value;
}

type_resource_lump_def::type_resource_lump_def(TAdventureObjectType objectType, i32 subtype, i32 value, i32 weight)
    : type_treasure_def(objectType, subtype, value, weight)
{
}

type_object* type_resource_lump_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_resource_lump(properties);
}

type_prison_def::type_prison_def(i32 experience, i32 value)
    : type_treasure_def(PRISON, 0, value, 30)
{
    this->m_experience = experience;
}

// A prison reserves a hero the map does not use yet (pick_hero); with none
// left there is no prison. The prisons of a mirrored map draw from a
// smaller pool, a hero for each level.
type_object* type_prison_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    THeroID heroIndex = generator.m_mirrored ? generator.m_mirrorPrisoners.Draw()
                                             : generator.pick_hero();
    if (heroIndex == eHeroNone)
        return NULL;
    return new type_hero(properties, &generator,
        heroIndex, m_experience, generator.getNextObjectId());
}

type_scholar_def::type_scholar_def()
    : type_treasure_def(SCHOLAR, 0, 1500, 100)
{
}

type_object* type_scholar_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_scholar(properties);
}

type_shrine_def::type_shrine_def(TAdventureObjectType newObjectType, i32 newValue)
    : type_treasure_def(newObjectType, 0, newValue, 100)
{
}

type_object* type_shrine_def::create_object(type_object_type_link* properties,
    type_random_map_generator&, type_map_zone*) const
{
    return new type_shrine(properties);
}

type_witch_hut_def::type_witch_hut_def()
    : type_treasure_def(WITCH_HUT, 0, 1500, 80)
{
}

type_object* type_witch_hut_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    u32 skills = RMG_WITCH_HUT_ALLOWED_SKILLS;
    if (generator.m_hdPlusRules)
        skills = HD_PLUS_WITCH_HUT_SKILLS;
    else if (g_rmgOfPlugins)
        skills = RMG_WITCH_HUT_PLUGIN_SKILLS;
    return new type_witch_hut(properties, skills);
}

// The seer hut treasures: the hut stands for its reward of creatures,
// experience or gold, and the treasure drawn is the artifact it asks for
// (a random artifact carrying the hut). Each is tied to one seer hut
// prototype (questIndex) and offered only while that prototype is the
// generator's current one and enough quest artifacts are left. The value is
// the reward's less 2000, times two thirds.
type_quest_creature_def::type_quest_creature_def(TCreatureType creatureType, i32 level, i32 questIndex)
    : type_black_box_creature_def(creatureType, level)
{
    m_objectType = SEER;
    m_subtype = questIndex;
}

i32 type_quest_creature_def::get_value(type_map_zone* zone, type_random_map_generator& generator) const
{
    if (generator.get_seer_hut_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator.isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    i32 value = type_black_box_creature_def::get_value(zone, generator);
    return (value - 2000) * 2 / 3;
}

bool type_quest_creature_def::is_linked() const { return true; }

type_object* type_quest_creature_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator.selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, &generator, seerHut, this);
    seerHut->add_creatures(m_creatureType, m_creatureCount);
    return object;
}

type_quest_experience_def::type_quest_experience_def(i32 experience, i32 questIndex)
    : type_treasure_def(SEER, questIndex, (experience - 2000) * 2 / 3, 10)
{
    this->m_experience = experience;
}

i32 type_quest_experience_def::get_value(type_map_zone*, type_random_map_generator& generator) const
{
    if (generator.get_seer_hut_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator.isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_quest_experience_def::is_linked() const { return true; }

type_object* type_quest_experience_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator.selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, &generator, seerHut, this);
    seerHut->add_experience(m_experience);
    return object;
}

type_quest_gold_def::type_quest_gold_def(i32 gold, i32 questIndex)
    : type_treasure_def(SEER, questIndex, (gold - 2000) * 2 / 3, 10)
{
    this->m_gold = gold;
}

i32 type_quest_gold_def::get_value(type_map_zone*, type_random_map_generator& generator) const
{
    if (generator.get_seer_hut_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator.isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_quest_gold_def::is_linked() const { return true; }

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
// spells that has a school and that maps do not disable by default.
type_spell_scroll_def::type_spell_scroll_def(i32 newSpellLevel, i32 newValue)
    : type_treasure_def(SPELL_SCROLL, 0, newValue, 30)
{
    m_spellLevel = newSpellLevel;
}

type_object* type_spell_scroll_def::create_object(type_object_type_link* properties,
    type_random_map_generator& generator, type_map_zone*) const
{
    if (const TRmgExtension::SpellPool* pool = generator.spellPool()) {
        if (u32(m_spellLevel) > TRmgExtension::SpellPool::MaxScrollLevel)
            return NULL;
        const std::vector<SpellID>& spells = pool->scrolls[m_spellLevel];
        if (spells.empty())
            return NULL;
        return new type_spell_scroll(properties, spells[g_rmgDraw() % spells.size()], m_spellLevel);
    }
    i32 count = 0;
    const TSpellTraits* traits;
    i32 spell;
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
    count = g_rmgDraw() % count;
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
    return new type_spell_scroll(properties, static_cast<SpellID>(spell), m_spellLevel);
}

// A keymaster's tent of one colour, offered only while that colour is the
// generator's next free one.
type_key_tent_def::type_key_tent_def(i32 subtype, i32 value)
    : type_treasure_def(BORDER_TENT, subtype, value, 10)
{
}

i32 type_key_tent_def::get_value(type_map_zone*, type_random_map_generator& generator) const
{
    if (generator.get_border_tent_index() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_key_tent_def::is_linked() const { return true; }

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
type_treasure_block::type_treasure_block()
    : m_map(RMG_TREASURE_GROUP_MAP_SIZE, RMG_TREASURE_GROUP_MAP_SIZE, 1)
{
    m_hasGuard = false;
    m_ready = false;
    clear();
}

// Empties the group without deleting its objects: the scratch map is reset
// and every cell is plain dirt again.
void type_treasure_block::clear()
{
    i32 count;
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
void type_treasure_block::destroy()
{
    for (u32 index = 0; index < m_objects.size(); ++index) {
        m_objects[index]->destroy();
        delete m_objects[index];
    }
    clear();
}

// Marks the group ready to place and flags its outline cells on the
// scratch map.
void type_treasure_block::mark_perimeter()
{
    m_ready = true;
    for (u32 index = 0; index < m_outline.size(); ++index) {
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
bool type_treasure_block::place_monster(type_object* guard)
{
    update_perimeter();

    u32 index;
    type_object* object;
    type_3d_point entrance;
    TTilePoint triggerCell;
    type_3d_point position;
    type_2d_point scanPosition;
    i32 direction;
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
    index = g_rmgDraw() % m_outline.size();
    guardPosition.m_x = m_outline[index].m_x;
    guardPosition.m_y = m_outline[index].m_y;
    place_object(guard, guardPosition);
    triggerCell = prototype->getTriggerLoc();
    guardPosition.m_x -= triggerCell.x();
    guardPosition.m_y -= triggerCell.y();

    type_2d_point point;
    i32 guardType = guardProperties->m_prototype->getType();
    for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
        point = guardPosition + g_rmgDirections[direction];
        item = m_map.get_square(point);
        if (!item->is_passable())
            continue;
        if (guardType == BORDER_GUARD && item->get_should_be_blocked())
            continue;
        item->set_should_be_passable(true);
        i32 fanDirection;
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
bool type_treasure_block::object_fits(type_object_type_link* properties,
    type_3d_point position)
{
    TObjectType* prototype = properties->m_prototype;
    i32 objectType = prototype->getType();
    i32 direction;
    TTilePoint trigger;
    type_2d_point origin;
    type_2d_point nearby;
    type_object* neighbor;
    i32 neighborType;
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
bool type_treasure_block::place_treasure(type_object* object)
{
    TRmgZoneBounds bounds;
    type_object_type_link* properties = object->get_link();
    TObjectType* prototype = properties->m_prototype;
    type_2d_vector trigger;
    TTilePoint triggerCell;
    u32 index;
    type_object* existing;
    TObjectType* existingPrototype;
    i32 existingType;
    bounds.m_minimumX = prototype->getWidth() + 2;
    bounds.m_minimumY = prototype->getHeight() + 2;
    bounds.m_maximumX = m_map.get_width() - 3;
    bounds.m_maximumY = m_map.get_height() - 3;
    triggerCell = prototype->getTriggerLoc();
    trigger.m_x = triggerCell.x();
    trigger.m_y = triggerCell.y();
    type_3d_point entrance;
    type_3d_point position;
    i32 direction;
    i32 first;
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
    index = g_rmgDraw() % candidates.size();
    position = candidates[index];
    place_object(object, position);
    return true;
}

// Whether every object of the group disappears when visited.
bool type_treasure_block::objectsAllowEntrances() const
{
    u32 index;
    i32 objectType;
    for (index = 0; index < m_objects.size(); ++index) {
        type_object* object = m_objects[index];
        objectType = object->get_link()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    return true;
}

// Adds an object to the group at a point of the scratch map.
void type_treasure_block::place_object(type_object* object, type_2d_point point)
{
    m_objects.push_back(object);
    m_map.place_object(object, type_3d_point(point.m_x, point.m_y, 0));
}

// The group's extent on its scratch map: every cell that is not open,
// reserved ground, so footprints, entrances and the ground kept clear of
// paths around guard requests.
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
    // Redundant.
    // The initial direction is overwritten before the first turn.
    i32 direction = RMG_DIRECTION_EAST;
    type_2d_vector start = position;
    type_2d_vector nearby;
    direction = RMG_DIRECTION_SOUTH;
    do {
        m_outline.push_back(position);
        for (i32 attempts = 0; attempts < RMG_CARDINAL_DIRECTION_COUNT; ++attempts) {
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

namespace {

// HD+'s seed: the time of generation in UTC, to the second, with the
// second scrambled and the year in the low bits:
//
//     bit 31   30 ..................................... 6   5 4   3 .. 0
//          0   ((day of year * 24 + hour) * 60 + minute)   r2    year - 2017
//              * 60 + (second ^ r1), 25 bits
//
// r1 (1 to 59) and r2 (0 to 3) do not come from the map's sequence.
enum ERmgTimeSeed {
    RMG_SEED_R1_VALUES = 59,
    RMG_SEED_R2_VALUES = 4,
    RMG_SEED_R2_SHIFT = 4,
    RMG_SEED_TIME_SHIFT = 6,
    RMG_SEED_TIME_MASK = 0x1ffffff,
    RMG_SEED_YEAR_MASK = 15,
    RMG_SEED_FIRST_YEAR = 2017,
    // Without a calendar the clock itself, its sign bit cleared.
    RMG_SEED_CLOCK_MASK = 0x7fffffff
};

i32 TimeSeed()
{
    const time_t now = platform::currentTime();
    const tm* utc = gmtime(&now);
    const u32 ticks = platform::milliseconds();
    const i32 r1 = 1 + static_cast<i32>(ticks % RMG_SEED_R1_VALUES);
    const i32 r2 = static_cast<i32>((ticks / RMG_SEED_R1_VALUES) % RMG_SEED_R2_VALUES);
    if (!utc)
        return static_cast<i32>(now) & RMG_SEED_CLOCK_MASK;
    const i32 minutes = (utc->tm_yday * 24 + utc->tm_hour) * 60 + utc->tm_min;
    const i32 seconds = (minutes * 60 + (utc->tm_sec ^ r1)) & RMG_SEED_TIME_MASK;
    return (seconds << RMG_SEED_TIME_SHIFT) | (r2 << RMG_SEED_R2_SHIFT)
        | ((utc->tm_year + 1900 - RMG_SEED_FIRST_YEAR) & RMG_SEED_YEAR_MASK);
}

} // namespace

i32 g_lastRandomMapSeed = RMG_NO_SEED;

// The part of the generator the random map and the map editor's object
// placer share: the map, the object prototypes and the obstacle filler.
// The random numbers are seeded from the clock here, so no two maps come
// out alike. HD+'s generator seeds from the time of generation (TimeSeed).
// Any seed but RMG_NO_SEED takes the place of the time.
t_abstract_random_generator::t_abstract_random_generator(i32 width, i32 height, i32 levels,
    type_progress_bar* progress, i32 additionalSteps, type_release_version version,
    bool timeSeed, i32 seed)
    : m_map(width, height, levels)
{
    m_progress = progress;
    m_mapVersion = version;
    if (progress)
        progress->set_max_value(progress->get_max_value() + additionalSteps + RMG_PROTOTYPE_LOAD_PROGRESS);
    if (seed != RMG_NO_SEED)
        m_randomSeed = seed;
    else if (timeSeed)
        m_randomSeed = TimeSeed();
    else
        m_randomSeed = platform::currentTime();
    g_lastRandomMapSeed = m_randomSeed;
    g_rmgSeed(m_randomSeed);
    loadObjectPrototypes();
}

// Loads objects.txt and files each prototype under its type's base type (so
// AB's second set of terrain obstacles goes under the first set's types).
// Objects newer than the map's format are left out. Monsters are sorted by
// creature type. Then rand_trn.txt binds the obstacle placement rules.
void t_abstract_random_generator::loadObjectPrototypes()
{
    // The mods have a table of their own, and their objects need the newest format of maps.
    if (g_rmgExtension && m_mapVersion >= RMG_MAP_SHADOW_OF_DEATH)
        m_objectsTxt.m_objectTypes = g_rmgExtension->m_prototypes;
    else
        m_objectsTxt.load("objects.txt");
    u32 index = 0;
    for (; index < m_objectsTxt.m_objectTypes.size(); ++index) {
        i32 type = m_objectsTxt.m_objectTypes[index].getType();
        if ((m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && type >= CLOVER_FIELD_2)
            || (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && type >= MAX_EVENT_TYPE))
            continue;
        if (m_mapVersion < RMG_MAP_SHADOW_OF_DEATH
            && (type == LITH_TWOWAY || type == LITH_ONEWAY_ENTRANCE || type == LITH_ONEWAY_EXIT)
            && m_objectsTxt.m_objectTypes[index].getExtra() >= PRE_SOD_MONOLITH_SUBTYPE_COUNT)
            continue;
        if (type >= 0 && type < ADVENTURE_OBJECT_TRAIT_COUNT) {
            type_object_type_link* properties =
                new type_object_type_link(&m_objectsTxt.m_objectTypes[index]);
            type = akAdvObjectTypeTraits[type].m_baseType;
            m_objectPrototypes[type].push_back(properties);
        }
    }
    // Exchange sort of the monsters by subtype; it swaps the prototypes the
    // links point to, not the links. Retail bug: with no monster prototype,
    // size() - 1 wraps to the largest unsigned value and the outer loop
    // makes four billion empty passes.
    for (index = 0; index < m_objectPrototypes[MONSTER].size() - 1; ++index) {
        for (u32 second = index + 1; second < m_objectPrototypes[MONSTER].size(); ++second) {
            if (m_objectPrototypes[MONSTER][index]->m_prototype->getExtra() > m_objectPrototypes[MONSTER][second]->m_prototype->getExtra()) {
                std::swap(m_objectPrototypes[MONSTER][index]->m_prototype, m_objectPrototypes[MONSTER][second]->m_prototype);
            }
        }
    }
    read_weights();
    if (m_progress)
        m_progress->increment(RMG_PROTOTYPE_LOAD_PROGRESS);
}

t_abstract_random_generator::~t_abstract_random_generator()
{
    i32 i;
    i32 j;
    for (i = 0; i < m_objects.size(); ++i)
        delete m_objects[i];
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i)
        for (j = 0; j < m_objectPrototypes[i].size(); ++j)
            delete m_objectPrototypes[i][j];
}

namespace {
// Whether a spreadsheet field holds something: not null, not empty and not
// starting with a space.
static bool isRmgTemplateFieldSet(const char* value)
{
    return value && value[0] && value[0] != ' ';
}
} // namespace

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
void t_abstract_random_generator::read_weights()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "rand_trn.txt");
    i32 row = RMG_FIRST_DATA_ROW;
    std::vector<TAdventureObjectType> objectTypes;
    std::vector<TTerrainType> terrains;
    std::vector<i32> subtypes;
    TAdventureObjectType objectType;
    TTerrainType terrain;
    i32 subtype;
    for (; row < sheet->GetNumberOfRows();) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        if (values[0][0] == ' ' || !values[0][0])
            break;
        type_obstacle_weight rule;
        rule.m_index = row - RMG_FIRST_DATA_ROW;
        objectType = static_cast<TAdventureObjectType>(atoi(values[RMG_PLACEMENT_COLUMN_OBJECT_TYPE]));
        subtype = atoi(values[RMG_PLACEMENT_COLUMN_SUBTYPE]);
        terrain = static_cast<TTerrainType>(atoi(values[RMG_PLACEMENT_COLUMN_TERRAIN]));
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
    i32 ruleCount = m_placementRules.size();
    i32 index;
    i32 match;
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
    ResourceManager::Dispose(sheet);

    std::vector<type_obstacle_weight*> rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    std::vector<i32> subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    i32 mappedType;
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
}

// Never called.
// An obstacle must cover at least one passable tile. Every impassable
// part of its footprint on the map must fit the terrain and spare paths.
bool t_abstract_random_generator::obstacle_fits(
    TObjectType* prototype, type_3d_point position)
{
    u32 column = 0;
    u32 row = 0;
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
// must lie on ground its prototype allows and off the reserved paths, or the
// place is RMG_PLACEMENT_INVALID. The score is the sum of the rule's scores
// for each kind of ground under those cells; below
// RMG_PLACEMENT_MINIMUM_TERRAIN_SCORE that sum is returned, and without any
// ground scoring above zero the place gets
// RMG_PLACEMENT_NO_TERRAIN_PREFERENCE. Then each object already on the map
// under the obstacle's picture or next to its impassable cells adds the
// rule's score for that object's rule: its blocked score when the obstacle
// stands on it, else its adjacent score. A place where the obstacle's
// picture would be drawn both in front of and behind one object (judged by
// the overlap depths of buildOverlapPriorities) is invalid, as is standing
// on an object without a rule. (Because of the bug below, no cell keeps its
// blocked mark, so the blocked scores never apply.)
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
i32 t_abstract_random_generator::obstacle_weight(
    type_object_type_link* properties, type_3d_point position)
{
    const u32 adjacentMark = 1;
    const u32 overlapMark = 2;
    const u32 blockedMark = 4;
    TObjectType* prototype = properties->m_prototype;
    u32 column = 0;
    u32 row = 0;
    type_3d_point cell;
    type_map_square* item;
    std::vector<type_object*> affected;
    u8 terrainSeen[kNumTerrainTypes];
    type_2d_point nearCell;
    u32 marks[OBJECT_MASK_WIDTH + 2][OBJECT_MASK_HEIGHT + 2];
    TRmgZoneBounds nearBounds;
    i32 index;
    i32 score;
    i32 ruleIndex;
    bool hasPositiveTerrain;
    type_obstacle_weight* rule;
    type_object* object;
    bool wasTouched;
    i32 priority;
    i32 objectPriority;
    u32 mark;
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
            // the adjacent bit, dropping its overlap and blocked bits. An
            // object under the obstacle's impassable cells therefore counts
            // only as a neighbour: the blocked scores, the drawing order
            // test there and the rejection of objects without a rule never
            // apply.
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
void t_abstract_random_generator::place_obstacle(type_3d_point position, i32 progressSteps)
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
        std::vector<i32> weights;
        TAdventureObjectType type;
        // Unused.
        std::vector<TAdventureObjectType> objectTypes;
        type_object_type_link* properties;
        TObjectType* prototype;
        type_3d_point candidatePosition;
        i32 score;
        i32 totalWeight = 0;
        i32 index;
        i32 slot;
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
        totalWeight = g_rmgDraw() % totalWeight;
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
        bounds.m_minimumX = max(candidatePosition.m_x - static_cast<i32>(prototype->getWidth()), 0);
        bounds.m_minimumY = max(candidatePosition.m_y - static_cast<i32>(prototype->getHeight()), 0);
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
void t_abstract_random_generator::place_obstacles()
{
    type_3d_point position;
    i32 progressSteps;
    type_map_square* item = m_map.get_square(0, 0);
    i32 count = 0;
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
inline i32 type_random_map_generator::get_castle_count(TTownType town) const
{
    return m_primaryTownZoneCountsByAlignment[town];
}

inline i32 type_random_map_generator::get_border_tent_index() const
{
    return m_nextKeyTentColor;
}

// The next object id, for a prison, guard or town.
inline i32 type_random_map_generator::getNextObjectId()
{
    return m_nextObjectId++;
}

inline i32 type_random_map_generator::get_seer_hut_index() const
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
// The original never sets the next keymaster's tent colour: the first
// border guard took its colour from leftover memory, and a seed did not
// give the same map twice.
type_random_map_generator::type_random_map_generator(
    const type_map_generator& request, type_progress_bar* progress)
    : t_abstract_random_generator(request.m_width, request.m_height,
        request.m_mirrored ? i32(MAP_LEVELS_SURFACE_ONLY) : request.m_levels,
        progress, request.m_width * request.m_height + RMG_STAGES_PROGRESS, request.m_mapVersion,
        request.m_hdPlusRules, request.m_seed),
      m_nextObjectId(1),
      m_humanPlayerCount(request.m_mirrored ? max(request.m_humanPlayerCount / MIRROR_COPIES, 1)
                                            : request.m_humanPlayerCount),
      m_humanTeamCount(request.m_humanTeamCount),
      m_computerPlayerCount(request.m_mirrored ? request.m_computerPlayerCount / MIRROR_COPIES
                                               : request.m_computerPlayerCount),
      m_computerTeamCount(request.m_computerTeamCount),
      m_questArtifactPoolLow(false),
      m_waterContent(TRmgWaterContent::resolve(request.m_waterContent)),
      m_monsterStrength(TRmgMonsterStrength::fromAdjustment(request.m_monsterStrength)),
      m_templateFile(request.m_templateFile),
      m_roadType(request.m_roadType),
      m_mapName(request.m_mapName),
      m_teamsByColour(request.m_teamsByColour),
      m_addedZonesDrawTowns(request.m_addedZonesDrawTowns),
      m_hdPlusRules(request.m_hdPlusRules),
      m_leftOutObjects(request.m_leftOutObjects),
      m_mirrored(request.m_mirrored),
      m_hiddenSeed(RMG_NO_SEED)
{
    memcpy(m_teamOfColour, request.m_teamOfColour, sizeof(m_teamOfColour));
    m_reservesStartingHeroes = request.m_reservesStartingHeroes;
    memset(m_reservedHeroes, 0, sizeof(m_reservedHeroes));
    memset(m_fixedHumanPlayers, 0, sizeof(m_fixedHumanPlayers));
    for (i32 seat = 0; seat < kNumPlayers; ++seat) {
        // On a mirrored map the generator sees one colour of each pair of
        // seats. The HD mod takes the seat's number for it, so that a person
        // from the fifth seat on would have no place on the map.
        if (request.m_isHumanSeat[seat]) {
            u8& fixed = m_fixedHumanPlayers[m_mirrored ? seat / MIRROR_COPIES : seat];
            fixed = static_cast<u8>(fixed | (m_mirrored ? 1 << (seat % MIRROR_COPIES) : 1));
        }
        m_townChoices[seat] = request.m_townChoices[seat];
        const THeroID chosen = request.m_heroChoices[seat];
        if (chosen >= 0 && chosen < kNumHeroes) {
            m_reservedHeroes[chosen] = true;
            m_mirrorPrisoners.Reserve(chosen);
        }
    }
    loadTemplates();
    if (m_mirrored)
        nameMirrorPortals();
    if (m_templates.size() == 0)
        return;
    m_nextSeerHutPrototypeIndex = 0;
    m_nextKeyTentColor = 0;
    memset(m_usedQuestArtifacts, 0, sizeof(m_usedQuestArtifacts));
    memset(m_disabledHeroes, 0, sizeof(m_disabledHeroes));
    memset(m_objectCountByType, 0, sizeof(m_objectCountByType));
    initializeObjectGenerators();
    i32 i;
    for (i = 0; i < kNumHeroes; ++i) {
        if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE && g_rmgExtension) {
            m_disabledHeroes[i] = !g_rmgExtension->m_heroPool[i];
            continue;
        }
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
    if (extension())
        for (i = 0; i < extension()->m_typeLimits.size(); ++i) {
            const TRmgExtension::TypeLimit& limit = extension()->m_typeLimits[i];
            i32& map = g_rmgMapCountLimits[limit.m_objectType];
            i32& zone = g_rmgZoneCountLimits[limit.m_objectType];
            if (limit.m_map != TRmgKindRule::OfGame)
                map = limit.m_map;
            if (limit.m_zone != TRmgKindRule::OfGame)
                zone = limit.m_zone;
            // Only an explicit zone setting moves its count from the
            // type to the individual subtypes (0x1003201E).
            zone = limit.m_zonePerKind ? map : min(zone, map);
        }
    if (m_mirrored) {
        // The game keeps so many visits of each of these for the whole map.
        static const TAdventureObjectType halved[] = {
            ARENA, BOAT, DEAD_GUY, DEFENSE_TOWER, GARDEN_OF_REVELATION, LEAN_TO,
            LIBRARY, MAGIC_SCHOOL, MAGIC_SPRING, MERC_CAMP, MYSTICAL_GARDEN,
            POWER_SCHOOL, TRAINING_GROUNDS, TREE_OF_KNOWLEDGE, WAR_SCHOOL
        };
        for (i = 0; i < static_cast<i32>(sizeof(halved) / sizeof(halved[0])); ++i)
            g_rmgMapCountLimits[halved[i]] /= MIRROR_COPIES;
        g_rmgMapCountLimits[OBELISK] = 0;
        g_rmgZoneCountLimits[OBELISK] = 0;
    }
}

namespace {

// One of the two names in the border guard column of a way across:
//
//     t5     a two-way portal of kind 5       o entrance   s gate
//     or1    an entrance named 1              e exit       t two-way
//     r1     whatever fits, named 1
const char* ParseMirrorPortalKind(const char* text, TRmgMirrorPortalKind& kind)
{
    kind.m_objectType = NOTHING;
    kind.m_named = false;
    kind.m_colour = 0;
    switch (tolower(static_cast<u8>(*text))) {
    case 'e': kind.m_objectType = LITH_ONEWAY_EXIT; break;
    case 'o': kind.m_objectType = LITH_ONEWAY_ENTRANCE; break;
    case 's': kind.m_objectType = UNDERGROUND_GATE; break;
    case 't': kind.m_objectType = LITH_TWOWAY; break;
    }
    if (kind.m_objectType != NOTHING)
        ++text;
    if (*text == 'r' || *text == 'R') {
        kind.m_named = kind.m_objectType != UNDERGROUND_GATE;
        ++text;
    }
    while (*text >= '0' && *text <= '9')
        kind.m_colour = kind.m_colour * 10 + *text++ - '0';
    return text;
}

// The whole column: "x o0 o1", or "o0 o1" for a way without a road.
TRmgMirrorPortal ParseMirrorPortal(const char* text)
{
    TRmgMirrorPortal portal;
    portal.m_hasRoad = *text == 'r' || *text == 'R' || *text == 'x' || *text == 'X';
    if (portal.m_hasRoad) {
        ++text;
        if (*text)
            ++text;
    }
    text = ParseMirrorPortalKind(text, portal.m_sides[MAP_LEVEL_SURFACE]);
    if (*text)
        ++text;
    ParseMirrorPortalKind(text, portal.m_sides[MAP_LEVEL_UNDERGROUND]);
    return portal;
}

} // namespace

// Gives the named portals of a mirrored map their numbers and notes the
// colours that lead across. HD draws the numbers from the clock, so a seed
// gives other portals each time; here they come from the seed, in a
// sequence of their own.
void type_random_map_generator::nameMirrorPortals()
{
    size_t i;
    i32 side;
    for (i = 0; i < m_mirrorPortals.size(); ++i) {
        for (side = 0; side < MAP_LEVELS_WITH_UNDERGROUND; ++side) {
            const TRmgMirrorPortalKind& kind = m_mirrorPortals[i].m_sides[side];
            if (kind.m_named || kind.m_colour >= TMirrorPortals::COLOUR_BITS)
                continue;
            if (kind.m_objectType == LITH_TWOWAY)
                m_mirrorColours.twoWay |= 1 << kind.m_colour;
            else if (kind.m_objectType == LITH_ONEWAY_EXIT)
                m_mirrorColours.exits |= 1 << kind.m_colour;
            else if (kind.m_objectType == LITH_ONEWAY_ENTRANCE)
                m_mirrorColours.entrances |= 1 << kind.m_colour;
        }
    }
    u32 state = m_randomSeed;
    drawNamedPortals(LITH_ONEWAY_EXIT, LITH_ONEWAY_EXIT, state);
    drawNamedPortals(LITH_ONEWAY_ENTRANCE, LITH_ONEWAY_ENTRANCE, state);
    drawNamedPortals(LITH_ONEWAY_ENTRANCE, LITH_TWOWAY, state);
    drawNamedPortals(LITH_TWOWAY, LITH_TWOWAY, state);
    drawNamedPortals(NOTHING, LITH_ONEWAY_ENTRANCE, state);
    drawNamedPortals(NOTHING, LITH_TWOWAY, state);
}

// Numbers for the names some portal of fromType has, among the highest
// free ones of toType. Everything with the name gets the number. A name
// with an exit joins entrances to it; any other makes all its portals
// toType. Without a free number the name waits for the next kind.
void type_random_map_generator::drawNamedPortals(i32 fromType, i32 toType, u32& state)
{
    size_t i;
    size_t j;
    i32 side;
    i32 other;
    std::vector<i32> names;
    for (i = 0; i < m_mirrorPortals.size(); ++i) {
        for (side = 0; side < MAP_LEVELS_WITH_UNDERGROUND; ++side) {
            const TRmgMirrorPortalKind& kind = m_mirrorPortals[i].m_sides[side];
            if (kind.m_named && kind.m_objectType == fromType
                && std::find(names.begin(), names.end(), kind.m_colour) == names.end())
                names.push_back(kind.m_colour);
        }
    }
    i32 left = names.size();
    // The generator of Numerical Recipes (ranqd1).
    const u32 factor = 1664525;
    const u32 addend = 1013904223;
    for (i = 0; i < m_mirrorPortals.size(); ++i) {
        for (side = 0; side < MAP_LEVELS_WITH_UNDERGROUND; ++side) {
            const TRmgMirrorPortalKind wanted = m_mirrorPortals[i].m_sides[side];
            if (!wanted.m_named || wanted.m_objectType != fromType)
                continue;
            u32& used = toType == LITH_TWOWAY ? m_mirrorColours.twoWay
                                              : m_mirrorColours.entrances;
            std::vector<i32> unused;
            for (i32 colour = kNumMirrorPortalColours - 1; colour >= 0; --colour) {
                if (!TMirrorPortals::Has(used, colour))
                    unused.push_back(colour);
            }
            if (unused.empty())
                return;
            state = state * factor + addend;
            const i32 drawn = unused[state % min(left, static_cast<i32>(unused.size()))];
            --left;
            used |= 1 << drawn;
            if (toType == LITH_ONEWAY_EXIT)
                m_mirrorColours.exits |= 1 << drawn;
            for (j = 0; j < m_mirrorPortals.size(); ++j) {
                for (other = 0; other < MAP_LEVELS_WITH_UNDERGROUND; ++other) {
                    TRmgMirrorPortalKind& kind = m_mirrorPortals[j].m_sides[other];
                    if (!kind.m_named || kind.m_colour != wanted.m_colour)
                        continue;
                    if (toType != LITH_ONEWAY_EXIT)
                        kind.m_objectType = toType;
                    else if (kind.m_objectType != LITH_ONEWAY_EXIT
                             && kind.m_objectType != LITH_ONEWAY_ENTRANCE)
                        continue;
                    kind.m_named = false;
                    kind.m_colour = drawn;
                }
            }
        }
    }
}

type_random_map_generator::~type_random_map_generator()
{
    i32 i;
    for (i = 0; i < m_zones.size(); ++i)
        delete m_zones[i];
    for (i = 0; i < m_templates.size(); ++i)
        delete m_templates[i];
    for (i = 0; i < m_objectGenerators.size(); ++i)
        delete m_objectGenerators[i];
}

// Reads a template's zones from its rows of rmg.txt (see
// ERmgTemplateColumn). A row is a zone if it has a zone number and reaches
// the last treasure column; a zone whose player limits exclude the request
// is dropped. The zone's kind is the last kind column filled in, treasure
// by default. RoE maps allow no Conflux. An empty terrain list defaults to
// dirt. Monster strength is n, w, a or s (average otherwise).
static void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, type_map_def* mapTemplate,
    i32 firstRow, i32 endRow, i32 humanPlayers, i32 computerPlayers,
    i32 mapVersion)
{
    i32 row;
    i32 index;
    bool anyTerrain;
    type_zone_def* slot;
    for (row = firstRow; row < endRow; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        // Retail bug: the test lets a row of exactly three fields through,
        // and the zone number is then read one past the row's end. The
        // game's own rmg.txt has no such row.
        if (values.size() < RMG_TEMPLATE_COLUMN_ZONE_INDEX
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
        // instead.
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
// and border guard flags. On a mirrored map (mirrorPortals) a second zone
// the template does not have makes a way across, whose portals stand in the
// border guard column.
static void readRmgTemplateConnections(const TSpreadsheetResource* sheet,
    type_map_def* mapTemplate, i32 firstRow, i32 endRow,
    i32 humanPlayers, i32 computerPlayers,
    std::vector<TRmgMirrorPortal>* mirrorPortals)
{
    i32 connectionRow;
    type_zone_def* first;
    type_zone_def* second;
    type_zone_connection connection;
    i32 firstZone;
    i32 secondZone;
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
        if (!first || (!second && !mirrorPortals))
            continue;
        connection.m_destination = second;
        connection.m_mirrorPortal = RMG_NO_MIRROR_PORTAL;
        if (!second) {
            connection.m_mirrorPortal = static_cast<i32>(mirrorPortals->size());
            mirrorPortals->push_back(
                ParseMirrorPortal(fields[RMG_TEMPLATE_COLUMN_CONNECTION_BORDER_GUARD]));
        }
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
        if (!second)
            continue;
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
// A template file chosen in the HD edition is read in place of the game's
// rmg.txt; the game's own is used when it cannot be read.
void type_random_map_generator::loadTemplates()
{
    TSpreadsheetResource* sheet = NULL;
    if (!m_templateFile.empty())
        sheet = ResourceManager::GetSpreadsheetFile(m_templateFile.c_str());
    if (!sheet)
        sheet = ResourceManager::GetSpreadsheet(
            "rmg.txt");
    i32 row = RMG_FIRST_DATA_ROW;
    i32 firstRow;
    i32 endRow;
    type_map_def* mapTemplate;
    i32 mapSize = m_map.get_height() * m_map.get_width() * m_map.get_levels()
                / (MAP_DIMENSION_SMALL * MAP_DIMENSION_SMALL);
    if (m_waterContent.isIslandMap())
        mapSize = max(mapSize / 2, 1);
    while (row < sheet->GetNumberOfRows()) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        // Retail bug: a row that ends at the minimum size passes this test
        // and the maximum size is read one past the row's end. The game's
        // own rmg.txt has no such row.
        if (values.size() < RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE)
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
            m_humanPlayerCount, m_computerPlayerCount,
            m_mirrored ? &m_mirrorPortals : NULL);
        if (!mapTemplate->hasPlayerSlots(m_humanPlayerCount, m_computerPlayerCount))
        {
            delete mapTemplate;
            continue;
        }
        for (u32 zone = 0; zone < mapTemplate->m_zones.size(); ++zone)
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
// RoE creatures and dwellings. HD+'s requests leave some objects out
// (m_leftOutObjects); none of them comes onto the map in another way, but
// for the tents of the template's border guards.
void type_random_map_generator::initializeObjectGenerators()
{
    m_objectGenerators.push_back(new type_treasure_def(ALTAR_OF_SACRIFICE, 0, 100, 20));
    m_objectGenerators.push_back(new type_treasure_def(ARENA, 0, 3000, 50));

    i32 i;
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
        i = kNumCreatureTypes;
    else
        i = kNumRoECreatureTypes;
    while (i--) {
        const i32 level = extension() ? extension()->m_tiers[i] : akCreatureTypeTraits[i].level;
        if (level < 0)
            continue;
        m_objectGenerators.push_back(
            new type_black_box_creature_def(static_cast<TCreatureType>(i), level));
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
        if (m_leftOutObjects & RMG_LEAVE_OUT_TREASURE_TENTS)
            continue;
        m_objectGenerators.push_back(new type_key_tent_def(i, 5000));
        m_objectGenerators.push_back(new type_key_tent_def(i, 7500));
        m_objectGenerators.push_back(new type_key_tent_def(i, 10000));
        m_objectGenerators.push_back(new type_key_tent_def(i, 15000));
        m_objectGenerators.push_back(new type_key_tent_def(i, 20000));
    }

    m_objectGenerators.push_back(new type_treasure_def(BLACK_MARKET, 0, 8000, 20));
    m_objectGenerators.push_back(new type_treasure_def(BUOY, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(CAMPFIRE, 0, 2000, 500));
    if (!(m_leftOutObjects & RMG_LEAVE_OUT_CARTOGRAPHERS)) {
        m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, CARTOGRAPHER_WATER, 5000, 20));
        m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, CARTOGRAPHER_LAND, 10000, 20));
        m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, CARTOGRAPHER_UNDERGROUND, 7500, 20));
    }
    m_objectGenerators.push_back(new type_treasure_def(CLOVER_FIELD, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_cyclops_bank, 3000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_dwarf_bank, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_griffin_bank, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_imp_bank, 5000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_medusa_bank, 1500, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_naga_bank, 3000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, const_dragonfly_bank, 9000, 100));

    i = extension() ? ERA_CREATURE_GENERATOR_1_TYPE_COUNT : CREATURE_GENERATOR_1_TYPE_COUNT;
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
    if (!(m_leftOutObjects & RMG_LEAVE_OUT_HILL_FORTS))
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
    if (!(m_leftOutObjects & RMG_LEAVE_OUT_OBELISKS))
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
        i32 creature;
        if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
            creature = kNumCreatureTypes;
        else
            creature = kNumRoECreatureTypes;
        while (creature--) {
            const i32 level = extension() ? extension()->m_tiers[creature] : akCreatureTypeTraits[creature].level;
            if (level < 0)
                continue;
            m_objectGenerators.push_back(
                new type_quest_creature_def(static_cast<TCreatureType>(creature), level, i));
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
    if (!(m_leftOutObjects & RMG_LEAVE_OUT_TRADING_POSTS))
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
    if (extension())
        applyExtension();
}

const TRmgKindRule* TRmgExtension::findRule(const TRmgKind& kind) const
{
    std::map<TRmgKind, TRmgKindRule>::const_iterator found = m_rules.find(kind);
    if (found == m_rules.end())
        found = m_rules.find(TRmgKind(kind.m_type, AnyVariant));
    return found == m_rules.end() ? NULL : &found->second;
}

static type_treasure_def* newTreasure(const TRmgKind& kind)
{
    const TAdventureObjectType type = static_cast<TAdventureObjectType>(kind.m_type);
    if (type == SPELL_SCROLL)
        return new type_spell_scroll_def(kind.m_variant, 20000);
    if (type == CREATURE_GENERATOR_1 || type == CREATURE_GENERATOR_4)
        return new type_map_dwelling_def(kind.m_variant, type);
    return new type_treasure_def(type, kind.m_variant, 0, 0);
}

// Appends the treasures of the mods and changes all by their rules, as in 0x10032570 of
// RMG_CustomizeObjectProperties.era. The order of the list decides which numbers of the draw
// belong to a treasure.
void type_random_map_generator::applyExtension()
{
    u32 i;
    for (i = 0; i < extension()->m_treasures.size(); ++i)
        m_objectGenerators.push_back(newTreasure(extension()->m_treasures[i]));
    std::vector<type_treasure_def*> kept;
    for (i = 0; i < m_objectGenerators.size(); ++i) {
        type_treasure_def* definition = m_objectGenerators[i];
        const TRmgKindRule* rule = definition->get_type() == SEER ? NULL
            : extension()->findRule(definition->get_kind());
        if (extension()->m_blocked[definition->get_type()] || (rule && !rule->m_enabled)) {
            delete definition;
            continue;
        }
        if (definition->get_type() == CREATURE_GENERATOR_1) {
            const TCreatureType* creatures = dwellingRow(CREATURE_GENERATOR_1, definition->getSubtype());
            if (!creatures || u32(creatures[0]) >= kNumCreatureAndSiegeWeaponTypes) {
                delete definition;
                continue;
            }
            definition->m_value = akCreatureTypeTraits[creatures[0]].AI_value;
        }
        if (rule && rule->m_value != TRmgKindRule::OfGame)
            definition->m_value = rule->m_value;
        if (rule && rule->m_weight > 0)
            definition->m_weight = rule->m_weight;
        kept.push_back(definition);
    }
    m_objectGenerators.swap(kept);
}

void type_random_map_generator::listTreasures(
    const TRmgExtension& mods, std::vector<TRmgTreasure>& treasures)
{
    // The smallest map, for which every file of templates has one.
    type_map_generator request(MAP_DIMENSION_SMALL, MAP_DIMENSION_SMALL, 1);
    request.set_human_positions(1, 1);
    request.set_computer_positions(1, 1);
    request.set_water_level(RMG_WATER_NONE);
    request.set_human(0);
    const TRmgExtension* const own = g_rmgExtension;
    // No map is made here, so the seed of the last one stays.
    const i32 lastSeed = g_lastRandomMapSeed;
    g_rmgExtension = &mods;
    type_random_map_generator generator(request, NULL);
    g_rmgExtension = own;
    g_lastRandomMapSeed = lastSeed;
    treasures.clear();
    for (u32 i = 0; i < generator.m_objectGenerators.size(); ++i) {
        const type_treasure_def& definition = *generator.m_objectGenerators[i];
        treasures.push_back(TRmgTreasure(definition, g_rmgMapCountLimits[definition.get_type()],
                                         g_rmgZoneCountLimits[definition.get_type()]));
    }
}

// Count the zones the generator actually placed. Water can create
// several disjoint zones for a single pair of islands.
void type_random_map_generator::prepareKindCounts()
{
    m_zoneKindCounts.resize(m_zones.size());
}

// 0x10032EC0. Objects without an entrance are not counted. What remove_object takes away stays
// counted.
void type_random_map_generator::countKind(const TRmgKind& kind, i32 zoneIndex)
{
    if (zoneIndex < 0 || zoneIndex >= m_zoneKindCounts.size())
        return;
    ++m_kindCounts[kind];
    ++m_zoneKindCounts[zoneIndex][kind];
}

static i32 countOf(const std::map<TRmgKind, i32>& counts, const TRmgKind& kind)
{
    std::map<TRmgKind, i32>::const_iterator found = counts.find(kind);
    return found == counts.end() ? 0 : found->second;
}

// 0x10032DD0. A kind without a limit of its own has the one of its type. The type is counted
// as well, but what remove_object takes away counts only here.
bool type_random_map_generator::isKindExhausted(const TRmgKind& kind, i32 zoneIndex) const
{
    if (kind.m_type == SEER || kind.m_type == PRISON)
        return false;
    if (zoneIndex < 0 || zoneIndex >= m_zoneKindCounts.size())
        return true;
    const TRmgKindRule* rule = extension()->findRule(kind);
    i32 mapLimit = g_rmgMapCountLimits[kind.m_type];
    i32 zoneLimit = g_rmgZoneCountLimits[kind.m_type];
    if (rule && rule->m_mapLimit != TRmgKindRule::OfGame)
        mapLimit = rule->m_mapLimit;
    if (rule && rule->m_zoneLimit != TRmgKindRule::OfGame)
        zoneLimit = rule->m_zoneLimit;
    if (countOf(m_kindCounts, kind) >= mapLimit)
        return true;
    return countOf(m_zoneKindCounts[zoneIndex], kind) >= min(zoneLimit, mapLimit);
}

const TRmgExtension::SpellPool* type_random_map_generator::spellPool() const
{
    return extension() ? &extension()->m_spells[m_waterContent.index() != 0] : NULL;
}

i32 type_random_map_generator::spellLevel(SpellID spell) const
{
    const TRmgExtension::SpellPool* pool = spellPool();
    return pool ? pool->levels[spell] : akSpellTraits[spell].m_level;
}

// Whether a zone may take its current site in the layout: a human or
// computer zone goes underground only with an Inferno, Necropolis or
// Dungeon town, and on one level every other zone's site stays at least
// 0.8 times the sum of the two sizes away.
bool type_random_map_generator::canPlaceZone(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    type_3d_point position = zone->get_center();
    i32 size = zone->get_definition()->m_size;
    i32 other;
    const bool playerStart = slot->m_kind == RMG_TEMPLATE_HUMAN
                          || slot->m_kind == RMG_TEMPLATE_COMPUTER;
    if (playerStart
        && position.m_z == RMG_UNDERGROUND_LEVEL
        && zone->get_town() != eTownInferno
        && zone->get_town() != eTownNecropolis
        && zone->get_town() != eTownDungeon)
        return false;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
    for (other = 0; other < m_zones.size(); ++other) {
        type_map_zone* otherZone = m_zones[other];
        if (otherZone->get_center().m_z != position.m_z)
            continue;
        if (otherZone->get_definition()->m_zoneIndex == zoneIndex)
            continue;
        i32 distance = getRmgDistance(otherZone->get_center(), position);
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
void type_random_map_generator::add_locations(const type_map_zone* center,
    type_map_zone* zone, std::vector<type_3d_point>& candidates)
{
    i32 direction;
    i32 radius = center->get_definition()->m_size + zone->get_definition()->m_size;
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
i32 type_random_map_generator::countPlacedZoneConnections(const type_map_zone* zone)
{
    const type_zone_def* slot = zone->get_definition();
    const type_zone_def* destination;
    i32 connection;
    i32 result = 0;
    for (connection = 0; connection < slot->m_connections.size(); ++connection) {
        destination = slot->m_connections[connection].m_destination;
        if (!destination || destination->m_zoneIndex >= m_zones.size())
            continue;
        if (m_zones[destination->m_zoneIndex]->is_adjacent(*zone))
            ++result;
    }
    return result;
}

// The rectangle the laid-out zones cover, each zone a square of its size
// round its site. It always holds the origin, where the first zone began.
void type_random_map_generator::getInitialZoneBounds(i32& minimumY, i32& minimumX,
    i32& maximumY, i32& maximumX) const
{
    i32 zone;
    type_3d_point position;

    minimumY = 0;
    minimumX = 0;
    maximumY = 0;
    maximumX = 0;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        position = m_zones[zone]->get_center();
        i32 size = m_zones[zone]->get_definition()->m_size;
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
void type_random_map_generator::filterZonePositions(
    type_map_zone* zone, std::vector<type_3d_point>& candidates, i32 mapSize)
{
    i32 i;
    i32 bestConnections = 0;
    i32 connections;
    u8 occupiedLevels[RMG_MAP_LEVEL_COUNT];
    i32 size;
    i32 minimumY;
    i32 maximumY;
    i32 minimumX;
    i32 maximumX;
    i32 candidateMinimumY;
    i32 candidateMaximumY;
    i32 candidateMinimumX;
    i32 candidateMaximumX;
    i32 candidateSize;
    i32 bestSize;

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
            // `> 0`, not `>= 0`: see the bug above.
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

// Chooses a site for one zone of the layout. The first zone starts at the
// origin, on either level where it may stand. Each later zone collects
// sites round the placed zones it connects to (add_locations), or round
// every placed zone if that gives none, narrows them (filterZonePositions)
// and takes one at random.
void type_random_map_generator::place_zone(type_map_zone* zone, i32 mapSize)
{
    i32 index;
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
            if (!destination || destination->m_zoneIndex >= m_zones.size())
                continue;
            add_locations(m_zones[destination->m_zoneIndex], zone, candidates);
        }
        if (candidates.size() == 0) {
            for (index = 0; index < m_zones.size(); ++index)
                add_locations(m_zones[index], zone, candidates);
        }
        filterZonePositions(zone, candidates, mapSize);
    }
    index = g_rmgDraw() % candidates.size();
    zone->set_location(candidates[index]);
}

// Measures each zone's bounding rectangle on the map from its cells.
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
void type_random_map_generator::place_zones(const type_map_def& mapTemplate)
{
    m_zones.clear();
    i32 slotIndex;
    i32 minimumSize = 32000;
    i32 mapSize;
    for (slotIndex = 0; slotIndex < mapTemplate.m_zones.size(); ++slotIndex) {
        const type_zone_def* slot = mapTemplate.m_zones[slotIndex];
        minimumSize = min(minimumSize, slot->m_size);
    }
    mapSize = minimumSize * m_map.get_width();
    mapSize = min(mapSize, minimumSize * m_map.get_height());
    mapSize /= m_waterContent.zoneSpacingDivisor();
    for (slotIndex = 0; slotIndex < mapTemplate.m_zones.size(); ++slotIndex) {
        type_zone_def* slot = mapTemplate.m_zones[slotIndex];
        type_map_zone* zone = new type_map_zone(slot);
        if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]
                + slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0
            && slot->m_playerIndex >= 0) {
            i32 player = m_playerIndexMap[slot->m_playerIndex + 1];
            if (player >= 0 && m_townChoices[player] != eTownNeutral)
                zone->set_town_type(m_townChoices[player]);
        }
        place_zone(zone, mapSize);
        m_zones.push_back(zone);
    }
    i32 pass;
    for (pass = 1; pass < 3; ++pass) {
        for (slotIndex = 0; slotIndex < mapTemplate.m_zones.size(); ++slotIndex)
            place_zone(m_zones[slotIndex], mapSize);
    }
    i32 minimumY, minimumX, maximumY, maximumX;
    i32 span;
    i32 size;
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
        // Every map version is >= 0.
        m_zones[slotIndex]->choose_dwelling_type(m_mapVersion >= RMG_MAP_RESTORATION_OF_ERATHIA,
                                                 m_hdPlusRules);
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
void type_random_map_generator::drawIrregularZoneBoundary(
    type_2d_point from, type_2d_point to, i32 zoneIndex, i32 level, i32 roughness)
{
    std::vector<type_2d_point> pending;
    type_2d_point midpoint;
    type_2d_vector perpendicular;
    i32 length;
    i32 displacement;
    type_map_square* item;
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || !m_waterContent.isIslandMap();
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
            displacement = g_rmgDraw() % displacement - displacement / 2;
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
void type_random_map_generator::mark_line(
    type_2d_point from, type_2d_point to, i32 zoneIndex, i32 level)
{
    if (from.m_x > to.m_x)
        std::swap(from, to);
    type_2d_vector delta = to - from;
    type_2d_vector straight;
    type_2d_vector diagonal;
    i32 error;
    i32 minor;
    i32 major;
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
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || !m_waterContent.isIslandMap();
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
void type_random_map_generator::traceZoneBoundary(
    type_edge* first, bool irregular)
{
    type_edge* vertex = first;
    type_map_zone* zone = vertex->get_zone();
    const type_zone_def* templateZone = zone->get_definition();
    i32 zoneIndex = templateZone->m_zoneIndex;
    type_3d_point zonePosition = zone->get_center();
    i32 level = zonePosition.m_z;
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
            i32 roughness = zone->get_size();
            if (neighbour) {
                i32 ownRoughness = roughness;
                i32 neighbourRoughness = neighbour->get_size();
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
void type_random_map_generator::mark_island_edge(type_2d_point from, type_2d_point to,
    i32 zoneIndex, i32 level, i32 roughness)
{
    std::vector<type_2d_point> pending;
    type_2d_point midpoint;
    type_2d_vector perpendicular;
    i32 length;
    i32 displacement;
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
            displacement = g_rmgDraw() % displacement - displacement / 2;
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
void type_random_map_generator::fillIslandInterior(type_map_zone* zone)
{
    std::vector<type_3d_point> pending;
    type_3d_point position;
    type_3d_point next;
    type_map_square* item;
    i32 direction;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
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
void type_random_map_generator::compute_center(type_map_zone* zone)
{
    TRmgZoneBounds bounds = zone->getBounds();
    type_zone_def* slot = zone->get_definition();
    i32 zoneIndex = slot->m_zoneIndex;
    type_3d_point total;
    type_3d_point cell;
    i32 count = 0;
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
void type_random_map_generator::insetIslandZone(type_map_zone* zone)
{
    const type_zone_def* templateZone = zone->get_definition();
    i32 zoneIndex = templateZone->m_zoneIndex;
    type_3d_point center = zone->get_center();
    i32 level = center.m_z;
    i32 roughness;
    i32 count = zone->get_vertex_count();
    type_2d_point point = zone->get_vertex(0);
    type_2d_point previous;
    type_2d_vector delta;
    delta.m_x = center.m_x - point.m_x;
    delta.m_y = center.m_y - point.m_y;
    i32 length = delta.length();
    i32 displacement;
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
void type_random_map_generator::fillZoneArea(type_map_zone* zone, type_edge* first)
{
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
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
        i32 clearance;
        i32 bestClearance = 0;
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
            if (!m_waterContent.isIslandMap() || position.m_z == RMG_UNDERGROUND_LEVEL)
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
void type_random_map_generator::update_zone_distances(type_map_zone* zone)
{
    std::vector<type_map_zone*> pending;
    std::vector<i32> costs;
    i32 distanceCount = zone->getZoneDistanceCount();
    type_map_zone* current;
    type_zone_def* slot;
    type_map_zone* next;
    type_zone_def* destination;
    i32 column;
    u32 connection;
    i32 distance;
    i32 last;
    i32 first;
    i32 middle;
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
                if (!destination)
                    continue;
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
void type_random_map_generator::joinExtraZones(
    i32 originalZones, type_triangle_map* diagram)
{
    i32 index;
    i32 other;
    i32 column;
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
// The original never sets the test zone's town flags and an added zone's,
// though the zone constructor draws a town when any is set: what the memory
// held before decided, and one seed gave different maps with water or an
// underground. Here they are all set for the HD edition, as they most often
// were, and all clear otherwise (m_addedZonesDrawTowns). An added zone's
// creature town is never set either. Drawing a treasure for the zone
// reads it, without effect: the rewards that ask for it, creatures in
// Pandora's boxes and from seers and the dwellings, never lie on water.
void type_random_map_generator::create_zones(
    type_map_def* mapTemplate, i32 level)
{
    i32 zone;
    type_map_zone* current;
    type_triangle_map diagram;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->get_center().m_z != level)
            continue;
        diagram.insert(current->get_center(), current);
    }
    i32 originalZones = m_zones.size();
    if (level == RMG_UNDERGROUND_LEVEL || m_waterContent.hasWater()) {
        i32 direction;
        i32 radius;
        type_zone_def testSlot;
        type_zone_def* slot;
        type_3d_point position;
        testSlot.m_zoneIndex = RMG_NO_ZONE;
        testSlot.m_kind = RMG_TEMPLATE_JUNCTION;
        testSlot.m_size = 0;
        memset(testSlot.m_allowedTowns, m_addedZonesDrawTowns, sizeof(testSlot.m_allowedTowns));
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
                position.m_x = static_cast<i32>(current->get_center().m_x
                    + g_rmgDirectionCosines[direction] * radius * 2);
                position.m_y = static_cast<i32>(current->get_center().m_y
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
                        slot = new type_zone_def;
                        slot->m_zoneIndex = mapTemplate->m_zones.size();
                        slot->m_size = radius;
                        memset(slot->m_allowedTowns, m_addedZonesDrawTowns, sizeof(slot->m_allowedTowns));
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
            zone < originalZones && (!m_waterContent.isIslandMap() || level == RMG_UNDERGROUND_LEVEL));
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
void type_random_map_generator::paintZoneTerrain()
{
    type_3d_point position;
    type_map_zone* zone;
    i32 zoneIndex;
    TRmgZoneBounds bounds;
    calculateZoneBounds();
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        compute_center(zone);
        if (m_waterContent.isIslandMap() && zone->get_center().m_z == RMG_SURFACE_LEVEL)
            insetIslandZone(zone);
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
    i32 progressSteps = 15800 / m_zones.size();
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
struct TRmgNoiseRegion {
    TRmgZoneBounds m_bounds;
    i32 m_corners[4];
    i32 m_variation;
};

// The noise values at the middles of a square's four edges.
struct TRmgNoiseMidpoints {
    i32 m_minYValue;
    i32 m_minXValue;
    i32 m_maxYValue;
    i32 m_maxXValue;
};

// Splits a noise square into its four quarters, which take the edge middles
// and the centre as their new corners; a quarter of no area is dropped.
// The quarters keep the square's variation (the caller halves it).
//
//   a ----- m1 ----- b
//   |       |        |      a, b, c, d the square's corners
//   m2 ---- C ------ m3     m1..m4 its edge middles, C its centre:
//   |       |        |      each quarter has one old corner, two edge
//   c ----- m4 ----- d      middles and the centre
void subdivideRmgNoiseRegion(std::vector<TRmgNoiseRegion>& pending,
    TRmgNoiseRegion region,
    TRmgNoiseMidpoints midpoints,
    i32 centerValue)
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

// Makes the noise for an island in a water zone: a width x height mask of
// values 0..255 by midpoint subdivision (the diamond-square idea). The
// whole mask starts with its corners at 0 and its centre at half the
// variation, a quarter of width plus height. Each square's edge middles
// are the means of their corners and its centre the mean of all four, each
// moved by a random amount below the variation; then the variation halves
// and the quarters are done the same way, down to single cells, whose
// value is clipped to 0..255. A cell above 0 is land.
void generateRmgIslandMask(u8* mask, i32 width, i32 height)
{
    std::vector<TRmgNoiseRegion> patches;
    TRmgNoiseRegion patch;
    TRmgNoiseMidpoints edges;
    i32 center;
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
            edges.m_minXValue += g_rmgDraw() % patch.m_variation - patch.m_variation / 2;
            edges.m_minYValue += g_rmgDraw() % patch.m_variation - patch.m_variation / 2;
            edges.m_maxXValue += g_rmgDraw() % patch.m_variation - patch.m_variation / 2;
            edges.m_maxYValue += g_rmgDraw() % patch.m_variation - patch.m_variation / 2;
            center += g_rmgDraw() % patch.m_variation - patch.m_variation / 2;
        }
        patch.m_variation = (patch.m_variation - 1) / 2 + 1;
        subdivideRmgNoiseRegion(patches, patch, edges, center);
    }
}

// Raises an island in a water zone within the given bounds: a random land
// terrain, dirt to rough, is painted where the noise mask is land, and every
// land cell of the bounds then asks for an obstacle, so the island is
// scenery.
void type_random_map_generator::createWaterZoneIsland(const TRmgZoneBounds& bounds, i32 level)
{
    i32 width = bounds.m_maximumX - bounds.m_minimumX;
    i32 height = bounds.m_maximumY - bounds.m_minimumY;
    u8* mask = new u8[width * height];
    type_3d_point point;
    type_map_square* item;
    {
        TTerrainType terrain = static_cast<TTerrainType>(g_rmgDraw() % 6);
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
static void insertRmgWorkItem(
    std::vector<type_3d_point>& positions,
    std::vector<i32>& costs,
    type_3d_point position,
    i32 cost)
{
    i32 first = 0;
    i32 last = positions.size();
    i32 middle;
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

// Measures, inside a water zone, how far each cell is from a start cell, for spacing
// the zone's islands. The distance goes into the cell's border distance; terrain and
// objects do not matter.
//
//     3 2 3
//     2 . 2      the cost of each step from the centre
//     3 2 3
void type_random_map_generator::floodWaterZoneDistances(type_3d_point position, i32 zoneIndex)
{
    std::vector<type_3d_point> positions;
    std::vector<i32> costs;
    u32 currentCost;
    u32 nextCost;
    type_map_square* item;
    type_3d_point next;
    i32 direction;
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
void type_random_map_generator::populateWaterZoneIslands(type_map_zone* zone)
{
    if (zone->get_terrain() != eTerrainWater)
        return;
    TRmgZoneBounds bounds = zone->getBounds();
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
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
    i32 radius;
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
        position = candidates[g_rmgDraw() % candidates.size()];
        item = m_map.get_square(position);
        radius = item->get_distance_to_border() / 3 - 5;
        radius = g_rmgDraw() % radius + RMG_ISLAND_MINIMUM_RADIUS;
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
void type_random_map_generator::markZoneBoundaryObstacles()
{
    type_3d_point position;
    type_3d_point nearby;
    TRmgZoneBounds bounds;
    type_map_square* current = m_map.get_square(0, 0, 0);
    type_map_square* item;
    type_map_zone* zone;
    type_zone_connection* connection;
    i32 zoneIndex;
    i32 radius;
    i32 otherZone;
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
void type_random_map_generator::repairWaterZoneBorders()
{
    type_3d_point position;
    type_3d_point nearby;
    TRmgZoneBounds bounds;
    type_map_square* current = m_map.get_square(0, 0, 0);
    type_map_square* item;
    type_map_zone* zone;
    type_zone_connection* connection;
    i32 zoneIndex;
    i32 destinationZone;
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
            for (u32 i = 0; i < positions.size(); ++i) {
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
    std::vector<i32> costs;
    type_3d_point currentPosition;
    type_3d_point nextPosition;
    i32 direction;
    i32 cost;
    i32 nextCost;
    i32 last;
    i32 first;
    i32 middle;
    type_map_square* item;
    i32 zoneIndex;
    currentPosition.m_x = position.m_x - trigger.x();
    currentPosition.m_y = position.m_y - trigger.y();
    currentPosition.m_z = position.m_z;
    item = m_map.get_square(currentPosition);
    zoneIndex = item->get_zone_number();
    if (zoneIndex >= 0) {
        type_map_zone* zone = m_zones[zoneIndex];
        i32 count = zone->get_object_count(objectType);
        zone->set_object_count(objectType, count + 1);
        if (extension())
            countKind(object->get_kind(), zoneIndex);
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
void type_random_map_generator::buildZoneConnectionPaths()
{
    i32 i;
    type_map_zone* zone;
    type_map_square* item;
    type_3d_point pathPosition;
    type_3d_point seed;
    bool found;
    TRmgZoneBounds bounds;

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
                if (item->get_should_be_passable() && item->is_passable()) {
                    found = true;
                    break;
                }
            }
        }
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
// Debug only.
// RMG_TRACE reports the unconnected cell before the shared early return.
void type_random_map_generator::openConnectionPath(
    type_3d_point position, u8 narrow)
{
    type_3d_point nearby;
    type_3d_point previous;
    TRmgZoneBounds bounds;
    type_map_square* item;
    i32 zone;
    item = get_terrain_ptr(position);
    zone = item->get_zone_number();
    if (item->get_distance_to_center() >= RMG_REACHED_COST_LIMIT) {
        RMG_TRACE(("(%i,%i,%i) is unconnected.", position.m_x, position.m_y,
                   position.m_z));
        return;
    }
    while (item->get_distance_to_center() > 0) {
        if (item->is_connected()) {
            i32 guardColor = item->getGuardColor();
            type_object_type_link* properties = selectObjectPrototype(
                eTerrainDirt, BORDER_GUARD, guardColor);
            type_object* object = new type_object(properties);
            item->setConnection(false, 0);
            item->set_should_be_passable(true);
            place_object(object, position);
        }
        item->set_should_be_passable(true);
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
// whatever the value and the zone's flags.
//
// Retail bug: the count of eligible creatures does not ask for a loaded
// prototype, the draw does. If some eligible creature has no prototype, a
// high draw runs past the last one, and creature -1 indexes the prototype
// table out of bounds. In the game's own objects.txt only creatures 122,
// 124, 126 and 128 have none. Their AI value is 0, so they are never
// eligible.
type_object* type_random_map_generator::make_monster(i32 value, type_map_zone* zone)
{
    type_zone_def* templateZone;
    i32 eligibleCount;
    u8 allowed[kNumTownTypes + 1];
    i32 creature;
    i32 averageCount;
    i32 cost;
    const TCreatureTypeTraits* traits;
    i32 prototypeIndices[kNumCreatureTypes];
    u32 index;
    i32 prototypeIndex;
    type_object_type_link* properties;
    i32 aiValue;
    i32 count;
    i32 variation;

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
    eligibleCount = g_rmgDraw() % eligibleCount;
    creature = kNumCreatureTypes;
    while (--creature >= 0) {
        if (prototypeIndices[creature] < 0)
            continue;
        if (--eligibleCount < 0)
            break;
    }
    // If the counts disagree, creature can reach -1 (see above).
    prototypeIndex = prototypeIndices[creature];
    properties = m_objectPrototypes[MONSTER][prototypeIndex];
    aiValue = akCreatureTypeTraits[creature].AI_value;
    count = (value + aiValue / 2) / aiValue;
    variation = count / 4 + 1;
    if (variation > 1) {
        // Separate statements fix the order of the draws.
        count += g_rmgDraw() % variation;
        count -= g_rmgDraw() % variation;
    }
    return new type_monster(properties, count, RMG_GUARD_DISPOSITION, getNextObjectId());
}

// Puts a guard worth value on a free cell, for the zone the cell lies in.
void type_random_map_generator::make_monster(i32 value, type_3d_point position)
{
    type_map_square* item = get_terrain_ptr(position);
    i32 zoneIndex = item->get_zone_number();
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
i32 type_random_map_generator::placeBorderGuard(
    type_3d_point position, i32 count, type_map_zone* zone)
{
    i32 index;
    i32 color = m_nextKeyTentColor;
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
void type_random_map_generator::markBorderObjectArea(
    type_3d_point position, i32 color)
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

// Cuts the crossings of a template connection between two land zones of one
// level. The candidates are the source zone's border cells that the
// destination's flood reached, free on both sides; only the cheapest are
// kept. If the zones already touch along open ground and nothing is to be
// placed, the connection needs no crossing. Otherwise there is one crossing
// for every 40 border cells (at least one, at most the candidates): a random
// candidate's paths are opened on both sides of the border (narrow when
// border guards go there), both ends are recorded as the zones' entrances,
// and the crossing gets either a border guard with its keymaster's tent on
// each side, or a guard of the connection's value on one side at random. A
// wide connection has no guard.
//
//     zone A        zone B
//     . . . . # | # . . . .      # the wall between the zones
//     . = = = s | o = = = .      s, o the crossing's two cells
//     . . . . # | # . . . .      = the opened paths
bool type_random_map_generator::createGroundConnection(
    type_map_zone* source,
    type_zone_connection* connection,
    std::vector<type_map_square*>* borderItems,
    std::vector<type_3d_point>* borderPositions)
{
    i32 sourceZone = source->get_definition()->m_zoneIndex;
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    i32 destinationZone = destination->get_definition()->m_zoneIndex;
    if (source->get_center().m_z != destination->get_center().m_z)
        return false;
    if (source->get_terrain() == eTerrainWater)
        return false;
    if (destination->get_terrain() == eTerrainWater)
        return false;

    std::vector<type_3d_point> candidates;
    i32 index;
    type_map_square* item;
    i32 cost;
    i32 eligibleCount = 0;
    i32 bestCost = RMG_MAXIMUM_CROSSING_COST;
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

    i32 guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = m_monsterStrength.guardValue(connection->m_value);
    if (bestCost == 1 && guardValue == 0 && !connection->m_placeBorderObjects)
        return true;

    i32 count = min((eligibleCount + 39) / 40, candidates.size());
    i32 selected;
    type_3d_point position;
    i32 borderColor;
    // Retail bug: a crossing is drawn without looking at those already cut.
    // Two can lie side by side and make one passage with two guards.
    for (index = 0; index < count; ++index) {
        selected = g_rmgDraw() % candidates.size();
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
            // "game bug fixes extended.dll" (0x541B6A) still draws, for nothing.
            if (!(g_rmgDraw() & 1) && !g_rmgOfPlugins)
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
void type_random_map_generator::floodConnectionRegion(type_3d_point position)
{
    std::vector<type_3d_point> openPositions;
    type_map_square* item;
    i32 direction;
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
// The water cells a shipyard may face. Shipyards are three tiles wide.
// North is up; digits are offset indices, P is the shipyard position, # the
// rest of its bottom row and . the row below.
//   0 # # P 1
//   2 . . . 3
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
bool type_random_map_generator::canPlaceShipyard(type_3d_point position)
{
    i32 waterOffset;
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
void type_random_map_generator::mark_shipyard_connection(type_object* shipyard)
{
    type_3d_point shipyardPosition = shipyard->get_location();
    type_3d_point waterPosition;
    i32 waterOffset;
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
bool type_random_map_generator::createShipyardConnection(
    type_map_zone* source, type_zone_connection* connection)
{
    i32 sourceZone = source->get_definition()->m_zoneIndex;
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    i32 destinationZone = destination->get_definition()->m_zoneIndex;
    if (source->get_center().m_z != destination->get_center().m_z)
        return false;

    std::vector<type_3d_point> candidates;
    type_3d_point position;
    type_map_square* item;
    type_3d_point nearby;
    TRmgZoneBounds bounds;
    i32 prototypeIndex = g_rmgDraw() % m_objectPrototypes[SHIPYARD].size();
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
    position = candidates[g_rmgDraw() % candidates.size()];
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

    i32 guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = m_monsterStrength.guardValue(connection->m_value);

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
bool type_random_map_generator::createSubterraneanGate(
    type_map_zone* source, type_zone_connection* connection)
{
    i32 sourceZone = source->get_definition()->m_zoneIndex;
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    i32 destinationZone = destination->get_definition()->m_zoneIndex;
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

    i32 gateIndex = g_rmgDraw() % m_objectPrototypes[UNDERGROUND_GATE].size();
    type_object_type_link* gateProperties = m_objectPrototypes[UNDERGROUND_GATE][gateIndex];
    // With the mods each gate has the picture for the ground of its zone (0x5426B5).
    type_object_type_link* own = extension()
        ? selectObjectPrototype(source->get_terrain(), UNDERGROUND_GATE, 0) : NULL;
    if (own)
        gateProperties = own;
    type_object_type_link* otherProperties = gateProperties;
    TObjectType* gatePrototype = gateProperties->m_prototype;
    type_map_square* item;
    type_3d_point otherPosition;
    std::vector<type_3d_point> candidates;
    i32 score;
    i32 bestScore = 0;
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
            // Drawn again for each square; the last one stands on the map (0x5427DA).
            own = extension()
                ? selectObjectPrototype(destination->get_terrain(), UNDERGROUND_GATE, 0) : NULL;
            otherProperties = own ? own : gateProperties;
            if (!m_map.canPlaceObject(otherProperties, otherPosition, destination))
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

    gateIndex = g_rmgDraw() % candidates.size();
    position = candidates[gateIndex];
    place_object(new type_object(gateProperties), position);
    otherPosition = position;
    otherPosition.m_z = destination->get_center().m_z;
    place_object(new type_object(otherProperties), otherPosition);

    TTilePoint trigger = gatePrototype->getTriggerLoc();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    otherPosition = position;
    otherPosition.m_z = destination->get_center().m_z;
    source->add_connection(position);
    destination->add_connection(otherPosition);

    i32 guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = m_monsterStrength.guardValue(connection->m_value);

    ++position.m_y;
    ++otherPosition.m_y;
    item = m_map.get_square(position);
    item->set_should_be_passable(true);
    item = m_map.get_square(otherPosition);
    item->set_should_be_passable(true);

    if (connection->m_placeBorderObjects) {
        i32 color = placeBorderGuard(position, RMG_SINGLE_BORDER_GUARD, destination);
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
bool type_random_map_generator::place_object(type_object* object, type_map_zone* zone)
{
    type_object_type_link* properties = object->get_link();
    TObjectType* prototype = properties->m_prototype;
    std::vector<type_3d_point> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    type_3d_point position;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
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
    u32 selected = g_rmgDraw() % candidates.size();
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
// North is up; digits are offset indices around the portal's entrance P.
//   2 P 1
//   4 0 3
bool type_random_map_generator::placeMonolithBorderGuard(
    type_3d_point position, type_map_zone* zone)
{
    type_2d_vector offsets[] = {
        type_2d_vector(0, 1),
        type_2d_vector(1, 0), type_2d_vector(-1, 0),
        type_2d_vector(1, 1), type_2d_vector(-1, 1)
    };
    const i32 offsetCount = sizeof(offsets) / sizeof(offsets[0]);
    i32 direction;
    type_map_square* item;
    type_3d_point borderPosition;
    type_3d_point nearby;
    i32 zoneIndex;
    i32 color;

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
void type_random_map_generator::createMonolithConnection(
    type_map_zone* source, type_zone_connection* connection, i32 prototypeIndex)
{
    type_map_zone* destination = m_zones[connection->m_destination->m_zoneIndex];
    type_object_type_link* properties;
    type_object* object;
    type_object_type_link* exitProperties = NULL;
    i32 guardValue;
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
        guardValue = m_monsterStrength.guardValue(connection->m_value);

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

// Puts a way across a mirrored map somewhere in its zone, where a road
// leads there if the template says so, and a guard of the connection's
// value below its entrance. The zone below gets the twins of both when the
// map is written.
void type_random_map_generator::placeMirrorPortal(
    type_map_zone* zone, const type_zone_connection& connection)
{
    const TRmgMirrorPortal& portal = m_mirrorPortals[connection.m_mirrorPortal];
    const i32 terrain = zone->get_terrain();
    type_object_type_link* properties = selectObjectPrototype(terrain,
        portal.m_sides[MAP_LEVEL_SURFACE].m_objectType,
        portal.m_sides[MAP_LEVEL_SURFACE].m_colour);
    type_object_type_link* twinProperties = selectObjectPrototype(terrain,
        portal.m_sides[MAP_LEVEL_UNDERGROUND].m_objectType,
        portal.m_sides[MAP_LEVEL_UNDERGROUND].m_colour);
    // HD ends here with an access violation.
    if (!properties || !twinProperties)
        return;
    type_object* object = new type_mirror_portal(properties, twinProperties);
    if (!place_object(object, zone)) {
        delete object;
        return;
    }

    TTilePoint trigger = properties->m_prototype->getTriggerLoc();
    type_3d_point position = object->get_location();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    zone->add_connection(position);
    if (portal.m_hasRoad)
        m_roadTargets.push_back(position);
    if (connection.m_unguarded)
        return;
    const i32 guardValue = m_monsterStrength.guardValue(connection.m_value);
    ++position.m_y;
    if (guardValue <= 0 || position.m_y >= m_map.get_height()
        || m_map.get_square(position)->get_object_count() > 0)
        return;
    type_object* guard = make_monster(guardValue, zone);
    if (guard)
        place_object(guard, position);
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

    i32 zoneIndex;
    i32 prototypeIndex = 0;
    type_map_zone* zone;
    type_map_zone* destination;
    type_zone_def* zoneTemplate;
    i32 connectionIndex;

    std::vector<type_3d_point> connectionPositionsScratch;
    type_zone_connection* oppositeConnection;
    i32 i;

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
            if (!connection->m_destination) {
                placeMirrorPortal(zone, *connection);
                connection->m_connected = true;
                continue;
            }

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
            // The next colour, on a mirrored map the next that does not
            // lead across. HD does not look at the first one.
            const i32 twoWayCount = m_objectPrototypes[LITH_TWOWAY].size();
            const i32 colourCount =
                twoWayCount + m_objectPrototypes[LITH_ONEWAY_ENTRANCE].size();
            i = 0;
            do {
                prototypeIndex = (prototypeIndex + 1) % colourCount;
            } while (m_mirrored
                     && (prototypeIndex < twoWayCount
                         ? TMirrorPortals::Has(m_mirrorColours.twoWay, prototypeIndex)
                         : TMirrorPortals::Has(m_mirrorColours.entrances,
                                               prototypeIndex - twoWayCount))
                     && ++i < colourCount);
        }
    }

    if (m_progress)
        m_progress->increment(6400);
}

// Turns the underground's unused ground to rock. Every passable cell that
// is no entrance and lies on no reserved path becomes rock; then each
// underground zone paints its terrain back on its rock cells that are paths
// or hold objects, which the rock's transitions may have reached.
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
    u32 zoneIndex;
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
type_2d_point type_random_map::traceBranchEnd(type_2d_point from, type_2d_point toward, i32 level)
{
    type_2d_vector delta = toward - from;
    type_2d_vector axial;
    type_2d_vector diagonal;
    type_3d_point nearby;
    i32 error;
    i32 minor;
    i32 major;
    i32 steps;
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
void type_random_map_generator::carveBranchingPaths()
{
    type_map_square* item = m_map.get_square(0, 0);
    i32 remaining = m_map.get_height() * m_map.get_width() * m_map.get_levels();
    while (remaining--) {
        if (!item->get_object_count())
            item->set_should_be_blocked(true);
        else
            item->set_should_be_passable(true);
        ++item;
    }
    i32 level;
    for (level = 0; level < m_map.get_levels(); ++level) {
        type_2d_point first;
        type_2d_point last;
        i32 length;
        i32 displacement;
        switch (g_rmgDraw() % RMG_BRANCH_SEED_PATTERN_COUNT) {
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
                    displacement = g_rmgDraw() % length - length / 2;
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
void type_random_map_generator::connectJunctionEntrance(type_2d_point from, type_2d_point to,
    type_map_zone* zone)
{
    std::vector<type_2d_point> pending;
    type_2d_point midpoint;
    type_2d_vector perpendicular;
    i32 length;
    i32 displacement;
    i32 level = zone->get_center().m_z;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
    i32 roughness = zone->get_size();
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
            displacement = g_rmgDraw() % displacement - displacement / 2;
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
void type_random_map_generator::fill_junction_zone(type_map_zone* zone)
{
    TRmgZoneBounds bounds = zone->getBounds();
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;
    type_map_square* item;
    type_3d_point position;
    i32 level = zone->get_center().m_z;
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
    for (i32 entrance = 1; entrance < zone->get_connection_count(); ++entrance) {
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

// Prepares the zones for their connections: carves the branching paths,
// walls the zones off from each other (markZoneBoundaryObstacles), puts
// obstacle requests on the free land outside every zone (rock and water
// excepted), scatters the water zones' islands, measures the path network
// (buildZoneConnectionPaths), closes unconnected water passages and makes
// the template's connections (connectZones).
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
    u32 zone;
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
void type_random_map_generator::place_first_town(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    TTownType alignment = zone->get_town();
    i32 player = m_playerIndexMap[slot->m_playerIndex + 1];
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
void type_random_map_generator::place_towns(type_map_zone* zone)
{
    type_zone_def* slot;
    TTownType alignment;
    i32 player;
    i32 i;
    bool skipPrimary;
    i32 totalDensity;
    i32 densities[RMG_TOWN_CATEGORY_COUNT];
    i32 counts[RMG_TOWN_CATEGORY_COUNT];
    i32 steps[RMG_TOWN_CATEGORY_COUNT];
    u8 finished[RMG_TOWN_CATEGORY_COUNT];
    i32 spacing;
    i32 product;
    i32 selected;
    i32 lowest;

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
    spacing = static_cast<i32>(sqrt(static_cast<double>(RMG_TOWN_AND_MINE_DENSITY_AREA / totalDensity)));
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
bool type_random_map_generator::place_town(type_map_zone* zone,
    TTownType alignment, i32 player, bool hasFort, i32 spacing)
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
            alignment = TTownType(g_rmgDraw() % alignment);
        }
    }
    if (!zone->has_town())
        return place_first_town(zone, alignment, player, hasFort);

    type_3d_point position;
    type_3d_point entrance;
    TRmgZoneBounds bounds;
    TRmgZoneBounds nearby;
    std::vector<type_3d_point> candidates;
    i32 zoneIndex = slot->m_zoneIndex;
    type_object_type_link* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    TTilePoint trigger = prototype->getTriggerLoc();
    type_3d_point cell;
    type_map_square* item;
    type_map_square* nearbyItem;
    i32 otherZone;
    bool valid;
    i32 score;
    u32 selected;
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
    object = new type_town(properties, writtenPlayer(player), hasFort, getNextObjectId());
    selected = g_rmgDraw() % candidates.size();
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
bool type_random_map_generator::place_first_town(
    type_map_zone* zone, TTownType alignment, i32 player, bool hasFort)
{
    if (alignment == eTownNeutral)
        return false;
    type_zone_def* slot = zone->get_definition();
    type_3d_point nearby;
    type_3d_point position = zone->get_center();
    TRmgZoneBounds bounds;
    std::vector<type_3d_point> candidates;
    i32 zoneIndex = slot->m_zoneIndex;
    type_object_type_link* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    i32 distance;
    i32 bestDistance = 32000;
    u32 selected;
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
    town = new type_town(properties, writtenPlayer(player), hasFort, getNextObjectId());
    selected = g_rmgDraw() % candidates.size();
    position = candidates[selected];
    place_object(town, position);
    TTilePoint trigger = prototype->getTriggerLoc();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    zone->set_town_location(position);
    m_roadTargets.push_back(position);
    ++position.m_y;
    m_map.get_square(position)->set_should_be_passable(true);
    return true;
}

// The guard value of a treasure or mine of a zone: the map's strength
// shifted by the zone's (average leaves it), at most the strongest; a zone
// without monsters has no guards.
i32 type_random_map_generator::get_guard_value(type_map_zone* zone, i32 value)
{
    return m_monsterStrength.guardValue(value, zone->get_definition()->m_monsterStrength);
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
bool type_random_map_generator::place_mine(type_object* object,
    type_map_zone* zone, bool startingMine, i32 spacing)
{
    type_object_type_link* properties = object->get_link();
    TObjectType* prototype = properties->m_prototype;
    std::vector<type_3d_point> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    type_3d_point position;
    type_3d_point nearby;
    type_map_square* item;
    type_zone_def* templateZone = zone->get_definition();
    i32 zoneIndex = templateZone->m_zoneIndex;
    i32 bestObstacleFillCount = 0;
    i32 obstacleFillCount = 0;
    u32 index;
    i32 bestDistance = RMG_STARTING_MINE_MAXIMUM_SQUARED_DISTANCE;
    // Candidate anchors are compared with the town entrance translated by
    // the mine trigger.
    type_3d_point targetAnchor;
    i32 distance;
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
    index = g_rmgDraw() % candidates.size();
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
bool type_random_map_generator::tryPlaceMine(type_map_zone* zone,
    i32 resource, bool startingMine, i32 spacing)
{
    type_object_type_link* properties;
    std::vector<type_object_type_link*> candidates;
    TObjectType* prototype;
    TTerrainType terrain = zone->get_terrain();
    u32 index;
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
    index = g_rmgDraw() % candidates.size();
    properties = candidates[index];
    type_flaggable* mine = new type_flaggable(properties);
    if (!place_mine(mine, zone, startingMine, spacing)) {
        delete mine;
        return false;
    }
    i32 value;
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
    i32 placed = 0;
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
            if (g_rmgDraw() % 2)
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
void type_random_map_generator::place_extra_mines(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    i32 resource;
    i32 total = 0;
    i32 score[NUM_RESOURCES];
    i32 increment[NUM_RESOURCES];
    u8 exhausted[NUM_RESOURCES];
    i32 spacing;
    i32 product = 1;
    i32 selected;
    i32 best;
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
void type_random_map_generator::place_mines()
{
    i32 resource;
    i32 mine;
    u32 index;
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
type_object_type_link* type_random_map_generator::selectObjectPrototype(
    i32 terrain, i32 objectType, i32 subtype)
{
    u32 index;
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
    return candidates[g_rmgDraw() % candidates.size()];
}

// How many cells an object's footprint occupies: its impassable and
// entrance cells.
static i32 countRmgOccupiedCells(const TObjectType* prototype)
{
    i32 occupied = 0;
    for (u32 x = 0; x < prototype->getWidth(); ++x) {
        for (u32 y = 0; y < prototype->getHeight(); ++y) {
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
type_object* type_random_map_generator::createTreasureObject(type_map_zone* zone,
    i32 minimum, i32 maximum, i32* value, bool primary,
    bool allowLinkedPlacement, bool compact,
    type_3d_point position)
{
    type_zone_def* templateZone = zone->get_definition();
    i32 zoneIndex = templateZone->m_zoneIndex;
    u32 index;
    i32 totalWeight = 0;
    type_treasure_def* definition;
    type_object_type_link* candidate;
    std::vector<type_treasure_def*> candidates;
    std::vector<type_object_type_link*> properties;
    i32 objectValue;
    TAdventureObjectType objectType;
    i32 bestValuePerCell = 0;
    i32 occupied;
    i32 valuePerCell;
    const i32 flags = i32(primary) | (i32(allowLinkedPlacement) << 1) | (i32(compact) << 2);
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
        if (extension() && isKindExhausted(definition->get_kind(), zoneIndex))
            continue;
        objectValue = definition->get_value(zone, *this);
        if (objectValue < 0 || objectValue < minimum || objectValue > maximum)
            continue;
        candidate = selectObjectPrototype(
            zone->get_terrain(), definition->get_type(), definition->getSubtype());
        if (!candidate)
            continue;
        if (TRmgExtension::s_observeTreasure)
            TRmgExtension::s_observeTreasure(zoneIndex, minimum, maximum, flags, index, objectValue, totalWeight);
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
    if (TRmgExtension::s_observeTreasure)
        TRmgExtension::s_observeTreasure(zoneIndex, minimum, maximum, flags, TRmgExtension::FinishedList, 0, totalWeight);
    totalWeight = g_rmgDraw() % totalWeight;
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
i32 type_random_map_generator::fillTreasureGroup(type_map_zone* zone,
    type_treasure_block* group, bool compact, i32 value)
{
    type_object* object;
    i32 remainder;
    i32 objectValue = 0;
    i32 total = 0;
    i32 attempts;
    i32 creationAttempts;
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
bool type_random_map_generator::assembleTreasureGroup(type_map_zone* zone,
    type_treasure_block* group, bool compact, i32 minimum, i32 maximum)
{
    group->clear();
    i32 value;
    if (maximum <= minimum)
        value = maximum;
    else
        value = g_rmgDraw() % (maximum - minimum) + minimum;
    value = fillTreasureGroup(zone, group, compact, value);
    if (!value)
        return false;
    i32 guardValue = get_guard_value(zone, value);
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
void type_random_map_generator::commitTreasureGroup(type_treasure_block* group,
    type_3d_point position)
{
    u32 index;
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
bool type_random_map_generator::canPlaceTreasureGroup(type_treasure_block* group,
    type_3d_point position, type_map_zone* zone)
{
    u32 index;
    type_object* object;
    type_3d_point workingPosition;
    TRmgZoneBounds bounds = group->m_bounds;
    type_map_square* source;
    type_map_square* destination;
    type_2d_vector point;
    i32 zoneIndex = zone->get_definition()->m_zoneIndex;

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
    i32 objectType;
    i32 direction;
    i32 firstDirection = RMG_DIRECTION_EAST;
    i32 lastDirection = RMG_DIRECTION_COUNT;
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
bool type_random_map_generator::place_block(type_treasure_block& group,
    type_map_zone* zone, i32 spacing)
{
    type_zone_def* templateZone = zone->get_definition();
    i32 zoneIndex = templateZone->m_zoneIndex;
    std::vector<type_3d_point> candidates;
    u32 selected;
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
    selected = g_rmgDraw() % candidates.size();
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
void type_random_map_generator::place_treasures(type_map_zone* zone)
{
    type_zone_def* slot = zone->get_definition();
    type_treasure_block group;
    i32 density = 0;
    i32 count[RMG_TREASURE_BAND_COUNT];
    i32 step[RMG_TREASURE_BAND_COUNT];
    u8 finished[RMG_TREASURE_BAND_COUNT];
    i32 spacing;
    i32 index;
    i32 product = 1;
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
        spacing = static_cast<i32>(sqrt(static_cast<double>(RMG_WATER_TREASURE_DENSITY_AREA / density)));
    else
        spacing = static_cast<i32>(sqrt(static_cast<double>(RMG_LAND_TREASURE_DENSITY_AREA / density)));
    memset(count, 0, sizeof(count));
    for (index = 0; index < RMG_TREASURE_BAND_COUNT; ++index) {
        if (slot->m_treasure[index].m_maximum >= RMG_TREASURE_MINIMUM_VALUE
            && slot->m_treasure[index].m_density > 0)
            step[index] = product / slot->m_treasure[index].m_density;
    }
    while (true) {
        i32 selected = RMG_NO_CATEGORY;
        i32 minimumCount = 0;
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

// Tallies the zones holding a main town, overall and by town type, for the
// creature treasures' values.
void type_random_map_generator::count_castles()
{
    memset(m_primaryTownZoneCountsByAlignment, 0, sizeof(m_primaryTownZoneCountsByAlignment));
    m_primaryTownZoneCount = 0;
    for (u32 index = 0; index < m_zones.size(); ++index) {
        type_map_zone* zone = m_zones[index];
        if (zone->has_town()) {
            ++m_primaryTownZoneCountsByAlignment[zone->get_town()];
            ++m_primaryTownZoneCount;
        }
    }
    if (extension())
        for (u32 i = 0; i < m_objectGenerators.size(); ++i) {
            type_treasure_def* treasure = m_objectGenerators[i];
            if (treasure->get_type() == CREATURE_GENERATOR_1 || treasure->get_type() == CREATURE_GENERATOR_4)
                static_cast<type_map_dwelling_def*>(treasure)->preparePrices(*this);
        }
}

// Forgets every cell's movement cost and predecessor before a road or
// river search.
void type_random_map_generator::resetMovementCosts()
{
    i32 mapItemCount;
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
void type_random_map_generator::mark_road_distances(type_3d_point position)
{
    std::vector<type_3d_point> openPositions;
    std::vector<i32> openCosts;
    i32 positionCost;
    i32 nextCost;
    i32 stepCost;
    type_map_square* mapItem;
    type_3d_point nextPosition;
    i32 direction;
    bool currentHasRoad;
    u32 i;
    type_object* object;
    i32 subtype;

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
                // A mirrored map's underground does not exist yet.
                if (m_map.get_levels() == MAP_LEVELS_SURFACE_ONLY)
                    break;
                nextPosition = position;
                nextPosition.m_z = 1 - position.m_z;
                mapItem = m_map.get_square(nextPosition);
                nextCost = positionCost + RMG_ROAD_GATE_COST;
                if (nextCost < mapItem->get_distance_to_center()) {
                    mapItem->set_distance_to_center(nextCost, position);
                    insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
                }
                break;
            default:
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
bool type_random_map_generator::make_road(type_3d_point position, TRoadType roadType)
{
    type_map_square* item;
    type_3d_point previous;
    bool painted = false;
    while (1) {
        i32 level = position.m_z;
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
// unsigned value and the loop reads targets from the empty list.
void type_random_map_generator::createRoads()
{
    u32 first;
    u32 second;
    type_3d_point source;
    type_3d_point destination;
    type_map_square* item;
    // A road type chosen in the HD edition takes the place of the draw (one
    // number fewer from the sequence); with eRoadNone no road is made.
    TRoadType roadType = m_roadType >= 0
        ? static_cast<TRoadType>(m_roadType)
        : static_cast<TRoadType>(g_rmgDraw() % RMG_ROAD_TYPE_COUNT + eRoadDirt);
    // Retail bug: with no road target, size() - 1 wraps.
#if HOMM3_FIX_BUGS
    for (first = 0; first + 1 < m_roadTargets.size(); ++first)
#else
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

// RMG_CustomizeObjectProperties.era 0x100333F0 checks all three coordinates
// before routing the river beside a wheel (0x549DE8).
static bool riverPointOnMap(const type_random_map& map, type_3d_point point)
{
    return point.m_x >= 0 && point.m_x < map.get_width() &&
           point.m_y >= 0 && point.m_y < map.get_height() &&
           point.m_z >= 0 && point.m_z < map.get_levels();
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
void type_random_map_generator::createRiverToJoin(type_3d_point source)
{
    resetMovementCosts();

    type_3d_point position;
    std::vector<type_3d_point> openPositions;
    std::vector<i32> openCosts;
    i32 positionCost;
    i32 nextCost;
    type_map_square* mapItem;
    type_3d_point nextPosition;
    i32 direction;
    bool sourceIsSnow;
    TRiverType riverType;
#if HOMM3_FIX_BUGS
    bool reached = false;
#endif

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

            nextCost = positionCost + (g_rmgDraw() & 31) + 1;
            if (mapItem->get_road_type() != eRoadNone)
                nextCost += 30;
            if (nextCost >= mapItem->get_distance_to_center())
                continue;

            mapItem->set_distance_to_center(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);

            if (mapItem->is_water_source()) {
#if HOMM3_FIX_BUGS
                reached = true;
#endif
                openPositions.clear();
                break;
            }
        }
    }

    // Retail bug: tests the last inspected tile, as in routeRiverBedTowardExit.
#if HOMM3_FIX_BUGS
    if (!reached)
        return;
#else
    if (!mapItem->is_water_source() || (extension() && !riverPointOnMap(m_map, nextPosition)))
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
        if (extension() && !riverPointOnMap(m_map, position))
            return;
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
void type_random_map_generator::markRiverCoastTarget(type_3d_point position, i32 direction)
{
    type_3d_point point;
    type_map_square* item;
    type_2d_vector step;
    i32 i;
#if HOMM3_FIX_BUGS
    const i32 lastColumn = m_map.get_width() - 1;
#else
    const i32 lastColumn = m_map.get_width();
#endif

    // Scan both coastal strips from bottom to top in the example above.
    point = position + g_rmgDirections[(direction + RMG_TURN_RIGHT) & TILE_DIRECTION_MASK];
    step = g_rmgDirections[(direction + RMG_TURN_LEFT) & TILE_DIRECTION_MASK];
    for (i = 0; i < 3; ++i) {
        if (point.m_x < 0 || point.m_x > lastColumn
            || point.m_y < 0 || point.m_y >= m_map.get_height())
            return;
        item = m_map.get_square(point);
        if (item->get_terrain() != eTerrainWater)
            return;
        point += step;
    }
    point = position + g_rmgDirections[(direction + 1) & TILE_DIRECTION_MASK];
    for (i = 0; i < 3; ++i) {
        if (point.m_x < 0 || point.m_x > lastColumn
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
        if (point.m_x < 0 || point.m_x > lastColumn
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
void type_random_map_generator::mark_river_sinks()
{
    type_3d_point position;
    type_map_square* item = m_map.get_square(0, 0, 0);
    for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->get_terrain() != eTerrainWater)
                    continue;
                for (i32 direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP)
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
// Retail bug: when the search runs out without reaching an outlet, the last cell
// it looked at is tested instead. If that cell is an outlet the search never
// reached, the drawing follows its unset predecessor (-1, -1, -1) and reads the
// map out of bounds: sampled maps crashed in type_river_map::getTileRiverType.
void type_random_map_generator::routeRiverBedTowardExit(type_3d_point source)
{
    resetMovementCosts();

    type_3d_point position(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION);
    std::vector<type_3d_point> openPositions;
    std::vector<i32> openCosts;
    i32 positionCost;
    i32 nextCost;
    type_map_square* mapItem;
    type_3d_point nextPosition;
    i32 direction;
    i32 index;
    bool sourceIsSnow;
    TRiverType riverType;
#if HOMM3_FIX_BUGS
    bool reached = false;
#endif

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

            nextCost = positionCost + (g_rmgDraw() & 31) + 1;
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
#if HOMM3_FIX_BUGS
                reached = true;
#endif
                openPositions.clear();
                break;
            }
        }
    }

    // Retail bug: tests the last inspected tile, even an unreached one.
#if HOMM3_FIX_BUGS
    if (!reached)
        return;
#else
    if (!mapItem->is_water_sink() || (extension() && !riverPointOnMap(m_map, nextPosition)))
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
        i32 prototypeIndex;
        TObjectType* prototype;
        type_object* riverDelta;
        TTerrainType landType;
        for (direction = 0; direction < RMG_CARDINAL_DIRECTION_COUNT; ++direction) {
            if (mapItem->getBlockedDirections() & (1 << direction))
                break;
        }

        // Each cardinal approach places the delta at a fixed offset from the
        // outlet.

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
        // After the first outlet tile a missing predecessor (seed 40)
        // ends this branch of an ERA river.
        if (extension() && !riverPointOnMap(m_map, position))
            return;
        mapItem = m_map.get_square(position);
        mapItem->set_water_sink(true);
        riverPainter(TTilePoint(position.m_x, position.m_y));
    }
}

// Marks the places rivers may join: every mountain, lake and gem mine, at
// its entrance or the middle of its footprint.
void type_random_map_generator::mark_water_sources()
{
    u32 index;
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
void type_random_map_generator::createRivers()
{
    u32 index;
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
        // The wheel may stand at the edge (0x549DE8 in RMG_CustomizeObjectProperties.era).
        if (!extension() || riverPointOnMap(m_map, position))
            routeRiverBedTowardExit(position);
        if (m_progress)
            m_progress->increment(1000);
    }
}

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
bool type_random_map_generator::make_map()
{
    i32 i;
    u32 selected;
    type_zone_def* slot;
    u8 humanSlots[kNumPlayers];
    u8 allSlots[kNumPlayers];
    i32 j;
    i32 players[kNumPlayers];
    type_map_zone* currentZone;

    // The generator sees one colour of each pair on a mirrored map, with
    // the town chosen for the first of the two.
    if (m_mirrored) {
        for (i = 0; i < m_humanPlayerCount + m_computerPlayerCount; ++i)
            m_townChoices[i] = m_townChoices[MIRROR_COPIES * i];
    }

    if (!m_templates.size())
        return false;
    selected = g_rmgDraw() % m_templates.size();
    m_templateName = m_templates[selected]->m_name;
    // HD makes a mirrored map only from a template whose own name says so.
    if (m_mirrored && !IsMirrorTemplateName(m_templateName.c_str()))
        return false;
    memset(humanSlots, 0, sizeof(humanSlots));
    memset(allSlots, 0, sizeof(allSlots));
    // Retail bug: a starting zone without a player number has index -1. The
    // game's own templates 2SM2i(2) and 2SM0k have such zones. The original
    // writes in front of both arrays, which marks the last human position.
    // Another compiler may keep the template's number there, so the position
    // is marked by name.
    for (i = 0; i < m_templates[selected]->m_zones.size(); ++i) {
        slot = m_templates[selected]->m_zones[i];
        if (slot->m_kind != RMG_TEMPLATE_HUMAN && slot->m_kind != RMG_TEMPLATE_COMPUTER)
            continue;
        if (slot->m_playerIndex < 0) {
#if !HOMM3_FIX_BUGS
            humanSlots[kNumPlayers - 1] = 1;
#endif
            continue;
        }
        if (slot->m_kind == RMG_TEMPLATE_HUMAN)
            humanSlots[slot->m_playerIndex] = 1;
        allSlots[slot->m_playerIndex] = 1;
    }
    j = 0;
    for (i = 0; i < static_cast<i32>(sizeof(m_playerIndexMap) / sizeof(m_playerIndexMap[0])); ++i)
        m_playerIndexMap[i] = -1;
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
        if (j >= kNumPlayers) {
            // Retail bug: there are more humans than positions. The original
            // clears the byte behind allSlots, the template's number, and
            // goes on with the first template.
            selected = 0;
            continue;
        }
        allSlots[j] = 0;
        m_playerIndexMap[++j] = players[i];
    }
    j = 0;
    while (i < m_humanPlayerCount + m_computerPlayerCount) {
        while (j < kNumPlayers && !allSlots[j])
            ++j;
        if (j < kNumPlayers)
            m_playerIndexMap[++j] = players[i];
        ++i;
    }
    place_zones(*m_templates[selected]);
    for (i = 0; i < m_map.get_levels(); ++i)
        create_zones(m_templates[selected], i);
    if (extension())
        prepareKindCounts();
    paintZoneTerrain();
    for (i = 0; i < m_zones.size(); ++i) {
        slot = m_zones[i]->get_definition();
        if (slot->m_playerIndex >= 0 && m_playerIndexMap[slot->m_playerIndex + 1] >= 0)
            m_mirrorPrisoners.AddPlayerTown(m_zones[i]->get_town());
        place_first_town(m_zones[i]);
    }
    for (i = 0; i < m_zones.size(); ++i)
        place_towns(m_zones[i]);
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

// The game's own description.
std::string type_random_map_generator::describe() const
{
    i32 index;
    // Retail bug: nothing bounds the description: a long template name, or
    // eight human seats each with a chosen town, wrote past the 500 bytes
    // Complete has here (sprintf, then unbounded appends). A translation can
    // be longer, so there is room for it.
    char description[2000];
    sprintf(
        description,
        language::Tr("random_map.description"),
        m_templateName.c_str(),
        m_randomSeed,
        m_map.get_width(),
        writtenLevels(),
        m_mirrored ? MIRROR_COPIES * m_humanPlayerCount : m_humanPlayerCount,
        m_mirrored ? MIRROR_COPIES * m_computerPlayerCount : m_computerPlayerCount,
        m_waterContent.description(),
        m_monsterStrength.descriptionLevel());

    switch (m_mapVersion) {
    case RMG_MAP_RESTORATION_OF_ERATHIA:
        strcat(
            description,
            language::Tr("random_map.edition.original"));
        break;
    case RMG_MAP_ARMAGEDDONS_BLADE:
        strcat(
            description,
            language::Tr("random_map.edition.first_expansion"));
        break;
    case RMG_MAP_SHADOW_OF_DEATH:
        strcat(
            description,
            language::Tr("random_map.edition.second_expansion"));
        break;
    }

    for (index = 0; index < kNumPlayers; ++index) {
        if (m_mirrored
                ? (m_fixedHumanPlayers[index / MIRROR_COPIES] >> (index % MIRROR_COPIES)) & 1
                : m_fixedHumanPlayers[index]) {
            strcat(
                description,
                ", ");
            strcat(description, language::Tr(g_rmgPlayerNames[index]));
            strcat(
                description,
                language::Tr("random_map.player_is_human"));
        }

        if (m_townChoices[index] != eTownNeutral) {
            strcat(
                description,
                ", ");
            strcat(description, language::Tr(g_rmgPlayerNames[index]));
            strcat(
                description,
                language::Tr("random_map.town_choice"));
            strcat(
                description,
                // Retail bug: the town named is the one numbered like the
                // player (red castle, blue rampart, ...), not the town
                // chosen. HD+ names the town chosen.
                language::Tr(g_rmgTownNames[m_hdPlusRules ? m_townChoices[index] : index]));
        }
    }
    return description;
}

// H3.RMGDescription.dll loads ten keys through ERA at 0x10002E80.
// The template string and six numbers at 0x10003550 are interleaved
// with the name of the water setting. Interpret only the supplied
// substitutions, so a translation never controls a printf call.
std::string type_random_map_generator::describe(const TRmgNames& names) const
{
    static const char* const waters[] = {
        "RMGDescription.water_none", "RMGDescription.water_normal", "RMGDescription.water_islands"
    };
    static const char* const editions[] = {
        "RMGDescription.original_map", "RMGDescription.first_expansion", "RMGDescription.second_expansion"
    };
    i32 index, humans = 0;
    for (index = 0; index < kNumPlayers; ++index)
        humans += m_fixedHumanPlayers[index] != 0;
    const std::string fields[] = {
        m_templateName, std::to_string(m_randomSeed), std::to_string(m_map.get_width()),
        std::to_string(writtenLevels()), std::to_string(humans), std::to_string(m_humanPlayerCount - humans),
        names.text(waters[m_waterContent.index()]), std::to_string(m_monsterStrength.descriptionLevel())
    };
    std::string text;
    u32 next = 0;
    for (const char* p = names.text("RMGDescription.map_creation"); *p; ++p) {
        if (*p == '%' && p[1] == '%')
            text += *++p;
        else if (*p == '%' && (p[1] == 's' || p[1] == 'i' || p[1] == 'd') && next < sizeof(fields) / sizeof(fields[0])) {
            text += fields[next++];
            ++p;
        } else
            text += *p;
    }
    const std::string separator = names.text("RMGDescription.separator");
    // write_header uses the WoG format only with the generator extension.
    if (m_mapVersion >= RMG_MAP_RESTORATION_OF_ERATHIA && m_mapVersion <= RMG_MAP_SHADOW_OF_DEATH)
        text += separator + names.text(extension() ? "RMGDescription.third_expansion" :
                                      editions[m_mapVersion - RMG_MAP_RESTORATION_OF_ERATHIA]);
    for (index = 0; index < kNumPlayers; ++index) {
        if (m_fixedHumanPlayers[index])
            text += separator + names.players[index] + names.text("RMGDescription.is_human");
        if (m_townChoices[index] != eTownNeutral)
            text += separator + names.players[index] + names.text("RMGDescription.town_choice")
                + names.towns[m_townChoices[index] + 1];
    }
    return text;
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
void type_random_map_generator::write_header(TAbstractFile* outfile)
{
    // HD+'s map description shows a seed drawn near the real one (one
    // number more from the sequence); the real one is hidden after the
    // description's end.
    if (m_hdPlusRules) {
        m_hiddenSeed = m_randomSeed;
        m_randomSeed = g_rmgDraw() % (RMG_SHOWN_SEED_FARTHEST - RMG_SHOWN_SEED_NEAREST + 1)
            + (m_hiddenSeed - RMG_SHOWN_SEED_FARTHEST);
    }

    i32 index;
    if (m_mirrored) {
        for (index = MIRROR_COPIES * (m_humanPlayerCount + m_computerPlayerCount) - 1;
             index >= 0; --index)
            m_townChoices[index] = m_townChoices[index / MIRROR_COPIES];
    }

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
        // WoG patches the format at 0x54A1D4 in the running game. The
        // rest of its header still follows the Shadow of Death layout.
        version = extension() ? MAP_FORMAT_WAKE_OF_GODS : MAP_FORMAT_SHADOW_OF_DEATH;
        break;
    }
    write_long(outfile, static_cast<i32>(version));

    write_char(outfile, 1);

    write_long(outfile, m_map.get_width());

    write_char(outfile, writtenLevels() > MAP_LEVELS_SURFACE_ONLY);

    std::string mapName(m_mapName);
    if (mapName.empty())
        mapName = language::Tr("random_map.name");
    write_long(outfile, mapName.length());
    outfile->write(mapName.c_str(), mapName.length());

    std::string description = g_rmgNames ? describe(*g_rmgNames) : describe();
    // HD+ hides the real seed after the description's end: its eight
    // nibbles as bytes 0 to 15, the lowest first, then a zero byte.
    if (m_hdPlusRules) {
        for (i32 nibble = 0; nibble < RMG_HIDDEN_SEED_NIBBLES; ++nibble)
            description += static_cast<char>(
                (m_hiddenSeed >> (RMG_NIBBLE_BITS * nibble)) & RMG_NIBBLE_MASK);
        description += '\0';
    }
    write_long(outfile, static_cast<i32>(description.size()));
    outfile->write(description.data(), description.size());

    write_char(outfile, GAME_DIFFICULTY_NORMAL);
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
        write_char(outfile, MAP_NO_HERO_LEVEL_LIMIT);
    }

    u8 canBeHuman[kNumPlayers];
    u8 canBeComputer[kNumPlayers];
    // Never read.
    u8 unusedPlayerFlags[kNumPlayers];
    i32 legalAlignments[kNumPlayers];
    type_3d_point mainTowns[kNumPlayers];
    memset(canBeHuman, 0, sizeof(canBeHuman));
    memset(canBeComputer, 0, sizeof(canBeComputer));
    memset(legalAlignments, 0, sizeof(legalAlignments));
    memset(unusedPlayerFlags, 0, sizeof(unusedPlayerFlags));
    memset(mainTowns, 0, sizeof(mainTowns));
    type_map_zone* zone;
    type_zone_def* templateZone;
    i32 player;
    i32 generatedHumanTowns = 0;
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

    // From here on both levels count: the colours above become the even
    // numbers, and each has its twin next to it.
    if (m_mirrored) {
        for (index = kNumPlayers / MIRROR_COPIES - 1; index >= 0; --index) {
            canBeHuman[MIRROR_COPIES * index + MIRROR_TWIN]
                = canBeHuman[MIRROR_COPIES * index] = canBeHuman[index];
            canBeComputer[MIRROR_COPIES * index + MIRROR_TWIN]
                = canBeComputer[MIRROR_COPIES * index] = canBeComputer[index];
            legalAlignments[MIRROR_COPIES * index + MIRROR_TWIN]
                = legalAlignments[MIRROR_COPIES * index] = legalAlignments[index];
            mainTowns[MIRROR_COPIES * index + MIRROR_TWIN]
                = mainTowns[MIRROR_COPIES * index] = mainTowns[index];
            mainTowns[MIRROR_COPIES * index + MIRROR_TWIN].m_z = RMG_UNDERGROUND_LEVEL;
        }
    }

    m_humanPlayerCount = 0;
    m_computerPlayerCount = 0;
    // Retail bug: a seat with both flags counts only as human but enters
    // both team draws. When teams are assigned, the computer draw can run
    // out of places and take g_rmgDraw() % 0. This needs a template that gives
    // one player a human and a computer zone. The game has none.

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

    // Teams chosen per colour in the HD edition: eight teams, each colour's
    // number; colours not in play are ignored when the map is read.
    if (m_teamsByColour) {
        write_char(outfile, kNumPlayers);
        outfile->write(m_teamOfColour, sizeof(m_teamOfColour));
    } else {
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
            write_char(outfile, RMG_NO_TEAMS);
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
    for (i32 artifactIndex = 0; artifactIndex < kNumArtifacts; ++artifactIndex) {
        disabledArtifacts[artifactIndex] =
            akArtifactTraits[artifactIndex].m_comboType != NO_ARTIFACT_COMBINATION;
    }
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

        for (i32 hero = 0; hero < kNumHeroes; ++hero) {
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
static void assignRmgTeams(
    i32 teamCount,
    i32 playerCount,
    i32 firstTeam,
    const u8* players,
    char* teams)
{
    i32 index;
    i32 team;
    i32 count;
    i32 playersPerTeam[kNumPlayers];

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

        count = g_rmgDraw() % count;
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
static void writeRmgObjectPrototype(TAbstractFile* outfile, TObjectType* prototype)
{
    i32 nameLength = prototype->getImageName().length();
    write_long(outfile, nameLength);
    outfile->write(prototype->getImageName().c_str(), nameLength);
    u8 mask[OBJECT_MASK_HEIGHT];
    i32 x;
    i32 y;
    i32 bit;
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
    u8 terrainMask[2];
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
    i32 reserved[kNumObjectTypeReserved / sizeof(i32)];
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
bool type_random_map_generator::save(TAbstractFile* outfile)
{
    write_header(outfile);
    write_long(outfile, 0);
    // A mirrored map's one level is written twice, and so are the objects.
    const i32 copies = m_mirrored ? MIRROR_COPIES : 1;
    i32 copy;
    type_3d_point position;
    for (copy = 0; copy < copies; ++copy) {
        type_map_square* item = m_map.get_square(0, 0);
        for (position.m_z = 0; position.m_z < m_map.get_levels(); ++position.m_z)
            for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y)
                for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
                    item->save(outfile);
                    ++item;
                }
    }
    i32 type;
    u32 index;
    i32 prototypeCount = 2;
    for (type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (index = 0; index < m_objectPrototypes[type].size(); ++index) {
            if (static_cast<i32>(m_objectPrototypes[type][index]->m_refCount) > 0)
                m_objectPrototypes[type][index]->m_prototypeIndex = prototypeCount++;
        }
    write_long(outfile, prototypeCount);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[RANDOM_MONSTER][0]->m_prototype);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[TERRAIN_HOLE][0]->m_prototype);
    for (type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (index = 0; index < m_objectPrototypes[type].size(); ++index) {
            if (static_cast<i32>(m_objectPrototypes[type][index]->m_refCount) > 0)
                writeRmgObjectPrototype(outfile, m_objectPrototypes[type][index]->m_prototype);
        }
    write_long(outfile, m_objects.size() * copies);
    i32 objectType;
    for (copy = 0; copy < copies; ++copy) {
        for (type = 0; type < m_objects.size(); ++type) {
            objectType = m_objects[type]->get_link()->m_prototype->getType();
            if (!akAdvObjectTypeTraits[objectType].m_isDecoration)
                continue;
            if (copy > 0)
                m_objects[type]->mirror();
            m_objects[type]->write(outfile, m_mapVersion);
        }
    }
    for (copy = 0; copy < copies; ++copy) {
        for (type = 0; type < m_objects.size(); ++type) {
            objectType = m_objects[type]->get_link()->m_prototype->getType();
            if (akAdvObjectTypeTraits[objectType].m_isDecoration)
                continue;
            if (copy > 0)
                m_objects[type]->mirror();
            m_objects[type]->write(outfile, m_mapVersion);
        }
    }
    if (m_progress)
        m_progress->increment(2000);
    return write_long(outfile, 0);
}

// Draws a hero for a prison among those the map does not use yet: the
// first RMG_PRISON_HERO_COUNT heroes from AB on, the RoE heroes before.
// The hero is then taken; with none left there is no hero.
//
// Retail bug: the draw does not look at the starting heroes the players
// chose. One of them can be drawn for a prison; the hero then starts with
// that player and the prison turns out to be empty. The HD edition draws
// with pick_unreserved_hero instead.
THeroID type_random_map_generator::pick_hero()
{
    if (m_reservesStartingHeroes)
        return pick_unreserved_hero();

    i32 hero;
    i32 available = 0;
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

    available = g_rmgDraw() % available;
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

// The HD edition's draw: among the heroes the map does not use yet and no
// player chose as a starting hero. The heroes the map's format cannot have
// in a prison are already barred, so without a choice the pool is the
// original's; but the draw counts the free heroes upwards from the first,
// so the same roll gives another hero.
THeroID type_random_map_generator::pick_unreserved_hero()
{
    i32 hero;
    i32 available = 0;
    for (hero = 0; hero < kNumHeroes; ++hero) {
        if (!m_disabledHeroes[hero] && !m_reservedHeroes[hero])
            ++available;
    }
    if (!available)
        return eHeroNone;

    available = g_rmgDraw() % available;
    for (hero = 0; hero < kNumHeroes; ++hero) {
        if (!m_disabledHeroes[hero] && !m_reservedHeroes[hero]) {
            if (available == 0)
                break;
            --available;
        }
    }
    m_disabledHeroes[hero] = true;
    return THeroID(hero);
}

// Measures how many connections each zone is from origin, over the
// template's connection graph; unreached zones stay at
// RMG_QUEST_UNREACHED_DISTANCE.
void type_random_map_generator::calculateQuestZoneDistances(type_map_zone* origin)
{
    u32 index;
    std::vector<type_map_zone*> pending;
    type_map_zone* current;
    type_map_zone* next;
    type_zone_def* slot;
    type_zone_def* destination;
    i32 last;
    i32 first;
    i32 middle;
    i32 distance;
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
            if (!destination)
                continue;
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
// The group keeps only RMG_QUEST_GROUP_SPACING from other objects.
bool type_random_map_generator::placeQuestGroup(
    type_treasure_block* group, type_map_zone* origin)
{
    std::vector<type_map_zone*> candidates;
    type_map_zone* sharedZone;
    u32 index;
    calculateQuestZoneDistances(origin);
    for (index = 0; index < m_zones.size(); ++index) {
        sharedZone = m_zones[index];
        if (sharedZone->get_zone_distance() == 1)
            sharedZone->set_zone_distance(RMG_QUEST_ADJACENT_ZONE_SCORE + g_rmgDraw() % RMG_QUEST_DISTANCE_SCALE);
        else
            sharedZone->set_zone_distance(sharedZone->get_zone_distance()
                * RMG_QUEST_DISTANCE_SCALE + g_rmgDraw() % RMG_QUEST_DISTANCE_SCALE);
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
        u32 insertion;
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
bool type_random_map_generator::create_quest(t_quest_artifact* object)
{
    i32 available = 0;
    i32 index;
    type_seer_hut* seerHut = object->get_seer();
    // Only treasure-class artifacts, with the mods no part of a combination (0x54B9C0).
    for (index = 0; index < kNumArtifacts; ++index) {
        if (akArtifactTraits[index].m_disabled)
            continue;
        if (extension() && akArtifactTraits[index].m_targetCombo != NO_ARTIFACT_COMBINATION)
            continue;
        if (!m_usedQuestArtifacts[index] && (akArtifactTraits[index].m_class & ArtifactClassTreasure))
            ++available;
    }
    if (available < RMG_LOW_QUEST_ARTIFACT_COUNT)
        m_questArtifactPoolLow = true;
    if (!available)
        return false;
    available = g_rmgDraw() % available;
    for (index = 0; index < kNumArtifacts; ++index) {
        if (akArtifactTraits[index].m_disabled)
            continue;
        if (extension() && akArtifactTraits[index].m_targetCombo != NO_ARTIFACT_COMBINATION)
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
    i32 zone = item->get_zone_number();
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
        i32 value = definition->get_value(origin, *this);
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
bool type_random_map_generator::placeKeyTentGuard(type_object* object, i32 maxValue)
{
    u32 index;
    i32 color = object->get_link()->m_prototype->getExtra();
    for (index = 0; index < m_objectPrototypes[BORDER_GUARD].size(); ++index) {
        if (m_objectPrototypes[BORDER_GUARD][index]->m_prototype->getExtra() == color)
            break;
    }
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return false;
    type_map_square* item = get_terrain_ptr(object->get_location());
    i32 zoneIndex = item->get_zone_number();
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
// object passed is always in the list. The test is written as the capacity
// check it amounts to, as in remove.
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
    if (m_objects.capacity() != 0)
    {
        m_objects.erase(found);
        --m_objectCountByType[prototype->getType()];
        TTilePoint trigger = prototype->getTriggerLoc();
        type_map_zone* zone;
        i32 zoneIndex;
        i32 count;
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

// Never called.
// Undo a placement using the tile flags saved by commitTreasureGroup.
void type_random_map_generator::remove_block(type_treasure_block* group)
{
    u32 index;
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
void type_random_map_generator::replaceObjectWithTreasure(type_object* object, i32 value)
{
    type_3d_point position = object->get_location();
    i32 actualValue;
    remove_object(object);
    type_map_square* item = get_terrain_ptr(position);
    i32 zoneIndex = item->get_zone_number();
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
type_map_generator::type_map_generator(i32 width, i32 height, i32 levels)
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
    m_reservesStartingHeroes = false;
    m_addedZonesDrawTowns = false;
    m_roadType = RMG_RANDOM_ROAD_TYPE;
    m_teamsByColour = false;
    memset(m_teamOfColour, 0, sizeof(m_teamOfColour));
    m_hdPlusRules = false;
    m_leftOutObjects = 0;
    m_mirrored = false;
    m_seed = RMG_NO_SEED;
    for (i32 player = 0; player < kNumPlayers; ++player) {
        m_townChoices[player] = eTownNeutral;
        m_heroChoices[player] = eHeroNone;
    }
}

// The request keeps the corrected player counts even if generation fails.
// Team adjustments made while writing the map affect only the generator.
type_map_generator_error type_map_generator::make_map(TAbstractFile* outfile, type_progress_bar* progress)
{
    if (!m_mirrored
        && m_humanPlayerCount + m_computerPlayerCount < RMG_MINIMUM_PLAYER_COUNT) {
        m_humanPlayerCount = 1;
        m_computerPlayerCount = 1;
    }
    type_random_map_generator generator(*this, progress);
    m_mirrorPortals = generator.m_mirrorColours;
    if (!generator.make_map())
        return RANDOM_MAP_GENERATION_FAILED;
    type_map_generator_error result = RANDOM_MAP_OK;
    if (!generator.save(outfile))
        result = RANDOM_MAP_WRITE_FAILED;
    return result;
}

// Generates a map into a new gzip file (compression level 6).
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
