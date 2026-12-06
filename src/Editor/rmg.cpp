#include "includes.h"
#include "bitset_iterator.h"
#include "packed_bits.h"
#include "homm3_minmax.h"

#include <algorithm>
#include <bitset>
#include <ctype.h>
#include <functional>
#include <list>
#include <math.h>
#include <queue>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>

// The game compiles this source against a precompiled header (/YX: the whole
// include block below), and rmg.h reads terrain.h. The back end merges the
// precompiled stream and this file's by body offset, so tryAddObject must
// stand 564 to 752 bytes of function bodies behind the first mask (a mask is
// 188). tryAddObject is at 81,233 of this file's stream; the includes ahead
// of rmg.h give 80,405. The request header, whose constructor this source
// defines, is read here ahead of the generator's header (rmg.h reads it
// behind terrain.h otherwise): its bodies add 86 and put the first mask at
// 80,491, 742 ahead of tryAddObject. The window is one constraint on two
// unknowns; which header the original read at this spot is not known.
#include "rmg_request.h"
#include "rmg.h"

#include "abstractfile.h"
#include "advmgr_objects.h"
#include "armygrp.h"
#include "artifact.h"
#include "hero.h"
#include "mapcell.h"
#include "objnames.h"
#include "resourcemanager.h"
#include "rmg_terrain.h"
#include "savegame.h"
#include "textresource.h"
#include "town.h"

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
    RMG_DIRECTION_COUNT = 8,
    // From here on (NW, N, NE) the directions step north.
    RMG_FIRST_NORTHERN_DIRECTION = RMG_DIRECTION_NORTH_WEST,
    // Cardinal c is direction c * 2; stepping by this visits E, S, W, N.
    RMG_CARDINAL_DIRECTION_STEP = 2,
    RMG_CARDINAL_DIRECTION_COUNT = RMG_DIRECTION_COUNT / RMG_CARDINAL_DIRECTION_STEP
};

// Candidate town types one zone terrain can list.
enum ERmgTerrainTownChoiceLimits {
    RMG_TERRAIN_TOWN_CHOICE_COUNT = 4
};

enum ERmgRadialDirectionLimits {
    RMG_RADIAL_DIRECTION_COUNT = 32
};

// Guard strengths: the zone scale (ERmgZoneMonsterStrength) shifted by the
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

// First plain (shape 0) water frame.
enum ERmgWaterFrames {
    RMG_WATER_BASE_FRAME = 21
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

// Bits of the H3M tile flag byte.
enum ERmgTileFlags {
    RMG_TILE_TERRAIN_FLIP_X = 0x01,
    RMG_TILE_TERRAIN_FLIP_Y = 0x02,
    RMG_TILE_RIVER_FLIP_X = 0x04,
    RMG_TILE_RIVER_FLIP_Y = 0x08,
    RMG_TILE_ROAD_FLIP_X = 0x10,
    RMG_TILE_ROAD_FLIP_Y = 0x20,
    RMG_TILE_COASTAL = 0x40
};

// Witch hut skill mask: the first 16 secondary skills except Navigation and
// Necromancy.
enum ERmgWitchHutSkills {
    RMG_WITCH_HUT_ALLOWED_SKILLS = 0xffff
        & ~((1 << eSecSkillNavigation) | (1 << eSecSkillNecromancy))
};

// getValue result for a treasure this zone or moment cannot offer.
enum ERmgTreasureOffer {
    RMG_TREASURE_NOT_OFFERED = -1
};

// Spell-trait flag of spells the map loader disables on every map (see
// game.cpp); never a generated reward. The ERmg* enums are also what
// tools/homm3-rmg reads from this file, so the generator keeps its own
// name for the armygrp.h flag.
enum ERmgSpellTraitFlags {
    RMG_SPELL_DISABLED_BY_DEFAULT = SPELL_FLAG_DISABLED_BY_DEFAULT
};

// Progress steps reported by loadObjectPrototypes, which the base
// constructor runs and budgets.
enum ERmgPrototypeLoadProgress {
    RMG_PROTOTYPE_LOAD_PROGRESS = 15300
};

// Monolith subtypes, per kind, that maps before Shadow of Death may use.
enum ERmgMonolithSubtypeLimits {
    RMG_PRE_SOD_MONOLITH_SUBTYPE_COUNT = 3
};

// Weighted placement counts reach about (count + 1) times the product of a
// zone's enabled densities; half the s32 range leaves room for their total.
enum ERmgDensityLimit {
    RMG_MAXIMUM_DENSITY_PRODUCT = 0x3fffffff
};

// Creature dwelling subtypes offered as treasures (gCreatureGenerator1Types).
enum ERmgDwellingSubtypeCounts {
    RMG_DWELLING_SUBTYPE_COUNT = 80,
    RMG_ROE_DWELLING_SUBTYPE_COUNT = 58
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
    // 144x144 tiles, the extra-large map size: towns and extra mines.
    RMG_TOWN_AND_MINE_DENSITY_AREA = 4 * 144 * 144,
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
    RMG_ROAD_TYPE_COUNT = eRoadCobblestone
};

// Artifact ids an AB map knows: it ends before the SoD combination artifacts.
enum ERmgArtifactCount {
    RMG_AB_ARTIFACT_COUNT = kNumABArtifacts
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

int getRmgDistance(TRmgPoint first, TRmgPoint second)
{
    return static_cast<int>(sqrt(static_cast<double>(
        (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y))));
}

typedef std::set<TRmgPoint> TRmgPointSet;

// These are real base-class defaults, not missing hooks.
void type_object::releaseReservation() {}
bool type_object::completePlacement() { return true; }

bool type_treasure_def::requiresLinkedPlacement() { return false; }
bool type_quest_creature_def::requiresLinkedPlacement() { return true; }
bool type_quest_experience_def::requiresLinkedPlacement() { return true; }
bool type_quest_gold_def::requiresLinkedPlacement() { return true; }
bool type_key_tent_def::requiresLinkedPlacement() { return true; }

int g_rmgMapObjectLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
int g_rmgZoneObjectLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
static const TRmgObjectLimit g_rmgMapObjectLimitOverrides[30] = {
    { EVENT, 200 },
    { BLACK_BOX, 200 },
    { OBELISK, 48 },
    { BOAT, 64 },
    { TRAINING_GROUNDS, 32 },
    { DEFENSE_TOWER, 32 },
    { GARDEN_OF_REVELATION, 32 },
    { MERC_CAMP, 32 },
    { POWER_SCHOOL, 32 },
    { TREE_OF_KNOWLEDGE, 32 },
    { LIBRARY, 32 },
    { ARENA, 32 },
    { MAGIC_SCHOOL, 32 },
    { WAR_SCHOOL, 32 },
    { UNIVERSITY, 32 },
    { WITCH_HUT, 32 },
    { SHRINE1, 32 },
    { SHRINE2, 32 },
    { SHRINE3, 32 },
    { SIREN, 32 },
    { MYSTICAL_GARDEN, 32 },
    { WATER_WHEEL, 32 },
    { WINDMILL, 32 },
    { MAGIC_SPRING, 32 },
    { DEAD_GUY, 32 },
    { LEAN_TO, 32 },
    { WARRIOR_TOMB, 32 },
    { WAGON, 32 },
    { SEER, 48 },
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

namespace {
// Defined ahead of the progress bar. The cinit writes these eight clockwise
// neighbours. The river search advances by two entries, selecting only the
// four cardinal offsets. The current TRmgPoint constructor reproduces all 127
// initializer bytes after resolving the 16 table references, including
// repeated constant loads.
TRmgPoint g_rmgDirections[RMG_DIRECTION_COUNT] = {
    TRmgPoint(1, 0),
    TRmgPoint(1, 1),
    TRmgPoint(0, 1),
    TRmgPoint(-1, 1),
    TRmgPoint(-1, 0),
    TRmgPoint(-1, -1),
    TRmgPoint(0, -1),
    TRmgPoint(1, -1)
};
}  // namespace

type_progress_bar::type_progress_bar(int totalSteps)
{
    m_steps = totalSteps;
    m_done = 0;
}

type_progress_bar::~type_progress_bar()
{
}

// The derived progress dialog overrides the same interface while the base
// Advance slot stays pure.
void type_progress_bar::setTotal(int totalSteps)
{
    m_steps = totalSteps;
}

namespace {
// Four six-entry tables drive Complete's guarded-zone connection strength.
int g_rmgGuardThresholdLow[RMG_GUARD_STRENGTH_COUNT] = {50000, 2500, 1500, 1000, 500, 0};
int g_rmgGuardThresholdHigh[RMG_GUARD_STRENGTH_COUNT] = {50000, 7500, 7500, 7500, 5000, 5000};
int g_rmgGuardScaleLow[RMG_GUARD_STRENGTH_COUNT] = {0, 2, 3, 4, 6, 6};
int g_rmgGuardScaleHigh[RMG_GUARD_STRENGTH_COUNT] = {0, 2, 3, 4, 4, 6};
int g_rmgTerrainTownChoices[kNumTownTypes][RMG_TERRAIN_TOWN_CHOICE_COUNT] = {
    {TOWN_CASTLE, TOWN_RAMPART, TOWN_NECROPOLIS, eTownNeutral},   // dirt
    {TOWN_STRONGHOLD, eTownNeutral, 0, 0},                        // sand
    {TOWN_CASTLE, TOWN_RAMPART, eTownNeutral, 0},                 // grass
    {TOWN_TOWER, eTownNeutral, 0, 0},                             // snow
    {TOWN_FORTRESS, TOWN_NECROPOLIS, eTownNeutral, 0},            // swamp
    {TOWN_STRONGHOLD, TOWN_CONFLUX, eTownNeutral, 0},             // rough
    {TOWN_DUNGEON, TOWN_INFERNO, TOWN_NECROPOLIS, eTownNeutral},  // subterranean
    {TOWN_INFERNO, eTownNeutral, 0, 0},                           // lava
    {eTownNeutral, 0, 0, 0}                                       // water
};
static const int g_rmgTownNativeTerrains[kNumTownTypes] = {
    eTerrainGrass, eTerrainGrass, eTerrainSnow, eTerrainLava, eTerrainDirt,
    eTerrainDirt, eTerrainRough, eTerrainSwamp, eTerrainGrass
};
// Decoration type ordinals, excluding terrain holes, rivers and roads. The
// final six are the expansion decorations, which the shared object type enum
// does not name.
static const int g_rmgDecorationTypes[45] = {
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
static const int g_rmgLandRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {2, 0, 3, 1};
static const int g_rmgSnowRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {7, 5, 4, 6};
}  // namespace

// So the anonymous namespace closes around it: it is the one external
// table of the run (rmg.h).
int g_rmgCreatureValueByLevel[7] = {5000, 7000, 9000, 12000, 16000, 21000, 27000};

namespace {
// Thirty-two radial directions used by the placement and boundary passes.
// North is up:
//         24
//   16     .     0
//          8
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

static const char* g_rmgWaterNames[3] = {
    "None",
    "normal",
    "islands"
};

static const char* g_rmgPlayerNames[RMG_PLAYER_COUNT] = {
    "red",
    "blue",
    "tan",
    "green",
    "orange",
    "purple",
    "teal",
    "pink"
};

static const char* g_rmgTownNames[kNumTownTypes] = {
    "castle",
    "rampart",
    "tower",
    "inferno",
    "necropolis",
    "dungeon",
    "stronghold",
    "fortress",
    "conflux"
};

// ReadRmgTemplateZones repeatedly tests a nullable field for a nonempty,
// non-space leading character.
static bool isRmgTemplateFieldSet(const char* value)
{
    return value && value[0] && value[0] != ' ';
}
} // namespace

static void assignRmgTeams(
    int teamCount,
    int playerCount,
    int firstTeam,
    const unsigned char* players,
    char* teams);

TRmgMapItem::TRmgMapItem()
{
    clear();
}

// The destructor is written out.
TRmgMapItem::~TRmgMapItem()
{
}

// The array constructor calls this initializer after constructing m_objects,
// and type_random_map::clear calls it for every allocated cell. Exact: erase
// the pointer vector before taking connection and tileData snapshots, and
// write terrain directly. Three snapshots, carrying the connection across the
// erase, or writing every packed field directly all fall short. The
// independent reset oracle checks 16,384 states and rejects six controls that
// corrupt masks, preserved coordinates, or pointer-vector clearing.
void TRmgMapItem::clear()
{
    m_objects.clear();
    TRmgBorderConnection connection = m_connection;
    TRmgGroundTileData tileData = m_tileData;

    connection.m_present = 0;
    m_tile.m_landType = eTerrainWater;
    m_tile.m_terrainFrame = RMG_WATER_BASE_FRAME;
    m_tile.m_riverType = 0;
    m_tile.m_riverFrame = 0;
    m_tile.m_roadType = 0;
    tileData.m_roadFrame = 0;
    tileData.m_blockedDirections = 0;
    tileData.m_connectionDirection = 0;
    tileData.m_terrainFlipX = 0;
    tileData.m_terrainFlipY = 0;
    tileData.m_riverFlipX = 0;
    tileData.m_riverFlipY = 0;
    tileData.m_roadFlipX = 0;
    tileData.m_roadFlipY = 0;
    tileData.m_coastal = 0;
    tileData.m_objectEntrance = 0;
    tileData.m_placementOutline = 0;
    tileData.m_passable = 1;
    tileData.m_obstacleFill = 0;
    tileData.m_pathClearance = 1;
    tileData.m_paintZoneTerrain = 0;
    tileData.m_riverJoinTarget = 0;
    tileData.m_riverOutletTarget = 0;
    tileData.m_nearRiver = 0;
    m_connection = connection;
    m_movement.m_cost = RMG_CLEARED_CELL_COST;
    m_movement.m_zonePathCost = RMG_CLEARED_CELL_COST;
    m_zoneState.m_objectDistance = RMG_CLEARED_CELL_COST;
    m_zoneState.m_zone = RMG_NO_ZONE;
    m_zoneState.m_connectionZone = RMG_NO_ZONE;
    m_previousTile.m_x = RMG_NO_POSITION;
    m_tileData = tileData;
}

// The one-level view constructor is written out, ahead of the allocating
// one.
type_random_map::type_random_map(TRmgMapItem* items, int width, int height, int levels)
{
    m_mapItems = items;
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = false;
}

// The allocation uses the initialized dimensions.
type_random_map::type_random_map(int width, int height, int levels)
{
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = true;
    m_mapItems = new TRmgMapItem[m_mapWidth * m_mapHeight * m_numberLevels];
}

// The array-delete helper for TRmgMapItem uses the 0x30-byte stride and
// delegates every element to the implicit destructor above.

type_random_map::~type_random_map()
{
    if (m_ownsMapItems)
        delete[] m_mapItems;
}

void type_random_map::clear()
{
    TRmgMapItem* mapItem = m_mapItems;
    int mapItemCount = m_mapWidth * m_mapHeight * m_numberLevels;
    while (mapItemCount--) {
        mapItem->clear();
        ++mapItem;
    }
}

bool type_random_map::hasConnectedOutline(
    const std::vector<TRmgPoint>& outline, TRmgMapPosition position,
    unsigned char allowEntrances, TRmgZone* zone, unsigned char requirePathClearance)
{
    bool blocked = true;
    bool foundBoundary = false;
    bool waterZone = zone->m_terrain == eTerrainWater;
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    for (unsigned int index = 0; index < outline.size() + 1; ++index) {
        bool previouslyBlocked = blocked;
        TRmgPoint offset(outline[index % outline.size()]);
        int x = position.m_x + offset.m_x;
        int y = position.m_y + offset.m_y;
        if (x < 0 || x >= m_mapWidth || y < 0 || y >= m_mapHeight) {
            blocked = true;
        } else {
            TRmgMapItem* item = getMapItem(x, y, position.m_z);
            if (!allowEntrances && item->isObjectEntrance())
                return false;
            blocked = !item->isPassable() || item->isObjectEntrance();
            if (requirePathClearance && !item->hasPathClearance())
                blocked = true;
            if ((item->getLandType() == eTerrainWater) != waterZone)
                blocked = true;
            if (item->m_zoneState.m_zone != zoneIndex)
                blocked = true;
        }
        if (blocked && !previouslyBlocked) {
            if (foundBoundary)
                return false;
            foundBoundary = true;
        }
    }
    if (blocked && !foundBoundary)
        return false;
    return true;
}

// The clipped 3x3 and 5x5 scans below write their four limits in place
// through min/max; the order differs by author: X minimum first in the map's
// own scans, Y first in the generator's. The map and its river adapter clip
// against the extent members; the generator's scans read
// getWidth()/getHeight(). Windows decides that only in
// repairWaterZoneBorders (see there). A shared per-axis helper is not the
// source: it packs repairWaterZoneBorders' limits onto the min/max argument
// slots in both Windows images.

void type_random_map::markCoastalTiles()
{
    TRmgMapPosition position;
    TRmgMapItem* item = m_mapItems;
    for (position.m_z = 0; position.m_z < m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_mapWidth; ++position.m_x, ++item) {
                if (item->getLandType() == eTerrainWater) {
                    TRmgZoneBounds bounds;
                    bounds.m_minimumX = max(position.m_x - 1, 0);
                    bounds.m_minimumY = max(position.m_y - 1, 0);
                    bounds.m_maximumX = min(position.m_x + 2, m_mapWidth);
                    bounds.m_maximumY = min(position.m_y + 2, m_mapHeight);
                    for (int nearY = bounds.m_minimumY; nearY < bounds.m_maximumY; ++nearY) {
                        for (int nearX = bounds.m_minimumX; nearX < bounds.m_maximumX; ++nearX) {
                            TRmgMapItem* neighbor = getMapItem(nearX, nearY, position.m_z);
                            if (neighbor->getLandType() != eTerrainWater
                                && neighbor->getLandType() != eTerrainRock)
                                neighbor->m_tileData.m_coastal = 1;
                        }
                    }
                }
            }
        }
    }
}

// BuildRoadCostMap and CreateRiver both materialize a separate by-value
// position immediately before this identical descending binary search.
static void insertRmgWorkItem(
    std::vector<TRmgMapPosition>& positions,
    std::vector<int>& costs,
    TRmgMapPosition position,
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

// Each neighbour is the shared by-value translation of the popped position.
// All eight sorted insertions in the other five position-worklist callers are
// position-first. Their position-insert argument addresses and 12-byte strides
// establish the order independently of labels. A global helper reorder
// contradicts those calls. Withdraw only this flood's contradicted helper
// attribution: its local cost-first routine consumes the neighbor itself,
// whereas the supported road/river expansions consume another by-value
// coordinate copy. The position-first helper and all its real callers stay
// intact. Vector/array/range and result-reference variants do not resolve that
// contradiction; none is used. Reusing queuedCost and scalar lookup overloads
// do not help.
void type_random_map::floodConnectionCosts(TRmgMapPosition position, bool waterZone)
{
    std::vector<int> costs;
    std::vector<TRmgMapPosition> positions;
    TRmgMapItem* seed = getMapItem(position);
    int zone = seed->m_zoneState.m_zone;
    positions.push_back(position);
    costs.push_back(0);
    seed->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    while (positions.size() > 0) {
        TRmgMapPosition currentPosition = positions.back();
        int cost = costs.back();
        TRmgMapItem* current = getMapItem(currentPosition);
        positions.pop_back();
        costs.pop_back();
        int currentZone = current->m_zoneState.m_zone;
        int currentCost = currentZone == zone
            ? current->m_movement.m_cost : current->m_movement.m_zonePathCost;
        int direction = RMG_DIRECTION_COUNT;
        if (current->isObjectEntrance()) {
            int objectType = current->getObjectType();
            if (!akAdvObjectTypeTraits[objectType].m_enterableFromNorth)
                direction = RMG_FIRST_NORTHERN_DIRECTION;
        }
        while (direction--) {
            cost = currentCost + 1;
            TRmgMapPosition nextPosition = currentPosition + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= getWidth()
                || nextPosition.m_y < 0 || nextPosition.m_y >= getHeight())
                continue;
            TRmgMapItem* next = getMapItem(nextPosition);
            if (next->m_zoneState.m_zone < 0 || !next->isPassable())
                continue;
            if (next->isObjectEntrance()) {
                int objectType = next->getObjectType();
                const TAdvObjectTraits& traits = akAdvObjectTypeTraits[objectType];
                if (traits.m_blocksLanding && !traits.m_clearedOnVisit)
                    continue;
                if (!traits.m_enterableFromNorth
                    && direction > RMG_DIRECTION_EAST && direction < RMG_DIRECTION_WEST)
                    continue;
            }
            if (next->m_zoneState.m_zone != zone) {
                cost = currentCost + 10;
                if (currentZone != zone && currentZone != next->m_zoneState.m_zone)
                    continue;
                if (next->m_movement.m_zonePathCost <= cost)
                    continue;
                next->setZonePath(cost, direction - 4, zone);
            } else {
                if (currentZone != zone)
                    continue;
                if (next->getLandType() == eTerrainWater)
                    cost = currentCost + 10;
                if (next->m_movement.m_cost <= cost)
                    continue;
                if (!currentCost && next->hasPathClearance()
                    && (next->getLandType() != eTerrainWater || waterZone))
                    cost = 0;
                next->setMovementCost(cost, currentPosition);
            }
            int last = positions.size();
            int first = 0;
            int middle;
            while (1) {
                middle = (first + last) >> 1;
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

bool type_random_map::isPlacementBlocked(
    TRmgObjectPropertiesRef* properties, TRmgMapPosition position,
    int zoneIndex, unsigned char rejectObstacleFill)
{
    TObjectType& prototype = *properties->m_prototype;
    if (position.m_x < static_cast<int>(prototype.getWidth()) - 1 || position.m_x >= m_mapWidth
        || position.m_y < static_cast<int>(prototype.getHeight()) - 1 || position.m_y >= m_mapHeight)
        return true;
    for (unsigned int y = 0; y < prototype.getHeight(); ++y) {
        for (unsigned int x = 0; x < prototype.getWidth(); ++x) {
            TTilePoint maskPoint(x, y);
            TRmgMapItem* item = getMapItem(TRmgMapPosition(position.m_x - x, position.m_y - y, position.m_z));
            if (prototype.getBCellTrigger(maskPoint.m_x, maskPoint.m_y)) {
                if (!item->isPassable()
                    || item->isObjectEntrance() || item->m_zoneState.m_zone != zoneIndex)
                    return true;
                if (rejectObstacleFill && item->hasObstacleFill())
                    return true;
            }
            if (!prototype.getBCellPassable(maskPoint.m_x, maskPoint.m_y)) {
                if (!item->isPassable()
                    || item->isObjectEntrance() || item->m_zoneState.m_zone != zoneIndex)
                    return true;
                if (item->getLandType() == eTerrainWater) {
                    if (prototype.getSlotCategory() != eCategoryGeneric
                        || !prototype.getRecommendedTerrainMask().test(eTerrainWater))
                        return true;
                } else if (prototype.getSlotCategory() == eCategoryGeneric
                           && prototype.getRecommendedTerrainMask().test(eTerrainWater)) {
                    return true;
                }
            }
        }
    }
    return false;
}

// The position restores the editor's 0x1c-byte frame.
void type_random_map::openPathPatch(int x, int y, int level)
{
    TRmgMapItem* item = getMapItem(x, y, level);
    item->setPathClearance(1);
    TRmgZoneBounds bounds;
    bounds.m_minimumX = max(x - 1, 0);
    bounds.m_minimumY = max(y - 1, 0);
    bounds.m_maximumX = min(x + 2, m_mapWidth);
    bounds.m_maximumY = min(y + 2, m_mapHeight);
    TRmgMapPosition nearbyPosition;
    nearbyPosition.m_z = level;
    for (nearbyPosition.m_y = bounds.m_minimumY; nearbyPosition.m_y < bounds.m_maximumY; ++nearbyPosition.m_y) {
        for (nearbyPosition.m_x = bounds.m_minimumX; nearbyPosition.m_x < bounds.m_maximumX; ++nearbyPosition.m_x) {
            TRmgMapItem* nearby = getMapItem(nearbyPosition);
            nearby->setPathClearance(1);
        }
    }
}

// Recovering that lifetime also matches the editor's 0x24-byte frame
// while preserving the exact game body.
void type_random_map::markObstacleFillPatch(TRmgMapPosition position)
{
    TRmgMapItem* item = getMapItem(position);
    item->setObstacleFill(1);
    TRmgZoneBounds bounds;
    bounds.m_minimumX = max(position.m_x - 1, 0);
    bounds.m_minimumY = max(position.m_y - 1, 0);
    bounds.m_maximumX = min(position.m_x + 2, m_mapWidth);
    bounds.m_maximumY = min(position.m_y + 2, m_mapHeight);
    TRmgMapPosition nearbyPosition;
    nearbyPosition.m_z = position.m_z;
    for (nearbyPosition.m_y = bounds.m_minimumY; nearbyPosition.m_y < bounds.m_maximumY; ++nearbyPosition.m_y) {
        for (nearbyPosition.m_x = bounds.m_minimumX; nearbyPosition.m_x < bounds.m_maximumX; ++nearbyPosition.m_x) {
            TRmgMapItem* nearby = getMapItem(nearbyPosition);
            if (!nearby->isObjectEntrance() && nearby->isPassable()
                && nearby->getLandType() != eTerrainWater)
                nearby->setPathClearance(0);
        }
    }
}

bool type_random_map::canPlaceObject(
    TRmgObjectPropertiesRef* properties, TRmgMapPosition position, TRmgZone* zone)
{
    TObjectType& prototype = *properties->m_prototype;
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    if (isPlacementBlocked(properties, position, zoneIndex, RMG_ALLOW_OBSTACLE_ENTRANCES))
        return false;
    int objectType = prototype.getType();
    properties->buildOutline();
    if (!hasConnectedOutline(properties->m_outline, position,
            akAdvObjectTypeTraits[objectType].m_clearedOnVisit && akAdvObjectTypeTraits[objectType].m_enterableFromNorth,
            zone, RMG_IGNORE_PATH_CLEARANCE))
        return false;
    if (!prototype.hasTrigger())
        return true;
    TTilePoint trigger = prototype.getTriggerLoc();
    TRmgMapPosition entrance(position.m_x - trigger.m_x,
        position.m_y - trigger.m_y, position.m_z);
    ++entrance.m_y;
    if (entrance.m_y >= m_mapHeight)
        return false;
    TRmgMapItem* item = getMapItem(entrance);
    if (!item->isPassable())
        return false;
    if (item->m_zoneState.m_zone < 0)
        return false;
    if (item->m_zoneState.m_zone != zoneIndex)
        return false;
    if (item->isObjectEntrance()) {
        int entranceType = item->getObjectType();
        if (!akAdvObjectTypeTraits[entranceType].m_clearedOnVisit)
            return false;
    }
    if ((item->getLandType() == eTerrainWater) != (zone->m_terrain == eTerrainWater))
        return false;
    return true;
}

void type_random_map::addObject(type_object& object, TRmgMapPosition position)
{
    TObjectType& prototype = *object.m_properties->m_prototype;
    object.m_position = position;
    TRmgMapPosition nearby;
    nearby.m_z = position.m_z;
    for (unsigned int y = 0; y < prototype.getHeight(); ++y) {
        nearby.m_y = position.m_y - y;
        if (nearby.m_y < 0 || nearby.m_y >= m_mapHeight)
            continue;
        for (unsigned int x = 0; x < prototype.getWidth(); ++x) {
            nearby.m_x = position.m_x - x;
            if (nearby.m_x < 0 || nearby.m_x >= m_mapWidth)
                continue;
            TTilePoint maskPoint(x, y);
            TRmgMapItem* item = getMapItem(nearby);
            if (prototype.getBCellTrigger(maskPoint.m_x, maskPoint.m_y)) {
                item->m_tileData.m_objectEntrance = 1;
                item->setPathClearance(1);
                item->m_objects.push_back(&object);
            } else if (!prototype.getBCellPassable(maskPoint.m_x, maskPoint.m_y)) {
                item->m_tileData.m_passable = 0;
                item->m_objects.push_back(&object);
            }
        }
    }
}

void type_random_map::setTile(const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgMapItem& item = *getMapItem(point.m_x, point.m_y);
    unsigned char flipY = tile.m_flipY;
    unsigned char flipX = tile.m_flipX;
    int frame = tile.m_frame;
    int terrain = tile.m_terrain;
    item.setTerrain(terrain, frame, flipX, flipY);
}

// Slot 2 updates only the packed eight-bit terrain frame.
void type_random_map::setFrame(const TTilePoint& point, int value)
{
    TRmgMapItem& item = *getMapItem(point.m_x, point.m_y);
    item.m_tile.m_terrainFrame = value;
}

// Slot 3 writes the explicit output and returns its address. This body alone
// also fits a hidden value result.
TTilePoint& type_random_map::getSize(TTilePoint& output)
{
    output = TTilePoint(m_mapWidth, m_mapHeight);
    return output;
}

TRmgTerrainTile type_random_map::getTile(const TTilePoint& point)
{
    TRmgMapItem& item = *getMapItem(point.m_x, point.m_y);
    TRmgTerrainTile tile;
    tile.m_terrain = item.getLandType();
    tile.m_frame = item.m_tile.m_terrainFrame;
    tile.m_flipX = item.m_tileData.m_terrainFlipX;
    tile.m_flipY = item.m_tileData.m_terrainFlipY;
    return tile;
}

// The two signed extracts select the six-bit land kind and its adjacent
// eight-bit terrain frame from TRmgGroundTile.
int type_random_map::getTerrain(const TTilePoint& point)
{
    return getMapItem(point.m_x, point.m_y)->getLandType();
}

int type_random_map::getFrame(const TTilePoint& point)
{
    return getMapItem(point.m_x, point.m_y)->m_tile.m_terrainFrame;
}

// The road map's implicit destructor.

void TRmgMapItem::setRoad(int roadType, int frame,
    unsigned char flipX, unsigned char flipY)
{
    m_tile.m_roadType = roadType;
    m_tileData.m_roadFrame = frame;
    m_tileData.m_roadFlipX = flipX;
    m_tileData.m_roadFlipY = flipY;
}

// Written out, ahead of the adapter's members.
type_road_map::type_road_map(type_random_map* map)
{
    m_map = map;
}

void type_road_map::setTile(
    const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.setRoad(tile.m_terrain, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

void type_road_map::setLineType(const TTilePoint& point, int value)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.m_tile.m_roadType = value;
}

TRmgTerrainTile type_road_map::getTile(const TTilePoint& point)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    TRmgTerrainTile tile;
    tile.m_terrain = item.m_tile.m_roadType;
    tile.m_frame = item.m_tileData.m_roadFrame;
    tile.m_flipX = item.m_tileData.m_roadFlipX;
    tile.m_flipY = item.m_tileData.m_roadFlipY;
    return tile;
}

int type_road_map::getLineType(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->m_tile.m_roadType;
}

int type_road_map::getTerrain(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->getLandType();
}

TTilePoint type_road_map::getSize()
{
    return m_map->getSize(TTilePoint());
}

// The editor calls this four-field writer. Like setRoad, its only caller is
// in this TU.
void TRmgMapItem::setRiver(int riverType, int frame,
    unsigned char flipX, unsigned char flipY)
{
    m_tile.m_riverType = riverType;
    m_tile.m_riverFrame = frame;
    m_tileData.m_riverFlipX = flipX;
    m_tileData.m_riverFlipY = flipY;
}

// Written out like the road adapter's.
type_river_map::type_river_map(type_random_map* newMap) : m_map(newMap)
{
}

void type_river_map::setTile(const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.setRiver(tile.m_terrain, tile.m_frame, tile.m_flipX, tile.m_flipY);
    unsigned char present = tile.m_terrain != 0;
    item.m_tileData.m_riverJoinTarget = present;
    if (tile.m_terrain != 0) {
        TRmgPoint nearby;
        TRmgZoneBounds bounds;
        bounds.m_minimumX = max(static_cast<int>(point.m_x) - 1, 0);
        bounds.m_minimumY = max(static_cast<int>(point.m_y) - 1, 0);
        bounds.m_maximumX = min(static_cast<int>(point.m_x) + 2, m_map->m_mapWidth);
        bounds.m_maximumY = min(static_cast<int>(point.m_y) + 2, m_map->m_mapHeight);
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                TRmgMapItem& neighbour = *m_map->getMapItem(nearby);
                neighbour.m_tileData.m_nearRiver = 1;
            }
        }
        bounds.m_minimumX = max(static_cast<int>(point.m_x) - 2, 0);
        bounds.m_minimumY = max(static_cast<int>(point.m_y) - 2, 0);
        bounds.m_maximumX = min(static_cast<int>(point.m_x) + 3, m_map->m_mapWidth);
        bounds.m_maximumY = min(static_cast<int>(point.m_y) + 3, m_map->m_mapHeight);
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                TRmgMapItem& neighbour = *m_map->getMapItem(nearby);
                if (neighbour.m_tile.m_riverType == 0) {
                    neighbour.m_tileData.m_riverOutletTarget = 0;
                }
            }
        }
    }
}

void type_river_map::setLineType(const TTilePoint& point, int value)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.m_tile.m_riverType = value;
    unsigned char present = value != 0;
    item.m_tileData.m_riverJoinTarget = present;
}

// Both concrete adapter vtables share this exact size forwarding body. The
// map query has an explicit output-reference contract; each adapter still
// returns a value. This is reproduced by returning the query's reference,
// rather than returning the named output.
TTilePoint type_river_map::getSize()
{
    return m_map->getSize(TTilePoint());
}

TRmgTerrainTile type_river_map::getTile(const TTilePoint& point)
{
    const TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    TRmgTerrainTile tile;
    tile.m_terrain = item.m_tile.m_riverType;
    tile.m_frame = item.m_tile.m_riverFrame;
    tile.m_flipX = item.m_tileData.m_riverFlipX;
    tile.m_flipY = item.m_tileData.m_riverFlipY;
    return tile;
}

int type_river_map::getLineType(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->m_tile.m_riverType;
}

int type_river_map::getTerrain(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->getLandType();
}

void TRmgMapItem::write(TAbstractFile* outfile)
{
    char land = m_tile.m_landType;
    outfile->write(&land, sizeof(land));
    char value = m_tile.m_terrainFrame;
    outfile->write(&value, sizeof(value));
    value = m_tile.m_riverType;
    outfile->write(&value, sizeof(value));
    value = m_tile.m_riverFrame;
    outfile->write(&value, sizeof(value));
    value = m_tile.m_roadType;
    outfile->write(&value, sizeof(value));
    value = m_tileData.m_roadFrame;
    outfile->write(&value, sizeof(value));
    char flags = 0;
    if (m_tileData.m_terrainFlipX) flags |= RMG_TILE_TERRAIN_FLIP_X;
    if (m_tileData.m_terrainFlipY) flags |= RMG_TILE_TERRAIN_FLIP_Y;
    if (m_tileData.m_riverFlipX) flags |= RMG_TILE_RIVER_FLIP_X;
    if (m_tileData.m_riverFlipY) flags |= RMG_TILE_RIVER_FLIP_Y;
    if (m_tileData.m_roadFlipX) flags |= RMG_TILE_ROAD_FLIP_X;
    if (m_tileData.m_roadFlipY) flags |= RMG_TILE_ROAD_FLIP_Y;
    if (m_tileData.m_coastal) flags |= RMG_TILE_COASTAL;
    value = flags;
    outfile->write(&value, sizeof(value));
}

// It returns -1 for an empty set. Windows keeps the constructor exact;
// additional-town placement shares the helper and its random-number
// consumption.
int TRmgTemplateZone::selectAllowedTown()
{
    int available = 0;
    for (int town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town])
            ++available;
    }
    if (!available)
        return eTownNeutral;
    int selected = rand() % available;
    for (town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town] && --selected < 0)
            return town;
    }
    return eTownNeutral;
}

TRmgZone::TRmgZone(TRmgTemplateZone* newSlot)
{
    m_templateZone = newSlot;
    m_alignment = newSlot->selectAllowedTown();
    m_scaledSize = newSlot->m_size;
    m_bounds.m_minimumX = 32000;
    m_bounds.m_maximumX = -32000;
    m_bounds.m_minimumY = 32000;
    m_bounds.m_maximumY = -32000;
    m_hasPrimaryTown = false;
    memset(m_objectCountByType, 0, sizeof(m_objectCountByType));
}

void TRmgZone::chooseCreatureTownType(bool expanded)
{
    if (m_alignment != eTownNeutral) {
        m_creatureTownType = m_alignment;
    } else {
        int count = 0;
        while (count < RMG_TERRAIN_TOWN_CHOICE_COUNT &&
            (g_rmgTerrainTownChoices[m_terrain][count] != eTownNeutral || expanded ||
             g_rmgTerrainTownChoices[m_terrain][count] != TOWN_CONFLUX))
            ++count;
        if (count == 0)
            m_creatureTownType = eTownNeutral;
        else
            m_creatureTownType = g_rmgTerrainTownChoices[m_terrain][rand() % count];
    }
}

void TRmgZone::chooseTerrain()
{
    if (m_templateZone->m_useNativeTerrain && m_alignment != eTownNeutral) {
        m_terrain = g_rmgTownNativeTerrains[m_alignment];
    } else {
        int count = 0;
        for (int terrain = 0; terrain < eTerrainWater; ++terrain) {
            if (m_templateZone->m_allowedTerrain[terrain]
                && (terrain != eTerrainSubterranean || m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL))
                ++count;
        }
        if (!count) {
            m_terrain = eTerrainDirt;
        } else {
            int selected = rand() % count;
            int terrain;
            for (terrain = 0; terrain < eTerrainWater; ++terrain) {
                if (m_templateZone->m_allowedTerrain[terrain]
                    && (terrain != eTerrainSubterranean || m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL)) {
                    if (selected-- <= 0)
                        break;
                }
            }
            m_terrain = terrain;
        }
    }
    if (m_levelPosition.m_z == RMG_UNDERGROUND_LEVEL && m_terrain != eTerrainLava)
        m_terrain = eTerrainSubterranean;
}

// The destructor releases the three member vectors in reverse declaration
// order: entrances, boundary, then distances.
TRmgZone::~TRmgZone()
{
}

void TRmgZone::decrementObjectCount(TAdventureObjectType objectType)
{
    --m_objectCountByType[objectType];
}

// Candidate placement loads all three coordinates before writing the zone,
// consistent with passing the coordinate value through an ordinary setter.
void TRmgZone::setLevelPosition(TRmgMapPosition position)
{
    m_levelPosition = position;
}

// One zone's row of the distance table: every original zone at the unreached
// sentinel, its own column zero.
void TRmgZone::initializeDistances(int originalZones)
{
    m_zoneDistances.resize(originalZones);
    for (int column = originalZones; column--;)
        m_zoneDistances[column] = RMG_UNREACHED_COST;
    if (m_templateZone->m_zoneIndex < originalZones)
        m_zoneDistances[m_templateZone->m_zoneIndex] = 0;
}

// Grows the zone's bounding rectangle over one map cell.
void TRmgZone::extendBounds(TRmgMapPosition position)
{
    m_bounds.m_minimumX = min(m_bounds.m_minimumX, position.m_x);
    m_bounds.m_minimumY = min(m_bounds.m_minimumY, position.m_y);
    m_bounds.m_maximumX = max(m_bounds.m_maximumX, position.m_x + 1);
    m_bounds.m_maximumY = max(m_bounds.m_maximumY, position.m_y + 1);
}

// FilterZonePositions calls this predicate.
bool TRmgZone::canConnect(const TRmgZone* other) const
{
    int distance = getRmgDistance(m_levelPosition, other->m_levelPosition);
    int combinedSize = getSize();
    combinedSize += other->getSize();
    if (other->m_levelPosition.m_z != m_levelPosition.m_z) {
        if (combinedSize < distance)
            return false;
        int minimumSize = getSize();
        if (other->getSize() < minimumSize)
            minimumSize = other->getSize();
        return combinedSize - distance > minimumSize / 2;
    }
    return 11 * combinedSize >= 10 * distance;
}

// A full 3x2 footprint gets this ring, walked clockwise from the start S.
// North is up; # is the footprint, P its bottom-right cell, o the outline.
//   o o o o o
//   o # # # o
//   o # # P o
//   o o o S o
void TRmgObjectPropertiesRef::buildOutline()
{
    if (m_outline.size() > 0)
        return;
    TRmgPoint position;
    position.m_y = 0;
    position.m_x = 0;
    while (static_cast<unsigned int>(-position.m_x) < m_prototype->getWidth()) {
        if (!m_prototype->getBCellPassable(-position.m_x, 0) || m_prototype->getBCellTrigger(-position.m_x, 0))
            break;
        --position.m_x;
    }
    if (position.m_x == -m_prototype->getWidth())
        return;
    position.m_y = 1;
    TRmgPoint start = position;
    int direction = RMG_DIRECTION_NORTH;
    do {
        m_outline.push_back(position);
        int attempts = 0;
        do {
            direction = (direction - 2) & 7;
            TRmgPoint offset = g_rmgDirections[direction];
            TRmgPoint nearby(position.m_x + offset.m_x, position.m_y + offset.m_y);
            if (nearby.m_x > 0 || static_cast<unsigned int>(-nearby.m_x) >= m_prototype->getWidth()
                || nearby.m_y > 0 || static_cast<unsigned int>(-nearby.m_y) >= m_prototype->getHeight())
                break;
            if (m_prototype->getBCellPassable(-nearby.m_x, -nearby.m_y) && !m_prototype->getBCellTrigger(-nearby.m_x, -nearby.m_y))
                break;
        } while (++attempts < 4);
        position = position + TRmgVector(g_rmgDirections[direction].m_x, g_rmgDirections[direction].m_y);
        direction = (direction - 4) & 7;
    } while (start != position);
}

void TRmgObjectPropertiesRef::buildOverlapPriorities()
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

TRmgTemplate::TRmgTemplate()
{
}

// The generator destructor calls this body, then frees the template. It
// deletes every owned slot, destroys zones, and finally name; the member
// offsets agree with the rmg.txt coordinator and zone reader.
TRmgTemplate::~TRmgTemplate()
{
    for (int zone = 0; zone < m_zones.size(); ++zone)
        delete m_zones[zone];
}

// The rmg.txt connection reader calls this for both endpoint identifiers.
// It searches the template's pointer vector and compares each slot's first
// field.
TRmgTemplateZone* TRmgTemplate::findZone(int zoneIndex)
{
    for (int zone = 0; zone < m_zones.size(); ++zone) {
        if (m_zones[zone]->m_zoneIndex == zoneIndex)
            return m_zones[zone];
    }
    return NULL;
}

// Human slots, then every player slot.
bool TRmgTemplate::hasPlayerSlots(s32 humanPlayers, s32 computerPlayers) const
{
    int playerSlots = 0;
    for (unsigned int slot = 0; slot < m_zones.size(); ++slot)
        if (m_zones[slot]->m_kind == RMG_TEMPLATE_HUMAN)
            ++playerSlots;
    if (playerSlots < humanPlayers)
        return false;
    for (slot = 0; slot < m_zones.size(); ++slot)
        if (m_zones[slot]->m_kind == RMG_TEMPLATE_COMPUTER)
            ++playerSlots;
    return playerSlots >= humanPlayers + computerPlayers;
}

type_object::type_object(TRmgObjectPropertiesRef* newProperties)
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

void type_object::clearPlacementMarks()
{
    m_candidateCovers = false;
    m_candidateBehind = false;
    m_adjacentToCandidate = false;
    m_overlapsCandidate = false;
    m_blockedByCandidate = false;
}

void type_object::write(TAbstractFile* outfile, int version)
{
    writeValue<char>(outfile, m_position.m_x);
    writeValue<char>(outfile, m_position.m_y);
    writeValue<char>(outfile, m_position.m_z);
    writeValue<int>(outfile, m_properties->m_prototypeIndex);
    char reserved[5];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

type_monster::type_monster(TRmgObjectPropertiesRef* properties, int count,
    int disposition, int objectId)
    : type_object(properties)
{
    m_count = count;
    m_disposition = disposition;
    m_objectId = objectId;
}

void type_monster::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        writeLittleEndianCopy<int>(outfile, m_objectId);
    }
    writeLittleEndianCopy<short>(outfile, m_count);
    writeValue<char>(outfile, m_disposition);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeLittleEndianCopy<short>(outfile, 0);
}

type_town::type_town(TRmgObjectPropertiesRef* properties, int player,
    unsigned char hasFort, int objectId)
    : type_object(properties)
{
    m_player = player;
    m_hasFort = hasFort;
    m_objectId = objectId;
}

void type_town::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        int value = m_objectId;
        outfile->write(&value, sizeof(value));
    }
    writeValue<char>(outfile, m_player);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, m_hasFort);
    char spells[9];
    memset(spells, 0, sizeof(spells));
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        outfile->write(spells, sizeof(spells));
    outfile->write(spells, sizeof(spells));
    writeValue<int>(outfile, 0);
    if (version >= RMG_MAP_SHADOW_OF_DEATH) {
        char value = -1;
        outfile->write(&value, sizeof(value));
    }
    char reserved[3];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

type_flaggable::type_flaggable(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

void type_flaggable::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    char reserved[3];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

type_random_artifact::type_random_artifact(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

void type_random_artifact::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, 0);
}

type_resource_lump::type_resource_lump(TRmgObjectPropertiesRef* properties)
    : type_random_artifact(properties)
{
}

void type_resource_lump::write(TAbstractFile* outfile, int version)
{
    type_random_artifact::write(outfile, version);
    writeValue<int>(outfile, 0);
    writeValue<int>(outfile, 0);
}

// The editor emits this constructor, before both destructors and write.
type_black_box::type_black_box(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
    m_creatureType = eCreatureNone;
    m_creatureCount = 0;
    m_experience = 0;
    memset(m_resources, 0, sizeof(m_resources));
}

void type_black_box::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, 0);
    writeValue<int>(outfile, m_experience);
    writeValue<int>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    outfile->write(m_resources, sizeof(m_resources));
    writeValue<int>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, m_spells.size());
    for (unsigned int i = 0; i < m_spells.size(); ++i) {
        char spell = m_spells[i];
        outfile->write(&spell, sizeof(spell));
    }
    if (m_creatureType == eCreatureNone) {
        char creatureCount = 0;
        outfile->write(&creatureCount, sizeof(creatureCount));
    } else {
        writeValue<char>(outfile, 1);
        if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
            short creatureType = m_creatureType;
            outfile->write(&creatureType, sizeof(creatureType));
        } else {
            char creatureType = m_creatureType;
            outfile->write(&creatureType, sizeof(creatureType));
        }
        writeValue<short>(outfile, m_creatureCount);
    }
    writeValue<int>(outfile, 0);
    writeValue<int>(outfile, 0);
}

void type_random_map_generator::replaceObjectWithTreasure(type_object* object, int value)
{
    TRmgMapPosition position = object->getPosition();
    removeObject(object);
    TRmgZone* zone = m_zones[getMapItem(position)->getZone()];
    int actualValue;
    type_object* replacement = createTreasureObject(
        zone, value, value * 3 / 2, &actualValue, false, false, false, position);
    if (replacement)
        addObject(replacement, position);
}

type_key_tent::type_key_tent(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, int value)
    : type_object(properties), m_generator(generator), m_value(value)
{
}

bool type_key_tent::completePlacement()
{
    if (m_generator->placeKeyTentGuard(this, m_value * 3 / 2))
        return true;
    m_generator->replaceObjectWithTreasure(this, m_value);
    return false;
}

t_quest_artifact::t_quest_artifact(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, type_seer_hut* seerHut,
    type_treasure_def* definition)
    : type_random_artifact(properties), m_generator(generator),
      m_seerHut(seerHut), m_definition(definition)
{
}

// The destructor deletes it before the ordinary artifact/base property
// release.

t_quest_artifact::~t_quest_artifact()
{
    delete m_seerHut;
}

// The generator places the seer hut on success and takes ownership. On
// failure the wrapper destroys its pending hut. Both paths clear ownership.
bool t_quest_artifact::completePlacement()
{
    if (m_generator->placeSeerHutForArtifact(this)) {
        m_seerHut = NULL;
        return true;
    }
    delete m_seerHut;
    m_seerHut = NULL;
    return false;
}

type_seer_hut::type_seer_hut(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
    m_experience = 0;
    m_artifact = eArtifactNone;
    m_resourceType = GOLD;
    m_resourceCount = 0;
    m_creatureType = eCreatureNone;
    m_creatureCount = 0;
}

// AB adds the quest kind, artifact count, deadline and three empty strings.
void type_seer_hut::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        writeValue<char>(outfile, 5);
        writeValue<char>(outfile, 1);
        writeLittleEndianCopy<short>(outfile, m_artifact);
        writeLittleEndianCopy<int>(outfile, -1);
        writeLittleEndianCopy<int>(outfile, 0);
        writeLittleEndianCopy<int>(outfile, 0);
        writeLittleEndianCopy<int>(outfile, 0);
    } else {
        char artifact = m_artifact;
        outfile->write(&artifact, sizeof(artifact));
    }
    if (m_experience > 0) {
        writeValue<char>(outfile, 1);
        writeLittleEndianCopy<int>(outfile, m_experience);
    } else if (m_creatureType != eCreatureNone) {
        writeValue<char>(outfile, 10);
        if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
            writeLittleEndianCopy<short>(outfile, m_creatureType);
        } else {
            char creature = m_creatureType;
            outfile->write(&creature, sizeof(creature));
        }
        writeLittleEndianCopy<short>(outfile, m_creatureCount);
    } else {
        writeValue<char>(outfile, 5);
        writeValue<char>(outfile, m_resourceType);
        writeLittleEndianCopy<int>(outfile, m_resourceCount);
    }
    writeLittleEndianCopy<short>(outfile, 0);
}

// The hero-object factory marks the selected index in disabledHeroes before
// construction.
type_hero::type_hero(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, const int& objectId, int heroIndex,
    int experience)
    : type_object(properties)
{
    m_generator = generator;
    m_heroIndex = heroIndex;
    m_objectId = objectId;
    m_experience = experience;
}

void type_hero::releaseReservation()
{
    m_generator->m_disabledHeroes[m_heroIndex] = 0;
}

void type_hero::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        int objectId = m_objectId;
        outfile->write(&objectId, sizeof(objectId));
    }
    writeValue<char>(outfile, -1);
    writeValue<char>(outfile, m_heroIndex);
    writeValue<char>(outfile, 0);
    if (version >= RMG_MAP_SHADOW_OF_DEATH) {
        writeValue<char>(outfile, m_experience != 0);
        if (m_experience != 0) {
            int experience = m_experience;
            outfile->write(&experience, sizeof(experience));
        }
    } else {
        int experience = m_experience;
        outfile->write(&experience, sizeof(experience));
    }
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, -1);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        writeValue<char>(outfile, 0);
        writeValue<char>(outfile, -1);
        if (version >= RMG_MAP_SHADOW_OF_DEATH) {
            writeValue<char>(outfile, 0);
            writeValue<char>(outfile, 0);
        } else {
            char spell = -2;
            outfile->write(&spell, sizeof(spell));
        }
    }
    char reserved[16];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

type_scholar::type_scholar(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

void type_scholar::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    writeValue<char>(outfile, 0);
    writeLittleEndianCopy<int>(outfile, 0);
    writeLittleEndianCopy<short>(outfile, 0);
}

type_shrine::type_shrine(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

void type_shrine::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    writeLittleEndianCopy<short>(outfile, 0);
    writeValue<char>(outfile, 0);
}

type_spell_scroll::type_spell_scroll(TRmgObjectPropertiesRef* properties, int spell)
    : type_object(properties)
{
    m_spell = spell;
}

void type_spell_scroll::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, m_spell);
    writeLittleEndianCopy<short>(outfile, 0);
    writeValue<char>(outfile, 0);
}

type_witch_hut::type_witch_hut(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

void type_witch_hut::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        unsigned int allowedSkills = RMG_WITCH_HUT_ALLOWED_SKILLS;
        outfile->write(&allowedSkills, sizeof(allowedSkills));
    }
}

type_treasure_def::type_treasure_def(
    int newObjectType, int newSubtype, int newValue, int newDensity)
{
    m_objectType = newObjectType;
    m_subtype = newSubtype;
    m_value = newValue;
    m_density = newDensity;
}

int type_treasure_def::getValue(TRmgZone*, type_random_map_generator*)
{
    return m_value;
}

type_object* type_treasure_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_object(properties);
}

type_artifact_def::type_artifact_def(int objectType, int value)
    : type_treasure_def(objectType, 0, value, 150)
{
}

type_object* type_artifact_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_random_artifact(properties);
}

type_black_box_creature_def::type_black_box_creature_def(int newCreatureType)
    : type_treasure_def(BLACK_BOX, 0, -1, 3),
      m_creatureType(newCreatureType)
{
    m_creatureCount =
        g_rmgCreatureValueByLevel[akCreatureTypeTraits[newCreatureType].level]
        / akCreatureTypeTraits[newCreatureType].AI_value;

    if (m_creatureCount > 50)
        m_creatureCount = ((m_creatureCount + 5) / 10) * 10;
    else if (m_creatureCount > 12)
        m_creatureCount = ((m_creatureCount + 2) / 5) * 5;
    else if (m_creatureCount > 5)
        m_creatureCount = ((m_creatureCount + 1) / 2) * 2;
}

// The zone test reads +8 (townType2), and the alignment weighting uses the
// generator's active-zone counts. These offsets distinguish both arguments
// from the old placeholders.
int type_black_box_creature_def::getValue(
    TRmgZone* zone, type_random_map_generator* generator)
{
    int alignment = akCreatureTypeTraits[m_creatureType].townType;
    if (alignment != zone->m_creatureTownType)
        return RMG_TREASURE_NOT_OFFERED;
    int value = akCreatureTypeTraits[m_creatureType].AI_value * m_creatureCount;
    int alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator->m_primaryTownZoneCountsByAlignment[alignment];
    int zoneCount = generator->m_primaryTownZoneCount;
    if (zoneCount > 0)
        value += alignmentCount * value / zoneCount;
    return value;
}

type_object* type_black_box_creature_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    int count = m_creatureCount;
    object->m_creatureType = m_creatureType;
    object->m_creatureCount = count;
    return object;
}

// The gold box, prison.
type_black_box_experience_def::type_black_box_experience_def(int experience)
    : type_treasure_def(BLACK_BOX, 0, experience * 12 / 10, 20)
{
    this->m_experience = experience;
}

type_object* type_black_box_experience_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->m_experience = m_experience;
    return object;
}

type_black_box_gold_def::type_black_box_gold_def(int gold)
    : type_treasure_def(BLACK_BOX, 0, gold, 5)
{
    this->m_gold = gold;
}

type_object* type_black_box_gold_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->m_resources[GOLD] += m_gold;
    return object;
}

type_black_box_spells_def::type_black_box_spells_def(int value, int minimumLevel, int maximumLevel, int schoolMask)
    : type_treasure_def(BLACK_BOX, 0, value, 2)
{
    this->m_minimumLevel = minimumLevel;
    this->m_maximumLevel = maximumLevel;
    this->m_schoolMask = schoolMask;
}

type_object* type_black_box_spells_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    for (int level = m_maximumLevel; level >= m_minimumLevel; --level) {
        for (long spell = 0; spell < kNumSpells; ++spell) {
            if (!(akSpellTraits[spell].m_flags & RMG_SPELL_DISABLED_BY_DEFAULT)
                && akSpellTraits[spell].m_level == level
                && (akSpellTraits[spell].m_school & m_schoolMask))
                object->m_spells.push_back(spell);
        }
    }
    return object;
}

type_flaggable_def::type_flaggable_def(int objectType, int subtype, int value, int density)
    : type_treasure_def(objectType, subtype, value, density)
{
}

// Both dwelling-definition tables share this ownable-object factory.
type_object* type_flaggable_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_flaggable(properties);
}

type_map_dwelling_def::type_map_dwelling_def(int subtype)
    : type_flaggable_def(CREATURE_GENERATOR_1, subtype, -1, 40)
{
}

int type_map_dwelling_def::getValue(TRmgZone* zone, type_random_map_generator* generator)
{
    const TCreatureTypeTraits& creature =
        akCreatureTypeTraits[gCreatureGenerator1Types[m_subtype]];
    if (creature.townType != zone->m_creatureTownType)
        return RMG_TREASURE_NOT_OFFERED;

    int value = creature.growthRate * creature.AI_value;
    int zoneCount = 0;
    if (creature.townType != eTownNeutral)
        zoneCount = generator->m_primaryTownZoneCountsByAlignment[creature.townType];
    if (generator->m_primaryTownZoneCount > 0)
        value += zoneCount * value / generator->m_primaryTownZoneCount;
    return value + creature.AI_value * zoneCount / 2;
}

type_resource_lump_def::type_resource_lump_def(int objectType, int subtype, int value, int density)
    : type_treasure_def(objectType, subtype, value, density)
{
}

// This and the scholar/shrine/witch-hut factories reproduce all 83 bytes.
type_object* type_resource_lump_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_resource_lump(properties);
}

type_prison_def::type_prison_def(int experience, int value)
    : type_treasure_def(PRISON, 0, value, 30)
{
    this->m_experience = experience;
}

type_object* type_prison_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    int heroIndex = generator->selectPrisonHero();
    if (heroIndex == eHeroNone)
        return NULL;
    return new type_hero(properties, generator,
        generator->m_nextObjectId++, heroIndex, m_experience);
}

type_scholar_def::type_scholar_def()
    : type_treasure_def(SCHOLAR, 0, 1500, 100)
{
}

type_object* type_scholar_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_scholar(properties);
}

type_shrine_def::type_shrine_def(int newObjectType, int newValue)
    : type_treasure_def(newObjectType, 0, newValue, 100)
{
}

type_object* type_shrine_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_shrine(properties);
}

type_witch_hut_def::type_witch_hut_def()
    : type_treasure_def(WITCH_HUT, 0, 1500, 80)
{
}

type_object* type_witch_hut_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_witch_hut(properties);
}

type_quest_creature_def::type_quest_creature_def(int creatureType, int questIndex)
    : type_black_box_creature_def(creatureType)
{
    m_objectType = SEER;
    m_subtype = questIndex;
}

int type_quest_creature_def::getValue(TRmgZone* zone, type_random_map_generator* generator)
{
    if (generator->m_nextSeerHutPrototypeIndex != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->m_questArtifactPoolLow)
        return RMG_TREASURE_NOT_OFFERED;
    int value = type_black_box_creature_def::getValue(zone, generator);
    return (2 * value - 4000) / 3;
}

type_object* type_quest_creature_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    TRmgObjectPropertiesRef* artifact = generator->selectObjectPrototype(eTerrainDirt, 0x41, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    int count = m_creatureCount;
    seerHut->m_creatureType = m_creatureType;
    seerHut->m_creatureCount = count;
    return object;
}

type_quest_experience_def::type_quest_experience_def(int experience, int questIndex)
    : type_treasure_def(SEER, questIndex, (2 * experience - 4000) / 3, 10)
{
    this->m_experience = experience;
}

int type_quest_experience_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->m_nextSeerHutPrototypeIndex != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->m_questArtifactPoolLow)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

int type_quest_gold_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->m_nextSeerHutPrototypeIndex != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->m_questArtifactPoolLow)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

type_object* type_quest_experience_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    TRmgObjectPropertiesRef* artifact = generator->selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    seerHut->m_experience = m_experience;
    return object;
}

type_quest_gold_def::type_quest_gold_def(int gold, int questIndex)
    : type_treasure_def(SEER, questIndex, (2 * gold - 4000) / 3, 10)
{
    this->m_gold = gold;
}

type_object* type_quest_gold_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    TRmgObjectPropertiesRef* artifact = generator->selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    int amount = m_gold;
    seerHut->m_resourceType = GOLD;
    seerHut->m_resourceCount = amount;
    return object;
}

type_spell_scroll_def::type_spell_scroll_def(int newSpellLevel, int newValue)
    : type_treasure_def(SPELL_SCROLL, 0, newValue, 30)
{
    m_spellLevel = newSpellLevel;
}

type_object* type_spell_scroll_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    int count = 0;
    int spell;
    for (spell = 0; spell < kNumSpells; ++spell) {
        if (!(akSpellTraits[spell].m_flags & RMG_SPELL_DISABLED_BY_DEFAULT)
            && akSpellTraits[spell].m_school != const_invalid_school
            && akSpellTraits[spell].m_level == m_spellLevel)
            ++count;
    }
    int selected = rand() % count;
    for (spell = 0; spell < kNumSpells; ++spell) {
        if (!(akSpellTraits[spell].m_flags & RMG_SPELL_DISABLED_BY_DEFAULT)
            && akSpellTraits[spell].m_school != const_invalid_school
            && akSpellTraits[spell].m_level == m_spellLevel) {
            if (selected-- <= 0)
                break;
        }
    }
    return new type_spell_scroll(properties, spell);
}

type_key_tent_def::type_key_tent_def(int subtype, int value)
    : type_treasure_def(BORDER_TENT, subtype, value, 10)
{
}

int type_key_tent_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->m_nextKeyTentColor != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

// The generator is the second factory argument.
type_object* type_key_tent_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    return new type_key_tent(properties, generator, m_value);
}

// It takes only `this` and builds the 16x16 single-level map.
TRmgTreasureGroup::TRmgTreasureGroup()
    : m_map(RMG_TREASURE_GROUP_MAP_SIZE, RMG_TREASURE_GROUP_MAP_SIZE, 1), m_hasGuard(false), m_ready(false)
{
    reset();
}

// The treasure-group constructor calls reset after its map and vectors are
// constructed. This clears container entries without deleting objects,
// clears map-cell state, then sets every surface cell to dirt/frame zero.
void TRmgTreasureGroup::reset()
{
    m_objects.clear();
    m_outline.clear();
    m_map.clear();
    m_hasGuard = false;
    m_ready = false;
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    int count = m_map.getHeight() * m_map.getWidth();
    while (count--) {
        item->setTerrain(eTerrainDirt, 0, 0, 0);
        ++item;
    }
}

// Its live object loop releases each reservation, reloads the object, then
// deletes it.
void TRmgTreasureGroup::discard()
{
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        m_objects[index]->releaseReservation();
        delete m_objects[index];
    }
    reset();
}

void TRmgTreasureGroup::markPlacementOutline()
{
    m_ready = true;
    for (unsigned int index = 0; index < m_outline.size(); ++index) {
        TRmgMapItem* item = m_map.getMapItem(m_outline[index].m_x, m_outline[index].m_y);
        item->m_tileData.m_placementOutline = 1;
    }
}

bool TRmgTreasureGroup::objectsAllowEntrances() const
{
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        int objectType = m_objects[index]->m_properties->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    return true;
}

// Its four callers pass one object and a two-dimensional point; map storage
// uses level zero.
void TRmgTreasureGroup::addObject(type_object* object, TRmgPoint point)
{
    m_objects.push_back(object);
    TRmgMapPosition position(point.m_x, point.m_y, 0);
    m_map.addObject(*object, position);
}

// The selected guard point uses the two-coordinate constructor. The game's
// final direction comparison names the adjacent shipyard table at the same
// physical address as g_rmgDirections+0x40. Open the next cell outward too;
// diagonals fan out to three cells. North is up; G is the guard, and each
// cell shows the direction index.
//   5 5 6 7 7
//   5 5 6 7 7
//   4 4 G 0 0
//   3 3 2 1 1
//   3 3 2 1 1
bool TRmgTreasureGroup::addGuard(type_object* guard)
{
    traceOutline();
    TObjectType* prototype;
    TRmgPoint scanPosition;
    TTilePoint triggerCell;
    TRmgMapPosition position;
    unsigned int index;
    for (index = 0; index < m_objects.size(); ++index) {
        type_object* object = m_objects[index];
        prototype = object->m_properties->m_prototype;
        TRmgMapPosition entrance = object->getPosition();
        triggerCell = prototype->getTriggerLoc();
        entrance -= TRmgPoint(triggerCell.x(), triggerCell.y());
        unsigned int direction = akAdvObjectTypeTraits[prototype->getType()].m_enterableFromNorth
            ? RMG_DIRECTION_COUNT : RMG_FIRST_NORTHERN_DIRECTION;
        while (direction--) {
            position = entrance + g_rmgDirections[direction];
            TRmgMapItem* item = m_map.getMapItem(position);
            if (item->isObjectEntrance() || !item->isPassable())
                continue;
            item->setObstacleFill(1);
            for (scanPosition.m_x = position.m_x - 1; scanPosition.m_x <= position.m_x + 1; ++scanPosition.m_x) {
                for (scanPosition.m_y = position.m_y - 1; scanPosition.m_y <= position.m_y + 1; ++scanPosition.m_y) {
                    TRmgMapItem* nearby = m_map.getMapItem(scanPosition);
                    if (nearby->isPassable() && !nearby->isObjectEntrance())
                        nearby->setPathClearance(0);
                }
            }
        }
    }
    TRmgObjectPropertiesRef* guardProperties = guard->m_properties;
    index = m_outline.size();
    position.m_z = 0;
    while (index--) {
        position.m_x = m_outline[index].m_x;
        position.m_y = m_outline[index].m_y;
        if (!m_map.getMapItem(position.m_x, position.m_y)->hasObstacleFill()
            || !canFitObject(guardProperties, position))
            m_outline.erase(m_outline.begin() + index);
    }
    if (!m_outline.size())
        return false;
    unsigned int outlineCount = m_outline.size();
    index = rand() % outlineCount;
    TRmgPoint guardPosition(m_outline[index].m_x, m_outline[index].m_y);
    addObject(guard, guardPosition);
    triggerCell = prototype->getTriggerLoc();
    guardPosition.m_x -= triggerCell.x();
    guardPosition.m_y -= triggerCell.y();
    int guardType = guardProperties->m_prototype->getType();
    for (int direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
        TRmgPoint point = g_rmgDirections[direction]
            + TRmgVector(guardPosition.m_x, guardPosition.m_y);
        TRmgMapItem* item = m_map.getMapItem(point);
        if (!item->isPassable())
            continue;
        if (guardType == BORDER_GUARD && item->hasObstacleFill())
            continue;
        item->setPathClearance(1);
        int fanDirection;
        unsigned int count;
        if (direction & 1) {
            fanDirection = (direction - 1) & 7;
            count = 3;
        } else {
            fanDirection = direction;
            count = 1;
        }
        while (count--) {
            scanPosition = g_rmgDirections[fanDirection]
                + TRmgVector(point.m_x, point.m_y);
            if (scanPosition.getX() >= 0 && scanPosition.getX() < m_map.getWidth()
                && scanPosition.getY() >= 0 && scanPosition.getY() < m_map.getHeight()) {
                TRmgMapItem* next = m_map.getMapItem(scanPosition);
                if (!next->hasObstacleFill() && !next->hasPathClearance()
                    && next->isPassable())
                    next->setPathClearance(1);
            }
            fanDirection = (fanDirection + 1) & 7;
        }
    }
    m_guardPosition = guardPosition;
    m_hasGuard = true;
    m_outline.clear();
    updateBounds();
    traceOutline();
    return true;
}

// Restricted approach types reject entrances behind them; the other five
// neighbors reject incompatible entrance objects. Monsters and border guards
// ignore the border veto but must leave one traversable non-border neighbor.
// All map lookups use the surface plane; the original position reaches
// isPlacementBlocked unchanged.
bool TRmgTreasureGroup::canFitObject(TRmgObjectPropertiesRef* properties,
    TRmgMapPosition position)
{
    TObjectType* prototype = properties->m_prototype;
    int objectType = prototype->getType();
    TTilePoint trigger = prototype->getTriggerLoc();
    TRmgVector origin(position.m_x, position.m_y);
    origin.m_x -= trigger.m_x;
    origin.m_y -= trigger.m_y;
    if (!akAdvObjectTypeTraits[objectType].m_enterableFromNorth) {
        for (int direction = RMG_FIRST_NORTHERN_DIRECTION; direction < RMG_DIRECTION_COUNT; ++direction) {
            TRmgPoint nearby = g_rmgDirections[direction] + origin;
            if (m_map.getMapItem(nearby.m_x, nearby.m_y)->isObjectEntrance())
                return false;
        }
    }
    for (int direction = 0; direction < RMG_FIRST_NORTHERN_DIRECTION; ++direction) {
        TRmgPoint nearby = g_rmgDirections[direction] + origin;
        TRmgMapItem* item = m_map.getMapItem(nearby.m_x, nearby.m_y);
        if (item->isObjectEntrance()) {
            int neighborType = item->getObjectType();
            if (!akAdvObjectTypeTraits[neighborType].m_clearedOnVisit
                || !akAdvObjectTypeTraits[neighborType].m_enterableFromNorth)
                return false;
        }
    }
    if (objectType == MONSTER || objectType == BORDER_GUARD) {
        if (m_map.isPlacementBlocked(properties, position, RMG_NO_ZONE, RMG_ALLOW_OBSTACLE_ENTRANCES))
            return false;
        int direction;
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            TRmgPoint nearby = g_rmgDirections[direction] + origin;
            TRmgMapItem* item = m_map.getMapItem(nearby.m_x, nearby.m_y);
            if (!item->isObjectEntrance() && item->isPassable()
                && !item->hasObstacleFill())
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

// Collect positions next to existing object entrances. Objects whose land traits
// permit full approach consider all eight directions; others use the three
// southern ones. Candidate bounds leave a margin around the group map. A
// successful random choice transfers the object to the group and stamps its
// footprint on surface level zero. Trigger snapshots precede the coordinate
// conversion/subtraction. The direction initialized is itself post-decremented,
// so there is no separate end local; that matches the editor's full body.
bool TRmgTreasureGroup::tryAddObject(type_object* object)
{
    TRmgObjectPropertiesRef* properties = object->m_properties;
    TObjectType* prototype = properties->m_prototype;
    TRmgZoneBounds bounds;
    bounds.m_minimumX = prototype->getWidth() + 2;
    bounds.m_minimumY = prototype->getHeight() + 2;
    bounds.m_maximumX = m_map.getWidth() - 3;
    bounds.m_maximumY = m_map.getHeight() - 3;
    TTilePoint triggerCell = prototype->getTriggerLoc();
    TRmgPoint trigger(triggerCell.x(), triggerCell.y());
    std::vector<TRmgMapPosition> candidates;
    TRmgMapPosition position;
    unsigned index;
    for (index = 0; index < m_objects.size(); ++index) {
        type_object* existing = m_objects[index];
        TObjectType* existingPrototype = existing->m_properties->m_prototype;
        TRmgMapPosition entrance = existing->getPosition();
        triggerCell = existingPrototype->getTriggerLoc();
        entrance -= TRmgPoint(triggerCell.x(), triggerCell.y());
        int direction;
        int first;
        if (akAdvObjectTypeTraits[existingPrototype->getType()].m_enterableFromNorth) {
            direction = RMG_DIRECTION_COUNT;
            first = RMG_DIRECTION_EAST;
        } else {
            direction = RMG_DIRECTION_WEST;
            first = RMG_DIRECTION_SOUTH_EAST;
        }
        while (direction-- > first) {
            position = entrance + g_rmgDirections[direction] + trigger;
            if (position.m_x >= bounds.m_minimumX && position.m_x < bounds.m_maximumX
                && position.m_y >= bounds.m_minimumY && position.m_y < bounds.m_maximumY
                && canFitObject(properties, position))
                candidates.push_back(position);
        }
    }
    unsigned count = candidates.size();
    if (!count)
        return false;
    index = rand() % count;
    position = candidates[index];
    addObject(object, position);
    return true;
}

void TRmgTreasureGroup::updateBounds()
{
    m_bounds.m_minimumX = 32000;
    m_bounds.m_minimumY = 32000;
    m_bounds.m_maximumX = -32000;
    m_bounds.m_maximumY = -32000;
    TRmgMapItem* item = m_map.m_mapItems;
    for (int y = 0; y < m_map.m_mapHeight; ++y) {
        for (int x = 0; x < m_map.m_mapWidth; ++x, ++item) {
            if (!item->isPassable()
                || item->isObjectEntrance() || !item->hasPathClearance()) {
                m_bounds.m_minimumX = min(m_bounds.m_minimumX, x);
                m_bounds.m_maximumX = max(m_bounds.m_maximumX, x + 1);
                m_bounds.m_minimumY = min(m_bounds.m_minimumY, y);
                m_bounds.m_maximumY = max(m_bounds.m_maximumY, y + 1);
            }
        }
    }
}

// Scan y/x for the first nontraversable group cell, begin immediately above
// it, then walk cardinal directions. Like the prototype's buildOutline,
// reverse direction after each accepted step and stop before duplicating the
// first point. The shared land predicate restores the scan's branch polarity.
// All 399 bytes and 32 blocks reproduce. A 41-state family tested
// initialized/assigned points, cached/direct bounds, and the predicate at the
// perimeter query; no other RMG score changed. Direction-table references
// resolve to g_rmgDirections and +4. The perimeter uses the surface lookup
// overload; that call keeps this context exact.
void TRmgTreasureGroup::traceOutline()
{
    if (m_outline.size() > 0)
        return;
    TRmgPoint position;
    position.m_x = 0;
    for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
        for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x) {
            TRmgMapItem* item = m_map.getMapItem(position.m_x, position.m_y);
            if (item->isObjectEntrance() || !item->isPassable() || !item->hasPathClearance())
                break;
        }
        if (position.m_x < m_map.m_mapWidth)
            break;
    }
    if (position.m_x == m_map.m_mapWidth)
        return;
    --position.m_y;
    TRmgPoint start = position;
    int direction = RMG_DIRECTION_SOUTH;
    do {
        m_outline.push_back(position);
        int attempts = 0;
        do {
            direction = (direction - 2) & 7;
            TRmgPoint offset = g_rmgDirections[direction];
            TRmgPoint nearby(position.m_x + offset.m_x, position.m_y + offset.m_y);
            if (nearby.m_x < 0 || nearby.m_x >= m_map.m_mapWidth
                || nearby.m_y < 0 || nearby.m_y >= m_map.m_mapHeight)
                break;
            TRmgMapItem* item = m_map.getMapItem(nearby.m_x, nearby.m_y);
            if (!item->isObjectEntrance() && item->isPassable() && item->hasPathClearance())
                break;
        } while (++attempts < 4);
        position = position + TRmgVector(g_rmgDirections[direction].m_x, g_rmgDirections[direction].m_y);
        direction = (direction - 4) & 7;
    } while (start != position);
}

t_abstract_random_generator::t_abstract_random_generator(int width, int height, int levels,
    type_progress_bar* progress, int additionalSteps, int version)
    : m_map(width, height, levels)
{
    m_progress = progress;
    m_mapVersion = version;
    if (progress)
        progress->setTotal(progress->m_steps + additionalSteps + RMG_PROTOTYPE_LOAD_PROGRESS);
    time(&m_randomSeed);
    srand(m_randomSeed);
    loadObjectPrototypes();
}

void t_abstract_random_generator::loadObjectPrototypes()
{
    m_objectsTxt.load("objects.txt");
    unsigned int index = 0;
    for (; index < m_objectsTxt.m_objectTypes.size(); ++index) {
        int type = m_objectsTxt.m_objectTypes[index].getType();
        if (m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && type >= CLOVER_FIELD_2)
            continue;
        if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && type >= MAX_EVENT_TYPE)
            continue;
        if (m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && (type == LITH_TWOWAY || type == LITH_ONEWAY_ENTRANCE || type == LITH_ONEWAY_EXIT)
            && m_objectsTxt.m_objectTypes[index].getExtra() >= RMG_PRE_SOD_MONOLITH_SUBTYPE_COUNT)
            continue;
        if (type < 0 || type >= ADVENTURE_OBJECT_TRAIT_COUNT)
            continue;
        TRmgObjectPropertiesRef* properties =
            new TRmgObjectPropertiesRef(&m_objectsTxt.m_objectTypes[index]);
        type = akAdvObjectTypeTraits[type].m_nameRow;
        m_objectPrototypes[type].push_back(properties);
    }
    // Exchange sort of the monsters by subtype. Retail bug: an empty monster
    // list wraps size() - 1.
    for (index = 0; index < m_objectPrototypes[MONSTER].size() - 1; ++index) {
        for (unsigned int second = index + 1; second < m_objectPrototypes[MONSTER].size(); ++second) {
            if (m_objectPrototypes[MONSTER][index]->m_prototype->getExtra() > m_objectPrototypes[MONSTER][second]->m_prototype->getExtra()) {
                std::swap(m_objectPrototypes[MONSTER][index]->m_prototype, m_objectPrototypes[MONSTER][second]->m_prototype);
            }
        }
    }
    readObjectPlacementRules();
    if (m_progress)
        m_progress->advance(RMG_PROTOTYPE_LOAD_PROGRESS);
}

// Its owned outline vector is constructed before the scalar stores below;
// the 8x6 priority table is left uninitialized until the lazy builder sets
// its flag.
TRmgObjectPropertiesRef::TRmgObjectPropertiesRef(TObjectType* prototype)
{
    m_prototype = prototype;
    m_placementRule = NULL;
    m_refCount = 0;
    m_prototypeIndex = 0;
    m_preferredTerrain = eTerrainNone;
    m_prioritiesInitialized = false;
}

t_abstract_random_generator::~t_abstract_random_generator()
{
    for (unsigned int object = 0; object < m_objects.size(); ++object)
        delete m_objects[object];
    for (int type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (unsigned int prototype = 0; prototype < m_objectPrototypes[type].size(); ++prototype)
            delete m_objectPrototypes[type][prototype];
}

// The final lookup's temporary reverse iterator preserves the signed match sentinel
// and last-duplicate precedence. Construct it only on the guarded RHS: an empty
// group never forms a pointer offset. This natural iterator form also restores the
// reader's single-insert call and all six vector helper bodies while preserving the
// earlier constructor expansions.

void t_abstract_random_generator::readObjectPlacementRules()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "rand_trn.txt");
    int row = RMG_FIRST_DATA_ROW;
    std::vector<TAdventureObjectType> objectTypes;
    std::vector<TTerrainType> terrains;
    std::vector<int> subtypes;
    TAdventureObjectType objectType;
    int subtype;
    TTerrainType terrain;
    for (; row < sheet->GetNumberOfRows();) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        if (values[0][0] == ' ' || values[0][0] == 0)
            break;
        TRmgObjectPlacementRule rule;
        rule.m_index = row - RMG_FIRST_DATA_ROW;
        objectType = (TAdventureObjectType)atoi(values[RMG_PLACEMENT_COLUMN_OBJECT_TYPE]);
        subtype = atoi(values[RMG_PLACEMENT_COLUMN_SUBTYPE]);
        terrain = (TTerrainType)atoi(values[RMG_PLACEMENT_COLUMN_TERRAIN]);
        objectTypes.push_back(objectType);
        terrains.push_back(terrain);
        subtypes.push_back(subtype);
        for (terrain = eTerrainDirt; terrain <= eTerrainWater;
             terrain = (TTerrainType)(terrain + 1))
            rule.m_terrainScores[terrain] = atoi(values[terrain + RMG_PLACEMENT_COLUMN_TERRAIN_SCORES]);
        for (; terrain < kNumTerrainTypes; terrain = (TTerrainType)(terrain + 1))
            rule.m_terrainScores[terrain] = RMG_PLACEMENT_INVALID;
        m_placementRules.push_back(rule);
        ++row;
    }
    int ruleCount = m_placementRules.size();
    for (row = RMG_FIRST_DATA_ROW; row < ruleCount + RMG_FIRST_DATA_ROW; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        TRmgObjectPlacementRule& rule = m_placementRules[row - RMG_FIRST_DATA_ROW];
        rule.m_adjacentScores.resize(ruleCount, 0);
        for (int index = 0; index < ruleCount; ++index)
            rule.m_adjacentScores[index] = atoi(values[index + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
        rule.m_blockedScores.resize(ruleCount, 0);
        for (index = 0; index < ruleCount; ++index)
            rule.m_blockedScores[index] = atoi(values[index + ruleCount + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
    }
    sheet->dispose();

    std::vector<TRmgObjectPlacementRule*> rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    std::vector<int> subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    for (int index = 0; index < ruleCount; ++index) {
        TRmgObjectPlacementRule* rule = &m_placementRules[index];
        rulesByType[objectTypes[index]][terrains[index]].push_back(rule);
        subtypesByType[objectTypes[index]][terrains[index]].push_back(subtypes[index]);
    }
    for (objectType = NOTHING; objectType < ADVENTURE_OBJECT_TRAIT_COUNT;
         objectType = (TAdventureObjectType)(objectType + 1)) {
        for (int index = 0; index < m_objectPrototypes[objectType].size();
             ++index) {
            TRmgObjectPropertiesRef* properties = m_objectPrototypes[objectType][index];
            TObjectType* prototype = properties->m_prototype;
            properties->m_placementRule = NULL;
            for (terrain = eTerrainDirt; terrain < eTerrainRock;
                 terrain = (TTerrainType)(terrain + 1)) {
                if (prototype->getRecommendedTerrainMask()[terrain])
                    break;
            }
            properties->m_preferredTerrain = terrain;
            if (terrain != eTerrainRock) {
                subtype = prototype->getExtra();
                // The traits row remaps aliases to their objnames.txt row.
                int mappedType = akAdvObjectTypeTraits[objectType].m_nameRow;
                int match = rulesByType[mappedType][terrain].size();
                while (match-- && *std::vector<int>::reverse_iterator(
                    subtypesByType[mappedType][terrain].begin() + match + 1) != subtype)
                    ;
                if (match >= 0)
                    properties->m_placementRule = rulesByType[mappedType][terrain][match];
            }
        }
    }
}

// Rank a footprint against terrain and already placed objects. The caller keeps
// only positive scores in its weighted candidate pool. This method temporarily
// marks affected objects and clears all five marks before returning.
//   c: 4 3 2 1 0
//      o o o o o  r = 3
//      o # # # o  r = 2
//      o # # P o  r = 1
//      o o o o o  r = 0
int t_abstract_random_generator::scoreObjectPlacement(
    TRmgObjectPropertiesRef* properties, TRmgMapPosition position)
{
    TObjectType* prototype = properties->m_prototype;
    std::vector<type_object*> affected;
    unsigned char terrainSeen[kNumTerrainTypes];
    unsigned int marks[OBJECT_MASK_WIDTH + 2][OBJECT_MASK_HEIGHT + 2];
    TRmgMapPosition cell;
    type_object* object;
    int index;
    unsigned int mark;
    int priority;
    TRmgMapItem* item;
    bool wasTouched;
    TRmgObjectPlacementRule* rule;
    unsigned int row;
    unsigned int column;
    int nearColumn;
    int nearRow;
    int firstRow;
    int lastRow;
    int firstColumn;
    int lastColumn;
    memset(terrainSeen, 0, sizeof(terrainSeen));
    memset(marks, 0, sizeof(marks));
    cell.m_z = position.m_z;
    for (row = 0; row < prototype->getHeight(); ++row) {
        cell.m_y = position.getY() - row;
        if (cell.getY() < 0 || cell.getY() >= m_map.getHeight())
            continue;
        for (column = 0; column < prototype->getWidth(); ++column) {
            cell.m_x = position.getX() - column;
            if (cell.getX() < 0 || cell.getX() >= m_map.getWidth())
                continue;
            if (!prototype->getBCellPlaced(column, row))
                continue;
            unsigned int& markCell = marks[column + 1][row + 1];
            markCell |= RMG_PLACEMENT_OVERLAP;
            if (!prototype->getBCellPassable(column, row)) {
                markCell |= RMG_PLACEMENT_BLOCKED;
                item = getMapItem(cell);
                if (!prototype->isAllowedTerrain(item->getLandType()))
                    return RMG_PLACEMENT_INVALID;
                if (item->hasPathClearance())
                    return RMG_PLACEMENT_INVALID;

                terrainSeen[item->getLandType()] = 1;
                markCell = RMG_PLACEMENT_ADJACENT;
                firstRow = position.getY() - min(cell.getY() + 1, m_map.getHeight()) + 1;
                lastRow = position.getY() - max(cell.getY() - 2, 0) + 1;
                firstColumn = position.getX() - min(cell.getX() + 1, m_map.getWidth()) + 1;
                lastColumn = position.getX() - max(cell.getX() - 2, 0) + 1;
                for (nearColumn = firstColumn; nearColumn < lastColumn; ++nearColumn) {
                    for (nearRow = firstRow; nearRow < lastRow; ++nearRow)
                        marks[nearColumn][nearRow] |= RMG_PLACEMENT_ADJACENT;
                }
            }
        }
    }

    rule = properties->m_placementRule;
    int score = 0;
    bool hasPositiveTerrain = false;
    for (int terrain = 0; terrain < kNumTerrainTypes; ++terrain) {
        if (terrainSeen[terrain]) {
            int terrainScore = rule->m_terrainScores[terrain];
            score += terrainScore;
            if (terrainScore > 0)
                hasPositiveTerrain = true;
        }
    }
    if (score < RMG_PLACEMENT_MINIMUM_TERRAIN_SCORE)
        return score;
    if (!hasPositiveTerrain)
        return RMG_PLACEMENT_NO_TERRAIN_PREFERENCE;

    properties->buildOverlapPriorities();
    for (row = 0; row < prototype->getHeight() + 2; ++row) {
        cell.m_y = position.getY() - row + 1;
        if (cell.getY() < 0 || cell.getY() >= m_map.getHeight())
            continue;
        for (column = 0; column < prototype->getWidth() + 2;
             ++column) {
            cell.m_x = position.getX() - column + 1;
            if (cell.getX() < 0 || cell.getX() >= m_map.getWidth())
                continue;
            mark = marks[column][row];
            if (!mark)
                continue;
            item = getMapItem(cell);
            if (item->isPassable())
                continue;
            if (mark & RMG_PLACEMENT_OVERLAP)
                priority = properties->m_overlapPriorities[column - 1][row - 1];
            for (index = 0; index < static_cast<int>(item->m_objects.size());
                 ++index) {
                object = item->getObject(index);
                wasTouched = object->isPlacementTouched();
                if (mark & RMG_PLACEMENT_OVERLAP) {
                    object->m_properties->buildOverlapPriorities();
                    if (object->m_properties->m_overlapPriorities
                            [object->m_position.getX() - cell.getX()][object->m_position.getY() - cell.getY()]
                        <= priority)
                        object->m_candidateCovers = true;
                    else
                        object->m_candidateBehind = true;
                    object->m_overlapsCandidate = true;
                }
                if (mark & RMG_PLACEMENT_ADJACENT)
                    object->m_adjacentToCandidate = true;
                if (mark & RMG_PLACEMENT_BLOCKED)
                    object->m_blockedByCandidate = true;
                if (!wasTouched && object->isPlacementTouched())
                    affected.push_back(object);
                if (object->m_candidateBehind && object->m_candidateCovers)
                    break;
            }
        }
    }

    for (index = 0; index < affected.size(); ++index) {
        object = affected[index];
        if (object->m_blockedByCandidate) {
            if (!object->m_properties->m_placementRule)
                score = RMG_PLACEMENT_INVALID;
            else
                score += rule->m_blockedScores[object->m_properties->m_placementRule->m_index];
        } else if (object->m_adjacentToCandidate) {
            if (object->m_properties->m_placementRule)
                score += rule->m_adjacentScores[object->m_properties->m_placementRule->m_index];
        }
        if (object->m_candidateBehind && object->m_candidateCovers)
            score = RMG_PLACEMENT_INVALID;
        object->clearPlacementMarks();
    }
    return score;
}

void t_abstract_random_generator::addObject(type_object* object, TRmgMapPosition position)
{
    m_map.addObject(*object, position);
    m_objects.push_back(object);
}

// The body uses base fields and virtual object insertion. Weighted decoration
// placement maintains a neighboring-cell worklist. The footprint bounds are set
// bottom first, then top, left and right, the order traceZoneBoundary's bounds use.
// Left-first orders leave the game's y and z in each other's registers. The clipped
// neighbourhood reads the map extents through getWidth() and getHeight(). The two
// accessors are two more sites after them (1797 over 30 and 29 sites: 59 and 61). A
// reference to m_objectPrototypes[type], a pointer-walked table, z before the bounds,
// a hoisted score and reusing item for the neighbour lookup are lower or flat.
// Candidate anchors put the start cell S under each blocked footprint cell in turn.
// For a fully blocked 3x2 object they are S and each o; North is up:
//   S o o
//   o o o
void t_abstract_random_generator::decorateMapCell(TRmgMapPosition position, int progressSteps)
{
    std::vector<TRmgMapPosition> pending;
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        if (m_progress)
            m_progress->advance(progressSteps);
        TRmgMapItem* item = getMapItem(position);
        if (!item->isPassable())
            continue;
        int terrain = item->getLandType();
        std::vector<TRmgObjectPropertiesRef*> candidates;
        std::vector<TRmgMapPosition> positions;
        std::vector<int> weights;
        // No element use survives.
        std::vector<TAdventureObjectType> objectTypes;
        TRmgObjectPropertiesRef* properties;
        TObjectType* prototype;
        TRmgZoneBounds bounds;
        TRmgMapPosition candidatePosition;
        int totalWeight = 0;
        unsigned int index;
        for (index = 0;
            index < sizeof(g_rmgDecorationTypes) / sizeof(g_rmgDecorationTypes[0]); ++index) {
            int type = g_rmgDecorationTypes[index];
            for (unsigned int slot = 0; slot < m_objectPrototypes[type].size(); ++slot) {
                properties = m_objectPrototypes[type][slot];
                prototype = properties->m_prototype;
                if (!properties->m_placementRule
                    || properties->m_placementRule->m_terrainScores[terrain] <= RMG_PLACEMENT_INVALID)
                    continue;
                if (m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && prototype->getType() >= CLOVER_FIELD_2)
                    continue;
                if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && prototype->getType() >= MAX_EVENT_TYPE)
                    continue;
                bounds.m_maximumY = position.m_y + prototype->getHeight();
                bounds.m_minimumY = position.m_y;
                bounds.m_minimumX = position.m_x;
                bounds.m_maximumX = position.m_x + prototype->getWidth();
                candidatePosition.m_z = position.m_z;
                for (candidatePosition.m_y = bounds.m_minimumY;
                    candidatePosition.m_y < bounds.m_maximumY; ++candidatePosition.m_y) {
                    for (candidatePosition.m_x = bounds.m_minimumX;
                        candidatePosition.m_x < bounds.m_maximumX; ++candidatePosition.m_x) {
                        if (prototype->getBCellPassable(
                                candidatePosition.m_x - position.m_x, candidatePosition.m_y - position.m_y))
                            continue;
                        int score = scoreObjectPlacement(properties, candidatePosition);
                        if (score > 0) {
                            totalWeight += score;
                            candidates.push_back(properties);
                            positions.push_back(candidatePosition);
                            weights.push_back(score);
                        }
                    }
                }
            }
        }
        if (!candidates.size())
            continue;
        int selected = rand() % totalWeight;
        for (index = 0; index < candidates.size(); ++index) {
            selected -= weights[index];
            if (selected < 0)
                break;
        }
        properties = candidates[index];
        candidatePosition = positions[index];
        prototype = properties->m_prototype;
        addObject(new type_object(properties), candidatePosition);
        bounds.m_minimumX = max(candidatePosition.m_x - static_cast<int>(prototype->getWidth()), 0);
        bounds.m_minimumY = max(candidatePosition.m_y - static_cast<int>(prototype->getHeight()), 0);
        bounds.m_maximumX = min(candidatePosition.m_x + 2, m_map.getWidth());
        bounds.m_maximumY = min(candidatePosition.m_y + 2, m_map.getHeight());
        candidatePosition.m_z = position.m_z;
        for (candidatePosition.m_y = bounds.m_minimumY;
            candidatePosition.m_y < bounds.m_maximumY; ++candidatePosition.m_y) {
            for (candidatePosition.m_x = bounds.m_minimumX;
                candidatePosition.m_x < bounds.m_maximumX; ++candidatePosition.m_x) {
                TRmgMapItem* nearby = getMapItem(candidatePosition);
                if (nearby->hasObstacleFill() && nearby->isPassable()) {
                    nearby->setObstacleFill(0);
                    pending.push_back(candidatePosition);
                }
            }
        }
    }
}

// One shared position value preserves all three scans and avoids an extra
// position constructor. Member/free and positive/negative predicate controls
// all reproduce the same exact caller. In-caller field tests, flattened
// dispatch and a named eligibility value fall short; a shared progress
// notifier is flat.
void t_abstract_random_generator::decorateMap()
{
    TRmgMapPosition position;
    int count = 0;
    TRmgMapItem* item = m_map.m_mapItems;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z)
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y)
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item)
                if (item->hasObstacleFill())
                    ++count;
    if (!count)
        return;
    int progressSteps = 276300 / count;
    item = m_map.m_mapItems;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item) {
                if (item->hasObstacleFill()) {
                    if (!item->isPassable()) {
                        if (m_progress)
                            m_progress->advance(progressSteps);
                        continue;
                    }
                    decorateMapCell(position, progressSteps);
                }
            }
        }
    }
    item = m_map.m_mapItems;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item) {
                if (!item->hasPathClearance() && item->isPassable())
                    item->setPathClearance(1);
            }
        }
    }
}

// Base and member initialization precede template loading. Hero eligibility uses bytes
// within the attributes field.
type_random_map_generator::type_random_map_generator(
    int width, int height, int levels, int humanPlayers, int humanTeams,
    int computerPlayers, int computerTeams, int waterContent,
    int monsterStrength, type_progress_bar* progress, int mapVersion)
    : t_abstract_random_generator(width, height, levels, progress,
        width * height + 326900, mapVersion)
{
    m_nextObjectId = 1;
    m_questArtifactPoolLow = false;
    m_waterContent = waterContent;
    m_monsterStrength = monsterStrength;
    m_humanPlayerCount = humanPlayers;
    m_humanTeamCount = humanTeams;
    m_computerPlayerCount = computerPlayers;
    m_computerTeamCount = computerTeams;
    if (m_waterContent == RMG_WATER_RANDOM)
        m_waterContent = rand() % 3;
    loadTemplates();
    if (m_templates.size()) {
        m_nextSeerHutPrototypeIndex = 0;
        memset(m_usedQuestArtifacts, 0, sizeof(m_usedQuestArtifacts));
        memset(m_disabledHeroes, 0, sizeof(m_disabledHeroes));
        memset(m_objectCountByType, 0, sizeof(m_objectCountByType));
        initializeObjectGenerators();
        for (int hero = 0; hero < kNumHeroes; ++hero) {
            if (akHeroTraits[hero].m_special)
                m_disabledHeroes[hero] = 1;
            else if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
                if (!akHeroTraits[hero].m_availableInExpansion)
                    m_disabledHeroes[hero] = 1;
            } else if (!akHeroTraits[hero].m_availableInOriginal)
                m_disabledHeroes[hero] = 1;
        }
        for (int zoneObjectType = 0; zoneObjectType < ADVENTURE_OBJECT_TRAIT_COUNT; ++zoneObjectType)
            g_rmgZoneObjectLimits[zoneObjectType] = 32000;
        for (int mapObjectType = 0; mapObjectType < ADVENTURE_OBJECT_TRAIT_COUNT; ++mapObjectType)
            g_rmgMapObjectLimits[mapObjectType] = 32000;
        for (int mapLimit = sizeof(g_rmgMapObjectLimitOverrides) / sizeof(g_rmgMapObjectLimitOverrides[0]); mapLimit--;)
            g_rmgMapObjectLimits[g_rmgMapObjectLimitOverrides[mapLimit].m_objectType]
                = g_rmgMapObjectLimitOverrides[mapLimit].m_limit;
        for (int zoneLimit = sizeof(g_rmgZoneObjectLimitOverrides) / sizeof(g_rmgZoneObjectLimitOverrides[0]); zoneLimit--;)
            g_rmgZoneObjectLimits[g_rmgZoneObjectLimitOverrides[zoneLimit].m_objectType]
                = g_rmgZoneObjectLimitOverrides[zoneLimit].m_limit;
        memset(m_fixedHumanPlayers, 0, sizeof(m_fixedHumanPlayers));
    }
}

type_random_map_generator::~type_random_map_generator()
{
    for (unsigned int zone = 0; zone < m_zones.size(); ++zone)
        delete m_zones[zone];
    for (unsigned int mapTemplate = 0; mapTemplate < m_templates.size(); ++mapTemplate)
        delete m_templates[mapTemplate];
    for (unsigned int definition = 0; definition < m_objectGenerators.size(); ++definition)
        delete m_objectGenerators[definition];
}

static void readRmgTemplateConnections(const TSpreadsheetResource* sheet,
    TRmgTemplate* mapTemplate, int firstRow, int endRow,
    int humanPlayers, int computerPlayers)
{
    TRmgZoneConnection connection;
    for (int connectionRow = firstRow; connectionRow < endRow; ++connectionRow) {
        const TSpreadsheetResource::TStringVector& fields = sheet->GetRow(connectionRow);
        // Retail bug: the second zone's blank test reads the first zone's
        // column again.
        if (fields.size() > RMG_TEMPLATE_COLUMN_CONNECTION_MAXIMUM_PLAYERS
            && fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0]
            && fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0] != ' '
            && fields[RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE][0]
            && fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0] != ' ') {
            int firstZone = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE]);
            int secondZone = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE]);
            TRmgTemplateZone* first = mapTemplate->findZone(firstZone);
            TRmgTemplateZone* second = mapTemplate->findZone(secondZone);
            if (first && second) {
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
                if (connection.m_minimumHumanPlayers <= humanPlayers
                    && connection.m_maximumHumanPlayers >= humanPlayers
                    && connection.m_minimumPlayers <= humanPlayers + computerPlayers
                    && connection.m_maximumPlayers >= humanPlayers + computerPlayers) {
                    first->m_connections.push_back(connection);
                    connection.m_destination = first;
                    second->m_connections.push_back(connection);
                }
            }
        }
    }
}

void type_random_map_generator::loadTemplates()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "rmg.txt");
    int mapSize = m_map.getHeight() * m_map.getWidth() * m_map.m_numberLevels / 1296;
    int row = RMG_FIRST_DATA_ROW;
    if (m_waterContent == RMG_WATER_ISLANDS)
        mapSize = max(mapSize / 2, 1);
    for (; row < sheet->GetNumberOfRows();) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        // Retail bug: a row that ends at the minimum size passes this test
        // and the maximum size is read past it.
        if (values.size() < RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE)
        {
            ++row;
            continue;
        }
        TRmgTemplate* mapTemplate = new TRmgTemplate;
        mapTemplate->m_minimumSize = atoi(values[RMG_TEMPLATE_COLUMN_MINIMUM_SIZE]);
        mapTemplate->m_maximumSize = atoi(values[RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE]);
        mapTemplate->m_name = values[RMG_TEMPLATE_COLUMN_NAME];
        int firstRow = row++;
        while (row < sheet->GetNumberOfRows()
            && (!sheet->GetRow(row)[0][0] || sheet->GetRow(row)[0][0] == ' '))
            ++row;
        bool accepted = mapSize >= mapTemplate->m_minimumSize
            && mapSize <= mapTemplate->m_maximumSize;
        if (accepted) {
            readRmgTemplateZones(sheet, mapTemplate, firstRow, row,
                m_humanPlayerCount, m_computerPlayerCount, m_mapVersion);
            readRmgTemplateConnections(sheet, mapTemplate, firstRow, row,
                m_humanPlayerCount, m_computerPlayerCount);
            accepted = mapTemplate->hasPlayerSlots(
                m_humanPlayerCount, m_computerPlayerCount);
        }
        if (!accepted) {
            delete mapTemplate;
        } else {
            for (unsigned int zone = 0; zone < mapTemplate->m_zones.size(); ++zone)
                mapTemplate->m_zones[zone]->m_zoneIndex = zone;
            m_templates.push_back(mapTemplate);
        }
    }
    ResourceManager::Dispose(sheet);
}

// Exact in both images.
void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, TRmgTemplate* mapTemplate,
    int firstRow, int endRow, int humanPlayers, int computerPlayers,
    int mapVersion)
{
    for (int row = firstRow; row < endRow; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        // Retail bug: a row ending before the zone index still reads it.
        if (values.size() >= RMG_TEMPLATE_COLUMN_ZONE_INDEX
            && isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ZONE_INDEX]) &&
            values.size() > RMG_TEMPLATE_COLUMN_LAST_TREASURE_DENSITY) {
            TRmgTemplateZone* slot = new TRmgTemplateZone;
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
                slot->m_minimumPlayers > humanPlayers + computerPlayers ||
                slot->m_maximumPlayers < humanPlayers + computerPlayers) {
                delete slot;
            } else {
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
                int townCount;
                if (mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
                    townCount = kNumTownTypes;
                else {
                    townCount = TOWN_TYPE_ROE_COUNT;
                    slot->m_allowedTowns[TOWN_CONFLUX] = 0;
                }
                while (townCount--) {
                    if (isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ALLOWED_TOWNS + townCount]))
                        slot->m_allowedTowns[townCount] = 1;
                    else
                        slot->m_allowedTowns[townCount] = 0;
                }
                int index;
                for (index = 0; index < NUM_RESOURCES; ++index)
                    slot->m_mineCounts[index] = atoi(values[RMG_TEMPLATE_COLUMN_MINE_COUNTS + index]);
                for (index = 0; index < NUM_RESOURCES; ++index)
                    slot->m_mineDensities[index] = atoi(values[RMG_TEMPLATE_COLUMN_MINE_DENSITIES + index]);
                slot->m_useNativeTerrain = isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_USE_NATIVE_TERRAIN]);
                bool anyTerrain = false;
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
                case 's': slot->m_monsterStrength = RMG_ZONE_MONSTERS_STRONG; break;
                case 'a': slot->m_monsterStrength = RMG_ZONE_MONSTERS_AVERAGE; break;
                default: slot->m_monsterStrength = RMG_ZONE_MONSTERS_AVERAGE; break;
                }
                slot->m_guardsMatchZone = isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_GUARDS_MATCH_ZONE]);
                // Neutral, then one slot per town type.
                for (index = 0; index < kNumTownTypes + 1; ++index)
                    slot->m_allowedMonsters[index] =
                        isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ALLOWED_MONSTERS + index]);
                // Retail bug: monster slots are offset by one (neutral first),
                // so this disallows Fortress guards, not Conflux.
                if (mapVersion < RMG_MAP_ARMAGEDDONS_BLADE)
                    slot->m_allowedMonsters[TOWN_CONFLUX] = 0;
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
    }
}

// - The two creature loops are the same text, braced alike (the loop and its
//   test), and the one-statement dwelling loop is not: 8012. That count is
//   the fact; braces on either test alone or a closing `return;` (8011)
//   measure the same, and the editor's bytes do not move with any.
void type_random_map_generator::initializeObjectGenerators()
{
    m_objectGenerators.push_back(new type_treasure_def(ALTAR_OF_SACRIFICE, 0, 100, 20));
    m_objectGenerators.push_back(new type_treasure_def(ARENA, 0, 3000, 50));

    int creature;
    if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
        creature = kNumCreatureTypes;
    else
        creature = kNumRoECreatureTypes;
    for (; creature--;) {
        if (akCreatureTypeTraits[creature].level >= 0) {
            m_objectGenerators.push_back(
                new type_black_box_creature_def(creature));
        }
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

    int color = m_objectPrototypes[BORDER_TENT].size();
    m_disabledKeyTents.resize(color);
    for (; color--;) {
        m_disabledKeyTents[color] = 0;
        m_objectGenerators.push_back(new type_key_tent_def(color, 5000));
        m_objectGenerators.push_back(new type_key_tent_def(color, 7500));
        m_objectGenerators.push_back(new type_key_tent_def(color, 10000));
        m_objectGenerators.push_back(new type_key_tent_def(color, 15000));
        m_objectGenerators.push_back(new type_key_tent_def(color, 20000));
    }

    m_objectGenerators.push_back(new type_treasure_def(BLACK_MARKET, 0, 8000, 20));
    m_objectGenerators.push_back(new type_treasure_def(BUOY, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(CAMPFIRE, 0, 2000, 500));
    m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, 0, 5000, 20));
    m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, 1, 10000, 20));
    m_objectGenerators.push_back(new type_treasure_def(CARTOGRAPHER, 2, 7500, 20));
    m_objectGenerators.push_back(new type_treasure_def(CLOVER_FIELD, 0, 100, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 0, 3000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 1, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 2, 2000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 3, 5000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 4, 1500, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 5, 3000, 100));
    m_objectGenerators.push_back(new type_treasure_def(CREATURE_BANK, 6, 9000, 100));

    int dwelling = RMG_DWELLING_SUBTYPE_COUNT;
    if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE)
        dwelling = RMG_ROE_DWELLING_SUBTYPE_COUNT;
    for (; dwelling--;)
        m_objectGenerators.push_back(new type_map_dwelling_def(dwelling));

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

    for (int seerSubtype = 0; seerSubtype < m_objectPrototypes[SEER].size(); ++seerSubtype) {
        int creature;
        if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
            creature = kNumCreatureTypes;
        else
            creature = kNumRoECreatureTypes;
        for (; creature--;) {
            if (akCreatureTypeTraits[creature].level >= 0) {
                m_objectGenerators.push_back(
                    new type_quest_creature_def(creature, seerSubtype));
            }
        }

        m_objectGenerators.push_back(
            new type_quest_experience_def(5000, seerSubtype));
        m_objectGenerators.push_back(
            new type_quest_experience_def(10000, seerSubtype));
        m_objectGenerators.push_back(
            new type_quest_experience_def(15000, seerSubtype));
        m_objectGenerators.push_back(
            new type_quest_experience_def(20000, seerSubtype));
        m_objectGenerators.push_back(new type_quest_gold_def(5000, seerSubtype));
        m_objectGenerators.push_back(new type_quest_gold_def(10000, seerSubtype));
        m_objectGenerators.push_back(new type_quest_gold_def(15000, seerSubtype));
        m_objectGenerators.push_back(new type_quest_gold_def(20000, seerSubtype));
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

// Candidate generators and the boundary coordinator call this predicate.
// Player zones placed underground require an underground town alignment.
// Restoring that shared call reproduces every Windows byte; its source partner
// TRmgZone::canConnect uses the same helper.
bool type_random_map_generator::canPlaceZone(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    TRmgMapPosition position = zone->getLevelPosition();
    int size = slot->m_size;
    if ((slot->m_kind == RMG_TEMPLATE_HUMAN ||
         slot->m_kind == RMG_TEMPLATE_COMPUTER) &&
        position.m_z == RMG_UNDERGROUND_LEVEL && zone->m_alignment != TOWN_INFERNO &&
        zone->m_alignment != TOWN_NECROPOLIS && zone->m_alignment != TOWN_DUNGEON)
        return false;
    int zoneIndex = slot->m_zoneIndex;
    for (int other = 0; other < m_zones.size(); ++other) {
        TRmgZone* otherZone = m_zones[other];
        if (otherZone->getLevelPosition().m_z != position.m_z ||
            otherZone->m_templateZone->m_zoneIndex == zoneIndex)
            continue;
        TRmgMapPosition otherPosition = otherZone->getLevelPosition();
        int distance = getRmgDistance(otherPosition, position);
        if (10 * distance < 8 * (otherZone->m_templateZone->m_size + size))
            return false;
    }
    return true;
}

void type_random_map_generator::appendZonePositions(TRmgZone* center,
    TRmgZone* zone, std::vector<TRmgMapPosition>& candidates)
{
    int radius = center->m_templateZone->m_size + zone->m_templateZone->m_size;
    TRmgMapPosition position = center->m_levelPosition;
    for (int direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; ++direction) {
        int y = static_cast<int>(position.m_y + radius * g_rmgDirectionSines[direction]);
        zone->m_levelPosition.m_x =
            static_cast<int>(position.m_x + radius * g_rmgDirectionCosines[direction]);
        zone->m_levelPosition.m_y = y;
        zone->m_levelPosition.m_z = position.m_z;
        if (canPlaceZone(zone))
            candidates.push_back(zone->getLevelPosition());
    }
    if (m_map.m_numberLevels == 1)
        return;
    zone->m_levelPosition.m_x = position.m_x;
    zone->m_levelPosition.m_y = position.m_y;
    int level = 1 - position.m_z;
    zone->m_levelPosition.m_z = level;
    if (canPlaceZone(zone))
        candidates.push_back(zone->getLevelPosition());
    radius = center->m_templateZone->m_size;
    if (radius < zone->m_templateZone->m_size)
        radius = zone->m_templateZone->m_size;
    for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; ++direction) {
        int y = static_cast<int>(position.m_y + radius * g_rmgDirectionSines[direction]);
        zone->m_levelPosition.m_x =
            static_cast<int>(position.m_x + radius * g_rmgDirectionCosines[direction]);
        zone->m_levelPosition.m_y = y;
        zone->m_levelPosition.m_z = level;
        if (canPlaceZone(zone))
            candidates.push_back(zone->getLevelPosition());
    }
}

// Both connection-count passes in filterZonePositions share this ordinary
// helper.
int type_random_map_generator::countPlacedZoneConnections(TRmgZone* zone) const
{
    int result = 0;
    TRmgTemplateZone* slot = zone->m_templateZone;
    for (int connection = 0; connection < slot->m_connections.size(); ++connection) {
        TRmgTemplateZone* destination = slot->m_connections[connection].m_destination;
        if (destination->m_zoneIndex < m_zones.size()
            && m_zones[destination->m_zoneIndex]->canConnect(zone))
            ++result;
    }
    return result;
}

// The bounds come back top, left, bottom, right (minimum y, minimum x,
// maximum y, maximum x), the order of a QuickDraw Rect. The y-first order is
// the original's: TRmgPoint keeps x at +0 and getMapItem indexes rows by y.
void type_random_map_generator::getInitialZoneBounds(int& minimumY, int& minimumX,
    int& maximumY, int& maximumX) const
{
    minimumY = 0;
    minimumX = 0;
    maximumY = 0;
    maximumX = 0;
    for (int zone = 0; zone < m_zones.size(); ++zone) {
        TRmgMapPosition position;
        position = m_zones[zone]->getLevelPosition();
        int size = m_zones[zone]->m_templateZone->m_size;
        minimumY = min(minimumY, position.m_y - size);
        minimumX = min(minimumX, position.m_x - size);
        maximumY = max(maximumY, position.m_y + size + 1);
        maximumX = max(maximumX, position.m_x + size + 1);
    }
}

// Called by the zone-position selector with a generated zone, its vector of
// 12-byte candidate coordinates and the requested map size. The ordinary
// by-value position setter preserves three loads before the stores; direct
// field assignment interleaves them. Default construction followed by
// assignment of the bounds-pass position; copy initialization and a
// lifetime-extended const reference emit the other order. One function-scope
// index serves every pass. Exact; an unsigned helper index, swapped
// result/slot births and a named second-pass count were flat before the
// shared index. Declaring the shared index ahead of bestConnections is flat
// in both; declaring bestConnections after the level block lowers both. No
// single form serves both images yet.
void type_random_map_generator::filterZonePositions(
    TRmgZone* zone, std::vector<TRmgMapPosition>& candidates, int mapSize)
{
    int bestConnections = 0;
    int i;
    if (m_map.m_numberLevels > 1) {
        unsigned char occupiedLevels[2] = {0, 0};
        for (i = 0; i < m_zones.size(); ++i) {
            if (m_zones[i] != zone)
                occupiedLevels[m_zones[i]->getLevelPosition().m_z] = 1;
        }
        if (!occupiedLevels[0] || !occupiedLevels[1]) {
            i = candidates.size();
            while (i--) {
                if (!occupiedLevels[candidates[i].m_z])
                    break;
            }
            // Retail quirk: `> 0`, so a lone unused-level candidate at index
            // zero leaves every candidate in place.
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
        zone->setLevelPosition(candidates[i]);
        int connections = countPlacedZoneConnections(zone);
        if (connections > bestConnections)
            bestConnections = connections;
    }
    for (i = candidates.size() - 1; i >= 0; --i) {
        zone->setLevelPosition(candidates[i]);
        if (countPlacedZoneConnections(zone) < bestConnections)
            candidates.erase(candidates.begin() + i);
    }

    int bestSize = 32000;
    int minimumY = 0;
    int minimumX = 0;
    int maximumY = 0;
    int maximumX = 0;
    for (i = 0; i < m_zones.size(); ++i) {
        if (m_zones[i] != zone) {
            TRmgMapPosition position;
            position = m_zones[i]->getLevelPosition();
            int size = m_zones[i]->getSize();
            minimumY = min(minimumY, position.m_y - size);
            minimumX = min(minimumX, position.m_x - size);
            maximumY = max(maximumY, position.m_y + size + 1);
            maximumX = max(maximumX, position.m_x + size + 1);
        }
    }
    int size = zone->getSize();
    for (i = 0; i < candidates.size(); ++i) {
        int candidateMinimumY = min(minimumY, candidates[i].m_y - size);
        int candidateMinimumX = min(minimumX, candidates[i].m_x - size);
        int candidateMaximumY = max(maximumY, candidates[i].m_y + size + 1);
        int candidateMaximumX = max(maximumX, candidates[i].m_x + size + 1);
        int candidateSize = max(mapSize, candidateMaximumY - candidateMinimumY);
        candidateSize = max(candidateSize, candidateMaximumX - candidateMinimumX);
        bestSize = min(bestSize, candidateSize);
    }
    for (i = candidates.size() - 1; i >= 0; --i) {
        int candidateMinimumY = min(minimumY, candidates[i].m_y - size);
        int candidateMinimumX = min(minimumX, candidates[i].m_x - size);
        int candidateMaximumY = max(maximumY, candidates[i].m_y + size + 1);
        int candidateMaximumX = max(maximumX, candidates[i].m_x + size + 1);
        int candidateSize = max(mapSize, candidateMaximumY - candidateMinimumY);
        candidateSize = max(candidateSize, candidateMaximumX - candidateMinimumX);
        if (bestSize < candidateSize)
            candidates.erase(candidates.begin() + i);
    }
}

void type_random_map_generator::positionZone(TRmgZone* zone, int mapSize)
{
    std::vector<TRmgMapPosition> candidates;
    if (m_zones.size() == 0) {
        zone->m_levelPosition.m_y = 0;
        zone->m_levelPosition.m_z = RMG_SURFACE_LEVEL;
        zone->m_levelPosition.m_x = 0;
        candidates.push_back(zone->getLevelPosition());
        if (m_map.getNumberLevels() > 1) {
            zone->m_levelPosition.m_x = 0;
            zone->m_levelPosition.m_y = 0;
            zone->m_levelPosition.m_z = RMG_UNDERGROUND_LEVEL;
            if (canPlaceZone(zone))
                candidates.push_back(zone->getLevelPosition());
        }
    } else {
        TRmgTemplateZone* slot = zone->m_templateZone;
        for (int connection = 0; connection < slot->m_connections.size(); ++connection) {
            TRmgTemplateZone* destination = slot->m_connections[connection].m_destination;
            if (destination->m_zoneIndex < m_zones.size())
                appendZonePositions(m_zones[destination->m_zoneIndex], zone, candidates);
        }
        if (candidates.size() == 0) {
            for (int other = 0; other < m_zones.size(); ++other)
                appendZonePositions(m_zones[other], zone, candidates);
        }
        filterZonePositions(zone, candidates, mapSize);
    }
    unsigned int count = candidates.size();
    unsigned int selected = rand() % count;
    TRmgMapPosition selectedPosition;
    selectedPosition = candidates[selected];
    zone->setLevelPosition(selectedPosition);
}

void type_random_map_generator::calculateZoneBounds()
{
    TRmgMapItem* item = m_map.m_mapItems;
    TRmgMapPosition position;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item) {
                if (item->m_zoneState.m_zone >= 0)
                    m_zones[item->m_zoneState.m_zone]->extendBounds(position);
            }
        }
    }
}

void type_random_map_generator::initializeZones(TRmgTemplate* mapTemplate)
{
    m_zones.clear();
    int minimumSize = 32000;
    for (int slotIndex = 0; slotIndex < mapTemplate->m_zones.size(); ++slotIndex)
        minimumSize = min(minimumSize, mapTemplate->m_zones[slotIndex]->m_size);
    int mapSize = min(minimumSize * m_map.m_mapWidth,
        minimumSize * m_map.m_mapHeight);
    switch (m_waterContent) {
    case RMG_WATER_NONE: mapSize /= 5; break;
    case RMG_WATER_NORMAL: mapSize /= 6; break;
    default: mapSize /= 7; break;
    }
    for (slotIndex = 0; slotIndex < mapTemplate->m_zones.size(); ++slotIndex) {
        TRmgTemplateZone* slot = mapTemplate->m_zones[slotIndex];
        TRmgZone* zone = new TRmgZone(slot);
        if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]
                + slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0
            && slot->m_playerIndex >= 0
            && m_playerIndexMap[slot->m_playerIndex + 1] >= 0
            && m_townChoices[m_playerIndexMap[slot->m_playerIndex + 1]] != eTownNeutral)
            zone->m_alignment = m_townChoices[m_playerIndexMap[slot->m_playerIndex + 1]];
        positionZone(zone, mapSize);
        m_zones.push_back(zone);
    }
    for (int pass = 1; pass < 3; ++pass) {
        for (slotIndex = 0; slotIndex < mapTemplate->m_zones.size(); ++slotIndex)
            positionZone(m_zones[slotIndex], mapSize);
    }
    int minimumY, minimumX, maximumY, maximumX;
    getInitialZoneBounds(minimumY, minimumX, maximumY, maximumX);
    int span = max(maximumX - minimumX, maximumY - minimumY);
    int size = max(m_map.m_mapWidth, m_map.m_mapHeight);
    minimumY = (minimumY - span + maximumY) / 2;
    minimumX = (minimumX - span + maximumX) / 2;
    for (slotIndex = 0; slotIndex < m_zones.size(); ++slotIndex) {
        TRmgMapPosition position = m_zones[slotIndex]->getLevelPosition();
        position.m_x = (position.m_x - minimumX) * size / span;
        position.m_y = (position.m_y - minimumY) * size / span;
        m_zones[slotIndex]->setLevelPosition(position);
        m_zones[slotIndex]->m_scaledSize = m_zones[slotIndex]->m_templateZone->m_size * size / span;
        m_zones[slotIndex]->chooseTerrain();
        // Every map version is >= 0.
        m_zones[slotIndex]->chooseCreatureTownType(m_mapVersion >= RMG_MAP_RESTORATION_OF_ERATHIA);
    }
}

// The long reference selectors reproduce both irregular boundary drawers.
// By-value wrappers add argument homes; int references omit conversion
// temporaries. The clamp arm builds a map position and clamps its
// coordinates in place, then looks the cell up by position: through the
// generator's forwarder here, through the map there.
void type_random_map_generator::drawIrregularZoneBoundary(
    TRmgPoint from, TRmgPoint to, int zoneIndex, int level, int roughness)
{
    std::vector<TRmgPoint> pending;
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_ISLANDS;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        TRmgPoint midpoint((from.m_x + to.m_x + 1) / 2, (from.m_y + to.m_y + 1) / 2);
        if (midpoint == from || midpoint == to) {
            TRmgMapPosition position(from.m_x, from.m_y, level);
            position.m_x = cppMax<long>(position.m_x, 0);
            position.m_x = cppMin<long>(position.m_x, m_map.m_mapWidth - 1);
            position.m_y = cppMax<long>(position.m_y, 0);
            position.m_y = cppMin<long>(position.m_y, m_map.m_mapHeight - 1);
            TRmgMapItem* item = getMapItem(position);
            item->m_zoneState.m_zone = zoneIndex;
            if (markBoundary)
                item->m_tileData.m_paintZoneTerrain = 1;
            from = to;
        } else {
            TRmgVector perpendicular;
            TRmgVector delta = to - from;
            perpendicular = getRmgPerpendicular(delta);
            int length = perpendicular.length();
            if (length > 1) {
                int limit = cppMin<long>(length, roughness);
                int displacement = rand() % limit - limit / 2;
                perpendicular = perpendicular * displacement / length;
                midpoint += perpendicular;
            }
            pending.push_back(to);
            pending.push_back(midpoint);
        }
    }
}

// The map editor calls abs at all three uses of the vertical distance.
void type_random_map_generator::drawStraightZoneBoundary(
    TRmgPoint from, TRmgPoint to, int zoneIndex, int level)
{
    if (from.m_x > to.m_x)
        std::swap(from, to);
    TRmgVector delta = to - from;
    int major;
    int minor;
    TRmgVector straight;
    TRmgVector diagonal;
    if (delta.m_x > abs(delta.m_y)) {
        major = delta.m_x;
        minor = abs(delta.m_y);
        straight.m_x = 1;
        straight.m_y = 0;
        diagonal.m_x = 1;
        diagonal.m_y = delta.m_y > 0 ? 1 : -1;
    } else {
        major = abs(delta.m_y);
        minor = delta.m_x;
        straight = TRmgVector(0, delta.m_y > 0 ? 1 : -1);
        diagonal = straight;
        diagonal.m_x = 1;
    }
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_ISLANDS;
    int error = major / 2;
    while (from != to) {
        TRmgMapItem* item = m_map.getMapItem(from.m_x, from.m_y, level);
        item->m_zoneState.m_zone = zoneIndex;
        if (markBoundary)
            item->m_tileData.m_paintZoneTerrain = 1;
        error += minor;
        if (error < major)
            from += straight;
        else {
            error -= major;
            from += diagonal;
        }
    }
    TRmgMapItem* lastItem = m_map.getMapItem(from.m_x, from.m_y, level);
    lastItem->m_zoneState.m_zone = zoneIndex;
}

// The zone coordinator calls this with its generator receiver and a vertex
// returned by the Voronoi lookup. The body clips each edge, marks the owning
// zone's map cells, and records the polygon at zone+0x3f4.
// 2046. An accessor copy of the position (-48), a contains() helper (-74 at
//                   ^             v
//               lowerLeft <- lowerRight
void type_random_map_generator::traceZoneBoundary(
    TRmgHalfEdge* first, bool irregular)
{
    TRmgHalfEdge* vertex = first;
    TRmgZone* zone = vertex->getZone();
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    TRmgMapPosition zonePosition = zone->m_levelPosition;
    TRmgZoneBounds bounds;
    bounds.m_maximumY = m_map.getHeight();
    bounds.m_minimumX = bounds.m_minimumY = 0;
    bounds.m_maximumX = m_map.getWidth();
    TRmgHalfEdge* next;
    TRmgPoint originalFrom;
    TRmgPoint originalTo;
    TRmgPoint from;
    TRmgPoint to;

    bool found = false;
    do {
        next = vertex->getNext();
        originalFrom = vertex->m_vertex;
        originalTo = next->m_vertex;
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
        TRmgPoint upperLeft(bounds.m_minimumX, bounds.m_minimumY);
        TRmgPoint lowerLeft(bounds.m_minimumX, bounds.m_maximumY - 1);
        from = TRmgPoint(bounds.m_maximumX - 1, bounds.m_maximumY - 1);
        to = TRmgPoint(bounds.m_maximumX - 1, bounds.m_minimumY);
        drawStraightZoneBoundary(from, to, zoneIndex, zonePosition.m_z);
        drawStraightZoneBoundary(to, upperLeft, zoneIndex, zonePosition.m_z);
        drawStraightZoneBoundary(upperLeft, lowerLeft, zoneIndex, zonePosition.m_z);
        drawStraightZoneBoundary(lowerLeft, from, zoneIndex, zonePosition.m_z);
        zone->m_boundary.push_back(TRmgPoint(from));
        zone->m_boundary.push_back(TRmgPoint(to));
        zone->m_boundary.push_back(TRmgPoint(upperLeft));
        zone->m_boundary.push_back(TRmgPoint(lowerLeft));
        return;
    }

    first = vertex;
    do {
        next = vertex->getNext();
        TRmgZone* neighbour = next->getOppositeZone();
        originalFrom = vertex->m_vertex;
        originalTo = next->m_vertex;
        from = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
        to = clipRmgBoundaryPoint(originalTo, originalFrom, bounds);
        zone->m_boundary.push_back(TRmgPoint(from));

        if (!neighbour || neighbour->m_templateZone->m_zoneIndex > zoneIndex) {
            int roughness = zone->m_scaledSize;
            if (neighbour) {
                int ownRoughness = roughness;
                int neighbourRoughness = neighbour->m_scaledSize;
                roughness = min(ownRoughness, neighbourRoughness);
            }
            if (irregular)
                drawIrregularZoneBoundary(from, to, zoneIndex, zonePosition.m_z, roughness);
            else
                drawStraightZoneBoundary(from, to, zoneIndex, zonePosition.m_z);
        }

        vertex = next;
        if (to != originalTo) {
            from = to;
            found = false;
            do {
                next = vertex->getNext();
                originalFrom = vertex->m_vertex;
                originalTo = next->m_vertex;
                to = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
                if (to.m_x >= bounds.m_minimumX && to.m_x < bounds.m_maximumX
                    && to.m_y >= bounds.m_minimumY && to.m_y < bounds.m_maximumY)
                    found = true;
                else
                    vertex = next;
            } while (!found);
            while (from.m_x != to.m_x && from.m_y != to.m_y) {
                TRmgPoint corner;
                if (from.m_x == bounds.m_minimumX && from.m_y != bounds.m_minimumY)
                    corner = TRmgPoint(bounds.m_minimumX, bounds.m_minimumY);
                else if (from.m_y == bounds.m_minimumY && from.m_x != bounds.m_maximumX - 1)
                    corner = TRmgPoint(bounds.m_maximumX - 1, bounds.m_minimumY);
                else if (from.m_x == bounds.m_maximumX - 1 && from.m_y != bounds.m_maximumY - 1)
                    corner = TRmgPoint(bounds.m_maximumX - 1, bounds.m_maximumY - 1);
                else
                    corner = TRmgPoint(bounds.m_minimumX, bounds.m_maximumY - 1);
                drawStraightZoneBoundary(from, corner, zoneIndex, zonePosition.m_z);
                zone->m_boundary.push_back(TRmgPoint(from));
                from = corner;
            }
            drawStraightZoneBoundary(from, to, zoneIndex, zonePosition.m_z);
            zone->m_boundary.push_back(TRmgPoint(from));
        }
    } while (vertex != first);
}

// The bounds follow both by-value points. The containment test is written
// out.
TRmgPoint clipRmgBoundaryPoint(
    TRmgPoint point, TRmgPoint toward, const TRmgZoneBounds& bounds)
{
    if (point.m_x >= bounds.m_minimumX && point.m_x < bounds.m_maximumX
        && point.m_y >= bounds.m_minimumY && point.m_y < bounds.m_maximumY)
        return point;

    TRmgVector delta = toward - point;
    TRmgPoint clipped = point;
    if (clipped.m_x < bounds.m_minimumX && delta.m_x) {
        clipped = clipped + delta * (bounds.m_minimumX - clipped.m_x) / delta.m_x;
        if (point.m_y >= bounds.m_minimumY && clipped.m_y < bounds.m_minimumY)
            return point;
        if (point.m_y < bounds.m_maximumY && clipped.m_y >= bounds.m_maximumY)
            return point;
    }
    if (clipped.m_y < bounds.m_minimumY && delta.m_y) {
        clipped = clipped + delta * (bounds.m_minimumY - clipped.m_y) / delta.m_y;
        if (point.m_x >= bounds.m_minimumX && clipped.m_x < bounds.m_minimumX)
            return point;
        if (point.m_x < bounds.m_maximumX && clipped.m_x >= bounds.m_maximumX)
            return point;
    }
    if (clipped.m_x >= bounds.m_maximumX && delta.m_x) {
        clipped = clipped + delta * (bounds.m_maximumX - clipped.m_x - 1) / delta.m_x;
        if (point.m_y >= bounds.m_minimumY && clipped.m_y < bounds.m_minimumY)
            return point;
        if (point.m_y < bounds.m_maximumY && clipped.m_y >= bounds.m_maximumY)
            return point;
    }
    if (clipped.m_y >= bounds.m_maximumY && delta.m_y) {
        clipped = clipped + delta * (bounds.m_maximumY - clipped.m_y - 1) / delta.m_y;
        if (point.m_x >= bounds.m_minimumX && clipped.m_x < bounds.m_minimumX)
            return point;
        if (point.m_x < bounds.m_maximumX && clipped.m_x >= bounds.m_maximumX)
            return point;
    }
    return clipped;
}

void type_random_map_generator::drawIslandBoundary(TRmgPoint from, TRmgPoint to,
    int zoneIndex, int level, int roughness)
{
    std::vector<TRmgPoint> pending;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        TRmgPoint midpoint;
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            TRmgMapPosition position(from.m_x, from.m_y, level);
            position.m_x = cppMax<long>(position.m_x, 0);
            position.m_x = cppMin<long>(position.m_x, m_map.m_mapWidth - 1);
            position.m_y = cppMax<long>(position.m_y, 0);
            position.m_y = cppMin<long>(position.m_y, m_map.m_mapHeight - 1);
            TRmgMapItem* item = m_map.getMapItem(position);
            if (item->m_zoneState.m_zone == zoneIndex)
                item->m_tileData.m_paintZoneTerrain = 1;
            from = to;
        } else {
            TRmgVector perpendicular;
            TRmgVector delta = to - from;
            perpendicular = getRmgPerpendicular(delta);
            int length = perpendicular.length();
            if (length > 1) {
                int limit = cppMin<long>(length / 2, roughness);
                int displacement = rand() % limit - limit / 2;
                perpendicular = perpendicular * displacement / length;
                midpoint += perpendicular;
            }
            pending.push_back(to);
            pending.push_back(midpoint);
        }
    }
}

// The map editor copies that returned value into the neighbour and tests
// size() > 0 unsigned (jbe).
void type_random_map_generator::fillIslandInterior(TRmgZone* zone)
{
    std::vector<TRmgMapPosition> pending;
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    TRmgMapPosition position = zone->getLevelPosition();
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        for (int direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            TRmgMapPosition next;
            next = position + g_rmgDirections[direction];
            if (next.m_x < 0 || next.m_x >= m_map.m_mapWidth
                || next.m_y < 0 || next.m_y >= m_map.m_mapHeight)
                continue;
            TRmgMapItem* item = m_map.getMapItem(next);
            if (item->shouldPaintZoneTerrain() || item->m_zoneState.m_zone != zoneIndex)
                continue;
            item->m_tileData.m_paintZoneTerrain = 1;
            pending.push_back(next);
        }
    }
}

// Terrain painting replaces the zone center with the average coordinates of
// its assigned cells, retaining its level.
void type_random_map_generator::recenterZone(TRmgZone* zone)
{
    TRmgZoneBounds bounds = zone->m_bounds;
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    int count = 0;
    TRmgMapPosition position;
    position = zone->getLevelPosition();
    TRmgMapPosition total;
    total.m_z = position.m_z;
    TRmgMapPosition cell;
    cell.m_z = position.m_z;
    total.m_x = 0;
    total.m_y = 0;
    for (cell.m_y = bounds.m_minimumY; cell.m_y < bounds.m_maximumY; ++cell.m_y) {
        for (cell.m_x = bounds.m_minimumX; cell.m_x < bounds.m_maximumX; ++cell.m_x) {
            if (m_map.getMapItem(cell)->m_zoneState.m_zone == zoneIndex) {
                ++count;
                total.m_x += cell.m_x;
                total.m_y += cell.m_y;
            }
        }
    }
    if (count) {
        total.m_x /= count;
        total.m_y /= count;
        zone->setLevelPosition(total);
    }
}

// Island mode redraws an inset polygon toward the zone's center, with
// displacement clamped from one quarter to one half of each radius. The
// clamp goes through the by-value includes.h max/min wrappers: their
// argument copies give the selector code, which the long reference
// selectors lose. One displacement vector serves the first vertex and the
// loop, its fields stored x before the y load.
void type_random_map_generator::insetIslandZone(TRmgZone* zone)
{
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    TRmgMapPosition center = zone->getLevelPosition();
    int count = zone->getBoundaryCount();
    TRmgPoint point = zone->m_boundary[0];
    TRmgVector delta;
    delta.m_x = center.m_x - point.m_x;
    delta.m_y = center.m_y - point.m_y;
    int length = delta.length();
    if (length > 0) {
        int displacement = max(4, length / 4);
        displacement = min(displacement, length / 2);
        delta = delta * displacement / length;
        point = point + delta;
    }
    while (count--) {
        TRmgPoint previous = point;
        point = zone->m_boundary[count];
        delta.m_x = center.m_x - point.m_x;
        delta.m_y = center.m_y - point.m_y;
        length = delta.length();
        if (length > 0) {
            int displacement = max(4, length / 4);
            displacement = min(displacement, length / 2);
            delta = delta * displacement / length;
            point = point + delta;
        }
        drawIslandBoundary(point, previous, zoneIndex, center.m_z, zone->m_scaledSize / 2);
    }
    fillIslandInterior(zone);
}

int TRmgZone::getBoundaryCount() const
{
    return m_boundary.size();
}

// The zone coordinator passes its zone and a closed Voronoi edge ring. A vector
// of three-coordinate seeds then drives a scanline fill of cells whose signed
// zone byte is -1. Assign the initial position from the shared owned-result
// getter; direct copy-initialization changes the insertion/erasure expansion.
// Controls: the single-position erase(end() - 1) that pop_back wraps, back(),
// [size() - 1] and *(end() - 1) tops, size()/empty()/size() > 0 loop tests,
// accessors only in the scanline tail and seed lifetimes are flat or lower. The
// compiled scanline body agrees with an independent BFS on all 13,824 in-bounds
// seed/3x3 grid/level/water-mode cases, with address and undefined- behavior
// sanitizers. That oracle covers filling and flags, not seed clipping. The scan
// reads the cursor through the point accessors; every call matches. The
// clearance is narrowed one comparison per statement: the nested call gave the
// three by-value operand pairs different frame homes in the game and loaded y
// after the first result in the editor. The zone index is read through
// getTemplateZone(); a named slot pointer is equal.
void type_random_map_generator::fillZoneArea(TRmgZone* zone, TRmgHalfEdge* first)
{
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    std::vector<TRmgMapPosition> pending;
    TRmgMapPosition position;
    position = zone->getLevelPosition();
    TRmgMapPosition upper;
    TRmgMapPosition lower;
    if (position.m_x < 0 || position.m_x >= m_map.getWidth()
        || position.m_y < 0 || position.m_y >= m_map.getHeight()) {
        int bestClearance = 0;
        TRmgPoint best;
        TRmgHalfEdge* edge = first;
        best.m_x = RMG_NO_POSITION;
        do {
            edge = edge->m_next;
            TRmgPoint point = edge->m_twin->m_sitePosition;
            if (point.m_x >= 1 && point.m_x < m_map.getWidth() - 1
                && point.m_y >= 1 && point.m_y < m_map.getHeight() - 1) {
                int clearance = min(point.m_x, m_map.getWidth() - point.m_x - 1);
                clearance = min(clearance, point.m_y);
                clearance = min(clearance, m_map.getHeight() - point.m_y - 1);
                if (clearance > bestClearance) {
                    bestClearance = clearance;
                    best = point;
                }
            }
        } while (edge != first);
        if (best.m_x < 0)
            return;
        TRmgZoneBounds bounds;
        bounds.m_minimumY = 0;
        bounds.m_minimumX = 0;
        bounds.m_maximumY = m_map.getHeight();
        bounds.m_maximumX = m_map.getWidth();
        TRmgPoint clipped = clipRmgBoundaryPoint(
            TRmgPoint(position.m_x, position.m_y), best, bounds);
        position.m_x = clipped.m_x;
        position.m_y = clipped.m_y;
    }
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        bool upperSpan = false;
        bool lowerSpan = false;
        TRmgMapItem* item = getMapItem(position);
        while (position.getX() > 0 && (item - 1)->m_zoneState.m_zone == RMG_NO_ZONE) {
            --item;
            --position.m_x;
        }
        while (position.getX() < m_map.getWidth() && item->m_zoneState.m_zone == RMG_NO_ZONE) {
            item->m_zoneState.m_zone = zoneIndex;
            if (m_waterContent != RMG_WATER_ISLANDS || position.m_z == RMG_UNDERGROUND_LEVEL)
                item->m_tileData.m_paintZoneTerrain = 1;
            if (position.getY() > 0) {
                if ((item - m_map.getWidth())->m_zoneState.m_zone == RMG_NO_ZONE) {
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
            if (position.m_y < m_map.getHeight() - 1) {
                if ((item + m_map.getWidth())->m_zoneState.m_zone == RMG_NO_ZONE) {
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

// JoinExtraZones initializes the short distance columns to 32000, zeros each
// original zone's own column, and calls this relaxation after adding graph
// edges. Parallel vectors keep pending zones sorted by distance; popping
// from the back takes the smallest distance. The per-zone short table, not
// the queued priority, supplies the next relaxed distance. The sorted
// insertion is spelled here, not in a helper. The distance count and the
// popped zone's template slot go through TRmgZone's getZoneDistanceCount and
// getTemplateZone. The connection subscripts, the generator's zone subscript
// and the queue size are direct. The loop locals are declared at function
// scope: the editor then gives the pushed zero a home of its own below the
// connection index and its scaled offset, where block-scoped locals let it
// share the offset's slot. A named zero in the column loop also gave the
// editor's frame but took the same extra home in the game.
void type_random_map_generator::propagateZoneDistances(TRmgZone* zone)
{
    std::vector<TRmgZone*> pending;
    std::vector<int> costs;
    int distanceCount = zone->getZoneDistanceCount();
    int column;
    TRmgZone* current;
    TRmgTemplateZone* slot;
    int distance;
    unsigned int connection;
    TRmgZone* next;
    int last;
    int first;
    int middle;
    for (column = 0; column < distanceCount; ++column) {
        pending.push_back(zone);
        costs.push_back(0);
        while (pending.size() > 0) {
            current = pending.back();
            pending.pop_back();
            slot = current->getTemplateZone();
            costs.pop_back();
            distance = current->getZoneDistance(column) + 1;
            for (connection = 0; connection < slot->m_connections.size(); ++connection) {
                next = m_zones[slot->m_connections[connection].m_destination->m_zoneIndex];
                if (next->getZoneDistance(column) > distance) {
                    next->setZoneDistance(column, distance);
                    last = pending.size();
                    first = 0;
                    while (1) {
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
}

// The editor's 18-byte copy follows its resize<short> unpadded.

// BuildZoneBoundaries passes the count from before the radial sites were
// added and its live Voronoi diagram. Extra-to-extra edges become completed
// unguarded connections when their shared boundary intersects the map.
// Extra-to-original edges are admitted only if they do not shorten another
// original-zone distance, then the changed graph is propagated again.
void type_random_map_generator::joinExtraZones(int originalZones, TRmgVoronoi* diagram)
{
    TRmgZoneBounds bounds;
    int index;
    TRmgZone* zone;
    TRmgHalfEdge* first;
    int other;
    TRmgZone* destination;
    TRmgHalfEdge* edge;
    bool found;
    TRmgPoint clipped;
    TRmgTemplateZone* zoneSlot;
    int column;
    bounds.m_minimumX = 0;
    bounds.m_minimumY = 0;
    bounds.m_maximumY = m_map.m_mapHeight;
    bounds.m_maximumX = m_map.m_mapWidth;
    for (index = originalZones; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        first = diagram->locate(zone->getLevelPosition());
        for (other = index + 1; other < m_zones.size(); ++other) {
            destination = m_zones[other];
            TRmgZoneConnection connection;
            if (destination->getLevelPosition().m_z != zone->getLevelPosition().m_z)
                continue;
            edge = first;
            found = false;
            while (true) {
                edge = edge->m_next;
                if (edge->m_twin->m_zone == destination) {
                    found = true;
                    break;
                }
                if (edge == first)
                    break;
            }
            if (!found)
                continue;
            clipped = clipRmgBoundaryPoint(edge->m_vertex, edge->m_previous->m_vertex, bounds);
            if (clipped.getX() >= 0) {
             if (clipped.getX() < bounds.m_maximumX) {
              if (clipped.getY() >= 0) {
               if (clipped.getY() < bounds.m_maximumY) {
                connection.m_destination = destination->getTemplateZone();
                connection.m_connected = true;
                connection.m_value = 0;
                connection.m_placeBorderObjects = 0;
                connection.m_unguarded = true;
                zone->getTemplateZone()->m_connections.push_back(connection);
                zoneSlot = zone->getTemplateZone();
                connection.m_destination = zoneSlot;
                destination->getTemplateZone()->m_connections.push_back(connection);
               }
              }
             }
            }
        }
    }
    for (index = 0; index < m_zones.size(); ++index)
        m_zones[index]->initializeDistances(originalZones);
    for (index = 0; index < originalZones; ++index)
        propagateZoneDistances(m_zones[index]);

    for (index = originalZones; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        first = diagram->locate(zone->getLevelPosition());
        for (other = 0; other < originalZones; ++other) {
            destination = m_zones[other];
            if (destination->getLevelPosition().m_z != zone->getLevelPosition().m_z)
                continue;
            edge = first;
            found = false;
            while (true) {
                edge = edge->m_next;
                if (edge->m_twin->m_zone == destination) {
                    found = true;
                    break;
                }
                if (edge == first)
                    break;
            }
            if (!found)
                continue;
            column = 0;
            for (; column < originalZones; ++column) {
                if (column != other) {
                    if (destination->getZoneDistance(column) > zone->getZoneDistance(column) + 1)
                        break;
                }
            }
            if (column < originalZones)
                continue;
            TRmgZoneConnection connection;
            connection.m_destination = destination->getTemplateZone();
            connection.m_connected = false;
            connection.m_value = 0;
            connection.m_placeBorderObjects = 0;
            connection.m_unguarded = true;
            zone->getTemplateZone()->m_connections.push_back(connection);
            zoneSlot = zone->getTemplateZone();
            connection.m_destination = zoneSlot;
            destination->getTemplateZone()->m_connections.push_back(connection);
            propagateZoneDistances(destination);
        }
    }
}

// The map-generation driver calls this once per level with its selected
// template. Sites for existing zones seed a subdivision; radial sites add
// water zones on the surface and unowned boundaries underground.
void type_random_map_generator::buildZoneBoundaries(
    TRmgTemplate* mapTemplate, int level)
{
    TRmgVoronoi diagram;
    for (int zone = 0; zone < m_zones.size(); ++zone) {
        if (m_zones[zone]->getLevelPosition().m_z == level)
            diagram.addSite(m_zones[zone]->getLevelPosition(), m_zones[zone]);
    }
    int originalZones = m_zones.size();
    if (level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_NONE) {
        TRmgTemplateZone testSlot;
        testSlot.m_zoneIndex = RMG_NO_ZONE;
        testSlot.m_kind = RMG_TEMPLATE_JUNCTION;
        testSlot.m_size = 0;
        TRmgZone testZone(&testSlot);
        TRmgZone* addedZone = NULL;
        for (zone = 0; zone < originalZones; ++zone) {
            TRmgZone* current = m_zones[zone];
            if (current->getLevelPosition().m_z != level)
                continue;
            int radius = current->m_scaledSize;
            testSlot.m_size = radius;
            TRmgMapPosition position = current->getLevelPosition();
            for (int direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; direction += 4) {
                TRmgMapPosition horizontalCenter;
                horizontalCenter = current->getLevelPosition();
                double dx = radius * g_rmgDirectionCosines[direction];
                position.m_x = static_cast<int>(horizontalCenter.m_x + dx * 2);
                TRmgMapPosition verticalCenter;
                verticalCenter = current->getLevelPosition();
                double dy = radius * g_rmgDirectionSines[direction];
                position.m_y = static_cast<int>(verticalCenter.m_y + dy * 2);
                if (position.m_x < 0 && position.m_x < dx)
                    continue;
                if (position.m_x >= m_map.m_mapWidth) {
                    int maximumWidth = m_map.m_mapWidth;
                    if (position.m_x >= maximumWidth + dx)
                        continue;
                }
                if (position.m_y < 0 && position.m_y < dy)
                    continue;
                if (position.m_y >= m_map.m_mapHeight) {
                    int maximumHeight = m_map.m_mapHeight;
                    if (position.m_y >= maximumHeight + dy)
                        continue;
                }
                testZone.setLevelPosition(position);
                if (!canPlaceZone(&testZone))
                    continue;
                if (position.m_z == RMG_SURFACE_LEVEL) {
                    // Recycled heap contents therefore affect RNG consumption; the
                    // execution oracle supplies allocation contents explicitly.
                    TRmgTemplateZone* slot = new TRmgTemplateZone;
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
                    addedZone = new TRmgZone(slot);
                    addedZone->m_terrain = eTerrainWater;
                    addedZone->setLevelPosition(position);
                    mapTemplate->m_zones.push_back(slot);
                    m_zones.push_back(addedZone);
                }
                diagram.addSite(TRmgPoint(position.m_x, position.m_y), addedZone);
            }
        }
    }
    diagram.buildVertices();
    for (zone = 0; zone < m_zones.size(); ++zone) {
        TRmgZone* current = m_zones[zone];
        if (current->getLevelPosition().m_z == level) {
            TRmgHalfEdge* first = diagram.locate(current->getLevelPosition());
            traceZoneBoundary(first,
                zone < originalZones && (m_waterContent != RMG_WATER_ISLANDS || level == RMG_UNDERGROUND_LEVEL));
        }
    }
    for (zone = 0; zone < m_zones.size(); ++zone) {
        TRmgZone* current = m_zones[zone];
        if (current->getLevelPosition().m_z == level)
            fillZoneArea(current, diagram.locate(current->getLevelPosition()));
    }
    joinExtraZones(originalZones, &diagram);
}

void type_random_map_generator::paintZoneTerrain()
{
    calculateZoneBounds();
    for (int zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        TRmgZone* zone = m_zones[zoneIndex];
        recenterZone(zone);
        if (m_waterContent == RMG_WATER_ISLANDS && zone->getLevelPosition().m_z == RMG_SURFACE_LEVEL)
            insetIslandZone(zone);
    }
    if (m_map.getNumberLevels() > 1) {
        type_random_map levelMap(m_map.getMapItem(0, 0, RMG_UNDERGROUND_LEVEL),
            m_map.getWidth(), m_map.getHeight());
        TTerrainPlacementOp brush(&levelMap, eTerrainRock, RMG_BRUSH_STRENGTH);
        brush.paintRectangle(0, 0, m_map.getWidth(), m_map.getHeight());
        if (m_progress)
            m_progress->advance(12500);
    }
    {
        TTerrainPlacementOp brush(&m_map, eTerrainWater, RMG_BRUSH_STRENGTH);
        brush.paintRectangle(0, 0, m_map.getWidth(), m_map.getHeight());
    }
    int progressSteps = 15800 / m_zones.size();
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        TRmgZone* zone = m_zones[zoneIndex];
        TRmgZoneBounds bounds = zone->getBounds();
        TRmgMapPosition position;
        position.m_z = zone->getLevelPosition().m_z;
        if (zone->getTerrain() == eTerrainWater)
            continue;
        type_random_map levelMap(m_map.getMapItem(0, 0, position.m_z),
            m_map.getWidth(), m_map.getHeight());
        TTerrainPlacementOp brush(&levelMap, zone->getTerrain(), RMG_BRUSH_STRENGTH);
        for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
            for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                TRmgMapItem* item = m_map.getMapItem(position);
                if (item->m_zoneState.m_zone == zoneIndex && item->shouldPaintZoneTerrain())
                    brush.paintRectangle(position.m_x, position.m_y, 1, 1);
            }
        }
        if (m_progress)
            m_progress->advance(progressSteps);
    }
}

void subdivideRmgNoiseRegion(std::vector<TRmgNoiseRegion>& pending,
    TRmgNoiseRegion region,
    TRmgNoiseMidpoints midpoints,
    int centerValue)
{
    int middle[2] = { (region.m_bounds.m_minimumY + region.m_bounds.m_maximumY) / 2, (region.m_bounds.m_minimumX + region.m_bounds.m_maximumX) / 2 };
    TRmgNoiseRegion part = region;
    part.m_bounds.m_minimumX = middle[1];
    part.m_bounds.m_minimumY = middle[0];
    part.m_corners[RMG_NOISE_MIN_X_MIN_Y] = centerValue;
    part.m_corners[RMG_NOISE_MIN_X_MAX_Y] = midpoints.m_maxYValue;
    part.m_corners[RMG_NOISE_MAX_X_MIN_Y] = midpoints.m_maxXValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);

    part = region;
    part.m_bounds.m_minimumX = middle[1];
    part.m_bounds.m_maximumY = middle[0];
    part.m_corners[RMG_NOISE_MIN_X_MIN_Y] = midpoints.m_minYValue;
    part.m_corners[RMG_NOISE_MIN_X_MAX_Y] = centerValue;
    part.m_corners[RMG_NOISE_MAX_X_MAX_Y] = midpoints.m_maxXValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);

    part = region;
    part.m_bounds.m_maximumX = middle[1];
    part.m_bounds.m_minimumY = middle[0];
    part.m_corners[RMG_NOISE_MIN_X_MIN_Y] = midpoints.m_minXValue;
    part.m_corners[RMG_NOISE_MAX_X_MIN_Y] = centerValue;
    part.m_corners[RMG_NOISE_MAX_X_MAX_Y] = midpoints.m_maxYValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);

    part = region;
    part.m_bounds.m_maximumX = middle[1];
    part.m_bounds.m_maximumY = middle[0];
    part.m_corners[RMG_NOISE_MIN_X_MAX_Y] = midpoints.m_minXValue;
    part.m_corners[RMG_NOISE_MAX_X_MIN_Y] = midpoints.m_minYValue;
    part.m_corners[RMG_NOISE_MAX_X_MAX_Y] = centerValue;
    if (part.m_bounds.m_minimumX != part.m_bounds.m_maximumX
        && part.m_bounds.m_minimumY != part.m_bounds.m_maximumY)
        pending.push_back(part);
}

// The nine-dword copy stride identifies the specialization independently of
// all other 36-byte structures. No source-only emission anchor is required.

TRmgZoneConnection* TRmgTemplateZone::findConnection(int destinationZone)
{
    for (unsigned int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

void generateRmgIslandMask(unsigned char* mask, int width, int height)
{
    std::vector<TRmgNoiseRegion> patches;
    TRmgNoiseRegion patch = {
        { 0, 0, height, width }, { 0, 0, 0, 0 }, (height + width) / 4 + 1
    };
    TRmgNoiseMidpoints edges;
    edges.m_minYValue = 0;
    edges.m_maxYValue = 0;
    edges.m_minXValue = 0;
    edges.m_maxXValue = 0;
    subdivideRmgNoiseRegion(patches, patch, edges, patch.m_variation / 2);
    while (patches.size() > 0) {
        patch = patches.back();
        patches.pop_back();
        if (patch.m_bounds.m_maximumY == patch.m_bounds.m_minimumY + 1
            && patch.m_bounds.m_maximumX == patch.m_bounds.m_minimumX + 1) {
            if (patch.m_bounds.m_minimumX < 0 || patch.m_bounds.m_minimumX >= height
                || patch.m_bounds.m_minimumY < 0 || patch.m_bounds.m_minimumY >= width)
                continue;
            patch.m_corners[RMG_NOISE_MIN_X_MIN_Y] = min(max(patch.m_corners[RMG_NOISE_MIN_X_MIN_Y], 0), 255);
            mask[patch.m_bounds.m_minimumX * width + patch.m_bounds.m_minimumY] = patch.m_corners[RMG_NOISE_MIN_X_MIN_Y];
            continue;
        }
        if (patch.m_bounds.m_maximumX < 0 || patch.m_bounds.m_maximumY < 0
            || patch.m_bounds.m_minimumX >= height || patch.m_bounds.m_minimumY >= width)
            continue;
        edges.m_minXValue = (patch.m_corners[RMG_NOISE_MIN_X_MAX_Y] + patch.m_corners[RMG_NOISE_MIN_X_MIN_Y]) / 2;
        edges.m_minYValue = (patch.m_corners[RMG_NOISE_MAX_X_MIN_Y] + patch.m_corners[RMG_NOISE_MIN_X_MIN_Y]) / 2;
        edges.m_maxXValue = (patch.m_corners[RMG_NOISE_MAX_X_MAX_Y] + patch.m_corners[RMG_NOISE_MAX_X_MIN_Y]) / 2;
        edges.m_maxYValue = (patch.m_corners[RMG_NOISE_MAX_X_MAX_Y] + patch.m_corners[RMG_NOISE_MIN_X_MAX_Y]) / 2;
        int center = (patch.m_corners[RMG_NOISE_MAX_X_MAX_Y] + patch.m_corners[RMG_NOISE_MAX_X_MIN_Y]
            + patch.m_corners[RMG_NOISE_MIN_X_MAX_Y] + patch.m_corners[RMG_NOISE_MIN_X_MIN_Y]) / 4;
        int range = patch.m_variation;
        if (range > 1) {
            edges.m_minXValue += rand() % range - range / 2;
            edges.m_minYValue += rand() % range - range / 2;
            edges.m_maxXValue += rand() % range - range / 2;
            edges.m_maxYValue += rand() % range - range / 2;
            center += rand() % range - range / 2;
        }
        patch.m_variation = (range - 1) / 2 + 1;
        subdivideRmgNoiseRegion(patches, patch, edges, center);
    }
}

void type_random_map_generator::createWaterZoneIsland(const TRmgZoneBounds& bounds, int level)
{
    int width = bounds.m_maximumX - bounds.m_minimumX;
    int height = bounds.m_maximumY - bounds.m_minimumY;
    unsigned char* mask = new unsigned char[width * height];
    TRmgMapPosition point;
    {
        int terrain = rand() % 6;
        type_random_map map(m_map.getMapItem(0, 0, level),
            m_map.m_mapWidth, m_map.m_mapHeight);
        TTerrainPlacementOp brush(&map, terrain, RMG_BRUSH_STRENGTH);
        generateRmgIslandMask(mask, width, height);
        point.m_z = level;
        for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
            for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
                if (mask[(point.m_y - bounds.m_minimumY) * width + point.m_x - bounds.m_minimumX] > 0)
                    brush.paintRectangle(point.m_x, point.m_y, 1, 1);
            }
        }
    }
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            TRmgMapItem* item = m_map.getMapItem(point);
            if (item->getLandType() != eTerrainWater)
                item->setObstacleFill(1);
        }
    }
    delete[] mask;
    if (m_progress)
        m_progress->advance(1000);
}

void type_random_map_generator::floodWaterZoneDistances(TRmgMapPosition position, int zoneIndex)
{
    std::vector<TRmgMapPosition> positions;
    std::vector<int> costs;
    positions.push_back(position);
    costs.push_back(0);
    TRmgMapItem* seed = m_map.getMapItem(position);
    seed->setZonePath(0, 0, 0);
    while (positions.size() > 0) {
        position = positions.back();
        costs.pop_back();
        positions.pop_back();
        unsigned currentCost = m_map.getMapItem(position)->m_movement.m_zonePathCost;
        for (int direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            TRmgMapPosition next = position + g_rmgDirections[direction];
            if (next.getX() < 0 || next.getX() >= m_map.getWidth()
                || next.getY() < 0 || next.getY() >= m_map.getHeight())
                continue;
            TRmgMapItem* item = m_map.getMapItem(next);
            if (item->m_zoneState.m_zone != zoneIndex)
                continue;
            unsigned nextCost;
            if (direction & 1)
                nextCost = currentCost + 3;
            else
                nextCost = currentCost + 2;
            if (nextCost >= item->m_movement.m_zonePathCost)
                continue;
            item->setZonePath(nextCost, direction, 0);
            insertRmgWorkItem(positions, costs, next, nextCost);
        }
    }
}

// Repeatedly seed islands in water areas at least 20 distance units from the
// current coast.
void type_random_map_generator::populateWaterZoneIslands(TRmgZone* zone)
{
    if (zone->m_terrain != eTerrainWater)
        return;
    TRmgZoneBounds bounds = zone->m_bounds;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    TRmgMapPosition position;
    TRmgMapItem* item;
    position.m_z = zone->getLevelPosition().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.getMapItem(position);
            item->setZonePath(RMG_UNREACHED_COST, 0, 0);
        }
    }
    TRmgZoneBounds surrounding;
    surrounding.m_minimumX = max(bounds.m_minimumX - 1, 0);
    surrounding.m_minimumY = max(bounds.m_minimumY - 1, 0);
    surrounding.m_maximumX = min(bounds.m_maximumX + 1, m_map.getWidth());
    surrounding.m_maximumY = min(bounds.m_maximumY + 1, m_map.getHeight());
    for (position.m_y = surrounding.m_minimumY; position.m_y < surrounding.m_maximumY; ++position.m_y) {
        for (position.m_x = surrounding.m_minimumX; position.m_x < surrounding.m_maximumX; ++position.m_x) {
            item = getMapItem(position);
            if (item->m_zoneState.m_zone != zoneIndex)
                floodWaterZoneDistances(position, zoneIndex);
        }
    }
    bounds.m_minimumX = max(bounds.m_minimumX, 3);
    bounds.m_minimumY = max(bounds.m_minimumY, 3);
    bounds.m_maximumX = min(bounds.m_maximumX, m_map.getWidth() - 4);
    bounds.m_maximumY = min(bounds.m_maximumY, m_map.getHeight() - 4);
    while (1) {
        std::vector<TRmgMapPosition> candidates;
        for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
            for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                item = m_map.getMapItem(position);
                if (item->m_movement.m_zonePathCost >= RMG_ISLAND_CLEARANCE)
                    candidates.push_back(position);
            }
        }
        if (!candidates.size())
            break;
        position = candidates[rand() % candidates.size()];
        item = m_map.getMapItem(position);
        int range = item->m_movement.m_zonePathCost / 3 - 5;
        int radius = rand() % range + RMG_ISLAND_MINIMUM_RADIUS;
        if (radius > RMG_ISLAND_MAXIMUM_RADIUS)
            radius = RMG_ISLAND_MAXIMUM_RADIUS;
        TRmgZoneBounds island;
        island.m_minimumX = max(position.m_x - radius, 0);
        island.m_minimumY = max(position.m_y - radius, 0);
        island.m_maximumX = min(position.m_x + radius, m_map.getWidth());
        island.m_maximumY = min(position.m_y + radius, m_map.getHeight());
        createWaterZoneIsland(island, position.m_z);
        floodWaterZoneDistances(position, zoneIndex);
    }
}

// Connection presence, level and guard policy decide whether to separate it.
void type_random_map_generator::markZoneBoundaryObstacles()
{
    TRmgMapItem* current = m_map.m_mapItems;
    TRmgMapPosition position;
    TRmgMapPosition nearby;
    TRmgMapItem* item;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++current) {
                int zoneIndex = current->m_zoneState.m_zone;
                if (zoneIndex < 0 || current->getLandType() == eTerrainWater)
                    continue;
                TRmgZoneBounds bounds;
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.getHeight());
                bounds.m_maximumX = min(position.m_x + 2, m_map.getWidth());
                TRmgZone* zone = m_zones[zoneIndex];
                bool found = false;
                int radius = 1;
                nearby.m_z = position.m_z;
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        int otherZone = item->m_zoneState.m_zone;
                        if (otherZone < 0) {
                            if (item->getLandType() == eTerrainWater)
                                found = true;
                        } else if (otherZone != zoneIndex) {
                            TRmgZoneConnection* connection = zone->getTemplateZone()->findConnection(otherZone);
                            if (!connection || position.m_z == RMG_UNDERGROUND_LEVEL)
                                found = true;
                            if (connection && !connection->m_unguarded)
                                found = true;
                            if (item->getLandType() != eTerrainWater)
                                radius = 1;
                        }
                    }
                }
                if (!found)
                    continue;
                current->setObstacleFill(1);
                bounds.m_minimumY = max(position.m_y - radius + 1, 0);
                bounds.m_minimumX = max(position.m_x - radius + 1, 0);
                bounds.m_maximumY = min(position.m_y + radius, m_map.getHeight());
                bounds.m_maximumX = min(position.m_x + radius, m_map.getWidth());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (item->getLandType() != eTerrainWater
                            && static_cast<int>(item->m_objects.size()) <= 0)
                            item->setObstacleFill(1);
                    }
                }
                bounds.m_minimumY = max(position.m_y - radius, 0);
                bounds.m_minimumX = max(position.m_x - radius, 0);
                bounds.m_maximumY = min(position.m_y + radius + 1, m_map.getHeight());
                bounds.m_maximumX = min(position.m_x + radius + 1, m_map.getWidth());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (static_cast<int>(item->m_objects.size()) <= 0)
                            item->setPathClearance(0);
                    }
                }
            }
        }
    }
    if (m_progress)
        m_progress->advance(1600);
}

// That caller uses a distinct integer/POD vector for subtypes. The first scan's
// last test is isPassable(). The three rectangles read the extents through
// getHeight()/getWidth(). Each scan looks its cell up through the generator's
// by-value forwarder. One cell pointer serves the three scans, as in
// markRiverCoastTarget and populateWaterZoneIslands. It was recorded as C2's
// phase flag; the shared pointer reaches the same bytes without it. With a
// pointer per scan, reading the third rectangle's position through getX()/getY()
// (either Y read alone) also gave them; with the shared pointer those reads
// lower the editor. Flat or lower before that: each setter written out (both
// scans), the three-coordinate lookup, the level read from the outer position, a
// repeated lookup, size() == 0, a reference item, resize(0) and clear() outside
// the test.
void type_random_map_generator::repairWaterZoneBorders()
{
    TRmgMapItem* current = m_map.m_mapItems;
    TTerrainType terrain;
    TRmgMapPosition position;
    TRmgMapPosition nearby;
    TRmgMapItem* item;
    std::vector<TRmgMapPosition> positions;
    std::vector<TTerrainType> terrains;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++current) {
                int zoneIndex = current->m_zoneState.m_zone;
                if (zoneIndex < 0 || current->getLandType() != eTerrainWater)
                    continue;
                int destinationZone = current->m_zoneState.m_connectionZone;
                if (destinationZone < 0)
                    continue;

                bool found = false;
                TRmgZoneBounds bounds;
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.getHeight());
                bounds.m_maximumX = min(position.m_x + 2, m_map.getWidth());
                nearby.m_z = position.m_z;
                TRmgZone* zone = m_zones[zoneIndex];
                for (nearby.m_y = bounds.m_minimumY;
                     nearby.m_y < bounds.m_maximumY && !found; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX;
                         nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (item->getLandType() != eTerrainWater
                            && item->getLandType() != eTerrainRock
                            && !item->hasObstacleFill()
                            && item->isPassable()) {
                            terrain = (TTerrainType)item->getLandType();
                            found = true;
                            break;
                        }
                    }
                }
                if (!found || zone->m_templateZone->findConnection(destinationZone))
                    continue;

                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.getHeight());
                bounds.m_maximumX = min(position.m_x + 2, m_map.getWidth());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        item->setObstacleFill(1);
                        if (item->getLandType() == eTerrainWater) {
                            positions.push_back(nearby);
                            terrains.push_back(terrain);
                        }
                    }
                }

                bounds.m_minimumY = max(position.m_y - 2, 0);
                bounds.m_minimumX = max(position.m_x - 2, 0);
                bounds.m_maximumY = min(position.m_y + 3, m_map.getHeight());
                bounds.m_maximumX = min(position.m_x + 3, m_map.getWidth());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (static_cast<int>(item->m_objects.size()) <= 0)
                            item->setPathClearance(0);
                    }
                }
            }
            if (m_progress)
                m_progress->advance(20);
        }
        if (positions.size() > 0) {
            TTerrainType lastTerrain = terrains[0];
            type_random_map levelMap(m_map.getMapItem(0, 0, position.m_z),
                m_map.m_mapWidth, m_map.m_mapHeight);
            TTerrainPlacementOp brush(&levelMap, lastTerrain, RMG_BRUSH_STRENGTH);
            for (unsigned int i = 0; i < positions.size(); ++i) {
                terrain = terrains[i];
                if (terrain != lastTerrain) {
                    brush.changeTerrain(terrain, RMG_BRUSH_STRENGTH);
                    lastTerrain = terrain;
                }
                position = positions[i];
                brush.paintRectangle(position.m_x, position.m_y, 1, 1);
            }
            positions.clear();
            terrains.clear();
        }
    }
}

void TRmgZone::incrementObjectCount(TAdventureObjectType objectType)
{
    ++m_objectCountByType[objectType];
}

void type_random_map_generator::addObject(type_object* object, TRmgMapPosition position)
{
    t_abstract_random_generator::addObject(object, position);
    TObjectType* prototype = object->m_properties->m_prototype;
    TAdventureObjectType objectType = prototype->getType();
    ++m_objectCountByType[objectType];
    int nextCost;
    if (prototype->hasTrigger()) {
        TTilePoint trigger = prototype->getTriggerLoc();
        std::vector<TRmgMapPosition> positions;
        std::vector<int> costs;
        TRmgMapPosition currentPosition;
        currentPosition.m_x = position.m_x - trigger.m_x;
        currentPosition.m_y = position.m_y - trigger.m_y;
        currentPosition.m_z = position.m_z;
        TRmgMapItem* seed = m_map.getMapItem(currentPosition);
        int zoneIndex = seed->m_zoneState.m_zone;
        if (zoneIndex >= 0)
            m_zones[zoneIndex]->incrementObjectCount(objectType);
        seed->m_zoneState.m_objectDistance = 0;
        positions.push_back(currentPosition);
        costs.push_back(0);
        while (positions.size() > 0) {
            currentPosition = positions.back();
            positions.pop_back();
            costs.pop_back();
            int cost = m_map.getMapItem(currentPosition)->m_zoneState.m_objectDistance;
            for (int direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
                nextCost = cost + 2;
                if (direction & 1)
                    ++nextCost;
                TRmgMapPosition nextPosition = currentPosition + g_rmgDirections[direction];
                if (nextPosition.getX() < 0 || nextPosition.getX() >= m_map.getWidth()
                    || nextPosition.getY() < 0 || nextPosition.getY() >= m_map.getHeight())
                    continue;
                TRmgMapItem* next = m_map.getMapItem(nextPosition);
                if (nextCost >= next->m_zoneState.m_objectDistance)
                    continue;
                next->m_zoneState.m_objectDistance = nextCost;
                int last = positions.size();
                int first = 0;
                int middle;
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
}

void type_random_map_generator::buildZoneConnectionPaths()
{
    int count = m_map.m_numberLevels * m_map.m_mapHeight * m_map.m_mapWidth;
    TRmgMapItem* item = m_map.m_mapItems;
    while (count--) {
        item->setZonePath(RMG_UNREACHED_COST, 0, RMG_NO_ZONE);
        TRmgMapPosition previous;
        previous.m_x = RMG_NO_POSITION;
        previous.m_y = RMG_NO_POSITION;
        previous.m_z = RMG_NO_POSITION;
        item->resetMovement(previous);
        ++item;
    }
    for (unsigned int zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        TRmgZone* zone = m_zones[zoneIndex];
        TRmgZoneBounds bounds = zone->m_bounds;
        TRmgMapPosition position = zone->m_levelPosition;
        TRmgMapPosition seed;
        TRmgMapPosition pathPosition;
        bool found = false;
        pathPosition.m_z = position.m_z;
        for (pathPosition.m_y = bounds.m_minimumY;
             pathPosition.m_y < bounds.m_maximumY && !found; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                TRmgMapItem* current = m_map.getMapItem(pathPosition);
                if (current->m_zoneState.m_zone == zoneIndex
                    && (current->getLandType() != eTerrainWater || zone->m_terrain == eTerrainWater)
                    && static_cast<int>(current->m_objects.size()) <= 0) {
                    seed = pathPosition;
                    if (current->hasPathClearance() && current->isPassable()) {
                        found = true;
                        break;
                    }
                }
            }
        }
        if (!found) {
            TRmgMapItem* current = m_map.getMapItem(seed);
            current->setPathClearance(1);
        }
        m_map.floodConnectionCosts(seed, zone->m_terrain == eTerrainWater);
        pathPosition = zone->m_levelPosition;
        for (pathPosition.m_y = bounds.m_minimumY; pathPosition.m_y < bounds.m_maximumY; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                TRmgMapItem* current = m_map.getMapItem(pathPosition);
                if (current->m_zoneState.m_zone == zoneIndex
                    && current->hasPathClearance() && current->isPassable() && current->m_movement.m_cost
                    && current->getLandType() != eTerrainWater) {
                    openConnectionPath(pathPosition, RMG_WIDE_CONNECTION_PATH);
                    m_map.floodConnectionCosts(pathPosition, zone->m_terrain == eTerrainWater);
                }
            }
        }
    }
}

// Complete's ground connection follows predecessor cells with positive movement cost,
// stopping at the zero-cost seed. It does not change costs: it clears border
// obstacles and marks the route traversable. Decoration cells select a BORDER_GUARD
// by key colour and place the ordinary object. After virtual addObject it rechecks
// present. The non-narrow path clears only the obstacle-fill flag in the clipped
// same-zone 3x3 neighbourhood; it must not mark all of those neighbours as route
// cells. The sites are the cell's getZone(), isConnectionPresent() and
// getGuardColor() and the position accessors of the two maximum bounds. Measured
// (game / editor), with A the accessor sites ahead of the object constructor and B
// those behind it. One cell pointer for the scan, function-scope
// bounds/nearby/previous, other bound orders and the level store ahead of the bounds
// are flat or lower. The setters testing isConnectionPresent() lower six functions.
void type_random_map_generator::openConnectionPath(
    TRmgMapPosition position, unsigned char narrow)
{
    TRmgMapItem* item = getMapItem(position);
    int zone = item->getZone();
    if (item->m_movement.m_cost >= RMG_REACHED_COST_LIMIT)
        return;
    while (item->m_movement.m_cost > 0) {
        if (item->isConnectionPresent()) {
            TRmgObjectPropertiesRef* properties = selectObjectPrototype(
                eTerrainDirt, BORDER_GUARD, item->getGuardColor());
            type_object* object = new type_object(properties);
            item->m_connection.m_present = 0;
            item->m_connection.m_guardColor = 0;
            item->setPathClearance(1);
            addObject(object, position);
        }
        item->setPathClearance(1);
        TRmgMapPosition previous = item->m_previousTile;
        if (!narrow) {
            TRmgZoneBounds bounds;
            bounds.m_minimumX = max(position.m_x - 1, 0);
            bounds.m_minimumY = max(position.m_y - 1, 0);
            bounds.m_maximumX = min(position.getX() + 2, m_map.getWidth());
            bounds.m_maximumY = min(position.getY() + 2, m_map.getHeight());
            TRmgMapPosition nearby;
            nearby.m_z = position.m_z;
            for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                    TRmgMapItem* cell = m_map.getMapItem(nearby);
                    if (cell->m_zoneState.m_zone == zone)
                        cell->setObstacleFill(0);
                }
            }
        }
        position = previous;
        item = getMapItem(previous);
    }
}

// Zone restrictions select a creature, the requested value determines its
// count, and the result is a newly allocated guarded object. The two variation
// draws are ordered; the first remainder is reduced by the second. The RoE
// exclusion ends at 117; the next predecrement begins eligibility at 116
// without clearing slot 117. A separate limit leaves setup moves reordered.
// Constructor value/reference combinations are neutral. Flat there:
// AI_value-first product, signed fill index, no fill-loop properties local,
// while-form predecrement loops; eligibleCount after creature costs the game
// 0.6% and aiValue before properties costs the editor 2.8%.
type_object* type_random_map_generator::createGuard(int value, TRmgZone* zone)
{
    unsigned char allowed[10];
    if (zone->m_templateZone->m_guardsMatchZone && zone->m_alignment != eTownNeutral) {
        memset(allowed, 0, sizeof(allowed));
        allowed[zone->m_alignment + 1] = 1;
    } else {
        memcpy(allowed, zone->m_templateZone->m_allowedMonsters, sizeof(allowed));
    }
    int prototypeIndices[kNumCreatureTypes];
    memset(prototypeIndices, RMG_NO_GUARD_PROTOTYPE, sizeof(prototypeIndices));
    for (unsigned int index = 0; index < m_objectPrototypes[MONSTER].size(); ++index) {
        TRmgObjectPropertiesRef* properties = m_objectPrototypes[MONSTER][index];
        prototypeIndices[properties->m_prototype->getExtra()] = index;
    }
    int eligibleCount = 0;
    int creature = kNumCreatureTypes;
    if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE) {
        while (--creature >= kNumRoECreatureTypes)
            prototypeIndices[creature] = RMG_NO_GUARD_PROTOTYPE;
    }
    for (--creature; creature >= 0; --creature) {
        const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
        if ((traits.wanderingHigh + traits.wanderingLow) / 2 * traits.AI_value <= value
            && value <= traits.AI_value * RMG_GUARD_MAXIMUM_COUNT
            && traits.level >= 0 && allowed[traits.townType + 1]) {
            ++eligibleCount;
        } else {
            prototypeIndices[creature] = RMG_NO_GUARD_PROTOTYPE;
        }
    }
    if (!eligibleCount)
        return NULL;
    int chosen = rand() % eligibleCount;
    for (creature = kNumCreatureTypes - 1; creature >= 0; --creature) {
        if (prototypeIndices[creature] >= 0 && --chosen < 0)
            break;
    }
    // Retail bug: if the counts disagree, creature can reach -1.
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[MONSTER][prototypeIndices[creature]];
    int aiValue = akCreatureTypeTraits[creature].AI_value;
    int count = (value + aiValue / 2) / aiValue;
    int variation = count / 4 + 1;
    if (variation > 1) {
        count = count + (rand() % variation - rand() % variation);
    }
    return new type_monster(properties, count, RMG_GUARD_DISPOSITION, m_nextObjectId++);
}

int type_random_map_generator::placeBorderGuard(
    TRmgMapPosition position, int count, TRmgZone* zone)
{
    int color = m_nextKeyTentColor;
    int index = 0;
    for (; index < m_objectPrototypes[BORDER_TENT].size(); ++index) {
        if (m_objectPrototypes[BORDER_TENT][index]->m_prototype->getExtra() == color)
            break;
    }
    if (index == m_objectPrototypes[BORDER_TENT].size())
        return RMG_BORDER_GUARD_NOT_PLACED;
    TRmgObjectPropertiesRef* tentProperties = m_objectPrototypes[BORDER_TENT][index];

    index = 0;
    for (; index < m_objectPrototypes[BORDER_GUARD].size(); ++index) {
        if (m_objectPrototypes[BORDER_GUARD][index]->m_prototype->getExtra() == color)
            break;
    }
    // Retail quirk: a missing guard prototype returns 0, which is also a
    // colour, so the callers take it for a placed guard.
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return 0;
    TRmgObjectPropertiesRef* guardProperties = m_objectPrototypes[BORDER_GUARD][index];
    type_object* tent = new type_object(tentProperties);
    if (!placeObjectInZone(tent, zone)) {
        delete tent;
        return RMG_BORDER_GUARD_NOT_PLACED;
    }

    for (index = 0; index < count; ++index) {
        type_object* guard = new type_object(guardProperties);
        TRmgMapItem* item = m_map.getMapItem(position);
        item->m_connection.m_present = 0;
        item->m_connection.m_guardColor = 0;
        item->setPathClearance(1);
        addObject(guard, position);
        ++position.m_x;
    }

    m_disabledKeyTents[color] = 1;
    m_nextKeyTentColor = 0;
    while (m_nextKeyTentColor < m_disabledKeyTents.size()
           && m_disabledKeyTents[m_nextKeyTentColor])
        ++m_nextKeyTentColor;
    return color;
}

void type_random_map_generator::markBorderObjectArea(
    TRmgMapPosition position, int color)
{
    TRmgZoneBounds bounds;
    bounds.m_minimumX = max(position.m_x - 1, 0);
    bounds.m_maximumX = min(position.m_x + 2, m_map.getWidth());
    bounds.m_minimumY = max(position.m_y - 1, 0);
    bounds.m_maximumY = min(position.m_y + 2, m_map.getHeight());
    TRmgMapPosition cell;
    cell.m_z = position.m_z;
    for (cell.m_y = bounds.m_minimumY; cell.m_y < bounds.m_maximumY; ++cell.m_y) {
        for (cell.m_x = bounds.m_minimumX; cell.m_x < bounds.m_maximumX; ++cell.m_x) {
            TRmgMapItem* item = m_map.getMapItem(cell);
            if (item->m_objects.size() == 0) {
                item->setObstacleFill(1);
                item->m_connection.m_guardColor = color;
                item->m_connection.m_present = 1;
            }
        }
    }
    cell = m_map.getMapItem(position)->m_previousTile;
    if (cell.m_x >= 0 && cell.m_x < m_map.m_mapWidth
        && cell.m_y >= 0 && cell.m_y < m_map.m_mapHeight) {
        TRmgMapItem* item = m_map.getMapItem(cell);
        item->m_connection.m_present = 0;
        item->m_connection.m_guardColor = 0;
        item->setPathClearance(1);
    }
}

// The incoming value is r4 and the copied position is r5/r6/r7.
void type_random_map_generator::placeGuard(int value, TRmgMapPosition position)
{
    TRmgMapItem* item = getMapItem(position);
    TRmgZone* zone = m_zones[item->m_zoneState.m_zone];
    if (static_cast<int>(item->m_objects.size()) > 0)
        return;
    type_object* guard = createGuard(value, zone);
    if (guard)
        addObject(guard, position);
}

bool type_random_map_generator::createGroundConnection(
    TRmgZone* source,
    TRmgZoneConnection* connection,
    std::vector<TRmgMapItem*>* borderItems,
    std::vector<TRmgMapPosition>* borderPositions)
{
    int sourceZone = source->getTemplateZone()->m_zoneIndex;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->m_templateZone->m_zoneIndex;
    if (source->getLevelPosition().m_z != destination->getLevelPosition().m_z)
        return false;
    if (source->getTerrain() == eTerrainWater)
        return false;
    if (destination->m_terrain == eTerrainWater)
        return false;

    std::vector<TRmgMapPosition> candidates;
    int eligibleCount = 0;
    int bestCost = RMG_MAXIMUM_CROSSING_COST;
    for (int index = 0; index < borderItems->size(); ++index) {
        TRmgMapItem* item = (*borderItems)[index];
        if (item->m_zoneState.m_zone == sourceZone
            && item->m_zoneState.m_connectionZone == destinationZone
            && static_cast<int>(item->m_objects.size()) <= 0) {
            TRmgMapPosition other = (*borderPositions)[index]
                + g_rmgDirections[item->m_tileData.m_connectionDirection];
            if (static_cast<int>(m_map.getMapItem(other)->m_objects.size()) <= 0) {
                ++eligibleCount;
                int cost = item->m_movement.m_zonePathCost;
                if (cost <= bestCost) {
                    if (cost < bestCost) {
                        candidates.clear();
                        bestCost = cost;
                    }
                    candidates.push_back((*borderPositions)[index]);
                }
            }
        }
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
    for (int crossing = 0; crossing < count; ++crossing) {
        int selected = rand() % candidates.size();
        TRmgMapPosition position = candidates[selected];
        TRmgMapItem* item = getMapItem(position);
        TRmgMapPosition otherPosition = candidates[selected]
            + g_rmgDirections[item->m_tileData.m_connectionDirection];

        openConnectionPath(candidates[selected], connection->m_placeBorderObjects);
        source->addEntrance(TRmgPoint(position.m_x, position.m_y));
        openConnectionPath(otherPosition, connection->m_placeBorderObjects);
        destination->addEntrance(TRmgPoint(otherPosition.m_x, otherPosition.m_y));
        candidates.erase(candidates.begin() + selected);

        if (connection->m_placeBorderObjects) {
            int borderColor = placeBorderGuard(position, RMG_SINGLE_BORDER_GUARD, destination);
            if (borderColor >= 0) {
                markBorderObjectArea(position, borderColor);
                guardValue = 0;
            }
            borderColor = placeBorderGuard(otherPosition, RMG_SINGLE_BORDER_GUARD, source);
            if (borderColor >= 0) {
                markBorderObjectArea(otherPosition, borderColor);
                guardValue = 0;
            }
        }

        if (guardValue > 0) {
            if (!(rand() & 1)) {
                placeGuard(guardValue, position);
            } else {
                placeGuard(guardValue, otherPosition);
            }
        }
    }
    return true;
}

// Mark admitted neighbours visited, but enqueue only water; gate-marked water
// cells are traversable. Exact with push_back, returned-position addition and
// integer land-kind accessors. Pass the seed position to getMapItem directly.
// Copy then += changes coordinate homes; byte terrain adds sign extensions.
void type_random_map_generator::floodConnectionRegion(TRmgMapPosition position)
{
    std::vector<TRmgMapPosition> openPositions;
    openPositions.push_back(position);
    m_map.getMapItem(position)->setConnectionVisited();
    while (openPositions.size() > 0) {
        position = openPositions.back();
        openPositions.pop_back();
        for (int direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            TRmgMapPosition nearby = position + g_rmgDirections[direction];
            if (nearby.m_x < 0 || nearby.m_x >= m_map.m_mapWidth
                || nearby.m_y < 0 || nearby.m_y >= m_map.m_mapHeight)
                continue;
            TRmgMapItem* item = m_map.getMapItem(nearby);
            unsigned char visited = item->isConnectionVisited();
            if (visited)
                continue;
            if (!item->hasPathClearance()) {
                int terrain = item->getLandType();
                if (terrain == eTerrainWater)
                    continue;
            }
            item->setConnectionVisited();
            int terrain = item->getLandType();
            if (terrain == eTerrainWater)
                openPositions.push_back(nearby);
        }
    }
}

static TRmgMapPosition getRmgShipyardWaterPosition(TRmgMapPosition shipyardPosition,
    int waterOffset);

namespace {
// Shipyards are three tiles wide. North is up; digits are offset indices,
// P is the shipyard position, # the rest of its bottom row and . the row
// below.
//   0 # # P 1
//   2 . . . 3
TRmgPoint g_rmgShipyardWaterOffsets[RMG_SHIPYARD_WATER_OFFSET_COUNT] = {
    TRmgPoint(-3, 0),
    TRmgPoint(1, 0),
    TRmgPoint(-3, 1),
    TRmgPoint(1, 1)
};
}  // namespace

bool type_random_map_generator::canPlaceShipyard(TRmgMapPosition position)
{
    if (position.m_y + 1 >= m_map.m_mapHeight)
        return false;
    TRmgMapPosition nearby = position;
    for (nearby.m_y = position.m_y; nearby.m_y <= position.m_y + 1; ++nearby.m_y) {
        for (nearby.m_x = position.m_x - 2; nearby.m_x <= position.m_x; ++nearby.m_x) {
            TRmgMapItem* item = m_map.getMapItem(nearby);
            if (item->getLandType() == eTerrainWater)
                return false;
            unsigned char entrance = item->isObjectEntrance();
            if (entrance || !item->isPassable())
                return false;
        }
    }
    int waterOffset;
    for (waterOffset = 0; waterOffset < RMG_SHIPYARD_WATER_OFFSET_COUNT; ++waterOffset) {
        nearby = getRmgShipyardWaterPosition(position, waterOffset);
        if (nearby.m_x < 0 || nearby.m_x >= m_map.m_mapWidth)
            continue;
        TRmgMapItem* item = m_map.getMapItem(nearby);
        int terrain = item->getLandType();
        if (terrain == eTerrainWater && item->hasPathClearance())
            break;
    }
    if (waterOffset == RMG_SHIPYARD_WATER_OFFSET_COUNT)
        return false;
    nearby = position;
    if (g_rmgShipyardWaterOffsets[waterOffset].m_x < 0)
        ++nearby.m_x;
    else
        nearby.m_x -= 3;
    if (nearby.m_x < 0 || nearby.m_x >= m_map.m_mapWidth)
        return false;
    int terrain = m_map.getMapItem(nearby)->getLandType();
    return terrain != eTerrainWater;
}

// canPlaceShipyard's water scans share the copied origin plus a by-value
// offset through this forwarder.
static TRmgMapPosition getRmgShipyardWaterPosition(TRmgMapPosition shipyardPosition,
    int waterOffset)
{
    return shipyardPosition + g_rmgShipyardWaterOffsets[waterOffset];
}

void type_random_map_generator::floodShipyardWater(type_object* shipyard)
{
    TRmgMapPosition shipyardPosition = shipyard->getPosition();
    TRmgMapPosition waterPosition;
    int waterOffset = 0;
    for (; waterOffset < RMG_SHIPYARD_WATER_OFFSET_COUNT; ++waterOffset) {
        waterPosition = shipyardPosition + g_rmgShipyardWaterOffsets[waterOffset];
        if (waterPosition.m_x >= 0 && waterPosition.m_x < m_map.getWidth()
            && m_map.getMapItem(waterPosition)->getLandType() == eTerrainWater)
            break;
    }
    if (waterOffset != RMG_SHIPYARD_WATER_OFFSET_COUNT)
        floodConnectionRegion(waterPosition);
}

bool type_random_map_generator::createShipyardConnection(
    TRmgZone* source, TRmgZoneConnection* connection)
{
    TRmgTemplateZone* sourceSlot = source->m_templateZone;
    int sourceZone = sourceSlot->m_zoneIndex;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    TRmgTemplateZone* destinationSlot = destination->m_templateZone;
    int destinationZone = destinationSlot->m_zoneIndex;
    if (source->getLevelPosition().m_z != destination->getLevelPosition().m_z)
        return false;

    std::vector<TRmgMapPosition> candidates;
    int prototypeIndex = rand() % m_objectPrototypes[SHIPYARD].size();
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[SHIPYARD][prototypeIndex];
    TObjectType* prototype = properties->m_prototype;
    TRmgMapPosition nearby;
    TRmgZoneBounds bounds = source->m_bounds;
    TRmgMapPosition scanPosition;
    scanPosition.m_z = source->getLevelPosition().m_z;
    for (scanPosition.m_y = bounds.m_minimumY; scanPosition.m_y < bounds.m_maximumY;
         ++scanPosition.m_y) {
        for (scanPosition.m_x = bounds.m_minimumX; scanPosition.m_x < bounds.m_maximumX;
             ++scanPosition.m_x) {
            TRmgMapItem* item = m_map.getMapItem(scanPosition);
            if (item->m_zoneState.m_zone == sourceZone
                && item->m_zoneState.m_connectionZone == destinationZone) {
                if (item->isConnectionVisited())
                    return true;
                if (item->getLandType() != eTerrainWater) {
                    nearby = scanPosition;
                    if (scanPosition.m_y + 1 < m_map.getHeight()) {
                        for (nearby.m_x = scanPosition.m_x;
                             nearby.m_x <= scanPosition.m_x + 2; ++nearby.m_x) {
                            if (m_map.canPlaceObject(properties, nearby, source)
                                && canPlaceShipyard(nearby))
                                candidates.push_back(nearby);
                        }
                    }
                }
            }
        }
    }
    if (candidates.size() == 0)
        return false;

    type_flaggable* shipyard = new type_flaggable(properties);
    TRmgMapPosition position = candidates[rand() % candidates.size()];
    addObject(shipyard, position);

    TTilePoint trigger = prototype->getTriggerLoc();
    nearby = position;
    nearby.m_x -= trigger.m_x;
    nearby.m_y -= trigger.m_y;
    m_roadTargets.push_back(nearby);

    nearby = position;
    ++nearby.m_y;
    for (nearby.m_x = position.m_x - prototype->getWidth() + 1;
         nearby.m_x <= position.m_x; ++nearby.m_x) {
        TRmgMapItem* item = m_map.getMapItem(nearby);
        item->setPathClearance(1);
        source->addEntrance(TRmgPoint(nearby.m_x, nearby.m_y));
    }

    floodShipyardWater(shipyard);

    int guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else {
        int strength = m_monsterStrength;
        int value = connection->m_value;
        guardValue = getRmgGuardValue(value, strength);
    }

    if (connection->m_placeBorderObjects) {
        nearby.m_x = position.m_x - 1;
        nearby.m_x -= trigger.m_x;
        if (placeBorderGuard(nearby, RMG_SHIPYARD_BORDER_GUARDS, destination) >= 0)
            guardValue = 0;
    }
    if (guardValue > 0) {
        nearby = position;
        nearby.m_x -= trigger.m_x;
        ++nearby.m_y;
        placeGuard(guardValue, nearby);
    }
    return true;
}

// The caller walks paired 0x1c-byte zone-connection records and invokes this
// method only when the two zones are on different levels. The independent scan
// oracle checks ordered queries, live level reads and both later coordinate
// projections; the ordinary placement helpers remain. At 244eb8..244ee0 and
// 245128..24515c, copy the whole position before replacing the destination
// level; Windows likewise preserves the old Z store before that getter. The
// editor loads the source zone index before indexing the destination zone. The
// template slots are read in place, without the unevidenced slot locals.
// Retail bug: the water test reads the source zone's terrain twice (the second
// was presumably meant for the destination). The scan reads the source cell's
// score before copying the position. The closing release check supplies two
// (getTemplateZone() twice). Three free sites (a terrain test added) and a
// terrain pair fit too; one site does not. A static
// chooseRandomPrototype(vector&) for the gate pick does this. A bounds
// intersection helper drops the root cb to 1387 and refuses the final
// destructor; a by-value getBounds() is flat.
bool type_random_map_generator::createSubterraneanGate(
    TRmgZone* source, TRmgZoneConnection* connection)
{
    int sourceZone = source->getTemplateZone()->m_zoneIndex;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->m_templateZone->m_zoneIndex;
    if (source->getLevelPosition().m_z == destination->getLevelPosition().m_z
        || source->getTerrain() == eTerrainWater || source->getTerrain() == eTerrainWater)
        return false;

    TRmgZoneBounds sourceBounds = source->m_bounds;
    TRmgZoneBounds destinationBounds = destination->m_bounds;
    sourceBounds.m_minimumX = max(
        sourceBounds.m_minimumX, destinationBounds.m_minimumX);
    sourceBounds.m_minimumY = max(
        sourceBounds.m_minimumY, destinationBounds.m_minimumY);
    sourceBounds.m_maximumX = min(
        sourceBounds.m_maximumX, destinationBounds.m_maximumX);
    sourceBounds.m_maximumY = min(
        sourceBounds.m_maximumY, destinationBounds.m_maximumY);
    if (sourceBounds.m_minimumX >= sourceBounds.m_maximumX || sourceBounds.m_minimumY >= sourceBounds.m_maximumY)
        return false;

    int gateIndex = rand() % m_objectPrototypes[UNDERGROUND_GATE].size();
    TRmgObjectPropertiesRef* gateProperties = m_objectPrototypes[UNDERGROUND_GATE][gateIndex];
    TObjectType* gatePrototype = gateProperties->m_prototype;

    std::vector<TRmgMapPosition> candidates;
    int bestScore = 0;
    TRmgMapPosition position;
    position.m_z = source->getLevelPosition().m_z;

    for (position.m_y = sourceBounds.m_minimumY; position.m_y < sourceBounds.m_maximumY; ++position.m_y) {
        for (position.m_x = sourceBounds.m_minimumX; position.m_x < sourceBounds.m_maximumX; ++position.m_x) {
            TRmgMapItem* item = m_map.getMapItem(position);
            if (item->m_zoneState.m_zone != sourceZone)
                continue;

            int score = item->m_zoneState.m_objectDistance;
            TRmgMapPosition otherPosition = position;
            otherPosition.m_z = destination->getLevelPosition().m_z;
            item = m_map.getMapItem(otherPosition);
            if (item->m_zoneState.m_zone != destinationZone)
                continue;

            score += item->m_zoneState.m_objectDistance;
            if (score < bestScore
                || !m_map.canPlaceObject(gateProperties, position, source)
                || !m_map.canPlaceObject(
                    gateProperties, otherPosition, destination))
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

    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    addObject(new type_object(gateProperties), position);

    TRmgMapPosition otherPosition = position;
    otherPosition.m_z = destination->getLevelPosition().m_z;
    addObject(new type_object(gateProperties), otherPosition);

    TTilePoint trigger = gatePrototype->getTriggerLoc();
    position.m_x -= trigger.m_x;
    position.m_y -= trigger.m_y;
    otherPosition = position;
    otherPosition.m_z = destination->getLevelPosition().m_z;
    source->addEntrance(TRmgPoint(position.m_x, position.m_y));
    destination->addEntrance(TRmgPoint(otherPosition.m_x, otherPosition.m_y));

    int guardValue;
    if (connection->m_unguarded) {
        guardValue = 0;
    } else {
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);
    }

    ++position.m_y;
    ++otherPosition.m_y;
    m_map.getMapItem(position)->setPathClearance(1);
    m_map.getMapItem(otherPosition)->setPathClearance(1);

    if (connection->m_placeBorderObjects) {
        int color = placeBorderGuard(position, RMG_SINGLE_BORDER_GUARD, destination);
        if (color >= 0) {
            guardValue = 0;
            --position.m_x;
            TRmgMapItem* item = m_map.getMapItem(position);
            if (item->m_objects.size() == 0) {
                item->setObstacleFill(1);
                item->m_connection.m_present = 1;
                item->m_connection.m_guardColor = color;
            }

            position.m_x += 2;
            item = m_map.getMapItem(position);
            if (item->m_objects.size() == 0) {
                item->setObstacleFill(1);
                item->m_connection.m_present = 1;
                item->m_connection.m_guardColor = color;
            }
        }

        color = placeBorderGuard(otherPosition, RMG_SINGLE_BORDER_GUARD, source);
        if (color >= 0) {
            guardValue = 0;
            --otherPosition.m_x;
            TRmgMapItem* item = m_map.getMapItem(otherPosition);
            if (item->m_objects.size() == 0) {
                item->setObstacleFill(1);
                item->m_connection.m_present = 1;
                item->m_connection.m_guardColor = color;
            }

            otherPosition.m_x += 2;
            item = m_map.getMapItem(otherPosition);
            if (item->m_objects.size() == 0) {
                item->setObstacleFill(1);
                item->m_connection.m_present = 1;
                item->m_connection.m_guardColor = color;
            }
        }
    }

    // Retail quirk: one guard value serves both entrances, so a border guard
    // on either side leaves neither entrance guarded.
    if (guardValue > 0) {
        placeGuard(guardValue, position);
        placeGuard(guardValue, otherPosition);
    }

    static_cast<void>(source->getTemplateZone() != destination->getTemplateZone());
    return true;
}

// Called by placeBorderGuard with a newly created tent and zone. Scans the
// zone bounds for matching cells accepted by canPlaceObject, then chooses a
// candidate through rand and forwards it to virtual addObject. The chosen
// candidate is assigned back to that coordinate before the virtual call. A
// named unsigned random index restores the selected coordinate's duplicate
// homes and the final success block. All six calls agree. The scan position
// consumes only the level coordinate of getLevelPosition; its x/y fields come
// from the loop bounds. Its canPlaceObject call is already in this source.
bool type_random_map_generator::placeObjectInZone(type_object* object, TRmgZone* zone)
{
    TRmgObjectPropertiesRef* properties = object->m_properties;
    TObjectType* prototype = properties->m_prototype;
    std::vector<TRmgMapPosition> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    bounds.m_minimumY += prototype->getHeight() - 1;
    bounds.m_minimumX += prototype->getWidth() - 1;
    TRmgMapPosition position;
    position.m_z = zone->getLevelPosition().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            if (getMapItem(position)->m_zoneState.m_zone == zoneIndex
                && m_map.canPlaceObject(properties, position, zone))
                candidates.push_back(position);
        }
    }
    if (!candidates.size())
        return false;
    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    addObject(object, position);
    return true;
}

// Monolith placement calls this for either endpoint. The five stack offsets
// cover the entrance's lower and side neighbors. A reachable positive-cost cell
// uses its path predecessor; a zero-cost cell selects a same-zone open
// neighbor, falling back to the cell directly below. Exact with position
// addition at the search, fallback and marking sites, a copied marking offset.
// Copy then += falls well short. Declaring the result coordinate beside the
// offsets restores the final three-load order. North is up; digits are offset
// indices around the portal position P.
//   2 P 1
//   4 0 3
bool type_random_map_generator::placeMonolithBorderGuard(
    TRmgMapPosition position, TRmgZone* zone)
{
    TRmgPoint offsets[5] = {
        TRmgPoint(0, 1), TRmgPoint(1, 0), TRmgPoint(-1, 0), TRmgPoint(1, 1), TRmgPoint(-1, 1)
    };
    TRmgMapPosition borderPosition;
    const int directionCount = sizeof(offsets) / sizeof(offsets[0]);
    buildZoneConnectionPaths();
    TRmgMapItem* item = m_map.getMapItem(position.m_x, position.m_y, position.m_z);
    int zoneIndex = item->m_zoneState.m_zone;
    unsigned movementCost = item->m_movement.m_cost;
    if (movementCost >= RMG_REACHED_COST_LIMIT)
        return false;
    if (movementCost > 0) {
        borderPosition = item->m_previousTile;
    } else {
        int direction;
        for (direction = 0; direction < directionCount; ++direction) {
            borderPosition = position + offsets[direction];
            TRmgMapItem* nearby = m_map.getMapItem(borderPosition);
            if (nearby->m_zoneState.m_zone == zoneIndex
                && nearby->hasPathClearance())
                break;
        }
        if (direction == directionCount) {
            borderPosition = position + TRmgPoint(0, 1);
        }
    }
    int color = placeBorderGuard(borderPosition, RMG_SINGLE_BORDER_GUARD, zone);
    if (color >= 0) {
        for (int direction = 0; direction < directionCount; ++direction) {
            TRmgPoint offset = offsets[direction];
            TRmgMapPosition nearby = position + offset;
            TRmgMapItem* neighbor = m_map.getMapItem(nearby);
            neighbor->setObstacleFill(1);
            neighbor->m_connection.m_guardColor = color;
            neighbor->m_connection.m_present = 1;
        }
    }
    return color >= 0;
}

// The final fallback in connectZones pairs monolith prototypes by index.
// Two-way prototypes need one object in each zone. One-way prototypes use
// the matched exit prototype as well, producing entrance/exit pairs in both
// zones. Placement failures delete only the failed object and continue. The
// border calls, four base-object allocations, property choices and
// placement sequence agree. Its second two-way push_back stays a call
// there, so end insertion in that registry is not used. placeGuard looks
// its cell up through the generator's by-value getMapItem forwarder (nested
// one level deeper). Each registry push is an if/else on the exit
// prototype. The entrance goes through the zone's by-value addEntrance and
// the position's planar reference. Not known: the two names, and whether
// the accessor belonged to the position or the object.
void type_random_map_generator::createMonolithConnection(
    TRmgZone* source, TRmgZoneConnection* connection, int prototypeIndex)
{
    TRmgObjectPropertiesRef* exitProperties = NULL;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    if (source->getTerrain() == eTerrainWater || destination->m_terrain == eTerrainWater)
        return;
    TRmgObjectPropertiesRef* properties;
    if (prototypeIndex < m_objectPrototypes[LITH_TWOWAY].size()) {
        properties = m_objectPrototypes[LITH_TWOWAY][prototypeIndex];
    } else {
        prototypeIndex -= m_objectPrototypes[LITH_TWOWAY].size();
        properties = m_objectPrototypes[LITH_ONEWAY_ENTRANCE][prototypeIndex];
        exitProperties = m_objectPrototypes[LITH_ONEWAY_EXIT][prototypeIndex];
    }
    int guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);

    type_object* object = new type_object(properties);
    if (!placeObjectInZone(object, source)) {
        delete object;
    } else {
        if (!exitProperties)
            m_monolithsTwoWay.push_back(object);
        else
            m_monolithsOneWay.push_back(object);
        source->addEntrance(object->m_position.getPoint());
        if (connection->m_placeBorderObjects
            && placeMonolithBorderGuard(object->getPosition(), destination))
            guardValue = 0;
        if (guardValue > 0)
            placeGuard(guardValue, object->getPosition() + TRmgPoint(0, 1));
    }
    object = new type_object(properties);
    if (!placeObjectInZone(object, destination)) {
        delete object;
    } else {
        if (!exitProperties)
            m_monolithsTwoWay.push_back(object);
        else
            m_monolithsOneWay.push_back(object);
        destination->addEntrance(object->m_position.getPoint());
        if (connection->m_placeBorderObjects
            && placeMonolithBorderGuard(object->getPosition(), source))
            guardValue = 0;
        if (guardValue > 0)
            placeGuard(guardValue, object->getPosition() + TRmgPoint(0, 1));
    }
    if (exitProperties) {
        object = new type_object(exitProperties);
        if (!placeObjectInZone(object, source)) {
            delete object;
        } else {
            m_monolithsOneWay.push_back(object);
            source->addEntrance(object->m_position.getPoint());
        }
        object = new type_object(exitProperties);
        if (!placeObjectInZone(object, destination)) {
            delete object;
        } else {
            m_monolithsOneWay.push_back(object);
            destination->addEntrance(object->m_position.getPoint());
        }
    }
}

// The coordinator reads and marks each directional record through these
// ordinary byte operations.
bool TRmgZoneConnection::isConnected() const
{
    return m_connected;
}

void TRmgZoneConnection::setConnected()
{
    m_connected = true;
}

void type_random_map_generator::connectZones()
{
    std::vector<TRmgMapItem*> borderItems;
    std::vector<TRmgMapPosition> borderPositions;

    TRmgMapItem* mapItem = m_map.m_mapItems;
    TRmgMapPosition position;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.getHeight(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.getWidth();
                 ++position.m_x, ++mapItem) {
                if (mapItem->m_zoneState.m_connectionZone < 0)
                    continue;

                if (mapItem->getLandType() == eTerrainWater
                    || !mapItem->isPassable())
                    continue;

                int direction = mapItem->m_tileData.m_connectionDirection;
                TRmgMapItem* otherMapItem = m_map.getMapItem(
                    position + g_rmgDirections[direction]);
                if (otherMapItem->getLandType() != eTerrainWater
                    && otherMapItem->m_zoneState.m_zone
                           != mapItem->m_zoneState.m_zone) {
                    borderItems.push_back(mapItem);
                    borderPositions.push_back(position);
                }
            }
        }
    }

    int prototypeIndex = 0;

    std::vector<TRmgMapPosition> connectionPositionsScratch;

    TRmgZone* zone;
    TRmgTemplateZone* zoneTemplate;
    TRmgZone* destination;
    TRmgZoneConnection* oppositeConnection;
    int connectionIndex;
    int zoneIndex;
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        zoneTemplate = zone->m_templateZone;
        if (zone->getTerrain() == eTerrainWater)
            continue;

        TRmgMapPosition levelPosition;
        levelPosition = zone->getLevelPosition();
        mapItem = m_map.getMapItem(TRmgMapPosition(0, 0, levelPosition.m_z));
        for (int remaining = m_map.getWidth() * m_map.getHeight();
             remaining--; ++mapItem)
            mapItem->m_tileData.m_connectionVisited = 0;

        for (connectionIndex = 0;
             connectionIndex < zoneTemplate->m_connections.size();
             ++connectionIndex) {
            TRmgZoneConnection* connection =
                &zoneTemplate->m_connections[connectionIndex];
            if (connection->isConnected())
                continue;

            destination =
                m_zones[connection->m_destination->m_zoneIndex];
            oppositeConnection =
                destination->m_templateZone->findConnection(zoneIndex);

            if (createGroundConnection(
                    zone,
                    connection,
                    &borderItems,
                    &borderPositions)) {
                connection->setConnected();
                oppositeConnection->setConnected();
                continue;
            }

            if (createShipyardConnection(zone, connection)) {
                connection->setConnected();
                continue;
            }

            if (destination->getTerrain() == eTerrainWater)
                continue;

            if (createSubterraneanGate(zone, connection)) {
                connection->setConnected();
                oppositeConnection->setConnected();
            }
        }
    }

    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        zoneTemplate = zone->m_templateZone;
        if (zone->getTerrain() == eTerrainWater)
            continue;

        connectionIndex = 0;
        while (connectionIndex < zoneTemplate->m_connections.size()
               && zoneTemplate->m_connections[connectionIndex].isConnected())
            ++connectionIndex;
        if (connectionIndex == zoneTemplate->m_connections.size())
            continue;

        TRmgMapPosition levelPosition;
        levelPosition = zone->getLevelPosition();
        mapItem = m_map.getMapItem(TRmgMapPosition(0, 0, levelPosition.m_z));
        for (int remaining = m_map.getWidth() * m_map.getHeight();
             remaining--; ++mapItem)
            mapItem->m_tileData.m_connectionVisited = 0;

        for (int objectIndex = 0; objectIndex < m_objects.size(); ++objectIndex) {
            type_object* object = m_objects[objectIndex];
            if (object->m_properties->m_prototype->getType() == SHIPYARD) {
                position = object->getPosition();
                if (m_map.getMapItem(position)->m_zoneState.m_zone == zoneIndex) {
                    floodShipyardWater(object);
                }
            }
        }

        for (;
             connectionIndex < zoneTemplate->m_connections.size();
             ++connectionIndex) {
            TRmgZoneConnection* connection =
                &zoneTemplate->m_connections[connectionIndex];
            if (connection->isConnected())
                continue;

            destination =
                m_zones[connection->m_destination->m_zoneIndex];
            oppositeConnection =
                destination->m_templateZone->findConnection(zoneIndex);

            if (createShipyardConnection(zone, connection)) {
                connection->setConnected();
                continue;
            }

            if (destination->getTerrain() == eTerrainWater)
                continue;

            createMonolithConnection(
                zone, connection, prototypeIndex);
            connection->setConnected();
            oppositeConnection->setConnected();
            prototypeIndex = (prototypeIndex + 1)
                % (m_objectPrototypes[LITH_TWOWAY].size()
                   + m_objectPrototypes[LITH_ONEWAY_ENTRANCE].size());
        }
    }

    if (m_progress)
        m_progress->advance(6400);
}

// The floor test spells its three cell predicates; one combined helper is
// lower. One borrowed level-one map and one brush span both scans. The first
// scan closes unused floor with rock; the second restores each zone's
// terrain at its occupied or path-reserved rock cells. Both progress updates
// precede cleanup. Bounds-before-terrain fixes the second scan's registers.
// The first scan's bounds read through the map's dimension accessors.
void type_random_map_generator::decorateUnderground()
{
    TRmgMapPosition scan;
    scan.m_z = RMG_UNDERGROUND_LEVEL;
    TRmgMapItem* item = m_map.getMapItem(0, 0, scan.m_z);
    TRmgPoint dimensions(m_map.m_mapWidth, m_map.m_mapHeight);
    type_random_map map(item, dimensions.m_x, dimensions.m_y);
    TTerrainPlacementOp brush(&map, eTerrainRock, RMG_BRUSH_STRENGTH);
    for (scan.m_y = 0; scan.m_y < m_map.getHeight(); ++scan.m_y) {
        for (scan.m_x = 0; scan.m_x < m_map.getWidth(); ++scan.m_x, ++item) {
            if (!item->hasPathClearance() && item->isPassable() && !item->isObjectEntrance())
                brush.paintRectangle(scan.m_x, scan.m_y, 1, 1);
        }
    }
    if (m_progress)
        m_progress->advance(1200);
    int currentTerrain = eTerrainRock;
    for (unsigned int zone = 0; zone < m_zones.size(); ++zone) {
        scan = m_zones[zone]->getLevelPosition();
        if (scan.m_z != RMG_UNDERGROUND_LEVEL)
            continue;
        TRmgZoneBounds bounds = m_zones[zone]->m_bounds;
        int terrain = m_zones[zone]->m_terrain;
        if (currentTerrain == eTerrainRock) {
            brush.changeTerrain(terrain, RMG_BRUSH_STRENGTH);
            currentTerrain = terrain;
        }
        for (int y = bounds.m_minimumY; y < bounds.m_maximumY; ++y) {
            for (int x = bounds.m_minimumX; x < bounds.m_maximumX; ++x) {
                TRmgMapItem* item = m_map.getMapItem(x, y, RMG_UNDERGROUND_LEVEL);
                if (item->getLandType() == eTerrainRock
                    && item->m_zoneState.m_zone == zone
                    && (item->hasPathClearance() || item->m_objects.size())) {
                    if (terrain != currentTerrain) {
                        brush.changeTerrain(terrain, RMG_BRUSH_STRENGTH);
                        currentTerrain = terrain;
                    }
                    brush.paintRectangle(x, y, 1, 1);
                }
            }
        }
    }
    if (m_progress)
        m_progress->advance(1200);
}

// The queued side branch supplies two points by value and a level. This
// integer ray continues beyond 'toward' until the map edge or an existing
// gate-marked tile in the 3x3 neighbourhood; the first two steps ignore those
// neighbours. Return the last point before the obstruction. Copy the axial
// step before changing its diagonal component and use one mutable
// map-position value for the scan; the horizontal axial step stores X before
// Y; the previous point snapshot precedes the error/count updates. A
// closed-form lattice-ray oracle covers zero/axis/diagonal directions, map
// edges and several obstacle patterns.
TRmgPoint type_random_map::traceBranchEnd(TRmgPoint from, TRmgPoint toward, int level)
{
    TRmgVector delta = toward - from;
    int major;
    int minor;
    TRmgVector axial;
    TRmgVector diagonal;
    if (abs(delta.m_x) > abs(delta.m_y)) {
        major = abs(delta.m_x);
        minor = abs(delta.m_y);
        axial.m_x = delta.m_x > 0 ? 1 : -1;
        axial.m_y = 0;
        diagonal.m_x = axial.m_x;
        diagonal.m_y = delta.m_y > 0 ? 1 : -1;
    } else {
        major = abs(delta.m_y);
        minor = abs(delta.m_x);
        axial = TRmgVector(0, delta.m_y > 0 ? 1 : -1);
        diagonal = axial;
        diagonal.m_x = delta.m_x > 0 ? 1 : -1;
    }
    int error = major / 2;
    int steps = 0;
    for (;;) {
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
            TRmgMapPosition nearby;
            nearby.m_z = level;
            for (nearby.m_x = from.m_x - 1; nearby.m_x <= from.m_x + 1; ++nearby.m_x) {
                for (nearby.m_y = from.m_y - 1; nearby.m_y <= from.m_y + 1; ++nearby.m_y) {
                    if (getMapItem(nearby)->hasPathClearance())
                        return toward;
                }
            }
        }
    }
}

// The eight-byte values are coordinate pairs. Pending segments use a vector as
// a LIFO; deferred branches use a plain list as a FIFO. Both containers live
// within one level, after the seed switch and before the level back edge.
void type_random_map_generator::carveBranchingPaths()
{
    TRmgMapItem* item = m_map.m_mapItems;
    int remaining = m_map.getHeight() * m_map.getWidth() * m_map.m_numberLevels;
    for (; remaining--; ++item) {
        if (!item->m_objects.size())
            item->setObstacleFill(1);
        else
            item->setPathClearance(1);
    }
    for (int level = 0; level < m_map.getNumberLevels(); ++level) {
        TRmgPoint first;
        TRmgPoint last;
        switch (rand() % RMG_BRANCH_SEED_PATTERN_COUNT) {
        case RMG_BRANCH_SEED_MAIN_DIAGONAL:
            first.m_x = 0;
            first.m_y = 0;
            last.m_x = m_map.getWidth() - 1;
            last.m_y = m_map.getHeight() - 1;
            break;
        case RMG_BRANCH_SEED_VERTICAL:
            first.m_x = m_map.getWidth() / 2;
            first.m_y = 0;
            last.m_x = first.m_x;
            last.m_y = m_map.getHeight() - 1;
            break;
        case RMG_BRANCH_SEED_ANTI_DIAGONAL:
            first.m_x = m_map.getWidth() - 1;
            first.m_y = 0;
            last.m_x = 0;
            last.m_y = m_map.getHeight() - 1;
            break;
        case RMG_BRANCH_SEED_HORIZONTAL:
            first.m_x = 0;
            first.m_y = m_map.getHeight() / 2;
            last.m_x = m_map.getWidth() - 1;
            last.m_y = first.m_y;
            break;
        }
        std::vector<TRmgPoint> pending;
        std::list<TRmgPoint> branches;
        pending.push_back(first);
        pending.push_back(last);
        while (pending.size() > 0) {
            while (pending.size() > 0) {
                last = pending.back();
                pending.pop_back();
                first = pending.back();
                pending.pop_back();
                TRmgPoint middle((first.m_x + last.m_x + 1) / 2,
                    (first.m_y + last.m_y + 1) / 2);
                if (middle == first || middle == last) {
                    if (contains(first))
                        m_map.openPathPatch(first.m_x, first.m_y, level);
                } else {
                    TRmgVector delta = last - first;
                    TRmgVector perpendicular = getRmgPerpendicular(delta);
                    int length = perpendicular.length();
                    if (length > 1) {
                        int displacement = rand() % length - length / 2;
                        middle += perpendicular * displacement / length;
                    }
                    pending.push_back(last);
                    pending.push_back(middle);
                    pending.push_back(middle);
                    pending.push_back(first);
                    if (length >= 8 && contains(middle)) {
                        first = middle + perpendicular;
                        branches.push_back(middle);
                        branches.push_back(first);
                        first.m_x = middle.m_x - perpendicular.m_x;
                        first.m_y = middle.m_y - perpendicular.m_y;
                        branches.push_back(middle);
                        branches.push_back(first);
                    }
                }
            }
            while (branches.size() > 0 && pending.empty()) {
                first = branches.front();
                branches.pop_front();
                last = branches.front();
                branches.pop_front();
                last = m_map.traceBranchEnd(first, last, level);
                if (getRmgSquaredDistance(last, first) >= 25) {
                    pending.push_back(last);
                    pending.push_back(first);
                }
            }
        }
    }
    item = m_map.m_mapItems;
    TRmgMapPosition position;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item) {
                if (item->getLandType() == eTerrainWater || item->getLandType() == eTerrainRock)
                    item->setPathClearance(1);
                if (item->hasObstacleFill())
                    m_map.markObstacleFillPatch(position);
            }
        }
    }
}

// The zone index is read through getTemplateZone(), as fillZoneArea and the
// gate and water passes read it. Reading the index before the level
// position is lower.
void type_random_map_generator::connectJunctionEntrance(TRmgPoint from, TRmgPoint to,
    TRmgZone* zone)
{
    std::vector<TRmgPoint> pending;
    TRmgMapPosition position = zone->getLevelPosition();
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    int roughness = zone->m_scaledSize;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        TRmgPoint midpoint((from.m_x + to.m_x + 1) / 2, (from.m_y + to.m_y + 1) / 2);
        if (midpoint == from || midpoint == to) {
            long x = cppMax<long>(from.m_x, 0);
            x = cppMin<long>(x, m_map.m_mapWidth - 1);
            long y = cppMax<long>(from.m_y, 0);
            y = cppMin<long>(y, m_map.m_mapHeight - 1);
            TRmgMapItem* item = m_map.getMapItem(x, y, position.m_z);
            if (item->m_zoneState.m_zone == zoneIndex) {
                item->setPathClearance(1);
                TRmgZoneBounds bounds;
                bounds.m_minimumX = cppMax<long>(x - 1, 0);
                bounds.m_minimumY = cppMax<long>(y - 1, 0);
                bounds.m_maximumX = cppMin<long>(x + 2, m_map.m_mapWidth);
                bounds.m_maximumY = cppMin<long>(y + 2, m_map.m_mapHeight);
                for (int row = bounds.m_minimumY; row < bounds.m_maximumY; ++row) {
                    for (int column = bounds.m_minimumX; column < bounds.m_maximumX; ++column) {
                        TRmgMapItem* nearby = m_map.getMapItem(column, row, position.m_z);
                        if (nearby->m_zoneState.m_zone == zoneIndex)
                            nearby->setObstacleFill(0);
                    }
                }
            }
            from = to;
        } else {
            TRmgVector perpendicular;
            TRmgVector delta = to - from;
            perpendicular = getRmgPerpendicular(delta);
            int length = perpendicular.length();
            if (length > 1) {
                int limit = cppMin<long>(length, roughness);
                int displacement = rand() % limit - limit / 2;
                perpendicular = perpendicular * displacement / length;
                midpoint += perpendicular;
            }
            pending.push_back(to);
            pending.push_back(midpoint);
        }
    }
}

// Junction zones reset their dry cells, seed the first entrance, then trace
// each reachable entrance back to a zero-cost cell before carving its path.
void type_random_map_generator::prepareJunctionZone(TRmgZone* zone)
{
    TRmgZoneBounds bounds = zone->m_bounds;
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    int level = zone->getLevelPosition().m_z;
    TRmgMapPosition position;
    position.m_z = level;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            TRmgMapItem* item = m_map.getMapItem(position);
            if (item->m_zoneState.m_zone == zoneIndex
                && item->getLandType() != eTerrainWater) {
                TRmgMapPosition previous;
                previous.m_x = RMG_NO_POSITION;
                previous.m_y = RMG_NO_POSITION;
                previous.m_z = RMG_NO_POSITION;
                item->resetMovement(previous);
                if (static_cast<int>(item->m_objects.size()) <= 0)
                    item->setObstacleFill(1);
            }
        }
    }
    if (!zone->getEntranceCount())
        return;
    TRmgPoint first = zone->m_entrances[0];
    position.m_x = first.m_x;
    position.m_y = first.m_y;
    position.m_z = level;
    TRmgMapItem* item = m_map.getMapItem(position);
    item->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    m_map.floodConnectionCosts(position, false);
    for (int entrance = 1; entrance < zone->getEntranceCount(); ++entrance) {
        TRmgPoint from = zone->m_entrances[entrance];
        position.m_x = from.m_x;
        position.m_y = from.m_y;
        item = m_map.getMapItem(position);
        unsigned int cost = item->m_movement.m_cost;
        if (!cost || cost > RMG_REACHED_COST_LIMIT)
            continue;
        TRmgMapPosition previous = position;
        while (item->m_movement.m_cost > 0) {
            previous = item->m_previousTile;
            item = m_map.getMapItem(previous);
        }
        connectJunctionEntrance(position, previous, zone);
        m_map.floodConnectionCosts(position, false);
    }
}

int TRmgZone::getEntranceCount() const
{
    return m_entrances.size();
}

void type_random_map_generator::prepareZoneConnections()
{
    carveBranchingPaths();
    markZoneBoundaryObstacles();
    TRmgMapItem* item = m_map.m_mapItems;
    TRmgMapPosition position;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item) {
                if (!item->hasObstacleFill() && item->isPassable() && !item->isObjectEntrance()
                    && static_cast<int>(item->m_objects.size()) <= 0
                    && item->m_zoneState.m_zone < 0 && item->getLandType() != eTerrainWater
                    && item->getLandType() != eTerrainRock)
                    m_map.markObstacleFillPatch(position);
            }
        }
    }
    for (unsigned int zone = 0; zone < m_zones.size(); ++zone)
        populateWaterZoneIslands(m_zones[zone]);
    buildZoneConnectionPaths();
    repairWaterZoneBorders();
    connectZones();
}

void type_random_map_generator::placePrimaryTown(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    int alignment = zone->m_alignment;
    int player = m_playerIndexMap[slot->m_playerIndex + 1];
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0
        && tryPlacePrimaryTown(zone, alignment, player, 1))
        return;
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] > 0
        && tryPlacePrimaryTown(zone, alignment, player, 0))
        return;
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] > 0
        && tryPlacePrimaryTown(zone, alignment, RMG_NEUTRAL_PLAYER, 1))
        return;
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] > 0)
        tryPlacePrimaryTown(zone, alignment, RMG_NEUTRAL_PLAYER, 0);
}

void type_random_map_generator::placeAdditionalTowns(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    int alignment = zone->m_alignment;
    int player = m_playerIndexMap[slot->m_playerIndex + 1];
    bool skipPrimary = true;
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0) {
        int i = 0;
        if (skipPrimary)
            i = 1;
        for (; i < slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT]; ++i)
            tryPlaceAdditionalTown(zone, alignment, player, 1, RMG_NO_SPACING);
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] > 0) {
        int i = 0;
        if (skipPrimary)
            i = 1;
        for (; i < slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]; ++i)
            tryPlaceAdditionalTown(zone, alignment, player, 0, RMG_NO_SPACING);
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] > 0) {
        int i = 0;
        if (skipPrimary)
            i = 1;
        for (; i < slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT]; ++i)
            tryPlaceAdditionalTown(zone, alignment, -1, 1, RMG_NO_SPACING);
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] > 0) {
        int i = 0;
        if (skipPrimary)
            i = 1;
        for (; i < slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT]; ++i)
            tryPlaceAdditionalTown(zone, alignment, -1, 0, RMG_NO_SPACING);
    }
    int totalDensity = 0;
    int product = 1;
    int densities[RMG_TOWN_CATEGORY_COUNT] = {
        slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_DENSITY], slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_DENSITY],
        slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_DENSITY], slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_DENSITY] };
    int counts[RMG_TOWN_CATEGORY_COUNT] = {
        slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT], slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT],
        slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT], slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] };
    int steps[RMG_TOWN_CATEGORY_COUNT];
    unsigned char finished[RMG_TOWN_CATEGORY_COUNT];
    for (int category = 0; category < RMG_TOWN_CATEGORY_COUNT; ++category) {
        if (densities[category] <= 0) {
            finished[category] = 1;
        } else {
            totalDensity += densities[category];
            finished[category] = 0;
            product *= densities[category];
        }
    }
    if (!totalDensity)
        return;
    int spacing = static_cast<int>(sqrt(static_cast<double>(RMG_TOWN_AND_MINE_DENSITY_AREA / totalDensity)));
    for (category = 0; category < RMG_TOWN_CATEGORY_COUNT; ++category) {
        if (densities[category] > 0) {
            steps[category] = product / densities[category];
            counts[category] *= steps[category];
        }
    }
    while (1) {
        int selected = RMG_NO_CATEGORY;
        int lowest = 0;
        for (category = 0; category < RMG_TOWN_CATEGORY_COUNT; ++category) {
            if (!finished[category] && (selected == RMG_NO_CATEGORY || counts[category] < lowest)) {
                lowest = counts[category];
                selected = category;
            }
        }
        if (selected == RMG_NO_CATEGORY)
            break;
        counts[selected] += steps[selected];
        switch (selected) {
        case RMG_TOWN_PLAYER_CASTLE:
            if (!tryPlaceAdditionalTown(zone, alignment, player, 1, spacing))
                finished[RMG_TOWN_PLAYER_CASTLE] = 1;
            break;
        case RMG_TOWN_PLAYER_BASIC:
            if (!tryPlaceAdditionalTown(zone, alignment, player, 0, spacing))
                finished[RMG_TOWN_PLAYER_BASIC] = 1;
            break;
        case RMG_TOWN_NEUTRAL_CASTLE:
            if (!tryPlaceAdditionalTown(zone, alignment, -1, 1, spacing))
                finished[RMG_TOWN_NEUTRAL_CASTLE] = 1;
            break;
        case RMG_TOWN_NEUTRAL_BASIC:
            if (!tryPlaceAdditionalTown(zone, alignment, -1, 0, spacing))
                finished[RMG_TOWN_NEUTRAL_BASIC] = 1;
            break;
        }
    }
}

// Additional-town placement picks an allowed alignment when needed, then ranks
// valid sites by spacing score. The trigger's clipped 3x3 neighbourhood must
// remain inside the zone.
bool type_random_map_generator::tryPlaceAdditionalTown(TRmgZone* zone,
    int alignment, int player, unsigned char hasFort, int spacing)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    if ((player == RMG_NEUTRAL_PLAYER && !slot->m_neutralTownsMatchZone)
        || alignment == eTownNeutral) {
        alignment = slot->selectAllowedTown();
        if (alignment == eTownNeutral) {
            int townCount = m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE ? kNumTownTypes : TOWN_TYPE_ROE_COUNT;
            alignment = rand() % townCount;
        }
    }
    if (!zone->m_hasPrimaryTown)
        return tryPlacePrimaryTown(zone, alignment, player, hasFort);

    std::vector<TRmgMapPosition> candidates;
    int zoneIndex = slot->m_zoneIndex;
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    TTilePoint trigger = prototype->getTriggerLoc();
    TRmgMapPosition position;
    TRmgMapPosition entrance;
    position.m_z = zone->getLevelPosition().m_z;
    TRmgZoneBounds bounds = zone->m_bounds;
    bounds.m_minimumY += prototype->getHeight();
    bounds.m_minimumX += prototype->getWidth();
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            entrance = position;
            entrance.m_x -= trigger.m_x;
            entrance.m_y -= trigger.m_y;
            TRmgMapItem* item = getMapItem(entrance);
            if (item->m_zoneState.m_zone != zoneIndex)
                continue;
            int score = item->m_zoneState.m_objectDistance;
            if (score < spacing || !m_map.canPlaceObject(properties, position, zone))
                continue;
            TRmgZoneBounds nearby;
            nearby.m_minimumY = max(entrance.m_y - 1, 0);
            nearby.m_minimumX = max(entrance.m_x - 1, 0);
            nearby.m_maximumY = min(entrance.m_y + 2, m_map.m_mapHeight);
            nearby.m_maximumX = min(entrance.m_x + 2, m_map.m_mapWidth);
            bool valid = true;
            TRmgMapPosition cell;
            cell.m_z = entrance.m_z;
            for (cell.m_y = nearby.m_minimumY; cell.m_y < nearby.m_maximumY; ++cell.m_y) {
                for (cell.m_x = nearby.m_minimumX; cell.m_x < nearby.m_maximumX; ++cell.m_x) {
                    TRmgMapItem* nearbyItem = getMapItem(cell);
                    int otherZone = nearbyItem->m_zoneState.m_zone;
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
    if (!candidates.size())
        return false;
    type_town* object = new type_town(properties, player, hasFort, m_nextObjectId++);
    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    addObject(object, position);
    entrance = position;
    entrance.m_x -= trigger.m_x;
    entrance.m_y -= trigger.m_y;
    m_roadTargets.push_back(entrance);
    ++entrance.m_y;
    TRmgMapItem* item = m_map.getMapItem(entrance);
    item->setPathClearance(1);
    return true;
}

bool type_random_map_generator::tryPlacePrimaryTown(
    TRmgZone* zone, int alignment, int player, unsigned char hasFort)
{
    if (alignment == eTownNeutral)
        return false;
    TRmgTemplateZone* slot = zone->m_templateZone;
    TRmgMapPosition position = zone->m_levelPosition;
    std::vector<TRmgMapPosition> candidates;
    int zoneIndex = slot->m_zoneIndex;
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    int bestDistance = 32000;
    TRmgMapPosition nearby;
    nearby.m_z = position.m_z;
    TRmgZoneBounds bounds = zone->m_bounds;
    for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
        for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
            if (getMapItem(nearby)->m_zoneState.m_zone != zoneIndex)
                continue;
            int dy = nearby.m_y - position.m_y;
            int dx = nearby.m_x - position.m_x;
            int distance = dx * dx + dy * dy;
            if (distance <= bestDistance && m_map.canPlaceObject(properties, nearby, zone)) {
                if (distance < bestDistance) {
                    bestDistance = distance;
                    candidates.clear();
                }
                candidates.push_back(nearby);
            }
        }
    }
    if (!candidates.size())
        return false;
    type_town* town = new type_town(properties, player, hasFort, m_nextObjectId++);
    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    addObject(town, position);
    TTilePoint trigger = prototype->getTriggerLoc();
    position -= TRmgPoint(trigger.x(), trigger.y());
    zone->m_primaryTownEntrance = position;
    zone->m_hasPrimaryTown = true;
    m_roadTargets.push_back(position);
    ++position.m_y;
    TRmgMapItem* item = m_map.getMapItem(position);
    item->setPathClearance(1);
    return true;
}

// A monster-free zone has no guard; other zones shift the map's strength.
int type_random_map_generator::getZoneGuardValue(const TRmgZone* zone, int value) const
{
    int strength = zone->m_templateZone->m_monsterStrength;
    if (!strength)
        return 0;
    strength += m_monsterStrength - RMG_ZONE_MONSTERS_AVERAGE;
    if (strength > RMG_STRONGEST_GUARD_STRENGTH) strength = RMG_STRONGEST_GUARD_STRENGTH;
    if (strength < 0) strength = 0;
    int guardValue = getRmgGuardValue(value, strength);
    return guardValue;
}

// Site selector called.
bool type_random_map_generator::placeMineSite(type_object* object,
    TRmgZone* zone, bool startingMine, int spacing)
{
    TRmgObjectPropertiesRef* properties = object->m_properties;
    TObjectType* prototype = properties->m_prototype;
    std::vector<TRmgMapPosition> candidates;
    TRmgZoneBounds bounds = zone->m_bounds;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    int bestObstacleFillCount = 0;
    int bestDistance = RMG_STARTING_MINE_MAXIMUM_SQUARED_DISTANCE;
    TRmgMapPosition targetAnchor;
    if (startingMine) {
        targetAnchor = zone->m_primaryTownEntrance;
        TTilePoint trigger = prototype->getTriggerLoc();
        targetAnchor += TRmgPoint(trigger.x(), trigger.y());
    }
    bounds.m_minimumY += prototype->getHeight() - 1;
    bounds.m_minimumX += prototype->getWidth() - 1;
    TRmgMapPosition position;
    position.m_z = zone->getLevelPosition().m_z;
    properties->buildOutline();
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            TRmgMapItem* item = getMapItem(position);
            if (item->m_zoneState.m_zone != zoneIndex || !m_map.canPlaceObject(properties, position, zone))
                continue;
            if (startingMine) {
                int dy = position.m_y - targetAnchor.m_y;
                int dx = position.m_x - targetAnchor.m_x;
                int distance = dx * dx + dy * dy;
                if (distance > bestDistance || distance < RMG_STARTING_MINE_MINIMUM_SQUARED_DISTANCE)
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
            int score = item->m_zoneState.m_objectDistance;
            if (score < spacing)
                continue;
            int obstacleFillCount = 0;
            for (unsigned int i = 0; i < properties->m_outline.size(); ++i) {
                TRmgPoint offset = properties->m_outline[i];
                int x = position.m_x + offset.m_x;
                int y = position.m_y + offset.m_y;
                if (x < 0 || x >= m_map.m_mapWidth || y < 0 || y >= m_map.m_mapHeight || y > position.m_y)
                    continue;
                TRmgMapItem* nearby = m_map.getMapItem(x, y, position.m_z);
                if (nearby->isPassable()
                    && nearby->hasObstacleFill())
                    ++obstacleFillCount;
            }
            if (obstacleFillCount > 5)
                obstacleFillCount = 5;
            if (obstacleFillCount < bestObstacleFillCount)
                continue;
            if (obstacleFillCount > bestObstacleFillCount) {
                candidates.clear();
                bestObstacleFillCount = obstacleFillCount;
            }
            if (score > spacing) {
                spacing = score;
                candidates.clear();
            }
            candidates.push_back(position);
        }
    }
    if (!candidates.size())
        return false;
    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    addObject(object, position);
    return true;
}

// Retail bug: the entrance and resource strip use the trigger and width of the last
// scanned prototype, not the randomly selected mine prototype. The path reservation is
// the setPathClearance(1) call.
bool type_random_map_generator::tryPlaceMine(TRmgZone* zone,
    int resource, bool startingMine, int spacing)
{
    std::vector<TRmgObjectPropertiesRef*> candidates;
    int terrain = zone->m_terrain;
    TRmgObjectPropertiesRef* properties;
    // Const pointer selects the const isRecommendedTerrain overload.
    const TObjectType* prototype;
    for (unsigned i = 0; i < m_objectPrototypes[MINE].size(); ++i) {
        properties = m_objectPrototypes[MINE][i];
        prototype = properties->m_prototype;
        if (prototype->getExtra() == resource && prototype->isRecommendedTerrain(terrain))
            candidates.push_back(properties);
    }
    if (!candidates.size()) {
        for (unsigned i = 0; i < m_objectPrototypes[MINE].size(); ++i) {
            properties = m_objectPrototypes[MINE][i];
            prototype = properties->m_prototype;
            if (prototype->getExtra() == resource)
                candidates.push_back(properties);
        }
    }
    if (!candidates.size())
        return false;
    unsigned int selected = rand() % candidates.size();
    properties = candidates[selected];
    type_flaggable* mine = new type_flaggable(properties);
    if (!placeMineSite(mine, zone, startingMine, spacing)) {
        delete mine;
        return false;
    }
    int value;
    switch (resource) {
    case WOOD: case ORE: value = 1500; break;
    case GOLD: value = 7000; break;
    default: value = 3500; break;
    }
    int guardValue = getZoneGuardValue(zone, value);
    TRmgMapPosition entrance = mine->getPosition();
    TTilePoint trigger = prototype->getTriggerLoc();
    entrance.m_x -= trigger.m_x;
    entrance.m_y = entrance.m_y + 1 - trigger.m_y;
    TRmgMapItem* item = m_map.getMapItem(entrance);
    item->setPathClearance(1);
    if (guardValue > 0)
        placeGuard(guardValue, entrance);
    int placed = 0;
    TRmgObjectPropertiesRef* resourceProperties = selectObjectPrototype(terrain, RESOURCE, resource);
    if (!resourceProperties)
        return true;
    entrance = mine->getPosition();
    TRmgZoneBounds bounds;
    bounds.m_minimumY = max(entrance.m_y + 1, 0);
    bounds.m_maximumY = min(entrance.m_y + 2, m_map.getHeight());
    bounds.m_minimumX = max(entrance.m_x - static_cast<int>(prototype->getWidth()), 0);
    bounds.m_maximumX = min(entrance.m_x + 2, m_map.getWidth());
    TRmgMapPosition position;
    position.m_z = entrance.m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX && placed <= 2; ++position.m_x) {
            if (rand() % 2 == 0 && m_map.canPlaceObject(resourceProperties, position, zone)) {
                ++placed;
                addObject(new type_resource_lump(resourceProperties), position);
            }
        }
    }
    return true;
}

// The final threshold is an early return.
int getRmgGuardValue(int value, int strength)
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

void type_random_map_generator::placeExtraMines(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    unsigned char exhausted[NUM_RESOURCES];
    int total = 0;
    int product = 1;
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        int weight = slot->m_mineDensities[resource];
        if (weight <= 0) {
            exhausted[resource] = 1;
        } else {
            total += weight;
            exhausted[resource] = 0;
            product *= weight;
        }
    }
    if (!total)
        return;
    int spacing = sqrt(static_cast<double>(RMG_TOWN_AND_MINE_DENSITY_AREA / total));
    int increment[NUM_RESOURCES];
    int score[NUM_RESOURCES];
    for (resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (slot->m_mineDensities[resource] > 0) {
            increment[resource] = product / slot->m_mineDensities[resource];
            score[resource] = slot->m_mineCounts[resource] * increment[resource];
        }
    }
    while (1) {
        int selected = RMG_NO_CATEGORY;
        int best = 0;
        for (resource = 0; resource < NUM_RESOURCES; ++resource) {
            if (!exhausted[resource] && (selected == RMG_NO_CATEGORY || score[resource] < best)) {
                best = score[resource];
                selected = resource;
            }
        }
        if (selected == RMG_NO_CATEGORY)
            break;
        score[selected] += increment[selected];
        if (!tryPlaceMine(zone, selected, false, spacing))
            exhausted[selected] = 1;
    }
}

void type_random_map_generator::placeMines()
{
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        TRmgZone* zone = m_zones[index];
        TRmgTemplateZone* slot = zone->m_templateZone;
        for (int resource = 0; resource <= GOLD; ++resource) {
            bool startingMine = false;
            if ((resource == WOOD || resource == ORE)
                && (slot->m_kind == RMG_TEMPLATE_HUMAN || slot->m_kind == RMG_TEMPLATE_COMPUTER)
                && zone->m_hasPrimaryTown)
                startingMine = true;
            for (int mine = 0; mine < slot->m_mineCounts[resource]; ++mine) {
                if (!tryPlaceMine(zone, resource, startingMine, RMG_NO_SPACING))
                    break;
                startingMine = false;
            }
        }
        placeExtraMines(zone);
    }
    if (m_progress)
        m_progress->advance(3900);
}

// It returns null when no candidate survives, otherwise rand()%size selects
// a property reference.
TRmgObjectPropertiesRef* type_random_map_generator::selectObjectPrototype(
    int terrain, int objectType, int subtype)
{
    std::vector<TRmgObjectPropertiesRef*> candidates;
    for (unsigned int index = 0; index < m_objectPrototypes[objectType].size(); ++index) {
        TRmgObjectPropertiesRef* properties = m_objectPrototypes[objectType][index];
        const TObjectType* prototype = properties->m_prototype;
        if (prototype->getExtra() != subtype)
            continue;
        if (prototype->getSlotCategory() == eCategoryArtifact
            || prototype->getSlotCategory() == eCategoryTreasure) {
            if (terrain == eTerrainWater)
                continue;
        } else if (!prototype->getRecommendedTerrainMask().test(terrain)) {
            continue;
        }
        candidates.push_back(properties);
    }
    if (!candidates.size())
        return NULL;
    return candidates[rand() % candidates.size()];
}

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

// Weighted treasure selection returns a newly generated object and writes its
// value through argument four.
type_object* type_random_map_generator::createTreasureObject(TRmgZone* zone,
    int minimum, int maximum, int* value, bool primary,
    bool allowLinkedPlacement, bool compact,
    TRmgMapPosition position)
{
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    int totalWeight = 0;
    std::vector<type_treasure_def*> candidates;
    std::vector<TRmgObjectPropertiesRef*> properties;
    int bestValuePerCell = 0;
    type_treasure_def* definition;
    for (unsigned int index = 0; index < m_objectGenerators.size(); ++index) {
        definition = m_objectGenerators[index];
        int objectType = definition->m_objectType;
        if (!primary && akAdvObjectTypeTraits[objectType].m_blocksLanding
            && !akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            continue;
        if (!allowLinkedPlacement && definition->requiresLinkedPlacement())
            continue;
        if (m_objectCountByType[objectType] >= g_rmgMapObjectLimits[objectType])
            continue;
        if (zone->m_objectCountByType[objectType] >= g_rmgZoneObjectLimits[objectType])
            continue;
        int objectValue = definition->getValue(zone, this);
        if (objectValue < 0 || objectValue < minimum || objectValue > maximum)
            continue;
        TRmgObjectPropertiesRef* candidate = selectObjectPrototype(
            zone->getTerrain(), definition->getObjectType(), definition->getSubtype());
        if (!candidate)
            continue;
        if (position.m_x >= 0
            && m_map.isPlacementBlocked(candidate, position, zoneIndex, RMG_REJECT_OBSTACLE_ENTRANCES))
            continue;
        if (compact) {
            int valuePerCell = objectValue / countRmgOccupiedCells(candidate->m_prototype);
            if (valuePerCell < 3 * bestValuePerCell / 4)
                continue;
            if (bestValuePerCell < 3 * valuePerCell / 4) {
                totalWeight = 0;
                candidates.clear();
                properties.clear();
                bestValuePerCell = valuePerCell;
            }
        }
        totalWeight += definition->getDensity();
        candidates.push_back(definition);
        properties.push_back(candidate);
    }
    if (!candidates.size())
        return NULL;
    int selected = rand() % totalWeight;
    unsigned int selectedIndex;
    for (selectedIndex = 0; selectedIndex < candidates.size(); ++selectedIndex) {
        selected -= candidates[selectedIndex]->getDensity();
        if (selected < 0)
            break;
    }
    definition = candidates[selectedIndex];
    *value = definition->getValue(zone, this);
    return definition->generate(properties[selectedIndex], this, zone);
}

// The first object is centered in the temporary map; later objects use the
// fit helper. Generation and fit have independent three-attempt limits.
// Failed fits release the object before retrying; accepted values accumulate
// until the target or a small remainder stops us. One object pointer serves
// both phases, and the centered anchor is a TRmgPoint declared up front (no
// level store; its slot 0x60 lies above the first attempt's position).
int type_random_map_generator::fillTreasureGroup(TRmgZone* zone,
    TRmgTreasureGroup* group, bool compact, int value)
{
    int objectValue = 0;
    type_object* object;
    int total = 0;
    int attempts;
    TRmgPoint position;
    for (attempts = 0; attempts < RMG_TREASURE_ATTEMPTS; ++attempts) {
        TRmgMapPosition unspecified;
        unspecified.m_x = -1;
        unspecified.m_y = -1;
        unspecified.m_z = -1;
        object = createTreasureObject(zone, value / 4, value, &objectValue,
            true, true, compact, unspecified);
        if (object)
            break;
    }
    if (!object)
        return 0;
    TObjectType* prototype = object->m_properties->m_prototype;
    position.m_x = (group->m_map.m_mapWidth + static_cast<unsigned>(prototype->getWidth())) / 2;
    position.m_y = (group->m_map.m_mapHeight + static_cast<unsigned>(prototype->getHeight())) / 2;
    group->addObject(object, position);
    total += objectValue;
    while (total < value) {
        int remainder = value - total;
        if (remainder < RMG_TREASURE_MINIMUM_REMAINDER && remainder < total / 2)
            break;
        for (attempts = 0; attempts < RMG_TREASURE_ATTEMPTS; ++attempts) {
            int creationAttempts;
            for (creationAttempts = 0; creationAttempts < RMG_TREASURE_ATTEMPTS;
                 ++creationAttempts) {
                TRmgMapPosition unspecified;
                unspecified.m_x = -1;
                unspecified.m_y = -1;
                unspecified.m_z = -1;
                object = createTreasureObject(zone, remainder / 4, 5 * remainder / 4,
                    &objectValue, false, true, compact, unspecified);
                if (object)
                    break;
            }
            if (!object)
                break;
            if (group->tryAddObject(object))
                break;
            object->releaseReservation();
            delete object;
            object = NULL;
        }
        if (!object)
            break;
        total += objectValue;
    }
    group->updateBounds();
    return total;
}

bool type_random_map_generator::assembleTreasureGroup(TRmgZone* zone,
    TRmgTreasureGroup* group, bool compact, int minimum, int maximum)
{
    group->reset();
    int value = maximum <= minimum ? maximum : rand() % (maximum - minimum) + minimum;
    int totalValue = fillTreasureGroup(zone, group, compact, value);
    if (!totalValue)
        return false;
    int guardValue = getZoneGuardValue(zone, totalValue);
    if (guardValue > 0) {
        type_object* guard = createGuard(guardValue, zone);
        if (guard && !group->addGuard(guard)) {
            group->discard();
            delete guard;
            return false;
        }
    }
    group->traceOutline();
    group->markPlacementOutline();
    return true;
}

void TRmgMapItem::setTerrain(int terrain, int frame,
    unsigned char flipX, unsigned char flipY)
{
    m_tile.m_landType = terrain;
    m_tile.m_terrainFrame = frame;
    m_tileData.m_terrainFlipX = flipX;
    m_tileData.m_terrainFlipY = flipY;
}

// The second overload returns an iterator (int*) rather than void.

// The insertion calls these value-assignment loops.

// Its 0x4c-stride loop and calls to
// TRmgObjectPlacementRule::~TRmgObjectPlacementRule distinguish it from
// the separate pointer-vector destructor emitted by the rule loader.

// FilterZonePositions erases 12-byte positions through this forward copy.

// Group objects use local XY coordinates; committing replaces their level and applies group
// reservations to the destination map. Its earlier flags are copied back into the group's scratch
// map.
void type_random_map_generator::commitTreasureGroup(TRmgTreasureGroup* group,
    TRmgMapPosition position)
{
    group->m_position = position;
    for (unsigned int i = 0; i < group->m_objects.size(); ++i)
        addObject(group->m_objects[i], group->m_objects[i]->getPlacedGroupPosition(position));
    TRmgZoneBounds bounds;
    bounds.m_minimumX = max(0, -position.m_x);
    bounds.m_minimumY = max(0, -position.m_y);
    bounds.m_maximumX = min(group->m_map.m_mapWidth, m_map.m_mapWidth - position.m_x);
    bounds.m_maximumY = min(group->m_map.m_mapHeight, m_map.m_mapHeight - position.m_y);
    TRmgPoint point;
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            TRmgMapItem* destination = m_map.getMapItem(position + point);
            unsigned char obstacleFill = destination->hasObstacleFill();
            unsigned char pathClearance = destination->hasPathClearance();
            TRmgMapItem* source = group->m_map.getMapItem(point.m_x, point.m_y);
            if (destination->getLandType() != eTerrainWater
                && !source->hasPathClearance() && source->isPassable()
                && !source->isObjectEntrance()
                && destination->isPassable() && !destination->isObjectEntrance()) {
                destination->setPathClearance(0);
                if (source->hasObstacleFill())
                    destination->setObstacleFill(1);
            }
            // Copy the destination's earlier marks back to the group map.
            source->setObstacleFill(obstacleFill);
            source->setPathClearance(pathClearance);
        }
    }
    for (unsigned int objectIndex = 0; objectIndex < group->m_objects.size(); ++objectIndex)
        group->m_objects[objectIndex]->completePlacement();
}

bool type_random_map_generator::canPlaceTreasureGroup(TRmgTreasureGroup* group,
    TRmgMapPosition position, TRmgZone* zone)
{
    TRmgMapPosition workingPosition;
    TRmgZoneBounds bounds = group->m_bounds;
    int zoneIndex = zone->m_templateZone->m_zoneIndex;
    for (unsigned int i = 0; i < group->m_objects.size(); ++i) {
        type_object* object = group->m_objects[i];
        workingPosition = object->getPlacedGroupPosition(position);
        TRmgObjectPropertiesRef* properties = object->m_properties;
        if (m_map.isPlacementBlocked(properties, workingPosition, zoneIndex, RMG_REJECT_OBSTACLE_ENTRANCES))
            return false;
    }
    TRmgMapPosition scanPosition;
    if (group->m_hasGuard) {
        TRmgPoint localGuard = group->m_guardPosition;
        workingPosition = position + localGuard;
        if (workingPosition.getX() < 1 || workingPosition.getX() + 1 >= m_map.getWidth()
            || workingPosition.getY() < 1 || workingPosition.getY() + 1 >= m_map.getHeight())
            return false;
        scanPosition.m_z = workingPosition.m_z;
        for (scanPosition.m_x = workingPosition.getX() - 1; scanPosition.m_x <= workingPosition.getX() + 1; ++scanPosition.m_x) {
            for (scanPosition.m_y = workingPosition.getY() - 1; scanPosition.m_y <= workingPosition.getY() + 1; ++scanPosition.m_y) {
                TRmgMapItem* item = m_map.getMapItem(scanPosition);
                if (item->isObjectEntrance()
                    && item->getObjectType() == MONSTER)
                    return false;
            }
        }
    }
    int firstDirection = 0;
    int lastDirection = RMG_DIRECTION_COUNT;
    bool waterZone = zone->m_terrain == eTerrainWater;
    type_object* lastObject = group->m_objects.back();
    TObjectType* prototype = lastObject->m_properties->m_prototype;
    TTilePoint triggerCell = prototype->getTriggerLoc();
    TRmgPoint offset(triggerCell.x(), triggerCell.y());
    workingPosition = lastObject->getPosition();
    workingPosition -= offset;
    workingPosition.m_z = position.m_z;
    if (!akAdvObjectTypeTraits[prototype->getType()].m_enterableFromNorth) {
        firstDirection = RMG_DIRECTION_SOUTH_EAST;
        lastDirection = RMG_DIRECTION_SOUTH_WEST + 1;
    }
    int direction;
    for (direction = firstDirection; direction < lastDirection; ++direction) {
        scanPosition = workingPosition + g_rmgDirections[direction];
        TRmgMapItem* source = group->m_map.getMapItem(scanPosition.m_x, scanPosition.m_y);
        if (!source->hasPathClearance() || !source->isPassable() || source->isObjectEntrance()
            || !source->isPlacementOutline())
            continue;
        scanPosition.m_x += position.m_x;
        scanPosition.m_y += position.m_y;
        if (scanPosition.getX() < 0 || scanPosition.getX() >= m_map.getWidth()
            || scanPosition.getY() < 0 || scanPosition.getY() >= m_map.getHeight())
            continue;
        TRmgMapItem* destination = m_map.getMapItem(scanPosition);
        if ((destination->getLandType() == eTerrainWater) == waterZone
            && destination->isPassable()
            && !destination->isObjectEntrance() && destination->hasPathClearance())
            break;
    }
    if (direction == lastDirection)
        return false;
    int allowEntrances = group->objectsAllowEntrances() && !group->m_hasGuard;
    if (!m_map.hasConnectedOutline(group->m_outline, position, allowEntrances, zone, RMG_REQUIRE_PATH_CLEARANCE))
        return false;
    TRmgPoint point;
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            TRmgMapItem* source = group->m_map.getMapItem(point.m_x, point.m_y);
            if (!source->hasPathClearance()) {
                workingPosition = position + point;
                if (workingPosition.getX() < m_map.getWidth() && workingPosition.getY() < m_map.getHeight()
                    && m_map.getMapItem(workingPosition)->isObjectEntrance())
                    return false;
            }
        }
    }
    return true;
}

// Candidate placement consumes the group and zone plus its spacing limit.
// Native controls cover ordered lookups, live post-fit score reads, cached
// bounds/zone identity and random tie order. As in the town placers. The
// translated centre is a named position; the unnamed temporary multiplies
// level by height. A candidate position is where the group map's origin O
// lands, so group cell g goes to position + g. Its occupied bounds (#) must
// fit the zone bounds, and the object distance under their centre c must
// reach the spacing. North is up:
//   O . . . . .
//   . . # # # .
//   . . # c # .
//   . . # # # .
bool type_random_map_generator::placeTreasureGroup(TRmgTreasureGroup* group,
    TRmgZone* zone, int spacing)
{
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    std::vector<TRmgMapPosition> candidates;
    TRmgZoneBounds bounds = zone->m_bounds;
    TRmgZoneBounds groupBounds = group->m_bounds;
    TRmgMapPosition position;
    position.m_z = zone->getLevelPosition().m_z;
    bounds.m_maximumX -= groupBounds.m_maximumX - 1;
    bounds.m_maximumY -= groupBounds.m_maximumY - 1;
    bounds.m_minimumX -= groupBounds.m_minimumX;
    bounds.m_minimumY -= groupBounds.m_minimumY;
    TRmgPoint center;
    center.m_x = (groupBounds.m_maximumX + groupBounds.m_minimumX) / 2;
    center.m_y = (groupBounds.m_maximumY + groupBounds.m_minimumY) / 2;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            TRmgMapPosition centerPosition = position + center;
            TRmgMapItem* item = m_map.getMapItem(centerPosition);
            if (item->m_zoneState.m_zone == zoneIndex && item->m_zoneState.m_objectDistance >= spacing
                && canPlaceTreasureGroup(group, position, zone)) {
                if (item->m_zoneState.m_objectDistance > spacing) {
                    spacing = item->m_zoneState.m_objectDistance;
                    candidates.clear();
                }
                candidates.push_back(position);
            }
        }
    }
    if (candidates.size() == 0)
        return false;
    unsigned int selected = rand() % candidates.size();
    position = candidates[selected];
    commitTreasureGroup(group, position);
    return true;
}

void type_random_map_generator::placeZoneTreasures(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    TRmgTreasureGroup group;
    unsigned char finished[RMG_TREASURE_BAND_COUNT];
    int density = 0;
    int product = 1;
    for (int band = 0; band < RMG_TREASURE_BAND_COUNT; ++band) {
        if (slot->m_treasure[band].m_maximum >= RMG_TREASURE_MINIMUM_VALUE && slot->m_treasure[band].m_density > 0) {
            finished[band] = 0;
            density += slot->m_treasure[band].m_density;
            product *= slot->m_treasure[band].m_density;
        } else {
            finished[band] = 1;
        }
    }
    if (density == 0)
        return;
    int spacing;
    if (zone->m_terrain == eTerrainWater)
        spacing = static_cast<int>(sqrt(static_cast<double>(RMG_WATER_TREASURE_DENSITY_AREA / density)));
    else
        spacing = static_cast<int>(sqrt(static_cast<double>(RMG_LAND_TREASURE_DENSITY_AREA / density)));
    int count[RMG_TREASURE_BAND_COUNT];
    memset(count, 0, sizeof(count));
    int step[RMG_TREASURE_BAND_COUNT];
    for (band = 0; band < RMG_TREASURE_BAND_COUNT; ++band) {
        if (slot->m_treasure[band].isActive())
            step[band] = product / slot->m_treasure[band].m_density;
    }
    for (;;) {
        int selected = RMG_NO_CATEGORY;
        int minimumCount = 0;
        for (band = 0; band < RMG_TREASURE_BAND_COUNT; ++band) {
            if (!finished[band] && (selected == RMG_NO_CATEGORY || count[band] < minimumCount)) {
                minimumCount = count[band];
                selected = band;
            }
        }
        if (selected == RMG_NO_CATEGORY)
            break;
        count[selected] += step[selected];
        int attempt;
        for (attempt = 0; attempt < RMG_TREASURE_ATTEMPTS; ++attempt) {
            if (assembleTreasureGroup(zone, &group, false, slot->m_treasure[selected].m_minimum,
                    slot->m_treasure[selected].m_maximum)) {
                if (placeTreasureGroup(&group, zone, spacing))
                    break;
                group.discard();
            }
        }
        if (attempt < RMG_TREASURE_ATTEMPTS)
            continue;
        for (attempt = 0; attempt < RMG_TREASURE_ATTEMPTS; ++attempt) {
            if (assembleTreasureGroup(zone, &group, true, slot->m_treasure[selected].m_minimum,
                    slot->m_treasure[selected].m_maximum)) {
                if (placeTreasureGroup(&group, zone, spacing))
                    break;
                group.discard();
            }
        }
        if (attempt == RMG_TREASURE_ATTEMPTS)
            finished[selected] = 1;
    }
}

// Tallies the zones holding a primary town, overall and by alignment, for
// the treasure and connection passes.
void type_random_map_generator::countPrimaryTownZones()
{
    memset(m_primaryTownZoneCountsByAlignment, 0, sizeof(m_primaryTownZoneCountsByAlignment));
    m_primaryTownZoneCount = 0;
    for (unsigned int zone = 0; zone < m_zones.size(); ++zone) {
        if (m_zones[zone]->m_hasPrimaryTown) {
            ++m_primaryTownZoneCountsByAlignment[m_zones[zone]->m_alignment];
            ++m_primaryTownZoneCount;
        }
    }
}

// Complete's road-target pass invokes this flood once for each prospective
// source. Worklist push_back/pop_back restore the outer container
// boundaries; flattening them into insert/erase is lower. The shared
// by-value predecessor setter restores the separate coordinate snapshot
// before the cost store. One next position, cell and cost serve the entrance
// arms and the neighbour relaxation, and the two monolith arms share their
// subtype, index and destination, all declared at function scope. Each
// monolith arm forms its cost between the position copy and the cell lookup.
// The entrance test reads one traits reference, like the neighbour test. The
// neighbour step is a separate value chosen by an if/else.
void type_random_map_generator::buildRoadCostMap(TRmgMapPosition position)
{
    std::vector<TRmgMapPosition> openPositions;
    std::vector<int> openCosts;
    TRmgMapPosition nextPosition;
    TRmgMapItem* nextMapItem;
    int nextCost;
    int subtype;
    int i;
    type_object* destination;

    openPositions.push_back(position);
    openCosts.push_back(0);

    TRmgMapItem* mapItem = m_map.getMapItem(position);
    mapItem->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));

    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();

        mapItem = m_map.getMapItem(position);
        int positionCost = mapItem->m_movement.m_cost;
        // Kept a byte: as bool the game build of this function drops.
        unsigned char currentHasRoad = mapItem->m_tile.m_roadType != 0;
        int direction = RMG_DIRECTION_COUNT;
        unsigned char objectEntrance = mapItem->isObjectEntrance();

        if (objectEntrance) {
            int objectType = mapItem->getObjectType();
            const TAdvObjectTraits& traits = akAdvObjectTypeTraits[objectType];
            if (!traits.m_enterableFromNorth && !traits.m_clearedOnVisit)
                direction = RMG_FIRST_NORTHERN_DIRECTION;

            switch (objectType) {
            case LITH_ONEWAY_ENTRANCE:
            case LITH_ONEWAY_EXIT: {
                subtype = mapItem->getObject(0)->m_properties->m_prototype->getExtra();
                for (i = 0; i < m_monolithsOneWay.size(); ++i) {
                    destination = m_monolithsOneWay[i];
                    if (destination->m_properties->m_prototype->getExtra() != subtype)
                        continue;

                    nextPosition = destination->m_position;
                    nextCost = positionCost + RMG_ROAD_MONOLITH_COST;
                    nextMapItem = m_map.getMapItem(nextPosition);
                    if (nextMapItem->m_movement.m_cost <= nextCost)
                        continue;

                    nextMapItem->setMovementCost(nextCost, position);
                    insertRmgWorkItem(
                        openPositions, openCosts, nextPosition, nextCost);
                }
                break;
            }

            case LITH_TWOWAY: {
                subtype = mapItem->getObject(0)->m_properties->m_prototype->getExtra();
                for (i = 0; i < m_monolithsTwoWay.size(); ++i) {
                    destination = m_monolithsTwoWay[i];
                    if (destination->m_properties->m_prototype->getExtra() != subtype)
                        continue;

                    nextPosition = destination->m_position;
                    nextCost = positionCost + RMG_ROAD_MONOLITH_COST;
                    nextMapItem = m_map.getMapItem(nextPosition);
                    if (nextMapItem->m_movement.m_cost <= nextCost)
                        continue;

                    nextMapItem->setMovementCost(nextCost, position);
                    insertRmgWorkItem(
                        openPositions, openCosts, nextPosition, nextCost);
                }
                break;
            }

            case UNDERGROUND_GATE: {
                nextPosition = position;
                nextPosition.m_z = 1 - position.m_z;
                nextMapItem = m_map.getMapItem(nextPosition);
                nextCost = positionCost + RMG_ROAD_GATE_COST;
                if (nextCost < nextMapItem->m_movement.m_cost) {
                    nextMapItem->setMovementCost(nextCost, position);
                    insertRmgWorkItem(
                        openPositions, openCosts,
                        nextPosition, nextCost);
                }
                break;
            }
            }
        }

        while (direction--) {
            nextPosition = position + g_rmgDirections[direction];

            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.getWidth()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.getHeight())
                continue;

            nextMapItem = m_map.getMapItem(nextPosition);
            if (nextMapItem->getLandType() == eTerrainWater
                || !nextMapItem->isPassable())
                continue;

            unsigned char nextObjectEntrance =
                nextMapItem->isObjectEntrance();
            if (nextObjectEntrance) {
                int objectType = nextMapItem->getObjectType();
                const TAdvObjectTraits& traits = akAdvObjectTypeTraits[objectType];
                if (traits.m_blocksLanding && !traits.m_clearedOnVisit)
                    continue;
                if (!traits.m_enterableFromNorth && !traits.m_clearedOnVisit
                    && direction > RMG_DIRECTION_EAST && direction < RMG_DIRECTION_WEST)
                    continue;
            }

            int stepCost;
            if (currentHasRoad && nextMapItem->m_tile.m_roadType)
                stepCost = RMG_ROAD_ALONG_ROAD_COST;
            else
                stepCost = RMG_ROAD_OFF_ROAD_COST;
            if (direction & 1)
                stepCost *= RMG_ROAD_DIAGONAL_FACTOR;
            nextCost = positionCost + stepCost;

            if (nextCost >= nextMapItem->m_movement.m_cost)
                continue;

            nextMapItem->setMovementCost(nextCost, position);
            insertRmgWorkItem(
                openPositions, openCosts, nextPosition, nextCost);
        }
    }
}

// This predecessor walk paints only same-level cardinal runs and restarts its
// map view at a diagonal or level transition. Reaching zero movement cost
// ends the walk and returns whether any painter was constructed.
bool type_random_map_generator::paintRoad(TRmgMapPosition position, int roadType)
{
    bool painted = false;
    for (;;) {
        int level = position.m_z;
        type_random_map levelMap(m_map.getMapItem(0, 0, level),
            m_map.getWidth(), m_map.getHeight());
        TRmgMapPosition previous = position;
        while (1) {
            TRmgMapItem* existing = m_map.getMapItem(position);
            if (existing->m_tile.m_roadType != roadType)
                break;
            if (existing->m_movement.m_cost == 0)
                return painted;
            previous = position;
            position = existing->m_previousTile;
        }
        if (position.m_z == level) {
            position = previous;
            type_road_map adapter(&levelMap);
            TRoadPlacementOp painter(
                &adapter, roadType, TTilePoint(position.getX(), position.getY()));
            painted = true;
            for (;;) {
                TRmgMapItem* item = m_map.getMapItem(position);
                if (item->m_movement.m_cost == 0)
                    return painted;
                position = item->m_previousTile;
                if (position.m_z != level
                    || (previous.m_x != position.m_x && previous.m_y != position.m_y))
                    break;
                painted = true;
                painter.m_walker.drawTo(TTilePoint(position.getX(), position.getY()));
                previous = position;
            }
        }
    }
}

// The river and road callers share the invalid-predecessor constructor,
// GetMapItem(0, 0), and whole-map cost reset. This ordinary helper preserves
// those source calls. The dimensions are read through the map accessors into
// width and height locals before the width * height * levels product.
void type_random_map_generator::resetMovementCosts()
{
    TRmgMapPosition resetPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION);
    TRmgMapItem* mapItem = m_map.getMapItem(0, 0);
    int width = m_map.getWidth();
    int height = m_map.getHeight();
    int mapItemCount = width * height * m_map.getNumberLevels();
    while (mapItemCount--) {
        mapItem->resetMovement(resetPosition);
        ++mapItem;
    }
}

// A successful draw changes traversal costs for subsequent targets. Exact
// with a copied destination and the shared scalar-volume reset. A
// destination reference leaves different register homes.
void type_random_map_generator::createRoads()
{
    int roadType = rand() % RMG_ROAD_TYPE_COUNT + eRoadDirt;
    // Retail bug: with no road target, size() - 1 wraps.
    for (unsigned int first = 0; first < m_roadTargets.size() - 1; ++first)
    {
        TRmgMapPosition source = m_roadTargets[first];
        resetMovementCosts();
        buildRoadCostMap(source);
        for (unsigned int second = first + 1; second < m_roadTargets.size(); ++second) {
            TRmgMapPosition destination = m_roadTargets[second];
            if (m_map.getMapItem(destination)->m_movement.m_cost <= RMG_REACHED_COST_LIMIT
                && paintRoad(destination, roadType)
                && second < m_roadTargets.size() - 1) {
                resetMovementCosts();
                buildRoadCostMap(source);
                if (m_progress)
                    m_progress->advance(1000);
            }
        }
        if (m_progress)
            m_progress->advance(1000);
    }
}

// This search omits the outlet search's near-river and direction vetoes. Its
// targets include existing rivers and the natural objects marked as joins. An
// invalid position is constructed and then copied to a separate formal before
// the cost/predecessor writes: setMovementCost. The open-list test is size() >
// 0. The neighbour bounds and painter points read through the point accessors,
// as in markRiverCoastTarget.
void type_random_map_generator::createRiverToJoin(TRmgMapPosition source)
{
    resetMovementCosts();
    std::vector<TRmgMapPosition> openPositions;
    std::vector<int> openCosts;
    openPositions.push_back(source);
    openCosts.push_back(0);
    TRmgMapItem* mapItem = m_map.getMapItem(source);
    mapItem->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    bool sourceIsSnow;
    int riverType;
    if (mapItem->getLandType() == eTerrainSnow) {
        sourceIsSnow = true;
        riverType = eRiverIcy;
    } else {
        sourceIsSnow = false;
        riverType = eRiverClear;
    }
    TRmgMapPosition position;
    TRmgMapPosition nextPosition;
    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();
        mapItem = m_map.getMapItem(position);
        int positionCost = mapItem->m_movement.m_cost;
        for (int direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nextPosition = position + g_rmgDirections[direction];
            if (nextPosition.getX() < 0 || nextPosition.getX() >= m_map.getWidth()
                || nextPosition.getY() < 0 || nextPosition.getY() >= m_map.getHeight())
                continue;
            mapItem = m_map.getMapItem(nextPosition);
            if (mapItem->getLandType() == eTerrainWater
                || mapItem->getLandType() == eTerrainRock
                || (mapItem->getLandType() == eTerrainSnow) != sourceIsSnow)
                continue;
            int nextCost = positionCost + (rand() & 31) + 1;
            if (mapItem->m_tile.m_roadType)
                nextCost += 30;
            if (nextCost >= mapItem->m_movement.m_cost)
                continue;
            mapItem->setMovementCost(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
            if (mapItem->isRiverJoinTarget()) {
                openPositions.clear();
                break;
            }
        }
    }
    // Retail bug: tests the last inspected tile, as in createRiverToOutlet.
    if (!mapItem->isRiverJoinTarget())
        return;
    type_random_map levelMap(m_map.getMapItem(0, 0, nextPosition.m_z),
        m_map.getWidth(), m_map.getHeight());
    type_river_map mapAdapter(&levelMap);
    TRiverPlacementOp riverPainter(
        &mapAdapter, riverType, TTilePoint(nextPosition.getX(), nextPosition.getY()));
    while (mapItem->m_movement.m_cost > 0) {
        position = mapItem->m_previousTile;
        mapItem = m_map.getMapItem(position);
        riverPainter.m_walker.drawTo(TTilePoint(position.getX(), position.getY()));
    }
}

// Three water cells across the shore, three dry entrance-free cells beside
// them, then four cells inland.
void type_random_map_generator::markRiverCoastTarget(TRmgMapPosition position, int direction)
{
    TRmgMapPosition point = position + g_rmgDirections[(direction + 2) & 7];
    TRmgPoint step = g_rmgDirections[(direction - 2) & 7];
    TRmgMapItem* item;
    for (int waterCount = 0; waterCount < 3; ++waterCount) {
        if (point.getX() < 0 || point.getX() > m_map.getWidth()
            || point.getY() < 0 || point.getY() >= m_map.getHeight())
            return;
        item = m_map.getMapItem(point);
        if (item->getLandType() != eTerrainWater)
            return;
        point += step;
    }
    point = position + g_rmgDirections[(direction + 1) & 7];
    for (int dryCount = 0; dryCount < 3; ++dryCount) {
        if (point.getX() < 0 || point.getX() > m_map.getWidth()
            || point.getY() < 0 || point.getY() >= m_map.getHeight())
            return;
        item = m_map.getMapItem(point);
        if (item->getLandType() == eTerrainWater || item->isObjectEntrance())
            return;
        point += step;
    }
    step = g_rmgDirections[direction];
    point = position + step;
    for (int inlandCount = 0; inlandCount < 4; ++inlandCount) {
        if (point.getX() < 0 || point.getX() > m_map.getWidth()
            || point.getY() < 0 || point.getY() >= m_map.getHeight())
            return;
        item = m_map.getMapItem(point);
        if (item->getLandType() == eTerrainWater || item->isObjectEntrance())
            return;
        point += step;
    }
    item->m_tileData.m_blockedDirections |= 1 << (((direction - 4) >> 1) & 3);
    item->m_tileData.m_riverOutletTarget = 1;
}

void type_random_map_generator::markRiverOutletTargets()
{
    TRmgMapPosition position;
    TRmgMapItem* item = m_map.m_mapItems;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x, ++item) {
                if (item->getLandType() == eTerrainWater) {
                    for (int direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP)
                        markRiverCoastTarget(position, direction);
                }
            }
        }
    }
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y) {
            item = m_map.getMapItem(0, position.m_y, position.m_z);
            item->m_tileData.m_riverOutletTarget = 1;
            item = m_map.getMapItem(m_map.m_mapWidth - 1, position.m_y, position.m_z);
            item->m_tileData.m_riverOutletTarget = 1;
        }
        for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x) {
            item = m_map.getMapItem(position.m_x, 0, position.m_z);
            item->m_tileData.m_riverOutletTarget = 1;
            item = m_map.getMapItem(position.m_x, m_map.m_mapHeight - 1, position.m_z);
            item->m_tileData.m_riverOutletTarget = 1;
        }
    }
    if (m_progress)
        m_progress->advance(1000);
}

// The bounds test and map view read the dimensions through the map's
// accessors, as createRiverToJoin does. The delta prototype filter calls
// bitset::test. Reading the neighbour, delta and painter coordinates through
// the point accessors (as markRiverCoastTarget does) restores the bounds-loop
// position constructor; the delta block's drawTo back to the outlet keeps
// fields. The river delta is placed at a translated outlet; its step then
// translates the saved outlet (`position`, slot 0x1ac). The offset table is
// therefore a TRmgPoint array.
void type_random_map_generator::createRiverToOutlet(TRmgMapPosition source)
{
    resetMovementCosts();

    TRmgMapPosition position(-1, -1, -1);
    TRmgMapPosition nextPosition;
    int direction;

    TRmgMapItem* mapItem;

    std::vector<TRmgMapPosition> openPositions;
    std::vector<int> openCosts;

    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.getMapItem(source);
    mapItem->setMovementCost(0, position);

    bool sourceIsSnow;
    int riverType;
    if (mapItem->getLandType() == eTerrainSnow) {
        sourceIsSnow = true;
        riverType = 2;
    } else {
        sourceIsSnow = false;
        riverType = 1;
    }

    --source.m_y;
    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.getMapItem(source);
    mapItem->setMovementCost(0, position);

    ++source.m_x;
    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.getMapItem(source);
    mapItem->setMovementCost(0, position);

    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();

        mapItem = m_map.getMapItem(position);
        int positionCost = mapItem->m_movement.m_cost;
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nextPosition = position + g_rmgDirections[direction];

            if (!contains(nextPosition))
                continue;

            mapItem = m_map.getMapItem(nextPosition);
            if (mapItem->getLandType() == eTerrainWater
                || mapItem->getLandType() == eTerrainRock
                || mapItem->isNearRiver()
                || (mapItem->getLandType() == eTerrainSnow) != sourceIsSnow)
                continue;

            int nextCost = positionCost + (rand() & 31) + 1;
            if (mapItem->m_tile.m_roadType)
                nextCost += 30;

            if (nextCost >= mapItem->m_movement.m_cost)
                continue;

            int oppositeDirection = ((direction - 4) >> 1) & 3;
            if (mapItem->m_tileData.m_blockedDirections
                & (1 << oppositeDirection))
                continue;

            mapItem->setMovementCost(nextCost, position);
            insertRmgWorkItem(
                openPositions, openCosts, nextPosition, nextCost);

            if (mapItem->isRiverOutletTarget()) {
                openPositions.clear();
                break;
            }
        }
    }

    // Retail bug: tests the last inspected tile, even an unreached one.
    if (!mapItem->isRiverOutletTarget())
        return;

    position = nextPosition;
    mapItem->m_tileData.m_riverOutletTarget = 1;

    type_random_map levelMap(m_map.getMapItem(0, 0, position.m_z),
        m_map.getWidth(), m_map.getHeight(), 1);
    type_river_map mapAdapter(&levelMap);
    TRiverPlacementOp riverPainter(
        &mapAdapter, riverType, TTilePoint(position.getX(), position.getY()));

    if (mapItem->m_tileData.m_blockedDirections) {
        for (direction = 0; direction < RMG_CARDINAL_DIRECTION_COUNT; ++direction) {
            if (mapItem->m_tileData.m_blockedDirections & (1 << direction))
                break;
        }

        // The guarded initializer registers atexit, the table's empty cleanup right after this function in
        // rmg's contribution.

        static TRmgPoint riverDeltaOffsets[4] = {
            TRmgPoint(4, 1),
            TRmgPoint(1, 4),
            TRmgPoint(-2, 1),
            TRmgPoint(1, -2)
        };

        int deltaIndex = sourceIsSnow
            ? g_rmgSnowRiverDeltaIndex[direction]
            : g_rmgLandRiverDeltaIndex[direction];
        int landType = mapItem->getLandType();
        int prototypeIndex = 0;
        for (; prototypeIndex < m_objectPrototypes[TERRAIN_RIVER_DELTA].size();
             ++prototypeIndex) {
            TRmgObjectPropertiesRef* properties =
                m_objectPrototypes[TERRAIN_RIVER_DELTA][prototypeIndex];
            const TObjectType* prototype = properties->m_prototype;
            if (prototype->isRecommendedTerrain(landType)
                && deltaIndex-- == 0)
                break;
        }

        if (prototypeIndex == m_objectPrototypes[TERRAIN_RIVER_DELTA].size())
            return;

        type_object* riverDelta = new type_object(
            m_objectPrototypes[TERRAIN_RIVER_DELTA][prototypeIndex]);
        nextPosition = nextPosition + riverDeltaOffsets[direction];
        addObject(riverDelta, nextPosition);

        nextPosition = position + g_rmgDirections[direction * 2];
        riverPainter.m_walker.drawTo(TTilePoint(nextPosition.getX(), nextPosition.getY()));
        mapItem = m_map.getMapItem(nextPosition);
        mapItem->m_tileData.m_riverOutletTarget = 1;

        riverPainter.m_walker.drawTo(TTilePoint(position.getX(), position.getY()));
        mapItem = m_map.getMapItem(position);
    }

    while (mapItem->m_movement.m_cost > 0) {
        position = mapItem->m_previousTile;
        mapItem = m_map.getMapItem(position);
        mapItem->m_tileData.m_riverOutletTarget = 1;
        riverPainter.m_walker.drawTo(TTilePoint(position.getX(), position.getY()));
    }
}

void type_random_map_generator::markRiverJoinTargets()
{
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        type_object* object = m_objects[index];
        TObjectType* prototype = object->m_properties->m_prototype;
        if (prototype->getType() == TERRAIN_MOUNTAIN
            || prototype->getType() == TERRAIN_LAKE
            || (prototype->getType() == MINE && prototype->getExtra() == GEMS)) {
            TRmgMapPosition position = object->m_position;
            int offsetX;
            int offsetY;
            if (prototype->hasTrigger()) {
                offsetX = prototype->getTriggerLoc().m_x;
                offsetY = prototype->getTriggerLoc().m_y;
            } else {
                offsetX = static_cast<unsigned int>(prototype->getWidth()) / 2;
                offsetY = static_cast<unsigned int>(prototype->getHeight()) / 2;
            }
            position.m_x -= offsetX;
            position.m_y -= offsetY;
            if (position.m_x >= 0 && position.m_x < m_map.m_mapWidth
                && position.m_y >= 0 && position.m_y < m_map.m_mapHeight)
            {
                TRmgMapItem* item = m_map.getMapItem(position.m_x, position.m_y, position.m_z);
                item->m_tileData.m_riverJoinTarget = 1;
            }
        }
    }
    if (m_progress)
        m_progress->advance(1000);
}

void type_random_map_generator::createRivers()
{
    markRiverJoinTargets();
    markRiverOutletTargets();
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        type_object* object = m_objects[index];
        TObjectType* prototype = object->m_properties->m_prototype;
        if (prototype->getType() == WATER_WHEEL) {
            TTilePoint trigger = prototype->getTriggerLoc();
            TRmgMapPosition position = object->m_position;
            position.m_x -= trigger.m_x;
            position.m_y -= trigger.m_y;
            createRiverToJoin(position);
            position.m_x -= 2;
            createRiverToOutlet(position);
            if (m_progress)
                m_progress->advance(1000);
        }
    }
}

bool type_random_map_generator::generate()
{
    if (!m_templates.size())
        return false;
    unsigned int selected = rand() % m_templates.size();
    m_templateName = m_templates[selected]->m_name;
    char humanSlots[RMG_PLAYER_COUNT];
    memset(humanSlots, 0, sizeof(humanSlots));
    char allSlots[RMG_PLAYER_COUNT];
    memset(allSlots, 0, sizeof(allSlots));
    for (unsigned int zone = 0; zone < m_templates[selected]->m_zones.size(); ++zone) {
        TRmgTemplateZone* slot = m_templates[selected]->m_zones[zone];
        if (slot->m_kind == RMG_TEMPLATE_HUMAN) {
            humanSlots[slot->m_playerIndex] = 1;
            allSlots[slot->m_playerIndex] = 1;
        } else if (slot->m_kind == RMG_TEMPLATE_COMPUTER) {
            allSlots[slot->m_playerIndex] = 1;
        }
    }
    int player;
    for (player = 0; player < static_cast<int>(sizeof(m_playerIndexMap) / sizeof(m_playerIndexMap[0])); ++player)
        m_playerIndexMap[player] = -1;
    int players[RMG_PLAYER_COUNT];
    int count = 0;
    for (player = 0; player < RMG_PLAYER_COUNT; ++player)
        if (m_fixedHumanPlayers[player])
            players[count++] = player;
    for (player = 0; player < RMG_PLAYER_COUNT; ++player)
        if (!m_fixedHumanPlayers[player])
            players[count++] = player;
    int slot = 0;
    for (player = 0; player < m_humanPlayerCount; ++player) {
        while (slot < RMG_PLAYER_COUNT && !humanSlots[slot])
            ++slot;
        allSlots[slot] = 0;
        m_playerIndexMap[++slot] = players[player];
    }
    slot = 0;
    for (; player < m_humanPlayerCount + m_computerPlayerCount; ++player) {
        while (slot < RMG_PLAYER_COUNT && !allSlots[slot])
            ++slot;
        m_playerIndexMap[++slot] = players[player];
    }
    initializeZones(m_templates[selected]);
    for (int level = 0; level < m_map.m_numberLevels; ++level)
        buildZoneBoundaries(m_templates[selected], level);
    paintZoneTerrain();
    for (zone = 0; zone < m_zones.size(); ++zone)
        placePrimaryTown(m_zones[zone]);
    for (zone = 0; zone < m_zones.size(); ++zone)
        placeAdditionalTowns(m_zones[zone]);
    prepareZoneConnections();
    for (zone = 0; zone < m_zones.size(); ++zone)
        if (m_zones[zone]->m_templateZone->m_kind == RMG_TEMPLATE_JUNCTION
            && m_zones[zone]->m_terrain != eTerrainWater)
            prepareJunctionZone(m_zones[zone]);
    placeMines();
    countPrimaryTownZones();
    buildZoneConnectionPaths();
    for (zone = 0; zone < m_zones.size(); ++zone) {
        placeZoneTreasures(m_zones[zone]);
        if (m_progress)
            m_progress->advance(6900 / m_zones.size());
    }
    if (m_map.m_numberLevels > 1)
        decorateUnderground();
    m_map.markCoastalTiles();
    decorateMap();
    createRoads();
    createRivers();
    return true;
}

// Complete's random-map pipeline calls this routine immediately before the
// generated terrain/object stream is emitted. The format switch, description
// fragments, player records, team assignment. Typed scalar/string writes,
// shared bit encoding and dimension queries restore the pre-c_str width/level
// loads. The hero-flag inversion is an std::transform in this body; a
// separate wrapper and the open-coded final zero writes starve the artifact
// copy's test/set boundary. The editor writers now match all six mask sizes
// independently. The name and description are written as a length prefix and
// payload in line. The seven multibyte scalar writes use the little-endian
// writer. The fixed header uses the same scalar writer for its flags and
// difficulty. The empty spell and skill masks are temporaries.
void type_random_map_generator::writeMapHeader(TAbstractFile* outfile)
{
    writeLittleEndianValue<int>(outfile, getSerializedMapVersion());

    writeLittleEndianValue<char>(outfile, 1);

    writeLittleEndianValue<int>(outfile, m_map.getWidth());

    writeLittleEndianValue<char>(outfile, m_map.m_numberLevels > 1);

    std::string mapName(
        "Random Map");
    writeLittleEndianValue<int>(outfile, mapName.length());
    outfile->write(mapName.c_str(), mapName.length());

    // Retail bug: unchecked sprintf/strcat can overflow this buffer.
    char description[500];
    sprintf(
        description,
        "Map created by the Random Map Generator.  Template was %s, " "Random seed was %i, size %i, levels %i, humans %i, " "computers %i, water %s, monsters %i",
        m_templateName.c_str(),
        m_randomSeed,
        m_map.getWidth(),
        m_map.getNumberLevels(),
        m_humanPlayerCount,
        m_computerPlayerCount,
        g_rmgWaterNames[m_waterContent],
        m_monsterStrength);

    switch (m_mapVersion) {
    case RMG_MAP_RESTORATION_OF_ERATHIA:
        strcat(
            description,
            ", original map");
        break;
    case RMG_MAP_ARMAGEDDONS_BLADE:
        strcat(
            description,
            ", first expansion map");
        break;
    case RMG_MAP_SHADOW_OF_DEATH:
        strcat(
            description,
            ", second expansion map");
        break;
    }

    for (int descriptionPlayer = 0; descriptionPlayer < RMG_PLAYER_COUNT;
         ++descriptionPlayer) {
        if (m_fixedHumanPlayers[descriptionPlayer]) {
            strcat(
                description,
                ", ");
            strcat(description, g_rmgPlayerNames[descriptionPlayer]);
            strcat(
                description,
                " is human");
        }

        if (m_townChoices[descriptionPlayer] != -1) {
            strcat(
                description,
                ", ");
            strcat(description, g_rmgPlayerNames[descriptionPlayer]);
            strcat(
                description,
                " town choice is ");
            strcat(
                description,
                // Retail bug: preserve that description bug when another town was chosen.
                g_rmgTownNames[descriptionPlayer]);
        }
    }

    writeLittleEndianValue<int>(outfile, strlen(description));
    outfile->write(description, strlen(description));

    writeLittleEndianValue<char>(outfile, 1);
    if (m_mapVersion >= 1) {
        writeLittleEndianValue<char>(outfile, 0);
    }

    unsigned char canBeHuman[RMG_PLAYER_COUNT];
    unsigned char canBeComputer[RMG_PLAYER_COUNT];
    int legalAlignments[RMG_PLAYER_COUNT];
    unsigned char unusedPlayerFlags[RMG_PLAYER_COUNT];
    TRmgMapPosition mainTowns[RMG_PLAYER_COUNT];
    memset(canBeHuman, 0, sizeof(canBeHuman));
    memset(canBeComputer, 0, sizeof(canBeComputer));
    memset(legalAlignments, 0, sizeof(legalAlignments));
    memset(unusedPlayerFlags, 0, sizeof(unusedPlayerFlags));
    memset(mainTowns, 0, sizeof(mainTowns));
    int generatedHumanTowns = 0;
    for (unsigned int zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        TRmgZone* zone = m_zones[zoneIndex];
        TRmgTemplateZone* templateZone = zone->m_templateZone;
        int player = templateZone->m_playerIndex;
        if (player < 0)
            continue;

        player = m_playerIndexMap[player + 1];
        if (player < 0 || !zone->m_hasPrimaryTown)
            continue;

        if (templateZone->m_kind == RMG_TEMPLATE_HUMAN
            && !canBeHuman[player]) {
            ++generatedHumanTowns;
            canBeHuman[player] = 1;
            mainTowns[player] = zone->getPrimaryTownEntrance();
        }

        if (templateZone->m_kind == RMG_TEMPLATE_COMPUTER
            && !canBeComputer[player]) {
            canBeComputer[player] = 1;
            mainTowns[player] = zone->getPrimaryTownEntrance();
        }

        legalAlignments[player] |= 1 << zone->m_alignment;
    }

    generatedHumanTowns -= m_humanPlayerCount;
    int reversePlayer = 8;
    while (reversePlayer--) {
        if (canBeHuman[reversePlayer]
            && !m_fixedHumanPlayers[reversePlayer]
            && generatedHumanTowns > 0) {
            canBeComputer[reversePlayer] = 1;
            canBeHuman[reversePlayer] = 0;
            --generatedHumanTowns;
        }
    }

    m_computerPlayerCount = m_humanPlayerCount = 0;

    for (int serializedPlayer = 0; serializedPlayer < RMG_PLAYER_COUNT;
         ++serializedPlayer) {
        writeValue<char>(outfile, canBeHuman[serializedPlayer]);

        writeValue<char>(outfile, canBeHuman[serializedPlayer] || canBeComputer[serializedPlayer]);

        writeValue<char>(outfile, 0);

        if (m_mapVersion >= 2) {
            writeValue<char>(outfile, 0);
        }

        if (m_mapVersion >= 1) {
            writeLittleEndianValue<unsigned short>(outfile, legalAlignments[serializedPlayer]);
        } else {
            writeValue<char>(outfile, legalAlignments[serializedPlayer]);
        }

        writeValue<char>(outfile, 0);

        if (!canBeHuman[serializedPlayer]
            && !canBeComputer[serializedPlayer]) {
            writeValue<char>(outfile, 0);
        } else {
            if (canBeHuman[serializedPlayer])
                ++m_humanPlayerCount;
            else
                ++m_computerPlayerCount;

            writeValue<char>(outfile, 1);

            if (m_mapVersion >= 1) {
                writeValue<char>(outfile, 1);
                writeValue<char>(outfile, -1);
            }

            writeValue<char>(outfile, mainTowns[serializedPlayer].m_x);
            writeValue<char>(outfile, mainTowns[serializedPlayer].m_y);
            writeValue<char>(outfile, mainTowns[serializedPlayer].m_z);
        }

        writeValue<char>(outfile, 0);
        writeValue<char>(outfile, -1);

        if (m_mapVersion >= 1) {
            writeValue<char>(outfile, 0);
            writeLittleEndianValue<int>(outfile, 0);
        }
    }

    writeValue<char>(outfile, -1);
    writeValue<char>(outfile, -1);

    if (!m_computerTeamCount)
        m_computerTeamCount = m_computerPlayerCount;
    if (!m_humanTeamCount)
        m_humanTeamCount = m_humanPlayerCount;
    if (!m_computerPlayerCount)
        m_humanTeamCount = max(m_humanTeamCount, 2);

    if (m_humanTeamCount >= m_humanPlayerCount
        && m_computerTeamCount >= m_computerPlayerCount) {
        writeValue<char>(outfile, 0);
    } else {
        char teams[8];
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

        writeValue<char>(outfile, m_humanTeamCount + m_computerTeamCount);
        outfile->write(teams, sizeof(teams));
    }

    if (m_mapVersion >= 1) {
        std::bitset<kNumHeroes> availableHeroes;
        std::transform(m_disabledHeroes, m_disabledHeroes + kNumHeroes,
            bitset_iterator<kNumHeroes>(availableHeroes, 0),
            std::logical_not<unsigned char>());

        writePackedBits(outfile, availableHeroes);
    } else {
        std::bitset<kNumRoEHeroes> availableHeroes;
        std::transform(m_disabledHeroes, m_disabledHeroes + kNumRoEHeroes,
            bitset_iterator<kNumRoEHeroes>(availableHeroes, 0),
            std::logical_not<unsigned char>());

        writePackedBits(outfile, availableHeroes);
    }

    if (m_mapVersion >= 1) {
        writeLittleEndianValue<int>(outfile, 0);
    }
    if (m_mapVersion >= 2) {
        writeValue<char>(outfile, 0);
    }

    char reserved[31];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));

    std::bitset<kNumArtifacts> disabledArtifacts;
    for (int artifactIndex = 0; artifactIndex < kNumArtifacts; ++artifactIndex) {
        disabledArtifacts[artifactIndex] =
            akArtifactTraits[artifactIndex].m_comboType != -1;
    }
    disabledArtifacts[eArtifactArmageddonsBlade] = true;
    disabledArtifacts[eArtifactVialOfDragonBlood] = true;

    if (m_mapVersion >= 2) {
        writePackedBits(outfile, disabledArtifacts);
    } else if (m_mapVersion >= 1) {
        std::bitset<kNumABArtifacts> legacyDisabledArtifacts;
        std::copy(
            bitset_iterator<kNumArtifacts>(disabledArtifacts, 0),
            bitset_iterator<kNumArtifacts>(disabledArtifacts, 0) + kNumABArtifacts,
            bitset_iterator<kNumABArtifacts>(legacyDisabledArtifacts, 0));

        writePackedBits(outfile, legacyDisabledArtifacts);
    }

    if (m_mapVersion >= 2) {
        writePackedBits(outfile, std::bitset<kNumSpells>());

        writePackedBits(outfile, std::bitset<kNumSecSkills>());

        for (int hero = 0; hero < kNumHeroes; ++hero)
            writeValue<char>(outfile, 0);
    }
}

static void assignRmgTeams(
    int teamCount,
    int playerCount,
    int firstTeam,
    const unsigned char* players,
    char* teams)
{
    int playersPerTeam[RMG_PLAYER_COUNT];
    int team;

    for (team = 0; team < teamCount; ++team) {
        playersPerTeam[team] =
            playerCount / teamCount + (playerCount % teamCount > team);
    }

    for (int player = 0; player < RMG_PLAYER_COUNT; ++player) {
        if (!players[player])
            continue;

        int nonemptyTeams = 0;
        for (team = 0; team < teamCount; ++team) {
            if (playersPerTeam[team] > 0)
                ++nonemptyTeams;
        }

        int selected = rand() % nonemptyTeams;
        for (team = 0; team < teamCount; ++team) {
            if (playersPerTeam[team] > 0 && --selected < 0)
                break;
        }

        teams[player] = firstTeam + static_cast<char>(team);
        --playersPerTeam[team];
    }
}

void writeRmgObjectPrototype(TAbstractFile*, TObjectType*);

// Header, zero reserved count, every cell, prototype indices and records,
// then placed objects in two trait-ordered passes. Their first entries
// occupy reserved prototype slots 0 and 1; referenced prototypes start at
// slot 2. The final four-byte reserved field goes through a separate encoded
// slot, then the write count is tested before returning a byte. All call
// decisions and branch directions agree. Scalar/coordinate scopes, vector
// reference/pointer bindings, result forms, shared/function-scoped wire
// buffers, shared counter scopes, signedness, public begin/subscript access,
// const vector receivers and property references do not close it; no raw
// vector layout is used. The oracle also appends prototypes during
// serialization and rejects cached loop sizes, so those per-iteration size
// queries must remain live. writeValue<int> for the three counts and a
// signed bucket index are flat too.
bool type_random_map_generator::writeMap(TAbstractFile* outfile)
{
    TRmgMapPosition position;
    writeMapHeader(outfile);
    writeLittleEndianCopy<int>(outfile, 0);
    TRmgMapItem* item = m_map.m_mapItems;
    for (position.m_z = 0; position.m_z < m_map.m_numberLevels; ++position.m_z)
        for (position.m_y = 0; position.m_y < m_map.m_mapHeight; ++position.m_y)
            for (position.m_x = 0; position.m_x < m_map.m_mapWidth; ++position.m_x) {
                item->write(outfile);
                ++item;
            }
    int prototypeCount = 2;
    for (int type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (unsigned int index = 0; index < m_objectPrototypes[type].size(); ++index) {
            if (static_cast<int>(m_objectPrototypes[type][index]->m_refCount) > 0)
                m_objectPrototypes[type][index]->m_prototypeIndex = prototypeCount++;
        }
    writeLittleEndianCopy<int>(outfile, prototypeCount);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[RANDOM_MONSTER][0]->m_prototype);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[TERRAIN_HOLE][0]->m_prototype);
    for (int objectType = 0; objectType < ADVENTURE_OBJECT_TRAIT_COUNT; ++objectType)
        for (unsigned int prototype = 0; prototype < m_objectPrototypes[objectType].size(); ++prototype) {
            if (static_cast<int>(m_objectPrototypes[objectType][prototype]->m_refCount) > 0)
                writeRmgObjectPrototype(outfile, m_objectPrototypes[objectType][prototype]->m_prototype);
        }
    writeLittleEndianCopy<int>(outfile, m_objects.size());
    for (unsigned int first = 0; first < m_objects.size(); ++first) {
        type_object* object = m_objects[first];
        if (akAdvObjectTypeTraits[object->m_properties->m_prototype->getType()].m_isDecoration)
            object->write(outfile, m_mapVersion);
    }
    for (unsigned int second = 0; second < m_objects.size(); ++second) {
        type_object* object = m_objects[second];
        if (!akAdvObjectTypeTraits[object->m_properties->m_prototype->getType()].m_isDecoration)
            object->write(outfile, m_mapVersion);
    }
    if (m_progress)
        m_progress->advance(2000);
    bool complete = writeLittleEndianCopy<int>(outfile, 0) == sizeof(int);
    return complete;
}

// H3M stores each fixed 8x6 footprint in reverse row/column order, packed
// least-significant bit first. On the map that is reading order: North is up,
// numbers are bit indices, byte k holds row k and P is the object's position.
//    0  1 ..  6  7
//    8  9 .. 14 15
//   ..
//   40 41 .. 46  P   (bit 47)
// Both footprint passes restart the bit counter. Sharing its lifetime keeps
// the game exact.
void writeRmgObjectPrototype(TAbstractFile* outfile, TObjectType* prototype)
{
    unsigned char terrainMask[2];
    int nameLength = prototype->getImageName().size();
    writeValue<int>(outfile, nameLength);
    outfile->write(prototype->getImageName().c_str(), nameLength);
    int bit;
    int x;
    int y;
    unsigned char mask[OBJECT_MASK_HEIGHT];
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
    terrainMask[0] = 0;
    terrainMask[1] = 0;
    int terrain;
    for (terrain = 0; terrain < kNumTerrainTypes; ++terrain)
        if (prototype->_m_terrainMask.test(terrain))
            terrainMask[terrain / 8] |= 1 << (terrain % 8);
    outfile->write(terrainMask, sizeof(terrainMask));
    terrainMask[0] = 0;
    terrainMask[1] = 0;
    for (terrain = 0; terrain < kNumTerrainTypes; ++terrain)
        if (prototype->getRecommendedTerrainMask().test(terrain))
            terrainMask[terrain / 8] |= 1 << (terrain % 8);
    outfile->write(terrainMask, sizeof(terrainMask));
    writeValue<int>(outfile, prototype->getType());
    writeValue<int>(outfile, prototype->getExtra());
    writeValue<char>(outfile, static_cast<char>(prototype->getSlotCategory()));
    writeValue<char>(outfile, prototype->getBUnderlay());
    int reserved[4];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

int type_random_map_generator::selectPrisonHero()
{
    int available = 0;
    int hero;
    for (hero = (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE ? RMG_PRISON_HERO_COUNT : kNumRoEHeroes) - 1; hero >= 0; --hero) {
        if (!m_disabledHeroes[hero])
            ++available;
    }
    if (!available)
        return eHeroNone;

    int selected = rand() % available;
    for (hero = (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE ? RMG_PRISON_HERO_COUNT : kNumRoEHeroes) - 1; hero >= 0; --hero) {
        if (!m_disabledHeroes[hero]) {
            --selected;
            if (selected < 0)
                break;
        }
    }
    m_disabledHeroes[hero] = 1;
    return hero;
}

// Quest-group placement calls this one-zone member. The template connection
// vector has 0x1c-byte records; each destination's leading index selects
// the generated zone. The search compares the live relaxed distance and is
// spelled here, as in propagateZoneDistances. The score goes through
// TRmgZone's accessors.
void type_random_map_generator::calculateQuestZoneDistances(TRmgZone* origin)
{
    std::vector<TRmgZone*> pending;
    unsigned int index;
    for (index = 0; index < m_zones.size(); ++index)
        m_zones[index]->setQuestPlacementScore(RMG_QUEST_UNREACHED_DISTANCE);
    origin->setQuestPlacementScore(0);
    pending.push_back(origin);
    while (pending.size() > 0) {
        TRmgZone* current = pending.back();
        pending.pop_back();
        TRmgTemplateZone* slot = current->getTemplateZone();
        int distance = current->getQuestPlacementScore() + 1;
        for (index = 0; index < slot->m_connections.size(); ++index) {
            TRmgZone* next = m_zones[slot->m_connections[index].m_destination->m_zoneIndex];
            if (next->getQuestPlacementScore() > distance) {
                next->setQuestPlacementScore(distance);
                int last = pending.size();
                int first = 0;
                int middle;
                while (1) {
                    middle = (last + first) >> 1;
                    if (last <= first)
                        break;
                    if (distance < pending[middle]->getQuestPlacementScore())
                        first = middle + 1;
                    else
                        last = middle;
                }
                pending.insert(pending.begin() + middle, next);
            }
        }
    }
}

// The quest-artifact worker's call passes its hut group and original zone.
// Distances become randomized ascending priorities; junction/water/origin
// zones and unreachable scores are excluded. The final loop calls the
// treasure-group placement with spacing 1. Guard scopes and all four
// signed/unsigned loop-index combinations are flat. The score accessors
// shared with the distance relaxation also make the editor copy exact. A
// 155,520-case oracle preserves stable ties, exclusions, random calls, live
// bounds and early exit; five corrupted controls fail.
bool type_random_map_generator::placeQuestGroup(
    TRmgTreasureGroup* group, TRmgZone* origin)
{
    std::vector<TRmgZone*> candidates;
    TRmgZone* sharedZone;
    calculateQuestZoneDistances(origin);
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        sharedZone = m_zones[index];
        int distance = sharedZone->getQuestPlacementScore();
        if (distance == 1)
            sharedZone->setQuestPlacementScore(RMG_QUEST_ADJACENT_ZONE_SCORE + rand() % RMG_QUEST_DISTANCE_SCALE);
        else {
            int priority = distance * RMG_QUEST_DISTANCE_SCALE + rand() % RMG_QUEST_DISTANCE_SCALE;
            sharedZone->setQuestPlacementScore(priority);
        }
    }
    for (index = 0; index < m_zones.size(); ++index) {
        sharedZone = m_zones[index];
        if (sharedZone == origin || sharedZone->m_templateZone->m_kind == RMG_TEMPLATE_JUNCTION
            || sharedZone->getQuestPlacementScore() > RMG_QUEST_MAXIMUM_SCORE || sharedZone->m_terrain == eTerrainWater)
            continue;
        unsigned int insertion = 0;
        while (insertion < candidates.size()
            && sharedZone->getQuestPlacementScore() >= candidates[insertion]->getQuestPlacementScore())
            ++insertion;
        candidates.insert(candidates.begin() + insertion, sharedZone);
    }
    for (index = 0; index < candidates.size(); ++index) {
        sharedZone = candidates[index];
        if (placeTreasureGroup(group, sharedZone, RMG_QUEST_GROUP_SPACING))
            return true;
    }
    return false;
}

// - The group's centre is two statements, x then y.
// - The cell is looked up through object->getPosition() again.
// - replaceObjectWithTreasure reads its zone through TRmgMapItem::getZone().
bool type_random_map_generator::placeSeerHutForArtifact(t_quest_artifact* object)
{
    type_seer_hut* seerHut = object->m_seerHut;
    int available = 0;
    int index;
    // Only treasure-class artifacts.
    for (index = 0; index < kNumArtifacts; ++index) {
        if (!akArtifactTraits[index].m_disabled && !m_usedQuestArtifacts[index]
            && (akArtifactTraits[index].m_class & ArtifactClassTreasure)) {
            ++available;
        }
    }
    if (available < RMG_LOW_QUEST_ARTIFACT_COUNT)
        m_questArtifactPoolLow = true;
    if (!available)
        return false;
    int selected = rand() % available;
    for (index = 0; index < kNumArtifacts; ++index) {
        if (!akArtifactTraits[index].m_disabled && !m_usedQuestArtifacts[index]
            && (akArtifactTraits[index].m_class & ArtifactClassTreasure)
            && selected-- <= 0)
            break;
    }
    int artifact;
    seerHut->m_artifact = artifact = index;
    for (index = 0; index < m_objectPrototypes[ARTIFACT].size(); ++index) {
        if (m_objectPrototypes[ARTIFACT][index]->m_prototype->getExtra() == artifact)
            break;
    }
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[ARTIFACT][index];
    --object->m_properties->m_refCount;
    object->m_properties = properties;
    ++properties->m_refCount;
    TRmgMapItem* item = getMapItem(object->getPosition());
    TRmgZone* origin = m_zones[item->m_zoneState.m_zone];
    TRmgTreasureGroup group;
    TObjectType* prototype = seerHut->m_properties->m_prototype;
    unsigned int x = (group.m_map.getWidth() + prototype->getWidth()) / 2u;
    unsigned int y = (group.m_map.getHeight() + prototype->getHeight()) / 2u;
    group.addObject(seerHut, TRmgPoint(x, y));
    group.updateBounds();
    group.traceOutline();
    group.markPlacementOutline();
    if (!placeQuestGroup(&group, origin)) {
        replaceObjectWithTreasure(object, object->m_definition->getValue(origin, this));
        return false;
    }
    m_usedQuestArtifacts[artifact] = 1;
    m_nextSeerHutPrototypeIndex = (m_nextSeerHutPrototypeIndex + 1)
        % m_objectPrototypes[SEER].size();
    return true;
}

bool type_random_map_generator::placeKeyTentGuard(type_object* object, int maxValue)
{
    TRmgObjectPropertiesRef* objectProperties = object->m_properties;
    int color = objectProperties->m_prototype->getExtra();
    unsigned int index;
    for (index = 0; index < m_objectPrototypes[BORDER_GUARD].size(); ++index) {
        if (m_objectPrototypes[BORDER_GUARD][index]->m_prototype->getExtra() == color)
            break;
    }
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return false;
    TRmgMapItem* item = getMapItem(object->getPosition());
    TRmgZone* origin = m_zones[item->m_zoneState.m_zone];
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[BORDER_GUARD][index];
    TRmgTreasureGroup group;
    type_object* guard = new type_object(properties);
    m_disabledKeyTents[color] = 1;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
        ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    bool placed = false;
    if (fillTreasureGroup(origin, &group, false, maxValue) && group.addGuard(guard)) {
        group.updateBounds();
        group.traceOutline();
        group.markPlacementOutline();
        placed = placeQuestGroup(&group, origin);
    } else {
        delete guard;
    }
    if (placed)
        return true;
    group.discard();
    m_disabledKeyTents[color] = 0;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
        ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    return false;
}

void type_random_map_generator::removeObject(type_object* object)
{
    TObjectType* prototype = object->m_properties->m_prototype;
    TRmgMapPosition position;
    position = object->m_position;
    std::vector<type_object*>::iterator found = std::find(m_objects.begin(), m_objects.end(), object);
    if (found)
    {
        m_objects.erase(found);
        --m_objectCountByType[prototype->getType()];
        TAdventureObjectType objectType = prototype->getType();
        TTilePoint trigger = prototype->getTriggerLoc();
        int zone = m_map.getMapItem(position.m_x - trigger.m_x,
            position.m_y - trigger.m_y, position.m_z)->m_zoneState.m_zone;
        if (zone >= 0) {
            m_zones[zone]->decrementObjectCount(objectType);
        }
    }
    if (prototype->getType() == BORDER_GUARD) {
        m_disabledKeyTents[prototype->getExtra()] = 0;
        for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
            ++m_nextKeyTentColor) {
            if (!m_disabledKeyTents[m_nextKeyTentColor])
                break;
        }
    }
    TTilePoint cell;
    TRmgMapPosition mapPosition;
    mapPosition.m_z = position.m_z;
    for (cell.m_y = 0; cell.m_y < prototype->getHeight(); ++cell.m_y) {
        mapPosition.m_y = position.m_y - cell.m_y;
        if (mapPosition.m_y < 0 || mapPosition.m_y >= m_map.m_mapHeight)
            continue;
        for (cell.m_x = 0; cell.m_x < prototype->getWidth(); ++cell.m_x) {
            mapPosition.m_x = position.m_x - cell.m_x;
            if (mapPosition.m_x < 0 || mapPosition.m_x >= m_map.m_mapWidth)
                continue;
            if (!prototype->getBCellPassable(cell.m_x, cell.m_y)
                || prototype->getBCellTrigger(cell.m_x, cell.m_y)) {
                m_map.getMapItem(mapPosition)->removeObject(object);
            }
        }
    }
}

TRandomMapRequest::TRandomMapRequest(int width, int height, int levels)
    : m_width(width), m_height(height), m_levels(levels)
{
    m_computerPlayerCount = 0;
    m_computerTeamCount = RMG_PLAYER_COUNT;
    m_humanPlayerCount = 2;
    m_humanTeamCount = 2;
    m_mapVersion = RMG_MAP_SHADOW_OF_DEATH;
    m_monsterStrength = 0;
    m_waterContent = RMG_WATER_RANDOM;
    memset(m_isHumanSeat, 0, sizeof(m_isHumanSeat));
    for (int player = 0; player < RMG_PLAYER_COUNT; ++player)
        m_townChoices[player] = eTownNeutral;
}

void type_random_map_generator::setHumanPlayer(int seat)
{
    m_fixedHumanPlayers[seat] = 1;
}

void type_random_map_generator::setTownChoice(int seat, int town)
{
    m_townChoices[seat] = town;
}

ERandomMapResult TRandomMapRequest::generateToFile(TAbstractFile* outfile, type_progress_bar* progress)
{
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
        m_computerTeamCount, m_waterContent, strength,
        static_cast<type_progress_bar*>(progress), m_mapVersion);
    for (int seat = 0; seat < RMG_PLAYER_COUNT; ++seat) {
        if (m_isHumanSeat[seat])
            generator.setHumanPlayer(seat);
        generator.setTownChoice(seat, m_townChoices[seat]);
    }
    if (!generator.generate())
        return RANDOM_MAP_GENERATION_FAILED;
    ERandomMapResult result = RANDOM_MAP_OK;
    if (!generator.writeMap(outfile))
        result = RANDOM_MAP_WRITE_FAILED;
    return result;
}

ERandomMapResult TRandomMapRequest::generate(const char* fileName, type_progress_bar* progress)
{
    try {
        TGzFile outfile(fileName, "wb6");
        return generateToFile(&outfile, progress);
    } catch (const TGzFile::TOpenFailure&) {
        return RANDOM_MAP_OPEN_FAILED;
    }
}
