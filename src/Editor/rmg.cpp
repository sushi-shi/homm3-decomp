// rmg.cpp - Complete-only random-map generator support.

// The Dreamcast build has no RMG compiland. Retail's direct caller graph
// reaches this library from TSingleSelectionWindow::GenerateRandomMap, and
// the tree node layout proves an eight-byte TRmgPoint value ordered by y, then x.
// Container end appends/removals use their public helpers; bound clamps use
// the shared min/max wrappers or reference selectors. These calls are inferred
// from retail and established project helpers; no RMG source spelling is
// attested by Dreamcast. Calling internal selectors or expanding container
// bodies had hidden some remaining nested-inline and lifetime differences.
#include "va.h"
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
#if defined(HOMM3_RMG_HOTFIX)
#include <memory>
#include "keycolor.h"
#include "advmgr.h"
#endif
#include <queue>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>

// The game compiles this source against a precompiled header (/YX: the whole
// include block below), and rmg.h reads terrain.h. Retail holds the ten mask
// initializers inside the code: four behind TRmgTreasureGroup::canFitObject
// (0x5357e0), tryAddObject (0x535970), then six, ahead of updateBounds
// (0x535df0). The back end merges the precompiled stream and this file's by
// body offset, so tryAddObject must stand 564 to 752 bytes of function
// bodies behind the first mask (a mask is 188). tryAddObject is at 81,233 of
// this file's stream; the includes ahead of rmg.h give 80,405. The request
// header, whose constructor this source defines, is read here ahead of the
// generator's header (rmg.h reads it behind terrain.h otherwise): its bodies
// add 86 and put the first mask at 80,491, 742 ahead of tryAddObject. The
// window is one constraint on two unknowns; which header the original read
// at this spot is not known (docs/reference/link-layout.md, "Inferred
// choices"). Of the source's other headers objnames.h would add 32 and
// abstractfile.h 16; artifact.h (597), which stood here until the stream
// ahead of tryAddObject lost 419 bytes on 2026-12-04, leaves two masks.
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


// Mac 0x22cef0 retains the shared two-point integer distance calculation.
// Its by-value point arguments are spilled as two adjacent coordinate pairs.
MAC_ADDRESS(0x22cef0, 0x84)
int getRmgDistance(TRmgPoint first, TRmgPoint second)
{
    return static_cast<int>(sqrt(static_cast<double>(
        (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y))));
}

typedef std::set<TRmgPoint> TRmgPointSet;

// Vtable 0x640a74 slots 1/2 retain the shared empty/true bodies at
// 0x5bc690/0x484620. These are real base-class defaults, not missing hooks.
void type_object::releaseReservation() {}
bool type_object::completePlacement() { return true; }

// Vtable 0x640b64 slot 2 is the shared false body at 0x484d50.
// Quest vtables 0x640c00/0x640c0c/0x640c18 and key tent 0x640c30
// replace it with the shared true body at 0x484620. No DC RMG counterpart.
bool type_treasure_def::requiresLinkedPlacement() { return false; }
bool type_quest_creature_def::requiresLinkedPlacement() { return true; }
bool type_quest_experience_def::requiresLinkedPlacement() { return true; }
bool type_quest_gold_def::requiresLinkedPlacement() { return true; }
bool type_key_tent_def::requiresLinkedPlacement() { return true; }

// Retail constructor defaults and overrides; 0x546257 compares map counts,
// while 0x546270 compares per-zone counts. Names are role-derived.
DATA(0x0069CE4C)
int g_rmgMapObjectLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
DATA(0x0069D1F4)
int g_rmgZoneObjectLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
DATA(0x00640718)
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

namespace {

// Defined ahead of the progress bar: retail's initializer (0x530da0) is the
// object's first code, before type_progress_bar's constructor at 0x530e20.
// The cinit at 0x530da0 writes these eight clockwise neighbours.  The river
// search advances by two entries, selecting only the four cardinal offsets.
// The current TRmgPoint constructor reproduces all 127 initializer bytes after
// resolving the 16 table references, including repeated constant loads.
DATA(0x0069CDC0)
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

VA(0x00530E20, 0x1C)
MAC_ADDRESS(0x22cf74, 0x18)
type_progress_bar::type_progress_bar(int totalSteps)
{
    m_steps = totalSteps;
    m_done = 0;
}

VA_COMPGEN(0x00530E40, 0x23, SCALAR_DELETING_DTOR, type_progress_bar)

VA(0x00530E70, 0x07)
MAC_ADDRESS(0x22cf8c, 0x48)
type_progress_bar::~type_progress_bar()
{
}

// Vtable 0x6409c0 slot 1 stores the new total at +4. The derived progress
// dialog overrides the same interface while the base Advance slot stays pure.
VA(0x00530E80, 0x0D)
MAC_ADDRESS(0x22cfd4, 0x8)  // Complete-only RMG progress base
void type_progress_bar::setTotal(int totalSteps)
{
    m_steps = totalSteps;
}

namespace {
// Four six-entry tables drive Complete's guarded-zone connection strength.
// Six dwords per row in the pinned Complete image; original names unknown.
DATA(0x006823F0) int g_rmgGuardThresholdLow[RMG_GUARD_STRENGTH_COUNT] = {50000, 2500, 1500, 1000, 500, 0};
DATA(0x00682408) int g_rmgGuardThresholdHigh[RMG_GUARD_STRENGTH_COUNT] = {50000, 7500, 7500, 7500, 5000, 5000};
DATA(0x00682420) int g_rmgGuardScaleLow[RMG_GUARD_STRENGTH_COUNT] = {0, 2, 3, 4, 6, 6};
DATA(0x00682438) int g_rmgGuardScaleHigh[RMG_GUARD_STRENGTH_COUNT] = {0, 2, 3, 4, 4, 6};
// Terrain-indexed town preferences consumed by initialization 0x53bf85.
// Nine four-entry rows read from the SHA-256-pinned retail image; a row ends
// at eTownNeutral and the rest is zero fill. The unusual sentinel/version
// scan is retained in the caller as retail code: it draws from all four
// entries, so the terminator and the fill (Castle's value) are candidates too.
DATA(0x00682450)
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
// Town-alignment preference used by chooseTerrain 0x532ace..0x532ad5.
// Nine dwords from the SHA-256-pinned Complete image; this is a distinct
// RMG table, not armygrp's native-terrain table at 0x643698. Role-derived
// name: no Dreamcast RMG compiland or original global spelling exists.
DATA(0x006408C8)
static const int g_rmgTownNativeTerrains[kNumTownTypes] = {
    eTerrainGrass, eTerrainGrass, eTerrainSnow, eTerrainLava, eTerrainDirt,
    eTerrainDirt, eTerrainRough, eTerrainSwamp, eTerrainGrass
};
// Pinned retail 0x6408ec..0x64099f: decoration type ordinals, excluding
// terrain holes, rivers and roads. The final six are the expansion
// decorations, which the shared object type enum does not name. Role-derived
// table name.
DATA(0x006408EC)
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
DATA(0x006409A0)
static const int g_rmgLandRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {2, 0, 3, 1};
DATA(0x006409B0)
static const int g_rmgSnowRiverDeltaIndex[RMG_CARDINAL_DIRECTION_COUNT] = {7, 5, 4, 6};
}  // namespace

// After g_rmgTerrainTownChoices in retail .data (0x6824e0 behind 0x682450)
// and before g_rmgDirectionCosines (0x682500), so the anonymous namespace
// closes around it: it is the one external table of the run (rmg.h).
// Complete-only creature reward values: seven signed dwords at 0x6824e0.
DATA(0x006824E0)
int g_rmgCreatureValueByLevel[7] = {5000, 7000, 9000, 12000, 16000, 21000, 27000};

namespace {

// Thirty-two radial directions used by the placement and boundary passes.
// Direction k lies k * 11.25 degrees from east; y grows southward, so k turns
// clockwise.
// North is up:
//         24
//   16     .     0
//          8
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

DATA(0x00682700)
static const char* g_rmgWaterNames[3] = {
    DATA_COMPGEN(0x006827EC, rmgWaterNone, "None"),
    DATA_COMPGEN(0x006827E4, rmgWaterNormal, "normal"),
    DATA_COMPGEN(0x006827DC, rmgWaterIslands, "islands")
};

DATA(0x0068270C)
static const char* g_rmgPlayerNames[RMG_PLAYER_COUNT] = {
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

// ReadRmgTemplateZones repeatedly tests a nullable field for a nonempty,
// non-space leading character. Keep the shared predicate as an ordinary
// helper; its original name and declaration are not in the DC corpus.
MAC_ADDRESS(0x23482c, 0x40)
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

// Vtable 0x6409cc slot 0 and the 0x18-byte concrete map layout identify this
// scalar deleting wrapper. Its non-deleting half destroys the owned array of
// 0x30-byte TRmgMapItem elements before restoring the abstract map vtable.
VA_COMPGEN(0x00530F80, 0x21, SCALAR_DELETING_DTOR, type_random_map)

VA(0x00530E90, 0x4A)
MAC_ADDRESS(0x22cfdc, 0x50)
TRmgMapItem::TRmgMapItem()
{
    clear();
}

// The destructor is written out: retail has it directly behind the
// constructor (0x530e90, 0x530ee0) and ahead of clear (0x530f10), where an
// implicit one, emitted behind its first caller, cannot be (that caller, the
// vector deleting destructor 0x531050, follows type_random_map's
// constructor); Mac has it in the same place (0x22d02c).
VA(0x00530EE0, 0x26)
MAC_ADDRESS(0x22d02c, 0x84)
TRmgMapItem::~TRmgMapItem()
{
}

// buildZoneBoundaries unwinds its local template through the connection
// vector at +0xc4; the trivial vector destructor folds with the byte vector.
VA_COMPGEN_AT(h3maped, 0x0049b3b6, 0xb, IMPLICIT_DTOR, TRmgTemplateZone)

// The array constructor at 0x530e90 calls this initializer after constructing
// m_objects, and type_random_map::clear calls it for every allocated cell.
// Dreamcast has no RMG compiland, so the original method spelling is unknown;
// `clear` describes the retail operation while preserving its real boundary.
// Exact: erase the pointer vector before taking connection and tileData
// snapshots, and write terrain directly. This recovers retail's EDI lifetime
// and all 111 bytes. Three snapshots, carrying the connection across the
// erase, or writing every packed field directly all fall short.
// The independent reset oracle checks 16,384 states and rejects six controls
// that corrupt masks, preserved coordinates, or pointer-vector clearing.
VA(0x00530F10, 0x6F)
MAC_ADDRESS(0x22d110, 0x15c)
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
// one: retail emits the class's deleting destructor (0x530f80) BEFORE the
// three-argument constructor (0x530fb0) and behind TRmgMapItem::clear
// (0x530f10), so a body in between was the first to need the vtable, and Mac
// keeps this constructor's body in exactly that place (0x22d320, between
// clear and the three-argument constructor). VC6 expands it at its eight
// callers and /OPT:REF drops the unreferenced body, so retail has no bytes
// for it. Mac stores its fourth argument as the level count; all callers
// pass 1 through the default.
MAC_ADDRESS(0x22d320, 0x2c)
type_random_map::type_random_map(TRmgMapItem* items, int width, int height, int levels)
{
    m_mapItems = items;
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = false;
}

// The allocation uses the initialized dimensions. Both forms emit the exact
// retained map constructor, but using its parameters instead over-inlines
// this body into t_abstract_random_generator::t_abstract_random_generator (0x536070).
// Member dimensions preserve that caller's retail constructor call and its
// exact match; no DC counterpart exists.
VA(0x00530FB0, 0xA0)
MAC_ADDRESS(0x22d394, 0xbc)
type_random_map::type_random_map(int width, int height, int levels)
{
    m_mapWidth = width;
    m_mapHeight = height;
    m_numberLevels = levels;
    m_ownsMapItems = true;
    m_mapItems = new TRmgMapItem[m_mapWidth * m_mapHeight * m_numberLevels];
}

// The array-delete helper for TRmgMapItem uses the recovered 0x30-byte stride
// and delegates every element to the implicit destructor above.
VA_COMPGEN(0x00531050, 0x58, VECTOR_DELETING_DTOR, TRmgMapItem)

VA(0x005310B0, 0x83)
MAC_ADDRESS(0x22d450, 0x84)
type_random_map::~type_random_map()
{
    if (m_ownsMapItems)
        delete[] m_mapItems;
}

VA(0x00531140, 0x2A)
MAC_ADDRESS(0x22d4d4, 0x60)
void type_random_map::clear()
{
    TRmgMapItem* mapItem = m_mapItems;
    int mapItemCount = m_mapWidth * m_mapHeight * m_numberLevels;
    while (mapItemCount--) {
        mapItem->clear();
        ++mapItem;
    }
}

VA(0x00531170, 0x19C)
MAC_ADDRESS(0x22d534, 0x244)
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
// own scans (Mac 0x22e2d8), Y first in the generator's (0x241f44). The map
// and its river adapter clip against the extent members; the generator's
// scans read getWidth()/getHeight(). Windows decides that only in
// repairWaterZoneBorders (see there); CodeWarrior scores the rest:
// openPathPatch 74.35 with members and 50.65 with accessors,
// markBorderObjectArea 34.12 and 52.35, openConnectionPath 43.34 and 44.82.
// A shared per-axis helper is not the source: it packs
// repairWaterZoneBorders' limits onto the min/max argument slots in both
// Windows images (frame 0x7c against retail's 0x84).

VA(0x00531310, 0x14B)
MAC_ADDRESS(0x22d778, 0x234)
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
// position immediately before this identical descending binary search.  The
// same expansion recurs in the surrounding retail RMG corpus, with no retained
// standalone body.  An ordinary internal helper reproduces that boundary and
// lets VC6 /Ob2 decide the expansions; Dreamcast has no RMG compiland, so the
// original spelling and linkage remain provisional.
// The search uses one top test with two unconditional back edges in retail.
// VC6 rotates for (;;) and while (first < last) spellings; while (1) keeps
// this top test and restores that flow in CreateRiver.
// Mac retains this body at 0x240e18 (called by both river searches and the
// road cost flood): the same top-tested search, then one insert per vector.
MAC_ADDRESS(0x240e18, 0xcc)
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

// Retail 0x5407dd/0x5408a2 pass the map, a by-value position and a water byte.
// Complete-only cost flood; its original source name is unavailable.
// The 0x58 frame and cost-first sorted insertion agree with retail.
// Each neighbour is the shared by-value translation of the popped position;
// Mac 0x22dc38..0x22dc8c copies both operands (copy plus operator+= kept the
// neighbour in memory).
// Call-argument audit: +0x3c6 uses costs at [ebp-0x64], stride 4;
// +0x3de uses positions at [ebp-0x54], stride 12. Both retain count-insert.
// This is not ICF name confusion. All eight sorted insertions in the other
// five position-worklist callers are position-first: buildRoadCostMap
// +0x2c9/+0x41a/+0x51c/+0x6f7, floodWaterZoneDistances +0x252,
// addObject +0x2b9, createRiverToJoin +0x323, createRiverToOutlet +0x457.
// Their position-insert argument addresses and 12-byte strides establish
// the order independently of labels. A global helper reorder contradicts
// those calls. Withdraw only this flood's contradicted helper attribution:
// its local cost-first routine consumes the neighbor itself, whereas the
// supported road/river expansions consume another by-value coordinate copy.
// The canonical position-first helper and all its real callers stay intact.
// A proposed common index-search helper retains new calls in the other
// floods, which retail expands. Vector/array/range and result-reference
// variants do not resolve that contradiction; none is used. Reusing
// queuedCost and scalar lookup overloads do not help; keep the existing
// position-lookup interface. The neighbour bounds read through
// getWidth()/getHeight(), whose /Ob2 site after the cost pop_back leaves
// erase out of line as retail calls it.
VA(0x00531460, 0x441)
MAC_ADDRESS(0x22d9ac, 0x5cc)
VA_AT(h3maped, 0x0049a318, 0x3e1)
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
            if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection)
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
                if (traits.m_stopOnTrigger && !traits.m_clearedOnVisit)
                    continue;
                if (!traits.m_approachFromAnyDirection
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

// Retail checks trigger and blocked-mask cells separately, even when both
// select the same tile. Only the trigger arm observes rejectObstacleFill. The
// category-zero water rule belongs to the blocked-mask arm, not the whole
// footprint. Bounds are signed; the two mask loops use unsigned indices.
// Mac 0x22e0a0 builds each cell's map position from the anchor
// (position - x, position - y, the anchor's level) as a temporary for the
// lookup; that spelling is exact in both the game and the map editor
// (0x49a6f9), where descending cursors or scalar lookups had split them.
VA(0x005318B0, 0x212)
MAC_ADDRESS(0x22dfe0, 0x2a4) // anchor-callee 0x531d29; thiscall, ret 0x18; retail-only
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

// Mac 0x22e284 advances a three-coordinate loop position at -0x24..-0x1c,
// storing the level once, and copies all three coordinates into each
// lookup: the by-value getMapItem(position), as in the obstacle patch. The
// position restores the editor's 0x1c-byte frame; both Windows bodies are
// exact.
VA(0x00531AD0, 0x100)
MAC_ADDRESS(0x22e284, 0x1d0)
VA_AT(h3maped, 0x0049a85d, 0xd5)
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

// Mac keeps the neighbouring cell as a three-coordinate loop position and
// copies it into getMapItem. Recovering that lifetime also matches the
// editor's 0x24-byte frame while preserving the exact game body.
VA(0x00531BD0, 0x11F)
MAC_ADDRESS(0x22e454, 0x254) // anchor-callee 0x544343; Complete-only, ret 0xc
VA_AT(h3maped, 0x0049a962, 0x101)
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

// The footprint/outline helper calls are retained, followed by an expanded
// entrance lookup one row below the trigger. Retail checks a negative zone
// separately from a different zone, then compares water membership as ints.
// The ordinary land predicate and cell-first water comparison preserve the
// native failure/return paths. Mac 0x22e788..0x22e7b4 captures both trigger
// coordinates before subtraction, constructs entrance X/Y/Z, then advances Y.
// Copying the existing getTriggerLoc result and using the three-coordinate
// constructor together recover all 421 game bytes; either change alone falls
// short, and scalar assignments and whole-position copies do not recover the
// combined lifetime. Mac can keep the trivial trigger copy in registers
// rather than a separate stack slot.
// The water-membership test is one more early failure return: the map
// editor's /O1 copy then keeps the shared false-return block after the first
// placement query, as retail does (93.79% -> 100%; the game is exact either
// way). Returning the comparison, directly or through a byte local, leaves
// that block at the end.
VA(0x00531CF0, 0x1A5)
MAC_ADDRESS(0x22e6a8, 0x270) // anchor-callee 0x541c73; thiscall, ret 0x14; retail-only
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
            akAdvObjectTypeTraits[objectType].m_clearedOnVisit && akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection,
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

// Treasure fill and guard placement pass a map in ECX, followed by an
// object address and a by-value position. Retail first stores that position
// into the object, then updates the footprint's cells and object vectors.
// At both STL insertion sites retail creates a pointer temporary at [ebp-4].
// A type_object reference supplies &object prvalues naturally; a pointer
// parameter binds directly from [ebp+8] instead. This source contract remains
// a retail-supported inference: there is no Dreamcast RMG declaration.
// Mac 0x22e96c keeps one position local: its level set once, its row and
// column recomputed from the anchor in each loop before the bounds tests,
// then passed by value to the lookup. Exact in both the game and the map
// editor.
VA(0x00531EA0, 0x2E6)
MAC_ADDRESS(0x22e918, 0x1c4) // anchor-callee 0x5465d9/0x535400; thiscall, ret 0x10; MAC_ABSTRACTION_FROM(tokens1:c64c4bee3e27,33.1731): unchanged body; CodeWarrior collateral of the vptr-first type_object layout proven by Mac constructor 0x2303ec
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

VA(0x00532190, 0x6D)
MAC_ADDRESS(0x22eadc, 0x70)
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
VA(0x00532200, 0x3C)
MAC_ADDRESS(0x22eb4c, 0x38)
void type_random_map::setFrame(const TTilePoint& point, int value)
{
    TRmgMapItem& item = *getMapItem(point.m_x, point.m_y);
    item.m_tile.m_terrainFrame = value;
}

// Slot 3 writes the explicit output and returns its address. This body alone
// also fits a hidden value result; retail adapter 0x532790 distinguishes the
// contracts by copying from the returned reference, not the named temporary.
VA(0x00532240, 0x15)
MAC_ADDRESS(0x22eb84, 0x14)
#if defined(HOMM3_TARGET_MAC)
// Mac 0x22eb84 returns the size through a hidden result pointer.
TTilePoint type_random_map::getSize()
{
    return TTilePoint(m_mapWidth, m_mapHeight);
}
#else
TTilePoint& type_random_map::getSize(TTilePoint& output)
{
    output = TTilePoint(m_mapWidth, m_mapHeight);
    return output;
}
#endif

// Slot 4 expands the packed terrain fields into the adapter's three-dword
// value, including the two independent flip bytes.
VA(0x00532260, 0x60)
MAC_ADDRESS(0x22eb98, 0x80)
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

// Vtable 0x6409cc slots 5 and 6 index the 0x30-byte cell array with the
// supplied x/y point. The two signed extracts select the six-bit land kind
// and its adjacent eight-bit terrain frame from TRmgGroundTile.
VA(0x005322C0, 0x2A)
MAC_ADDRESS(0x22ec18, 0x34)
int type_random_map::getTerrain(const TTilePoint& point)
{
    return getMapItem(point.m_x, point.m_y)->getLandType();
}

VA(0x005322F0, 0x2A)
MAC_ADDRESS(0x22ec4c, 0x34)
int type_random_map::getFrame(const TTilePoint& point)
{
    return getMapItem(point.m_x, point.m_y)->m_tile.m_terrainFrame;
}

// The road map's implicit destructor: its body is the inline base
// destructor (lineplacement.h), and the deleting wrapper calls it.
VA_COMPGEN(0x00532350, 0x07, IMPLICIT_DTOR, type_road_map)
MAC_COMPGEN_ADDRESS(0x24c680, 0x54, IMPLICIT_DTOR, type_road_map)

VA_COMPGEN(0x00537940, 0x23, SCALAR_DELETING_DTOR, TRoadOp__TAbstractMap)

// The editor retains this packed-field writer at 0x49ae79; the game's
// road adapter expands it. Mac 0x22ed20..0x22ed44 has the same four stores.
// No original RMG name survives. Only this TU calls it, so keep its ordinary
// body visible here without adding an unsupported inline qualifier. Naming
// the cell before the call reproduces the game's field-load schedule.
VA_AT(h3maped, 0x0049ae79, 0x4c)
void TRmgMapItem::setRoad(int roadType, int frame,
    unsigned char flipX, unsigned char flipY)
{
    m_tile.m_roadType = roadType;
    m_tileData.m_roadFrame = frame;
    m_tileData.m_roadFlipX = flipX;
    m_tileData.m_roadFlipY = flipY;
}

// Written out, ahead of the adapter's members: retail emits the class's
// deleting destructor (0x532320) and destructor (0x532350) here, behind
// type_random_map::getFrame and ahead of setTile, so a constructor body in
// this place was the first to need the vtable. VC6 expands it at its caller
// (paintRoad) and /OPT:REF drops the body.
MAC_ADDRESS(0x22ec80, 0x18)
type_road_map::type_road_map(type_random_map* map)
{
    m_map = map;
}

VA(0x00532360, 0x6E)
MAC_ADDRESS(0x22ece0, 0x6c)
void type_road_map::setTile(
    const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.setRoad(tile.m_terrain, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

VA(0x005323D0, 0x3C)
MAC_ADDRESS(0x22ed4c, 0x3c)
void type_road_map::setLineType(const TTilePoint& point, int value)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.m_tile.m_roadType = value;
}

VA(0x00532410, 0x62)
MAC_ADDRESS(0x22edc4, 0xa0)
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

VA(0x00532480, 0x2D)
MAC_ADDRESS(0x22ee64, 0x38)
int type_road_map::getLineType(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->m_tile.m_roadType;
}

VA(0x005324B0, 0x2D)
MAC_ADDRESS(0x22ee9c, 0x38)
int type_road_map::getTerrain(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->getLandType();
}

// The two concrete adapter vtables share retail 0x532790. Keep both source
// methods; the river method below owns their joint ICF representative.
// VC6 accepts the temporary output at the non-const-reference slot; copy
// its returned reference before the full expression ends, as in the painter.
MAC_ADDRESS(0x22ed88, 0x3c)
TTilePoint type_road_map::getSize()
{
#if defined(HOMM3_TARGET_MAC)
    return m_map->getSize();  // Mac 0x22f2e4
#else
    return m_map->getSize(TTilePoint());
#endif
}

// The real road-painting stack construction at 0x548120 retains the
// concrete adapter vtable and this ordinary deleting wrapper naturally.
VA_COMPGEN(0x00532320, 0x21, SCALAR_DELETING_DTOR, type_road_map)

VA_COMPGEN(0x00532510, 0x07, IMPLICIT_DTOR, type_river_map)
MAC_COMPGEN_ADDRESS(0x24ce34, 0x54, IMPLICIT_DTOR, type_river_map)

VA_COMPGEN(0x00537910, 0x23, SCALAR_DELETING_DTOR, TRiverOp__TAbstractMap)

// Vtable 0x640a3c slot 0 and the 0x08 concrete adapter layout identify this
// scalar deleting wrapper. The retained body delegates to the adapter-interface
// destructor at 0x532510 before conditionally releasing the object.
VA_COMPGEN(0x005324E0, 0x21, SCALAR_DELETING_DTOR, type_river_map)

// The editor calls this four-field writer at 0x49b170. The game expands
// it, and Mac 0x22ef78..0x22efa4 preserves the same store group before the
// separate join-target update. Like setRoad, its only caller is in this TU.
VA_AT(h3maped, 0x0049b170, 0x4c)
void TRmgMapItem::setRiver(int riverType, int frame,
    unsigned char flipX, unsigned char flipY)
{
    m_tile.m_riverType = riverType;
    m_tile.m_riverFrame = frame;
    m_tileData.m_riverFlipX = flipX;
    m_tileData.m_riverFlipY = flipY;
}

// Written out like the road adapter's: retail emits the class's deleting
// destructor (0x5324e0) and destructor (0x532510) here, behind
// type_road_map::getTerrain and ahead of setTile.
MAC_ADDRESS(0x22eed4, 0x18)
type_river_map::type_river_map(type_random_map* newMap) : m_map(newMap)
{
}

// Mac 0x22f09c..0x22f0c0 walks one point (-0x20/-0x1c) through both
// rectangles and copies it as the by-value getMapItem argument; scanning
// that point (rather than separate x/y counters) also gives the editor's
// first row counter its retail stack home. Both images are exact.
VA(0x00532520, 0x205)
MAC_ADDRESS(0x22ef34, 0x35c)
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

VA(0x00532730, 0x57)
MAC_ADDRESS(0x22f290, 0x54) // anchor-vtable + packed-field evidence; Complete-only
void type_river_map::setLineType(const TTilePoint& point, int value)
{
    TRmgMapItem& item = *m_map->getMapItem(point.m_x, point.m_y);
    item.m_tile.m_riverType = value;
    unsigned char present = value != 0;
    item.m_tileData.m_riverJoinTarget = present;
}

// Both concrete adapter vtables share this exact size forwarding body.
// The map query has an explicit output-reference contract; each adapter still
// returns a value. Retail moves the returned pointer EAX to ECX, then copies
// into its own result with interleaved loads/stores. This is reproduced by
// returning the query's reference, rather than returning the named output.
// Value-result forwarding, cv qualification and signed-dimension conversion
// controls do not recover that source/result ownership (37B or wrong 39B).
VA(0x00532790, 0x27)
MAC_ADDRESS(0x22f2e4, 0x3c) // vtable 0x640a3c slot 3, ICF with road slot 3
TTilePoint type_river_map::getSize()
{
#if defined(HOMM3_TARGET_MAC)
    return m_map->getSize();  // Mac 0x22f2e4
#else
    return m_map->getSize(TTilePoint());
#endif
}

VA(0x005327C0, 0x63)
MAC_ADDRESS(0x22f320, 0xa4) // anchor-vtable + packed-field evidence; Complete-only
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

// Concrete river-adapter vtable 0x640a3c slots 5 and 6 read the packed river
// kind and underlying land kind from the wrapped map's 0x30-byte cell array.
VA(0x00532830, 0x2D)
MAC_ADDRESS(0x22f3c4, 0x38)
int type_river_map::getLineType(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->m_tile.m_riverType;
}

VA(0x00532860, 0x2D)
MAC_ADDRESS(0x22f3fc, 0x38)
int type_river_map::getTerrain(const TTilePoint& point)
{
    return m_map->getMapItem(point.m_x, point.m_y)->getLandType();
}

VA(0x00532890, 0x104)
MAC_ADDRESS(0x22f434, 0x1d4)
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

VA_COMPGEN(0x005329A0, 0x32, IMPLICIT_DTOR, TRmgTemplateZone)
MAC_COMPGEN_ADDRESS(0x22f660, 0x68, IMPLICIT_DTOR, TRmgTemplateZone)

// Native 0x22f6c8 counts enabled town types and uniformly selects one.
// It returns -1 for an empty set. Both the zone constructor (0x22f834)
// and additional-town placement (0x248878) retain this shared selection.
// Windows keeps the constructor exact; additional-town placement shares the
// helper and its random-number consumption.
MAC_ADDRESS(0x22f6c8, 0xb4)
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

VA(0x005329E0, 0xCF)
MAC_ADDRESS(0x22f7c4, 0xc0) // anchor-callee 0x53e149/0x53e45c; thiscall, ret 4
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

// Native 0x22f9d8 retains this selection; initializeZones calls it at
// 0x23d1b4. Both builds retain the unusual OR condition in the town scan.
MAC_ADDRESS(0x22f9d8, 0xcc)
void TRmgZone::chooseCreatureTownType(bool expanded)
{
    if (m_alignment != eTownNeutral) {
        m_creatureTownType = m_alignment;
    } else {
        int count = 0;
        // Retail 0x53bf8c..0x53bf98 continues on != -1, then on
        // expanded, then on != 8. Preserve this observed condition,
        // even though no table entry can satisfy both equalities.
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

VA(0x00532AB0, 0x96)
MAC_ADDRESS(0x22faa4, 0x130)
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

// The destructor releases the three member vectors in reverse
// declaration order: entrances (+0x404), boundary (+0x3f4), then distances
// (+0x3e4). Retail 0x532b62/0x532b85/0x532ba6 frees each backing allocation
// and clears its three pointers. No vptr, owned pointee or user cleanup is
// present. Keep the ordinary empty definition here: VC6 must see its cleanup
// before the derived generator destructor at 0x537df0. Implicit ownership
// emits the same retained bytes later but leaves five extra unwind actions
// and a state store in that caller. Both ownership forms preserve
// buildZoneBoundaries' exact expansion; the declaration-only control emits
// no body. Ordinary ownership restores all three exact bodies and matches
// the earlier recovered definition; original explicitness remains a retail
// inference because RMG is absent from Dreamcast.
VA(0x00532B50, 0x76)
MAC_ADDRESS(0x22fbd4, 0xa0)
TRmgZone::~TRmgZone()
{
}

// Provisional Complete-only bookkeeping boundary, inferred from the
// expansion in removeObject (0x54bc50); no separate retained body is known.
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
// sentinel, its own column zero. Mac 0x22fc74 and h3maped 0x49b61b (thiscall,
// ret 4) keep it out of line, called from joinExtraZones' zone loop; the game
// expands it. Role-derived name.
VA_AT(h3maped, 0x0049b61b, 0x52)
MAC_ADDRESS(0x22fc74, 0x90)
void TRmgZone::initializeDistances(int originalZones)
{
    m_zoneDistances.resize(originalZones);
    for (int column = originalZones; column--;)
        m_zoneDistances[column] = RMG_UNREACHED_COST;
    if (m_templateZone->m_zoneIndex < originalZones)
        m_zoneDistances[m_templateZone->m_zoneIndex] = 0;
}

// Grows the zone's bounding rectangle over one map cell. Mac 0x22fd04 and
// h3maped 0x49b66d (thiscall, the position by value, ret 0xc) keep it out of
// line for calculateZoneBounds, its only caller; the game expands it.
// Role-derived name.
VA_AT(h3maped, 0x0049b66d, 0x75)
MAC_ADDRESS(0x22fd04, 0xbc)
void TRmgZone::extendBounds(TRmgMapPosition position)
{
    m_bounds.m_minimumX = min(m_bounds.m_minimumX, position.m_x);
    m_bounds.m_minimumY = min(m_bounds.m_minimumY, position.m_y);
    m_bounds.m_maximumX = max(m_bounds.m_maximumX, position.m_x + 1);
    m_bounds.m_maximumY = max(m_bounds.m_maximumY, position.m_y + 1);
}

// FilterZonePositions calls this predicate at 0x53b4b7 and 0x53b5ae.
// The two center coordinates, template sizes and map-level comparison prove
// its role independently of the provisional name. Return value is in al.
// Mac 0x22fdec calls the shared two-point distance helper, accumulates this
// zone's size before the other's and keeps both values live across the level
// test. Separate size snapshots change VC6's allocation; use the canonical
// accessors and retain the native signed minimum/division.
VA(0x00532BD0, 0xA8)
MAC_ADDRESS(0x22fdc0, 0xc8) // anchor-callee 0x53b4b7/0x53b5ae; thiscall, ret 4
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
VA(0x00532C80, 0x1BA)
MAC_ADDRESS(0x22fe88, 0x208)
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

VA(0x00532E40, 0x19E)
MAC_ADDRESS(0x230090, 0x16c)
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

// Retail Mac calls this constructor out of line from the rmg.txt
// coordinator (0x2373bc) and keeps it beside the destructor; it constructs
// only the name and zone vector. Windows expands it at the `new` site.
MAC_ADDRESS(0x2301fc, 0x58)
TRmgTemplate::TRmgTemplate()
{
}

// The generator destructor calls this body at 0x537e84, then frees the
// template. It deletes every owned slot, destroys zones, and finally name;
// the member offsets agree with the rmg.txt coordinator and zone reader.
VA(0x00532FE0, 0xB4)
MAC_ADDRESS(0x230254, 0xb0)
TRmgTemplate::~TRmgTemplate()
{
    for (int zone = 0; zone < m_zones.size(); ++zone)
        delete m_zones[zone];
}

// The rmg.txt connection reader calls this for both endpoint identifiers.
// It searches the template's pointer vector and compares each slot's first
// field; ret 4 fixes the member's one integer argument.
VA(0x005330A0, 0x3E)
MAC_ADDRESS(0x230304, 0x48)
TRmgTemplateZone* TRmgTemplate::findZone(int zoneIndex)
{
    for (int zone = 0; zone < m_zones.size(); ++zone) {
        if (m_zones[zone]->m_zoneIndex == zoneIndex)
            return m_zones[zone];
    }
    return NULL;
}

#if !defined(HOMM3_RMG_HOTFIX)
// Mac keeps this body after findZone (0x23034c); Windows loadTemplates, its
// one caller, expands it. Human slots, then every player slot.
MAC_ADDRESS(0x23034c, 0xa0)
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
#endif

#if defined(HOMM3_RMG_HOTFIX)
TRmgMapPosition type_object::getEntrance() const
{
    const TTilePoint& trigger = m_properties->m_prototype->getTriggerLoc();
    TRmgMapPosition position = getPosition();
    position -= TRmgPoint(trigger.m_x, trigger.m_y);
    return position;
}
#endif

VA(0x005330E0, 0x39)
MAC_ADDRESS(0x2303ec, 0x5c)
type_object::type_object(TRmgObjectPropertiesRef* newProperties)
{
    m_properties = newProperties;
    ++m_properties->m_refCount;
    m_position.m_x = RMG_NO_POSITION;
    m_position.m_y = RMG_NO_POSITION;
    m_position.m_z = RMG_NO_POSITION;
    clearPlacementMarks();
}

// Base-object vtable 0x640a74 slot 0 retains the generated deleting wrapper;
// its non-deleting half is the shared refcount release at 0x5338d0.
VA_COMPGEN(0x00533120, 0x2D, SCALAR_DELETING_DTOR, type_object)

// Vptr restoration and the property reference release at 0x5338d0.
// Keep the body visible to the ownable destructor so the base cleanup can
// expand there. A separate TU leaves a five-byte derived tail-call thunk;
// an explicit empty derived destructor adds its own vptr store as well.
// With the body visible, base and ownable destructors have identical 13-byte
// bodies and the same base-vtable relocation, proving their ICF identity.
VA_AT(h3maped, 0x0049bad6, 0xd) // type_black_box unwind; base vtable and reference release
VA(0x005338D0, 0x0D)
MAC_ADDRESS(0x230448, 0x58)
type_object::~type_object()
{
    --m_properties->m_refCount;
}

VA(0x00533150, 0x12)
MAC_ADDRESS(0x2304a0, 0x1c)
void type_object::clearPlacementMarks()
{
    m_candidateCovers = false;
    m_candidateBehind = false;
    m_adjacentToCandidate = false;
    m_overlapsCandidate = false;
    m_blockedByCandidate = false;
}

VA(0x00533170, 0x79)
MAC_ADDRESS(0x2304c8, 0xfc)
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

// Retail Mac keeps the guard constructor out of line before its writer
// (0x2305c4); createGuard (0x243470) passes the count, disposition 3 and
// the post-incremented object id in r5..r7, stored in that order. Both
// Windows images expand it.
MAC_ADDRESS(0x2305c4, 0x68)
type_monster::type_monster(TRmgObjectPropertiesRef* properties, int count,
    int disposition, int objectId)
    : type_object(properties)
{
    m_count = count;
    m_disposition = disposition;
    m_objectId = objectId;
}

VA(0x005331F0, 0xFD)
MAC_ADDRESS(0x23062c, 0x144) // anchor-vtable 0x640a84+0x0c; thiscall, ret 8; MAC_ABSTRACTION_FROM(tokens1:a32690c943d9,86.4198): the braced staging scalars are the canonical inline writeValue (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x2515d0, 0x60, IMPLICIT_DTOR, type_monster)

// Retail Mac keeps the town constructor out of line before its writer
// (0x230770); both town placements (0x248cb8, 0x24903c) pass the player,
// fort byte and post-incremented object id in r5..r7, stored in that
// order. Both Windows images expand it.
MAC_ADDRESS(0x230770, 0x68)
type_town::type_town(TRmgObjectPropertiesRef* properties, int player,
    unsigned char hasFort, int objectId)
    : type_object(properties)
{
    m_player = player;
    m_hasFort = hasFort;
    m_objectId = objectId;
}

VA(0x005332F0, 0x16A)
MAC_ADDRESS(0x2307d8, 0x20c)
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251570, 0x60, IMPLICIT_DTOR, type_town)

// Retail Mac keeps this constructor out of line just before the writer
// (0x2309e4), called by the flaggable generator, the shipyard and mine
// placement; both Windows images expand it.
MAC_ADDRESS(0x2309e4, 0x38)
type_flaggable::type_flaggable(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

VA(0x00533460, 0xA0)
MAC_ADDRESS(0x230a1c, 0x78) // base serialization plus unowned player and reserved bytes
void type_flaggable::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    char reserved[3];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

// Artifact vtable 0x640ab4 is the only change from the base constructor.
// Its factory at 0x5341f0 expands this ordinary constructor and the canonical
// base body. Mac retains the constructor called by its factory at 0x231dac.
MAC_ADDRESS(0x230a94, 0x38)
type_random_artifact::type_random_artifact(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

VA(0x00533500, 0x8A)
MAC_ADDRESS(0x230acc, 0x50)
void type_random_artifact::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x230b54, 0x60, IMPLICIT_DTOR, type_random_artifact)

// The base-sized default-payload classes retain separate serialization
// vtables. Their ordinary constructors expand the same canonical base call.
// These Complete generator classes have no Dreamcast RMG compiland or
// class/procedure counterparts. The factories 0x534870/0x534970/0x534a00/
// 0x534a90 allocate only the base's 0x1c bytes and install 0x640ac4/0x640b24/
// 0x640b34/0x640b54 respectively; writer slot 3 proves each payload role.
MAC_ADDRESS(0x230b1c, 0x38)
type_resource_lump::type_resource_lump(TRmgObjectPropertiesRef* properties)
    : type_random_artifact(properties)
{
}

VA_COMPGEN(0x00533590, 0x21, SCALAR_DELETING_DTOR, type_flaggable)
MAC_COMPGEN_ADDRESS(0x249c2c, 0x60, SCALAR_DELETING_DTOR, type_flaggable)

VA(0x005335C0, 0xB2)
MAC_ADDRESS(0x230bb4, 0x78) // anchor-vtable 0x640ac4 slot 3; thiscall ret 8
void type_resource_lump::write(TAbstractFile* outfile, int version)
{
    // Mac calls the base type_random_artifact::write (0x230acc) here.
    type_random_artifact::write(outfile, version);
    writeValue<int>(outfile, 0);
    writeValue<int>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251504, 0x6c, IMPLICIT_DTOR, type_resource_lump)

// The editor emits this constructor at 0x49bdfc, before both destructors
// and write. The game retains the same order for the two destructors.
// The three simple reward factories expand this same constructor. The
// vector's automatic construction precedes these scalar/default writes.
// Complete's generation classes have no Dreamcast RMG compiland, class or
// procedure counterparts. DC's BlackBoxData and NewfullMap::readBlackBox
// are the gameplay payload and reader, not these generator definitions.
// Retail 0x534380/0x534410/0x534490 allocate 0x54 bytes, install 0x640ad4,
// clear vector words +0x48/+0x4c/+0x50, and set the reward defaults below.
VA_AT(h3maped, 0x0049bdfc, 0x45)
MAC_ADDRESS(0x230c2c, 0x80)
type_black_box::type_black_box(TRmgObjectPropertiesRef* properties)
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

VA(0x005336F0, 0x1E0)
MAC_ADDRESS(0x230cac, 0x32c)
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

// Mac 0x250ec8 snapshots position before removing the object, then fills
// its cell with treasure worth between value and 1.5 * value. The retained
// callers are the key-tent fallback (0x23107c) and quest fallback (0x250824).
// Both game callers expand it, so keep one visible ordinary source body.
// The map editor's copy 0x4adef7 is a generator member: the callers pass the
// generator in ECX, push object and value, and it returns with ret 8.
// The zone index is read through TRmgMapItem::getZone(): the quest fallback's
// expansion needs that inline site (see placeSeerHutForArtifact). The
// key-tent fallback's expansion is unchanged by it.
MAC_ADDRESS(0x250ec8, 0x118)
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

MAC_ADDRESS(0x230fd8, 0x58)
type_key_tent::type_key_tent(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, int value)
    : type_object(properties), m_generator(generator), m_value(value)
{
}

VA(0x005338E0, 0xD4)
MAC_ADDRESS(0x231030, 0x68)
bool type_key_tent::completePlacement()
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251428, 0x60, IMPLICIT_DTOR, type_key_tent)

MAC_ADDRESS(0x231098, 0x68)
t_quest_artifact::t_quest_artifact(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, type_seer_hut* seerHut,
    type_treasure_def* definition)
    : type_random_artifact(properties), m_generator(generator),
      m_seerHut(seerHut), m_definition(definition)
{
}

// Vtable 0x640af4 owns a pending polymorphic seer-hut object. The retained
// destructor deletes it before the ordinary artifact/base property release.
VA_COMPGEN(0x005339C0, 0x21, SCALAR_DELETING_DTOR, t_quest_artifact)

VA(0x005339F0, 0x58)
MAC_ADDRESS(0x231100, 0x9c)
t_quest_artifact::~t_quest_artifact()
{
    delete m_seerHut;
}

// The generator places the seer hut on success and takes ownership. On
// failure the wrapper destroys its pending hut. Both paths clear ownership.
VA(0x00533A50, 0x33)
MAC_ADDRESS(0x2311fc, 0x78) // vtable 0x640af4 slot 2 + retained callee 0x54b490
bool t_quest_artifact::completePlacement()
{
    if (m_generator->placeSeerHutForArtifact(this)) {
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

// The editor retains this constructor at 0x49c0d3 immediately before write.
VA_AT(h3maped, 0x0049c0d3, 0x32)
MAC_ADDRESS(0x231274, 0x5c)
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

// Vtable 0x640b04 serializes the artifact quest followed by exactly one
// reward: experience, creatures, or resources, in that precedence order.
// AB adds the quest kind, artifact count, deadline and three empty strings.
VA(0x00533A90, 0x1E0)
MAC_ADDRESS(0x2312d0, 0x31c)  // MAC_ABSTRACTION_FROM(tokens1:f1626baa7ad9,78.7688): the braced staging scalars are the canonical inline writeValue (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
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

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x23119c, 0x60, IMPLICIT_DTOR, type_seer_hut)

// The hero-object factory marks the selected index in disabledHeroes before
// construction. Vtable 0x640b14 slot 1 clears that byte when the reservation
// is released.
MAC_ADDRESS(0x2315ec, 0x58)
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

VA(0x00533C70, 0x0F)
MAC_ADDRESS(0x231644, 0x18)  // factory 0x5348d0; Complete-only RMG object
void type_hero::releaseReservation()
{
    m_generator->m_disabledHeroes[m_heroIndex] = 0;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x2513c8, 0x60, IMPLICIT_DTOR, type_hero)

VA(0x00533C80, 0x1E4)
MAC_ADDRESS(0x23165c, 0x318) // anchor-vtable + ordered versioned H3M writes; ret 8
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

MAC_ADDRESS(0x231974, 0x38)
type_scholar::type_scholar(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

VA(0x00533E70, 0xC3)
MAC_ADDRESS(0x2319ac, 0xbc) // anchor-vtable + default serialization bytes; ret 8; MAC_ABSTRACTION_FROM(tokens1:ebe164162046,91.4894): the braced staging scalars are the canonical inline writeValue (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
void type_scholar::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    writeValue<char>(outfile, 0);
    writeLittleEndianCopy<int>(outfile, 0);
    writeLittleEndianCopy<short>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251368, 0x60, IMPLICIT_DTOR, type_scholar)

MAC_ADDRESS(0x231a68, 0x38)
type_shrine::type_shrine(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

VA(0x00533F40, 0xAF)
MAC_ADDRESS(0x231aa0, 0x9c) // anchor-vtable + ordered write sizes; ret 8
void type_shrine::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    writeLittleEndianCopy<short>(outfile, 0);
    writeValue<char>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251308, 0x60, IMPLICIT_DTOR, type_shrine)

// Assigned in the body: the map editor's expansion in
// type_spell_scroll_def::generate stores the vtable before the spell, which
// a member initializer would precede (the game's /O2 copy is the same either way).
MAC_ADDRESS(0x231b3c, 0x48)
type_spell_scroll::type_spell_scroll(TRmgObjectPropertiesRef* properties, int spell)
    : type_object(properties)
{
    m_spell = spell;
}

VA(0x00533FF0, 0xC2)
MAC_ADDRESS(0x231b84, 0xc8)
void type_spell_scroll::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, m_spell);
    writeLittleEndianCopy<short>(outfile, 0);
    writeValue<char>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x2512a8, 0x60, IMPLICIT_DTOR, type_spell_scroll)

MAC_ADDRESS(0x231c4c, 0x38)
type_witch_hut::type_witch_hut(TRmgObjectPropertiesRef* properties)
    : type_object(properties)
{
}

VA(0x005340C0, 0x93)
MAC_ADDRESS(0x231c84, 0x68) // anchor-vtable + version guard and mask 0xefdf; ret 8
void type_witch_hut::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        unsigned int allowedSkills = RMG_WITCH_HUT_ALLOWED_SKILLS;
        outfile->write(&allowedSkills, sizeof(allowedSkills));
    }
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251248, 0x60, IMPLICIT_DTOR, type_witch_hut)

// Complete-only helper called by InitializeObjectGenerators at 0x538b10.
// The four argument loads, five stores, vtable relocation, and `ret 0x10`
// independently prove this constructor and the shared 0x14-byte prefix.
VA(0x00534160, 0x27)
MAC_ADDRESS(0x231cec, 0x1c)
type_treasure_def::type_treasure_def(
    int newObjectType, int newSubtype, int newValue, int newDensity)
{
    m_objectType = newObjectType;
    m_subtype = newSubtype;
    m_value = newValue;
    m_density = newDensity;
}

VA(0x00534190, 0x06)
MAC_ADDRESS(0x231d10, 0x8)
int type_treasure_def::getValue(TRmgZone*, type_random_map_generator*)
{
    return m_value;
}

VA(0x005341A0, 0x4D)
MAC_ADDRESS(0x231d18, 0x50)
type_object* type_treasure_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_object(properties);
}

MAC_ADDRESS(0x231d68, 0x44)
type_artifact_def::type_artifact_def(int objectType, int value)
    : type_treasure_def(objectType, 0, value, 150)
{
}

VA(0x005341F0, 0x53)
MAC_ADDRESS(0x231dac, 0x50)
type_object* type_artifact_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_random_artifact(properties);
}

VA(0x00534250, 0xB5)
MAC_ADDRESS(0x231dfc, 0x108)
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

// Creature-definition vtable 0x640b7c slot 1. The zone test reads +8
// (townType2), and the alignment weighting uses the generator's active-zone
// counts. These offsets distinguish both arguments from the old placeholders.
VA(0x00534310, 0x64)
MAC_ADDRESS(0x231f04, 0x6c)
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

VA(0x00534380, 0x85)
MAC_ADDRESS(0x231f70, 0x6c)
type_object* type_black_box_creature_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    int count = m_creatureCount;
    object->m_creatureType = m_creatureType;
    object->m_creatureCount = count;
    return object;
}

// Mac 0x231fdc and its four callers prove a one-argument constructor: the
// value is experience * 12 / 10 (mulli 12, then /10). The gold box, prison,
// and seer-hut experience/gold constructors below follow their Mac bodies and
// argument registers the same way.
MAC_ADDRESS(0x231fdc, 0x70)
type_black_box_experience_def::type_black_box_experience_def(int experience)
    : type_treasure_def(BLACK_BOX, 0, experience * 12 / 10, 20)
{
    this->m_experience = experience;
}

VA(0x00534410, 0x7F)
MAC_ADDRESS(0x23204c, 0x64)
type_object* type_black_box_experience_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->m_experience = m_experience;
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
type_object* type_black_box_gold_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->m_resources[GOLD] += m_gold;
    return object;
}

MAC_ADDRESS(0x232174, 0x78)
type_black_box_spells_def::type_black_box_spells_def(int value, int minimumLevel, int maximumLevel, int schoolMask)
    : type_treasure_def(BLACK_BOX, 0, value, 2)
{
    this->m_minimumLevel = minimumLevel;
    this->m_maximumLevel = maximumLevel;
    this->m_schoolMask = schoolMask;
}

VA(0x00534520, 0x267)
MAC_ADDRESS(0x2321ec, 0xc0) // anchor-vtable 0x640ba0 slot 0; object vptr 0x640ad4; ret 0xc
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

// Mac 0x2322ac forwards r4..r7 to the treasure constructor untouched; its
// only caller 0x232334 (the dwelling constructor) loads 17, subtype, -1, 40.
MAC_ADDRESS(0x2322ac, 0x38)
type_flaggable_def::type_flaggable_def(int objectType, int subtype, int value, int density)
    : type_treasure_def(objectType, subtype, value, density)
{
}

// Both dwelling-definition tables share this ownable-object factory.
VA(0x00534790, 0x53)
MAC_ADDRESS(0x2322e4, 0x50)
type_object* type_flaggable_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_flaggable(properties);
}

MAC_ADDRESS(0x232334, 0x48)
type_map_dwelling_def::type_map_dwelling_def(int subtype)
    : type_flaggable_def(CREATURE_GENERATOR_1, subtype, -1, 40)
{
}

VA(0x005347F0, 0x79)
MAC_ADDRESS(0x23237c, 0x88)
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

MAC_ADDRESS(0x232404, 0x38)
type_resource_lump_def::type_resource_lump_def(int objectType, int subtype, int value, int density)
    : type_treasure_def(objectType, subtype, value, density)
{
}

// Resource-definition table 0x640bc4 constructs the base-sized resource
// object and replaces its vptr with 0x640ac4 after the canonical base call.
// This and the scholar/shrine/witch-hut factories reproduce all 83 bytes.
VA(0x00534870, 0x53)
MAC_ADDRESS(0x23243c, 0x50) // anchor-definition table + allocated-object vptr; ret 0xc
type_object* type_resource_lump_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_resource_lump(properties);
}

MAC_ADDRESS(0x23248c, 0x58)
type_prison_def::type_prison_def(int experience, int value)
    : type_treasure_def(PRISON, 0, value, 30)
{
    this->m_experience = experience;
}

// Prison-definition table 0x640bd0 selects this factory. Retail reserves
// a hero, returns null on exhaustion, and expands the 0x2c-byte object's
// constructor with the definition's experience and the next generator id.
// Complete-only: no Dreamcast counterpart; constructor spelling provisional.
// Passing the post-incremented object id by const reference keeps its
// temporary alive through construction and reproduces all 147 retail bytes.
// The eight value/reference combinations confirm that experience remains a
// value; the hero index is neutral, and a value id falls short.
VA(0x005348D0, 0x93)
MAC_ADDRESS(0x2324e4, 0x84) // anchor-definition/object vtables + selectPrisonHero
type_object* type_prison_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    int heroIndex = generator->selectPrisonHero();
    if (heroIndex == eHeroNone)
        return NULL;
    return new type_hero(properties, generator,
        generator->m_nextObjectId++, heroIndex, m_experience);
}

MAC_ADDRESS(0x232568, 0x48)
type_scholar_def::type_scholar_def()
    : type_treasure_def(SCHOLAR, 0, 1500, 100)
{
}

// Scholar-definition table 0x640bdc selects object vtable 0x640b24.
VA(0x00534970, 0x53)
MAC_ADDRESS(0x2325b0, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_scholar_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_scholar(properties);
}

VA(0x005349D0, 0x29)
MAC_ADDRESS(0x232600, 0x44)
type_shrine_def::type_shrine_def(int newObjectType, int newValue)
    : type_treasure_def(newObjectType, 0, newValue, 100)
{
}

// Shrine-definition table 0x640be8 selects object vtable 0x640b34.
VA(0x00534A00, 0x53)
MAC_ADDRESS(0x232644, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_shrine_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_shrine(properties);
}

VA(0x00534A60, 0x25)
MAC_ADDRESS(0x232694, 0x48)
type_witch_hut_def::type_witch_hut_def()
    : type_treasure_def(WITCH_HUT, 0, 1500, 80)
{
}

// Witch-hut definition 0x640bf4 selects object vtable 0x640b54.
VA(0x00534A90, 0x53)
MAC_ADDRESS(0x2326dc, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_witch_hut_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_witch_hut(properties);
}

MAC_ADDRESS(0x23272c, 0x50)
type_quest_creature_def::type_quest_creature_def(int creatureType, int questIndex)
    : type_black_box_creature_def(creatureType)
{
    m_objectType = SEER;
    m_subtype = questIndex;
}

VA(0x00534AF0, 0x9E)
MAC_ADDRESS(0x23277c, 0x68)
int type_quest_creature_def::getValue(TRmgZone* zone, type_random_map_generator* generator)
{
    if (generator->m_nextSeerHutPrototypeIndex != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->m_questArtifactPoolLow)
        return RMG_TREASURE_NOT_OFFERED;
    int value = type_black_box_creature_def::getValue(zone, generator);
    return (2 * value - 4000) / 3;
}

VA(0x00534B90, 0xE7)
MAC_ADDRESS(0x2327ec, 0xa4) // anchor-vtable + canonical hut/wrapper allocations; ret 0xc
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

MAC_ADDRESS(0x232890, 0x70)
type_quest_experience_def::type_quest_experience_def(int experience, int questIndex)
    : type_treasure_def(SEER, questIndex, (2 * experience - 4000) / 3, 10)
{
    this->m_experience = experience;
}

// Seer-hut definition tables 0x640c0c and 0x640c18 share this ICF body.
// Both classes exist independently and use the same availability checks:
// current prototype at +0xf58, then the exhausted-artifact flag at +0x10b4.
VA(0x00534C80, 0x34)
MAC_ADDRESS(0x232900, 0x34)
int type_quest_experience_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->m_nextSeerHutPrototypeIndex != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->m_questArtifactPoolLow)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

MAC_ADDRESS(0x232a48, 0x34)
int type_quest_gold_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->m_nextSeerHutPrototypeIndex != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->m_questArtifactPoolLow)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

VA(0x00534CC0, 0xE1)
MAC_ADDRESS(0x23293c, 0x9c)
type_object* type_quest_experience_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    TRmgObjectPropertiesRef* artifact = generator->selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    seerHut->m_experience = m_experience;
    return object;
}

MAC_ADDRESS(0x2329d8, 0x70)
type_quest_gold_def::type_quest_gold_def(int gold, int questIndex)
    : type_treasure_def(SEER, questIndex, (2 * gold - 4000) / 3, 10)
{
    this->m_gold = gold;
}

VA(0x00534DB0, 0xE8)
MAC_ADDRESS(0x232a84, 0xa4)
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

VA(0x00534EA0, 0x30)
MAC_ADDRESS(0x232b28, 0x58)
type_spell_scroll_def::type_spell_scroll_def(int newSpellLevel, int newValue)
    : type_treasure_def(SPELL_SCROLL, 0, newValue, 30)
{
    m_spellLevel = newSpellLevel;
}

VA(0x00534ED0, 0xC3)
MAC_ADDRESS(0x232b80, 0x108)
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

MAC_ADDRESS(0x232c88, 0x4c)
type_key_tent_def::type_key_tent_def(int subtype, int value)
    : type_treasure_def(BORDER_TENT, subtype, value, 10)
{
}

VA(0x00534FA0, 0x21)
MAC_ADDRESS(0x232cd4, 0x20)
int type_key_tent_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->m_nextKeyTentColor != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

// Definition vtable 0x640c30 slot 0 constructs the concrete 0x24-byte tent.
// The generator is the second factory argument; +0x20 receives m_value,
// not the definition subtype/color (that is already in its properties).
VA(0x00534FD0, 0x64)
MAC_ADDRESS(0x232cfc, 0x70)
type_object* type_key_tent_def::generate(TRmgObjectPropertiesRef* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    return new type_key_tent(properties, generator, m_value);
}

// Mac 0x232d6c and editor 0x49ce04 are retained out-of-line bodies placed
// between the key-tent factory and reset, so this is an ordinary source
// definition there: Mac calls it from every group owner, the editor's /O1
// callers call its copy, and the game expands it (its unreferenced copy is
// not linked). It takes only `this` and builds the 16x16 single-level map.
MAC_ADDRESS(0x232d6c, 0x104)
TRmgTreasureGroup::TRmgTreasureGroup()
    : m_map(RMG_TREASURE_GROUP_MAP_SIZE, RMG_TREASURE_GROUP_MAP_SIZE, 1), m_hasGuard(false), m_ready(false)
{
    reset();
}

// The treasure-group constructor calls reset after its map and vectors
// are constructed. This clears container entries without deleting objects,
// clears map-cell state, then sets every surface cell to dirt/frame zero.
// Complete-only role and ownership proven by 0x547360 and 0x5466e0.
// Reading the dimensions through getWidth()/getHeight() gives two more /Ob2
// sites that keep both _Destroy calls out of line here; their product
// without width/height locals costs 130, so discard still expands this body
// in assembleTreasureGroup and placeZoneTreasures. The canonical
// two-coordinate lookup expands here but is called by retail reset copies at
// 0x547625/0x547717. Keep its one ordinary body in this TU. The cell count
// is height * width, outermost extent first, as in the game's
// levels * height * width map buffer sizes.
VA(0x00535040, 0xC6)
MAC_ADDRESS(0x232e70, 0xa8) // anchor-callee 0x5473d2; thiscall, ret 0; retail-only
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

// Mac 0x232f18 follows reset and precedes outline finalization. Its live
// object loop releases each reservation, reloads the object, then deletes it.
MAC_ADDRESS(0x232f18, 0xac)
void TRmgTreasureGroup::discard()
{
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        m_objects[index]->releaseReservation();
        delete m_objects[index];
    }
    reset();
}

// Native 0x232fc4 marks the group ready and flags every surface-outline cell.
// Its retained callers are assembleTreasureGroup, placeSeerHutForArtifact and
// placeKeyTentGuard; Windows expands the same shared loop in those callers.
// Keep the map-item result in a named pointer: retail uses that complete
// address both in this retained editor body and in the game caller expansion.
MAC_ADDRESS(0x232fc4, 0x64)
void TRmgTreasureGroup::markPlacementOutline()
{
    m_ready = true;
    for (unsigned int index = 0; index < m_outline.size(); ++index) {
        TRmgMapItem* item = m_map.getMapItem(m_outline[index].m_x, m_outline[index].m_y);
        item->m_tileData.m_placementOutline = 1;
    }
}

// Native 0x233d18 tests each group's object trait before the caller checks
// its separate guard flag. The only retained caller is 0x24b22c.
MAC_ADDRESS(0x233d18, 0x60)
bool TRmgTreasureGroup::objectsAllowEntrances() const
{
    for (unsigned int index = 0; index < m_objects.size(); ++index) {
        int objectType = m_objects[index]->m_properties->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    return true;
}

// Mac keeps this shared group insertion at 0x233d78. Its four callers
// pass one object and a two-dimensional point; map storage uses level zero.
MAC_ADDRESS(0x233d78, 0xd4)
void TRmgTreasureGroup::addObject(type_object* object, TRmgPoint point)
{
    m_objects.push_back(object);
    TRmgMapPosition position(point.m_x, point.m_y, 0);
    m_map.addObject(*object, position);
}

// Complete-only guard placement. Mac 0x233088/0x2333fc captures the same
// trigger snapshot before translating the entrance and selected guard point.
// The position at sp+0xac survives the entrance scan and outline filtering;
// 0x233304..0x233310 reads the outline count before setting its level once.
// The two-coordinate scan at sp+0xa4 also serves the later outward fan.
// Retain the surface-point lookups whose copied arguments are visible at
// 0x233228, 0x233490 and 0x2335cc, and the shared point additions.
// These lifetimes recover the 0x3c game frame and all 73 branch-flow blocks.
// Residual: the expanded addition's Y-result register is compiler state; a
// named direction offset lowers the game, so keep the canonical operator+.
// The selected guard point uses the two-coordinate constructor: retail loads
// y before x and keeps the outline element address alive.
// The game's final direction comparison names the adjacent shipyard table
// at the same physical address as g_rmgDirections+0x40; retain direction<8.
// Open the next cell outward too; diagonals fan out to three cells.
// North is up; G is the guard, and each cell shows the direction index.
//   5 5 6 7 7
//   5 5 6 7 7
//   4 4 G 0 0
//   3 3 2 1 1
//   3 3 2 1 1
VA(0x00535110, 0x4AB)
MAC_ADDRESS(0x233028, 0x6a8) // anchor-callee 0x546843; thiscall, ret 4
VA_AT(h3maped, 0x0049cf34, 0x393)
bool TRmgTreasureGroup::addGuard(type_object* guard)
{
    traceOutline();
    // Retail 0x535150 saves the existing object's prototype; 0x535405
    // still reads that last prototype's trigger after inserting the guard.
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
        unsigned int direction = akAdvObjectTypeTraits[prototype->getType()].m_approachFromAnyDirection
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

// Complete-only group fit predicate. Restricted approach types reject
// entrances behind them; the other five neighbors reject incompatible
// entrance objects. Monsters and border guards ignore the border veto but
// must leave one traversable non-border neighbor. All map lookups use the
// surface plane; the original position reaches isPlacementBlocked unchanged.
//
// Mac 0x233700..0x233734 copies the trigger before translating the shared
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
VA(0x005355E0, 0x1F9)
MAC_ADDRESS(0x2336d0, 0x374) // anchor-callee 0x535ab9; thiscall, ret 0x10
bool TRmgTreasureGroup::canFitObject(TRmgObjectPropertiesRef* properties,
    TRmgMapPosition position)
{
    TObjectType* prototype = properties->m_prototype;
    int objectType = prototype->getType();
    TTilePoint trigger = prototype->getTriggerLoc();
    TRmgVector origin(position.m_x, position.m_y);
    origin.m_x -= trigger.m_x;
    origin.m_y -= trigger.m_y;
    if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection) {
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
                || !akAdvObjectTypeTraits[neighborType].m_approachFromAnyDirection)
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

// Collect positions next to existing object entrances. Objects whose land
// traits permit full approach consider all eight directions; others use
// the three southern ones. Candidate bounds leave a margin around the group map.
// A successful random choice transfers the object to the group and stamps
// its footprint on surface level zero. Names describe Complete-only roles.
// Mac retains addObject at 0x233cf0 and reuses the candidate position for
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
        if (akAdvObjectTypeTraits[existingPrototype->getType()].m_approachFromAnyDirection) {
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

VA(0x00535DF0, 0xEA)
MAC_ADDRESS(0x233e4c, 0x16c) // anchor-callee 0x5466c6/0x5355a4; thiscall, ret 0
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

// Complete-only cached perimeter walk. Scan y/x for the first nontraversable
// group cell, begin immediately above it, then walk cardinal directions.
// The cell predicates match the two retail expansions at 0x535f39 and
// 0x536000, including the byte-return entrance/gate queries. Like the
// prototype's buildOutline, reverse direction after each accepted step and
// stop before duplicating the first point.
// The shared land predicate restores the scan's branch polarity; direct
// map dimensions then restore initialization/reload scheduling. All 399 bytes
// and 32 blocks reproduce. A 41-state family tested initialized/assigned
// points, cached/direct bounds, and the predicate at the perimeter query;
// no other RMG score changed. Keep x == width after the scan, including the
// retail zero-height behavior; it is not a y == height exhaustion test.
// The retained vector<TRmgPoint>::insert matches all 582 bytes of the folded
// vector<type_artifact> body at 0x54d330, with identical new/delete calls.
// Direction-table references resolve to g_rmgDirections (0x69cdc0) and +4.
// The native perimeter uses the surface lookup overload; that call keeps
// this context exact.
VA(0x00535EE0, 0x18F)
MAC_ADDRESS(0x233fb8, 0x274) // anchor-callee 0x5468ea/0x53511b; thiscall, ret 0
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

VA(0x00536070, 0xFB)
MAC_ADDRESS(0x23422c, 0xec)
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

VA_COMPGEN(0x00536170, 0x21, SCALAR_DELETING_DTOR, t_abstract_random_generator)

VA_COMPGEN(0x005361B0, 0x23, SCALAR_DELETING_DTOR, TTerrainPlacementOp__TAbstractMap)

VA_COMPGEN(0x005361E0, 0x18, DEFAULT_CTOR_CLOSURE, TRmgObjectPropertiesRef)

#if defined(HOMM3_RMG_HOTFIX)
// Prototypes the generator can place: the footprint fits the mask frame and
// has a cell in its bottom row, where the outline starts; a monster's
// subtype is a creature type.
static bool isUsableRmgPrototype(const TObjectType& prototype)
{
    if (prototype.getWidth() < 1 || prototype.getWidth() > OBJECT_MASK_WIDTH
        || prototype.getHeight() < 1 || prototype.getHeight() > OBJECT_MASK_HEIGHT)
        return false;
    // writeMap serializes a hole in its reserved prototype slot; generation
    // never places it or walks its outline. Shipped holes have no footprint.
    if (prototype.getObjectType() == TERRAIN_HOLE)
        return true;
    s32 column = 0;
    while (column < prototype.getWidth()
        && (prototype.isPassableCell(column, 0) && !prototype.isTriggerCell(column, 0)))
        ++column;
    if (column == prototype.getWidth())
        return false;
    s32 mappedType = akAdvObjectTypeTraits[prototype.getObjectType()].m_nameRow;
    return mappedType != MONSTER || (prototype.getSubtype() >= 0
        && prototype.getSubtype() < kNumCreatureTypes);
}
#endif

// h3maped retains the constructor below this caller (0x49db76 after
// 0x49da08). Defining it first lets VC6 remove retail's allocation cleanup.
// The traits remap is an int load, also visible at Mac 0x234524; a scalar
// memcpy adds a retained call under the editor's compiler profile.
VA(0x00536200, 0x1AC)
MAC_ADDRESS(0x234440, 0x24c)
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
#if defined(HOMM3_RMG_HOTFIX)
        if (!isUsableRmgPrototype(m_objectsTxt.m_objectTypes[index]))
            continue;
#endif
        TRmgObjectPropertiesRef* properties =
            new TRmgObjectPropertiesRef(&m_objectsTxt.m_objectTypes[index]);
        type = akAdvObjectTypeTraits[type].m_nameRow;
        m_objectPrototypes[type].push_back(properties);
    }
#if defined(HOMM3_RMG_HOTFIX)
    // Without monsters, generateToFile fails before generation.
    if (m_objectPrototypes[MONSTER].size())
#endif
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

// The game loader inlines construction of each reference. Its owned outline
// vector is constructed before the scalar stores below; the 8x6 priority
// table is left uninitialized until the lazy builder sets its flag.
TRmgObjectPropertiesRef::TRmgObjectPropertiesRef(TObjectType* prototype)
{
    m_prototype = prototype;
    m_placementRule = NULL;
    m_refCount = 0;
    m_prototypeIndex = 0;
    m_preferredTerrain = eTerrainNone;
    m_prioritiesInitialized = false;
}

VA(0x005363B0, 0x1A9)
MAC_ADDRESS(0x2346a0, 0x18c)
t_abstract_random_generator::~t_abstract_random_generator()
{
    for (unsigned int object = 0; object < m_objects.size(); ++object)
        delete m_objects[object];
    for (int type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (unsigned int prototype = 0; prototype < m_objectPrototypes[type].size(); ++prototype)
            delete m_objectPrototypes[type][prototype];
}

#if defined(HOMM3_RMG_HOTFIX)
// Table rows up to the first row whose first field is blank.
static s32 countRmgPlacementRuleRows(const TSpreadsheetResource* sheet)
{
    s32 row = RMG_FIRST_DATA_ROW;
    while (row < sheet->getNumberOfRows()) {
        const TSpreadsheetResource::TStringVector& values = sheet->getRow(row);
        if (!values.size() || !values[0] || values[0][0] == ' ' || values[0][0] == 0)
            break;
        ++row;
    }
    return row - RMG_FIRST_DATA_ROW;
}

#endif

// The final lookup's temporary reverse iterator preserves the signed match
// sentinel and last-duplicate precedence. Construct it only on the guarded
// RHS: an empty group never forms a pointer offset. This natural iterator
// form also restores the reader's retained single-insert call and all six
// vector helper bodies while preserving the earlier constructor expansions.
// The indexed-lookup control over-inlines single-insert; persistent
// subtype cursors load end() eagerly, and an outer nonempty guard changes
// retail's CFG. Before enum recovery, combined lifetime/range families matched;
// these bytes do not prove unique original syntax. See docs/vc6/source-families.md.
// Mac 0x234998/0x2349a4 use separate object/terrain enum-vector families,
// distinct from the subtype integer/POD vector at 0x2348e4. The object list
// indexes the adventure-object traits/prototypes, establishing its domain.
// Loki's const getRecommendedTerrainMask accessor preserves the read-only
// bitset query retained by Mac 0x234db4 and expanded by editor 0x49dc9e.
// The game is exact. Editor residual: stack homes, with all 49 blocks,
// calls and relocations aligned. A const
// prototype pointer and direct mask.test spelling do not improve the editor;
// isRecommendedTerrain retains an extra editor call and changes game inlining.
// One function-scope index for the rule, score and prototype loops (99.36),
// or the prototype loop reusing the rule loop's index, is not better
// (2026-12-06).

VA(0x00536560, 0x5F2)
MAC_ADDRESS(0x23486c, 0x6a0) // anchor-string rand_trn.txt; thiscall, ret 0; retail-only
void t_abstract_random_generator::readObjectPlacementRules()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006827F4, rmgPlacementRulesFilename, "rand_trn.txt"));
    int row = RMG_FIRST_DATA_ROW;
    std::vector<TAdventureObjectType> objectTypes;
    std::vector<TTerrainType> terrains;
    std::vector<int> subtypes;
    TAdventureObjectType objectType;
    int subtype;
    TTerrainType terrain;
#if defined(HOMM3_RMG_HOTFIX)
    s32 tableRows = countRmgPlacementRuleRows(sheet);
#endif
    for (; row < sheet->GetNumberOfRows();) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (row == RMG_FIRST_DATA_ROW + tableRows)
            break;
#else
        if (values[0][0] == ' ' || values[0][0] == 0)
            break;
#endif
#if defined(HOMM3_RMG_HOTFIX)
        bool usable = values.size() >= static_cast<u32>(RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES + 2 * tableRows);
        for (u32 column = 0; usable && column < values.size(); ++column)
            usable = values[column] != 0;
        if (!usable) {
            ++row;
            continue;
        }
#endif
        TRmgObjectPlacementRule rule;
        rule.m_index = row - RMG_FIRST_DATA_ROW;
        objectType = H3_ENUM_DECODE(TAdventureObjectType, atoi(values[RMG_PLACEMENT_COLUMN_OBJECT_TYPE]));
        subtype = atoi(values[RMG_PLACEMENT_COLUMN_SUBTYPE]);
        terrain = H3_ENUM_DECODE(TTerrainType, atoi(values[RMG_PLACEMENT_COLUMN_TERRAIN]));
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
             terrain = H3_ENUM_DECODE(TTerrainType, terrain + 1))
            rule.m_terrainScores[terrain] = atoi(values[terrain + RMG_PLACEMENT_COLUMN_TERRAIN_SCORES]);
        for (; terrain < kNumTerrainTypes; terrain = H3_ENUM_DECODE(TTerrainType, terrain + 1))
            rule.m_terrainScores[terrain] = RMG_PLACEMENT_INVALID;
        m_placementRules.push_back(rule);
        ++row;
    }
    int ruleCount = m_placementRules.size();
#if defined(HOMM3_RMG_HOTFIX)
    // Score columns retain their source row indices, including skipped rows.
    for (s32 ruleIndex = 0; ruleIndex < ruleCount; ++ruleIndex) {
        TRmgObjectPlacementRule& rule = m_placementRules[ruleIndex];
        const TSpreadsheetResource::TStringVector& values =
            sheet->getRow(rule.m_index + RMG_FIRST_DATA_ROW);
        rule.m_adjacentScores.resize(tableRows, 0);
        rule.m_blockedScores.resize(tableRows, 0);
        for (s32 index = 0; index < tableRows; ++index) {
            rule.m_adjacentScores[index] = atoi(values[index + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
            rule.m_blockedScores[index] = atoi(values[index + tableRows + RMG_PLACEMENT_COLUMN_NEIGHBOUR_SCORES]);
        }
    }
#else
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
#endif
    sheet->dispose();

#if defined(HOMM3_TARGET_MAC)
    // CodeWarrior's 32K frame limit: Mac 0x23486c news both tables in one 0xd980 block.
    struct TPlacementTables {
        std::vector<TRmgObjectPlacementRule*> m_rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][10];
        std::vector<int> m_subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][10];
    };
    TPlacementTables* tables = new TPlacementTables;
    std::vector<TRmgObjectPlacementRule*> (&rulesByType)[ADVENTURE_OBJECT_TRAIT_COUNT][10] =
        tables->m_rulesByType;
    std::vector<int> (&subtypesByType)[ADVENTURE_OBJECT_TRAIT_COUNT][10] =
        tables->m_subtypesByType;
#else
    std::vector<TRmgObjectPlacementRule*> rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
    std::vector<int> subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][kNumTerrainTypes];
#endif
    for (int index = 0; index < ruleCount; ++index) {
        TRmgObjectPlacementRule* rule = &m_placementRules[index];
        rulesByType[objectTypes[index]][terrains[index]].push_back(rule);
        subtypesByType[objectTypes[index]][terrains[index]].push_back(subtypes[index]);
    }
    for (objectType = NOTHING; objectType < ADVENTURE_OBJECT_TRAIT_COUNT;
         objectType = H3_ENUM_DECODE(TAdventureObjectType, objectType + 1)) {
        for (int index = 0; index < m_objectPrototypes[objectType].size();
             ++index) {
            TRmgObjectPropertiesRef* properties = m_objectPrototypes[objectType][index];
            TObjectType* prototype = properties->m_prototype;
            properties->m_placementRule = NULL;
            for (terrain = eTerrainDirt; terrain < eTerrainRock;
                 terrain = H3_ENUM_DECODE(TTerrainType, terrain + 1)) {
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
#if defined(HOMM3_TARGET_MAC)
    delete tables;
#endif
}

// Rank a footprint against terrain and already placed objects. The caller
// at 0x5375ff keeps only positive scores in its weighted candidate pool.
// This method temporarily marks affected objects and clears all five marks
// before returning. Names describe retail roles; there is no DC counterpart.
// memset zeroing of terrainSeen/marks (dword,dword,word + one rep stosd, as
// retail) and a non-const terrain-mask reference keep the two <48> tests out
// of line (88.46 -> 90.95); a const mask, .test() or a bool local re-inline them.
// Residual: retail retains bitset<48>::test at 0x536ca3/0x536cc1 and
// bitset<10>::test at 0x536d06; these subscript/conversion expansions
// still inline test and retain _Xran. Direct .test calls also expand the
// exception construction. Provisional footprint wrappers did not recover
// those calls, so they were removed.
// A temporary inline_depth(0) diagnostic on just those three .test calls
// (since removed) matched the opening draw/passability call sequence and left
// the gate extraction, clamp operands, neighbor-loop lowering and local
// homes divergent. Canonical min/max with (coordinate, bound) gives retail's
// compare polarity; the byte gate accessor gives its shr/test-byte form.
// The remaining neighbor loop is strength-reduced to pointers here while
// retail recomputes its array address. Do not infer source assertions from
// its redundant lea. The insert callee's widget* name is an ICF alias of
// this pointer-vector instantiation, not another inlining difference.
// Further public-API/lifetime controls leave all three tests expanded: a
// const prototype (selecting const operator[]), the position-value getMapItem
// overload (byte-flat) and aggregate zero initialization of both scratch
// arrays. None emits bitset<10>::test. Aggregate zero initialization scores
// above memset; keep the accesses while resolving the caller's inliner state.
// Mac 0x2351c8..0x235208 keeps one cell position in memory for both scans
// (level stored once, row and column rewritten per iteration) and looks it
// up through the generator's by-value getMapItem (the dead second copy at
// 0x235294/0x235598).
// Replay: both images refuse test (cost 58; isPlacementBlocked expands it
// at 61) only if this root's budget per remaining site falls about a third,
// i.e. a root cost near 754..825 or 19+ more free sites after the terrain
// mask read. Mac 0x2352fc returns -5000 straight after destroying the
// vector, so the footprint scan is not an inlined helper.
// The 8x6 footprint plus a one-cell border; footprint cell (column, row)
// is marks[column + 1][row + 1].
// marks[c][r] lies at P + (1 - c, 1 - r): c grows west, r north. North is
// up; a 3x2 footprint #, its position P (marks[1][1]) and the border o:
//   c: 4 3 2 1 0
//      o o o o o  r = 3
//      o # # # o  r = 2
//      o # # P o  r = 1
//      o o o o o  r = 0
// The row and column counters are function-scope unsigned ints shared by the
// cell scan and the footprint loops. This raises the game copy 91.6960 ->
// 91.7438 and the h3maped copy 88.6247 -> 88.6538.
// Semantic re-derivation (2026-12-06): every condition, clamp and bound
// agrees with retail. Retail evaluates all four neighbor bounds before
// either loop, in the order first row (0x536d42, min(y + 1, height)), last
// row (0x536d57, max(y - 2, 0)), first column (0x536d81, min(x + 1,
// width)), last column (0x536d9e, max(x - 2, 0)); the inner loop starts
// from the hoisted first row (`mov eax, ebx` at 0x536dc2). Function-scope
// bound locals in that order: game 91.74 -> 92.35%, h3maped 88.65 -> 93.48%.
// Residual there: ours strength-reduces the mark loop to a pointer walk.
// Failed probes: neighbor bounds hoisted into block-scoped locals with a
// reference marks update (86.34); unsigned neighbor counters with static_cast
// bounds (87.89); an 80-step declaration-order search found no order above
// 91.7438, and equal-score orders are not adopted without retail evidence.
// 2026-12-06: both retail copies leave the mark loop unreduced (index
// recomputed, a dead `lea` of the cell address after the `or`); h3maped's is
// also unrotated. `nearRow = firstRow; while (1) { if (nearRow >= lastRow)
// break; ...; ++nearRow; }` reproduces h3maped's loop exactly (93.48 ->
// 94.43) but costs ~6 cb, so getBCellPassable's test is no longer refused
// and the call stays out of line; the game copy then stays unrotated where
// retail rotates (91.74 -> 89.41). Not adopted. A plain while, for(;;)+break,
// a reference local per cell and a function-scope cell pointer shared with
// the first scan all keep the reduced loop (86.32-93.48).
// 2026-12-07: the game build's calls now equal retail's (the three bitset
// tests stay calls; `vc6 states` finds no budget difference at root cost
// 1498), so the "Residual" and "Replay" lines above are history; what is
// left is the mark loop's reduction and the frame.
VA(0x00536BC0, 0x5F4)
MAC_ADDRESS(0x23515c, 0x7a0) // anchor-callee 0x5375ff; thiscall, ret 0x10; retail-only
VA_AT(h3maped, 0x0049e1bf, 0x50e)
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

                // Retail 0x536d34 overwrites the complete mark with one
                // before marking the surrounding area; retain that store.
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

VA(0x005371C0, 0x1DA)
MAC_ADDRESS(0x2358fc, 0xb8)
void t_abstract_random_generator::addObject(type_object* object, TRmgMapPosition position)
{
    m_map.addObject(*object, position);
    m_objects.push_back(object);
}

// Map-decoration caller 0x537a59 passes a position value and progress share.
// The body uses base fields and virtual object insertion; ownership/name provisional.
// Weighted decoration placement maintains a neighboring-cell worklist.
// Mac 0x23603c..0x236084 expands the byte-valued land predicate before
// clearing the obstacle-fill mark. Keep those shared cell operations.
// Both images destroy the four candidate vectors separately on the
// no-candidate path, so it is an early continue. Mac 0x235bf0..0x235c18 and
// both Windows images reread the prototype type for each version test, so
// the tests are spelled in place; a single-use static type/version
// predicate given the prototype lowers the game.
// Both lookups go through the generator's by-value getMapItem: Mac
// 0x235a78..0x235ab4 and 0x235fc0..0x235ff8 copy the position twice more
// (one copy dead) before the map formula, the pattern CodeWarrior gives that
// nested by-value forwarder. VC6 then keeps the map lookup out of line at
// depth 2 in both images, as retail does.
// Mac 0x235b9c..0x235de0 walks the decoration table by an unsigned index
// (cmplwi 0x2d) into a held type value and indexes m_objectPrototypes[type]
// directly; retail likewise keeps this+type*16 and folds the vector offset
// (add, then +0x38). Mac reuses that index register for the weighted
// selection and writes properties/candidatePosition to the same slots in
// both phases, so they share one declaration; both Windows frames then
// shrink by the 0x1c of a second bounds/position pair.
// The footprint bounds are set bottom first, then top, left and right, the
// order traceZoneBoundary's bounds use: retail stores the bottom before the
// right edge (0x537587, 0x53758a) and Mac loads the height before the
// position's y (0x235c20, 0x235c24), which CodeWarrior does only for that
// order (compiled; top-first loads y first). Left-first orders leave the
// game's y and z in each other's registers (99.43).
// The clipped neighbourhood reads the map extents through getWidth() and
// getHeight(). Inline budget (replay): the positions and weights appends
// keep insert(P, x) as a call, which needs budget / remaining sites below
// 64 at both (it was 64 at each). The two accessors are two more sites
// after them (1797 over 30 and 29 sites: 59 and 61); the 128 the unexpanded
// inserts leave also expands _Destroy in the pending vector's destructor,
// as retail does. Both images are exact with them; with the fields the
// game expands both inserts and the editor keeps the positions append a
// call.
// A reference to m_objectPrototypes[type], a pointer-walked table, z before
// the bounds, a hoisted score and reusing item for the neighbour lookup are
// lower or flat.
// Candidate anchors put the start cell S under each blocked
// footprint cell in turn. For a fully blocked 3x2 object they
// are S and each o; North is up:
//   S o o
//   o o o
VA(0x005373A0, 0x53D)
MAC_ADDRESS(0x2359b4, 0x76c)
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
        // Retail constructs a fourth vector at frame -0x84 and destroys it
        // before weights (-0x48), positions (-0x58), candidates (-0x38).
        // No element use survives. Mac 0x235b84 constructs it with
        // 0x235154, the object-type vector constructor that
        // readObjectPlacementRules (0x2348b0) uses for its objectTypes; the
        // decoration table holds object types. The name is provisional.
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

// Retail 0x549c91 calls this base-prefix pass after coastal marking.
// Keep the canonical tile-field names: bits 26/27 and 25 are observed here,
// regardless of their additional roles in zone connection and road routing.
// One shared position value preserves all three scans and avoids an extra
// position constructor. The ordinary isPassable predicate recovers the
// progress/placement branch layout and all 409 retail bytes. Member/free and
// positive/negative predicate controls all reproduce the same exact caller.
// In-caller field tests, flattened dispatch and a named eligibility value
// fall short; a shared progress notifier is flat.
VA(0x00537970, 0x199)
MAC_ADDRESS(0x236120, 0x2c4)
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

// Retail-only constructor: base and member initialization precede template
// loading. Hero eligibility uses bytes within the canonical attributes field;
// 0x537d11/+0x3a excludes special heroes, +0x38/+0x39 selects map-version availability.
// The three availability bytes have a typed retail view alongside the
// canonical Dreamcast unsigned attributes word in THeroTraits.
// Explicit special/version branches reproduce retail's byte loads and CFG.
// The two default-limit counted loops also belong to this reconstruction:
// replacing either one alone with fill_n retains string::_Tidy; replacing
// both leaves a nested budget of 134 against its cost 152. Ordinary loops
// recover the natural expansion and all 680 retail bytes. The 60-state
// policy/range family and three 51-state followups preserve canonical helper
// boundaries; empty-member/array-fill alternatives alone do not close it.
// The joint winner preserves all sibling scores. Native policy/limit oracles
// cover all four attribute bytes, versions, old flags and duplicate overrides.
VA(0x00537B10, 0x2A8)
MAC_ADDRESS(0x2363e4, 0x2ec)
type_random_map_generator::type_random_map_generator(
    int width, int height, int levels, int humanPlayers, int humanTeams,
    int computerPlayers, int computerTeams, int waterContent,
    int monsterStrength, type_progress_bar* progress, int mapVersion)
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

VA_COMPGEN(0x00537DC0, 0x21, SCALAR_DELETING_DTOR, type_random_map_generator)

VA(0x00537DF0, 0x200)
MAC_ADDRESS(0x23685c, 0x1cc)
type_random_map_generator::~type_random_map_generator()
{
    for (unsigned int zone = 0; zone < m_zones.size(); ++zone)
        delete m_zones[zone];
    for (unsigned int mapTemplate = 0; mapTemplate < m_templates.size(); ++mapTemplate)
        delete m_templates[mapTemplate];
    for (unsigned int definition = 0; definition < m_objectGenerators.size(); ++definition)
        delete m_objectGenerators[definition];
}

// Role-derived ordinary helpers: the retail coordinator snapshots player
// counts before each pass. Separate lifetimes preserve those parameter values
// and let VC6 choose the nested findZone/vector call boundaries.
// One connection record serves every row (Mac keeps it at 0x38(r1)): its
// address escapes to push_back on an earlier iteration, so each flag store
// invalidates the field-vector pointer and retail reloads it before every
// column, exact in the editor. A per-row record keeps the pointer live, and
// the zone-file field predicate adds null tests retail lacks. Mac 0x237144
// tests column 76 against ' ' again after column 77's nonempty test; VC6
// folds that repeated test.
MAC_ADDRESS(0x2370bc, 0x230)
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

#if defined(HOMM3_RMG_HOTFIX)
void TRmgTemplate::getPlayerSlots(b8* humanSlots, b8* allSlots) const
{
    std::fill(humanSlots, humanSlots + RMG_PLAYER_COUNT, false);
    std::fill(allSlots, allSlots + RMG_PLAYER_COUNT, false);
    for (u32 index = 0; index < m_zones.size(); ++index) {
        const TRmgTemplateZone* zone = m_zones[index];
        if (zone->m_kind == RMG_TEMPLATE_HUMAN)
            humanSlots[zone->m_playerIndex] = allSlots[zone->m_playerIndex] = true;
        else if (zone->m_kind == RMG_TEMPLATE_COMPUTER)
            allSlots[zone->m_playerIndex] = true;
    }
}

bool TRmgTemplate::hasPlayerSlots(s32 humanPlayers, s32 computerPlayers) const
{
    b8 humanSlots[RMG_PLAYER_COUNT];
    b8 allSlots[RMG_PLAYER_COUNT];
    getPlayerSlots(humanSlots, allSlots);
    s32 humans = 0;
    s32 players = 0;
    for (s32 seat = 0; seat < RMG_PLAYER_COUNT; ++seat) {
        humans += humanSlots[seat] != 0;
        players += allSlots[seat] != 0;
    }
    return humans >= humanPlayers && players >= humanPlayers + computerPlayers;
}

void TRmgTemplateZone::getTownCategories(s32* densities, s32* counts) const
{
    static const ERmgTownPlacementParameter densitySlots[RMG_TOWN_CATEGORY_COUNT] = {
        RMG_TOWN_PLAYER_CASTLE_DENSITY, RMG_TOWN_PLAYER_BASIC_DENSITY,
        RMG_TOWN_NEUTRAL_CASTLE_DENSITY, RMG_TOWN_NEUTRAL_BASIC_DENSITY
    };
    static const ERmgTownPlacementParameter countSlots[RMG_TOWN_CATEGORY_COUNT] = {
        RMG_TOWN_PLAYER_CASTLE_COUNT, RMG_TOWN_PLAYER_BASIC_COUNT,
        RMG_TOWN_NEUTRAL_CASTLE_COUNT, RMG_TOWN_NEUTRAL_BASIC_COUNT
    };
    for (s32 category = 0; category < RMG_TOWN_CATEGORY_COUNT; ++category) {
        densities[category] = m_townPlacement[densitySlots[category]];
        counts[category] = m_townPlacement[countSlots[category]];
    }
}

// Nonpositive densities disable a category, as in retail.
static bool hasRepresentableRmgDensities(const s32* densities, const s32* counts,
    s32 categoryCount)
{
    s32 product = 1;
    s32 category;
    for (category = 0; category < categoryCount; ++category) {
        if (densities[category] <= 0)
            continue;
        if (densities[category] > RMG_MAXIMUM_DENSITY_PRODUCT / product)
            return false;
        product *= densities[category];
    }
    s32 countLimit = RMG_MAXIMUM_DENSITY_PRODUCT / product - 1;
    for (category = 0; category < categoryCount; ++category) {
        if (densities[category] > 0
            && (counts[category] < -countLimit || counts[category] > countLimit))
            return false;
    }
    return true;
}

// Sizes scale the layout and bound boundary roughness; player numbers are
// 1-8, or 0 (none) outside player zones; density arithmetic stays in range.
bool TRmgTemplateZone::isUsable() const
{
    if (m_size <= 0)
        return false;
    s32 lowestPlayer = m_kind == RMG_TEMPLATE_HUMAN
        || m_kind == RMG_TEMPLATE_COMPUTER ? 0 : -1;
    if (m_playerIndex < lowestPlayer || m_playerIndex >= RMG_PLAYER_COUNT)
        return false;
    s32 townDensities[RMG_TOWN_CATEGORY_COUNT];
    s32 townCounts[RMG_TOWN_CATEGORY_COUNT];
    getTownCategories(townDensities, townCounts);
    if (!hasRepresentableRmgDensities(townDensities, townCounts, RMG_TOWN_CATEGORY_COUNT))
        return false;
    if (!hasRepresentableRmgDensities(m_mineDensities, m_mineCounts, NUM_RESOURCES))
        return false;
    // placeZoneTreasures skips bands with a maximum below 100.
    s32 treasureDensities[RMG_TREASURE_BAND_COUNT];
    s32 treasureCounts[RMG_TREASURE_BAND_COUNT] = {0};
    for (s32 band = 0; band < RMG_TREASURE_BAND_COUNT; ++band)
        treasureDensities[band] = m_treasure[band].isActive() ? m_treasure[band].m_density : 0;
    return hasRepresentableRmgDensities(treasureDensities, treasureCounts, RMG_TREASURE_BAND_COUNT);
}

// Templates are offered only with usable zones whose distinct player
// numbers seat the humans, then every player.
bool TRmgTemplate::isUsable(s32 humanPlayers, s32 computerPlayers) const
{
    if (!m_zones.size())
        return false;
    for (u32 index = 0; index < m_zones.size(); ++index) {
        if (!m_zones[index]->isUsable())
            return false;
    }
    return hasPlayerSlots(humanPlayers, computerPlayers);
}
#endif

// Retail-only rmg.txt coordinator. The normalized map volume uses 36*36
// cells per size unit; islands halve it with a minimum of one. Rows 76..84
// describe bidirectional connections after the canonical zone reader.
// The shared rejection arm restores retail's single destructor/delete pair;
// acceptance first, acceptance plus continue, and two independent delete
// sites all fall short. Mac keeps the player-slot check as a TRmgTemplate
// method after findZone. The map editor's /O1 copy (0x49f0cd) scans the
// block with the row cursor itself, after saving its first row
// (mov edi,[row]; inc [row]); in the editor only the connection reader's
// unplaced label differs.
// The sheet is released through ResourceManager::Dispose, as every other
// spreadsheet loader does (creature traits, hero and spell definitions,
// seer huts, creature banks): that remaining inline site after the
// template push_back is what keeps the name's assign(const char*, size_t)
// a call in the game, as retail does. Residual (game): sheet and template
// register homes and the volume product's operand order. Mac deletes the
// rejected template at two sites (size, then slots); both Windows images
// keep one destructor/delete pair, and the editor is exact with one.
// Frame/register homes and field-pointer reloads also differ. The four
// size() calls and the template push_back's
// insert are retained in retail under ICF-folded labels. Assignment
// operator, a named name pointer, explicit strlen, volume-product order and
// separate island division are flat; separate size-reject and slot-reject
// deletes (Mac's order) keep two destructor calls; flattened
// parsing/validation passes expand findZone and vector calls retail
// retains. Preserve the ordinary helpers and the single cleanup.
VA(0x00537FF0, 0x482)
MAC_ADDRESS(0x2372ec, 0x304)
void type_random_map_generator::loadTemplates()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00682804, rmgTemplatesFilename, "rmg.txt"));
    int mapSize = m_map.getHeight() * m_map.getWidth() * m_map.m_numberLevels / 1296;
    int row = RMG_FIRST_DATA_ROW;
    if (m_waterContent == RMG_WATER_ISLANDS)
        mapSize = max(mapSize / 2, 1);
    for (; row < sheet->GetNumberOfRows();) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (values.size() <= RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE)
#else
        // Retail bug: a row that ends at the minimum size passes this test
        // and the maximum size is read past it.
        if (values.size() < RMG_TEMPLATE_COLUMN_MAXIMUM_SIZE)
#endif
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
#if defined(HOMM3_RMG_HOTFIX)
            accepted = mapTemplate->isUsable(m_humanPlayerCount, m_computerPlayerCount);
#else
            accepted = mapTemplate->hasPlayerSlots(
                m_humanPlayerCount, m_computerPlayerCount);
#endif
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

// Mac counts every fixed-field loop (mines, mine densities, terrain,
// monsters, treasure) in one register, r20 (0x236db0..0x23702c), as it does
// the town countdown: one shared index, which also gives the editor retail's
// operand order in the mine-count load. Exact in both images; separate
// per-loop counters, a mine/density-only share and reversed index sums leave
// the editor at 99.98%.
VA(0x00538480, 0x687)
MAC_ADDRESS(0x236a28, 0x694)
void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, TRmgTemplate* mapTemplate,
    int firstRow, int endRow, int humanPlayers, int computerPlayers,
    int mapVersion)
{
    for (int row = firstRow; row < endRow; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (values.size() > RMG_TEMPLATE_COLUMN_ZONE_INDEX
            && isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ZONE_INDEX]) &&
#else
        // Retail bug: a row ending before the zone index still reads it.
        if (values.size() >= RMG_TEMPLATE_COLUMN_ZONE_INDEX
            && isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ZONE_INDEX]) &&
#endif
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

// Complete-only object-generator roster. Retail proves construction followed
// by canonical append through all three stages of VC6's real inline
// ladder: early sites retain vector::insert(pos, value), middle sites retain
// vector::insert(pos, 1, value), and late sites retain vector::push_back.
// Those are compiler expansion choices for one honest source operation, not
// three manually selected overloads.  The four loops below are likewise the
// only repeated structures present in retail; every other registration is an
// unrolled source statement.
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
//   the seer-hut loop declares its own counter (reusing the first loop's
//   measures h3maped 99.87 -> 99.95, against that record).
// - The root's cost must be 8011..8013 for the game's pattern (replay): at
//   8010 the expansion of insert(pos, value) starts one site late (the
//   artifact 0x45 and resource 0x4c registrations swap their retained call).
//   The two creature loops are the same text, braced alike (the loop and
//   its test), and the one-statement dwelling loop is not: 8012. That count
//   is the retail fact; braces on either test alone or a closing `return;`
//   (8011) measure the same, and the editor's bytes do not move with any.
// Both creature loops assign the count with if/else straight into the loop
// counter: Mac branches to two separate count loads (unlike the dwelling
// loop's one-armed overwrite), and the retail loop entries (mov/dec/test)
// of both images reject a ternary-plus-copy local. m_disabledKeyTents is an
// MSL vector<bool> on Mac; VC6's std::vector<bool> is the byte vector with
// the same inline costs (compiled).
// Retail calls vector<type_treasure_def*>::insert(pos, n, value) at 0x54d120,
// the pointer-vector body recruit.cpp labels for widget; `homm3 delink`
// admits that fold once this caller matches.
// Residual (h3maped 99.87): the fourth key tent's inlined constructor stores
// subtype, value, type, density; ours stores type first, as retail does at
// the other four sites.
VA(0x00538B10, 0x2241)
MAC_ADDRESS(0x2375f0, 0x4880)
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
// Player zones placed underground require an underground town alignment;
// same-level zones with different template IDs must keep 80% of the sum of
// their nominal radii. The whole-position copies are retained retail evidence.
// Mac 0x23bf6c retains getRmgDistance on the XY bases of these owned
// positions. Restoring that shared call reproduces every Windows byte;
// its source partner TRmgZone::canConnect uses the same helper.
VA(0x0053AD60, 0x113)
MAC_ADDRESS(0x23be70, 0x14c) // anchor-callee 0x53e2ea/0x53af04; thiscall, ret 4
VA_AT(h3maped, 0x004a1701, 0xf4)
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

// Candidate selector 0x53b970 passes an existing center, the zone being
// placed and its 12-byte position vector. Retail samples offsets around
// the center and appends positions accepted by canPlaceZone. Provisional
// role name; Complete-only, no Dreamcast counterpart.
// Each probe stores its coordinates straight into the zone: Mac 0x23c09c..
// 0x23c0a4 and 0x23c1ec..0x23c1f4 write the two converted values and the
// level to zone+0x10/0x14/0x18 with no constructed position between, as the
// opposite-level probe does (Mac 0x23c0f0..0x23c104, editor 0x4a18f7..
// 0x4a1913). Retail converts y before x (0x53aeda sines, 0x53aee9 cosines)
// and keeps y on the stack across the second conversion, so y is a local
// formed first. The center's position is copied from the member (Mac
// 0x23bff8..0x23c004 loads the three fields) and each accepted position is
// read back through getLevelPosition(), which preserves the snapshot even
// if the predicate changes the zone.
// Retail stores x and y before it computes the new level (0x53af56..
// 0x53af61), so the level is formed after those two stores.
// Inline budget (replay): the last push_back's insert(pos, n, value) expands
// two of its size() calls, which needs 701..784 left there. This body sits
// at the 1000 floor and charges three getLevelPosition() copies and two
// inserts (728). A fourth accessor copy for the center leaves 680, and the
// former constructed candidates (two more charged constructors) 618; both
// are byte-identical elsewhere and expand one size() only.
VA(0x0053AE80, 0x36A)
MAC_ADDRESS(0x23bfbc, 0x28c) // anchor-callee 0x53bab9/0x53bb23; thiscall, ret 0xc
VA_AT(h3maped, 0x004a17f5, 0x172)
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
// helper. The map editor retains it at 0x4a1967; the game expands both calls.
// Keep the destination zone pointer through the vector-size comparison:
// retail loads its index afterward. Snapshotting the index first lets VC6
// fold away the empty-vector path; this order matches all 134 retail bytes.
// Mac 0x23c274..0x23c28c likewise reads the vector count before the index.
MAC_ADDRESS(0x23c248, 0x9c)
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
VA(0x0053B1F0, 0xFE)
MAC_ADDRESS(0x23c2e4, 0x170)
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

// Called by the zone-position selector at 0x53bb38 with a generated zone,
// its vector of 12-byte candidate coordinates and the requested map size.
// Prefer unused levels, then maximum connections, then the smallest square
// enclosing the existing zones plus this candidate. Complete-only code;
// the role and call ABI are retail-proven; source names remain provisional.
// The ordinary by-value position setter preserves three loads before the
// stores; direct field assignment interleaves them. Retail retains all four
// connection-vector size calls: the first expanded counting pass has a
// nested budget of exactly the size call's cost (42) unless the two later
// zone sizes are read through getSize, whose two extra candidate sites lower
// that budget to 40. Default construction followed by assignment of the
// bounds-pass position, as in getInitialZoneBounds, fixes the LEA operand
// order at +0x3e5; copy initialization and a lifetime-extended const
// reference emit the other order. Keeping the connection helper's
// destination pointer recovers both receiver chains; localizing
// bestConnections or grouping the connection/bounds phases in scopes does
// not. One function-scope index serves every pass, as Mac 0x23c454 keeps
// every loop counter in r27: a separate bounds-pass index takes another
// slot and reorders its zero stores, a level-block-scoped index commutes the
// second expanded helper's [connections + offset] load, and separate
// level-block while counters commute the first. Exact; an unsigned helper
// index, swapped result/slot births and a named second-pass count were flat
// before the shared index.
// Map editor (/O1) residue 98.74: the first two candidate passes form
// `offset + begin` where retail forms `begin + offset` (+0x10a and two in the
// second pass). Measured 2026-12-04 over the four index choices (level-block
// zone loop, level-block while counters, candidate passes, zone-bounds pass;
// shared function-scope index or own declaration): only the fully shared
// index is exact in the game, and only own indices for the passes and the
// bounds pass (with a separate level-block zone index) are exact in the
// editor (that form: game 99.71). Declaring the shared index ahead of
// bestConnections is flat in both; declaring bestConnections after the level
// block lowers both. No single form serves both images yet.
VA(0x0053B2F0, 0x678)
MAC_ADDRESS(0x23c454, 0x62c) // anchor-callee 0x53bb38; thiscall, ret 0xc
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

#if defined(HOMM3_RMG_HOTFIX)
// A layout can exhaust its candidates even after template validation.
struct TRmgZonePlacementFailure {};
#endif

// Complete-only zone-position selector. The first zone starts at the
// origin on either eligible level; later zones sample template neighbors,
// falling back to all placed zones before applying the shared filter.
// Retail retains the candidate append/filter calls and chooses an unsigned
// vector index with rand() % size(). Role-derived name, no DC counterpart.
// Exact 562-byte body: preserve the destination slot, separate unsigned
// count/index locals, and an owned snapshot of the selected coordinate.
// The shared getter's owned return result restores the two retained
// single-position vector insert calls at 0x54c3f0; a direct member return,
// or naming only the getter result without that snapshot, falls short. All eight call
// relocations, the unwind reference and every non-relocation byte agree.
// Related assigned snapshots keep the boundary builder exact and preserve
// the fill caller's established insertion/erasure boundaries. The level
// count goes through the map accessor: the editor loads it before comparing
// it with the constant level number it then stores.

VA(0x0053B970, 0x232)
MAC_ADDRESS(0x23ca80, 0x20c) // anchor-callee 0x53bde2/0x53be39; thiscall, ret 8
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
#if defined(HOMM3_RMG_HOTFIX)
    if (!count)
        throw TRmgZonePlacementFailure();
#endif
    unsigned int selected = rand() % count;
    TRmgMapPosition selectedPosition;
    selectedPosition = candidates[selected];
    zone->setLevelPosition(selectedPosition);
}

VA(0x0053BBB0, 0xFD)
MAC_ADDRESS(0x23cc8c, 0xf8)
VA_AT(h3maped, 0x004a2105, 0x87)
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

// Complete-only initialization, called by generation coordinator 0x549930.
// The two placement passes precede normalization to a centered square.
// Names are role-derived; the Dreamcast build has no RMG counterpart.
// Direct table expressions preserve retail's unusual sentinel/version loop;
// caching one town entry lets VC6 fold it away. Named scaled-width/height
// locals are flat. The retained chooseCreatureTownType call is restored.
// The centered square's span is the larger of the horizontal and vertical
// extents, horizontal first. Mac counts the two placement passes from 1 to 3
// (0x23cfa4, 0x23cfe4) and keeps one index register (r28) for all four
// loops: the scaling loop reuses slotIndex, which also gives the editor's
// placement counters retail's parameter-home slot (exact in both images).
// A separate final index, a hoisted declaration and folding minimumSize into
// mapSize are flat for the editor.
VA(0x0053BCB0, 0x33B)
MAC_ADDRESS(0x23cd84, 0x458)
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
#if defined(HOMM3_RMG_HOTFIX)
        // The generator owns the zone only after successful placement.
        std::auto_ptr<TRmgZone> pendingZone(zone);
#endif
        if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]
                + slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0
            && slot->m_playerIndex >= 0
            && m_playerIndexMap[slot->m_playerIndex + 1] >= 0
            && m_townChoices[m_playerIndexMap[slot->m_playerIndex + 1]] != eTownNeutral)
            zone->m_alignment = m_townChoices[m_playerIndexMap[slot->m_playerIndex + 1]];
        positionZone(zone, mapSize);
        m_zones.push_back(zone);
#if defined(HOMM3_RMG_HOTFIX)
        pendingZone.release();
#endif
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
        // Every map version is >= 0, so `expanded` is always set.
        m_zones[slotIndex]->chooseCreatureTownType(m_mapVersion >= RMG_MAP_RESTORATION_OF_ERATHIA);
    }
}

// The long reference selectors reproduce both irregular boundary drawers.
// By-value wrappers add argument homes; int references omit conversion
// temporaries. The RMG spelling remains a retail-supported source model.
// Mac 0x23d778..0x23d7bc (and drawIslandBoundary 0x23e424..0x23e468)
// tests midpoint == from, then == to, and lays the clamp arm out first,
// as in connectJunctionEntrance; Windows-flat.
// The clamp arm builds a map position and clamps its coordinates in place
// (Mac 0x23d7c0..0x23d8a8 here, 0x23e468..0x23e54c in drawIslandBoundary),
// then looks the cell up by position: through the generator's forwarder
// here (two copies, 0x23d8ac..0x23d8cc), through the map there (one,
// 0x23e550..0x23e564). Both Windows images are exact with either spelling;
// connectJunctionEntrance keeps its scalars for the reason recorded there.
VA(0x0053BFF0, 0x22B)
MAC_ADDRESS(0x23d684, 0x408)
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
#if defined(HOMM3_RMG_HOTFIX)
                // A zone scaled below one cell (two on island coasts) still draws,
                // but leaves the midpoint in place.
                if (limit < 1)
                    limit = 1;
#endif
                int displacement = rand() % limit - limit / 2;
                perpendicular = perpendicular * displacement / length;
                midpoint += perpendicular;
            }
            pending.push_back(to);
            pending.push_back(midpoint);
        }
    }
}

// The map editor calls abs at all three uses of the vertical distance; the
// game's intrinsic folds them. Both bodies are exact.
// Mac 0x23dafc..0x23db30 copies both endpoints into the point difference,
// each step setup stores its own diagonal X (0x23db60, 0x23dbc4), the loop
// test is the materialized operator!= (0x23dcb8..0x23dce4) and each step
// passes a copied vector to operator+= (0x23dc50..0x23dc7c); all
// Windows-flat.
VA(0x0053C220, 0x16A)
MAC_ADDRESS(0x23da90, 0x2a4)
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

// The zone coordinator at 0x53e050 calls this with its generator receiver
// and a vertex returned by the Voronoi lookup at 0x5fd6b0. The body clips
// each edge, marks the owning zone's map cells, and records the polygon at
// zone+0x3f4. All names are provisional; Dreamcast has no RMG compiland.
// The found flag folds away, but its do/while plus post-search fallback
// recovers retail's backward jne, rectangle fall-through, and later success
// block; returning from inside the search sinks the rectangle to the end.
// All seven appends copy a point; a named copy is byte-identical to
// TRmgPoint(from), while reconstructing the main-loop copies from x/y, direct
// single/count insert calls (bypassing the push_back chain) and a nested
// success body all lower the game. Retail stores height, zero y/x, then
// width. Its min also spills separate inputs only when the neighbour exists,
// keeping the result unaliased; moving the owning-zone read inside the
// neighbour arm loses that lifetime, and a bounds constructor is lower.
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
// fields; getX()/getY() give the reverse of both (compiled). The zone's
// position is copied from the member, as appendZonePositions copies its
// center; retail keeps the whole 12-byte copy (0x53c3b2..0x53c3ca).
// Inline budget (replay): the corner append expands _Ucopy and _Ufill, the
// final append _Ucopy, _Ufill, _Ucopy and _Destroy but not the fourth
// size(), which needs 2034..2093 left at the corner append. This body has
// 2046. An accessor copy of the position (-48), a contains() helper (-74 at
// each site, less the written test's 27 of root cost) and coordinate
// accessors (+6 of root cost each) all move it; the former
// accessor-everywhere body had 1874.
// Follow the map border clockwise, one corner at a time.
// North is up:  upperLeft -> upperRight
//                   ^             v
//               lowerLeft <- lowerRight
VA(0x0053C390, 0x730)
MAC_ADDRESS(0x23dd34, 0x614) // caller 0x53e5f4/0x53e602, ret 8; retail-only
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

// The bounds follow both by-value points: editor EBP+0x1c, and retail Mac
// 0x23d1dc receives point in r4/r5, toward in r6/r7 and bounds in r8.
// The game's fastcall passes the bounds in EDX with either source order.
// The containment test is written out: retail Mac branches on each of its
// four comparisons, where an inline predicate's result is materialized as a
// byte. Mac residual: CodeWarrior gives this leaf a frame.
VA(0x0053CAC0, 0x266)
MAC_ADDRESS(0x23d1dc, 0x4a8) // MAC_ABSTRACTION_FROM(tokens1:3cd178d8ffc7,19.3792): the bounds test is written out because retail Mac branches on each comparison (0x23d1f0..0x23d224), and CodeWarrior now emits those 19 instructions word for word; its frame (stwu) still shifts every later instruction, so the positional score falls to 12.8356.
VA_AT(h3maped, 0x004a2b33, 0x1a9)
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

VA(0x0053CD30, 0x212)
MAC_ADDRESS(0x23e348, 0x3f0) // anchor-callee 0x53d34e; thiscall, ret 0x1c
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
#if defined(HOMM3_RMG_HOTFIX)
                // A zone scaled below one cell (two on island coasts) still draws,
                // but leaves the midpoint in place.
                if (limit < 1)
                    limit = 1;
#endif
                int displacement = rand() % limit - limit / 2;
                perpendicular = perpendicular * displacement / length;
                midpoint += perpendicular;
            }
            pending.push_back(to);
            pending.push_back(midpoint);
        }
    }
}

// Mac 0x23e7ec..0x23e844 copies the offset and position as by-value
// operands of the shared position translation, then 0x23e878 passes a copy
// of the result to getMapItem. The map editor copies that returned value
// into the neighbour and tests size() > 0 unsigned (jbe).
// Declaring the neighbour before assigning keeps the game's erase/copy
// inline split exact; direct initialization over-expands copy.
VA(0x0053CF50, 0x177)
MAC_ADDRESS(0x23e738, 0x1f0)
VA_AT(h3maped, 0x004a2ec3, 0x137)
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

// Terrain painting replaces the zone center with the average coordinates
// of its assigned cells, retaining its level. Provisional Complete-only role.
// The three-coordinate total preserves retail's 0x34 frame and scan/output
// homes; scalar/TRmgPoint totals lose four frame bytes.
// Mac 0x23e97c..0x23e9c0 gives the total and a scan position the zone's
// level, zeroes the sums and passes the scan position by value to
// getMapItem; the map editor stores that level before the zeros.
// Declaring the existing position and zoneIndex before the zeroed total
// preserves their independent lifetimes and reproduces the retail entry.
// Earlier accessor and counter-reuse probes did not recover this ordering.
VA(0x0053D0D0, 0xE3)
MAC_ADDRESS(0x23e928, 0x184) // anchor-callee 0x53e6e8; thiscall, ret 4
VA_AT(h3maped, 0x004a2ffa, 0xc8)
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
// displacement clamped from one quarter to one half of each radius.
// The recovered interior-fill call restores the complete retail call
// sequence; the clamp argument order is native. The clamp goes through the
// by-value includes.h max/min wrappers: their argument copies give the
// selector code, which the long reference selectors lose (editor 92.74).
// One displacement vector serves the first vertex and the loop, its fields
// stored x before the y load: Mac keeps both blocks in one 0x8c/0x90 slot
// with direct field stores (0x23eb08..0x23eb1c, 0x23ec24..0x23ec38), as do
// both Windows frames. A per-vertex offset vector leaves count in EBX and a
// second vector slot (game 76.04, editor 96.88), and constructor-built
// vectors keep the scaled offset's multiply off retail's registers (game
// 75.89-79.94, editor 93.01-98.54). The map editor keeps the inset point in
// ESI/EDI and adds the offset in registers, so the point is translated by
// value (point = point + delta) rather than through operator+= (editor
// 78.27); it decrements count in its frame slot (while (count--); a
// separate loop index drops the editor to 3.01).
VA(0x0053D1C0, 0x1B9)
MAC_ADDRESS(0x23eaac, 0x2b0) // anchor-callee 0x53e70f; thiscall, ret 4
VA_AT(h3maped, 0x004a30c2, 0x182)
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

// The map editor keeps this accessor out of line right after the island
// inset (h3maped 0x4a3244, this in ECX), its only caller; the game expands
// it and drops the body. Role-derived name, after getEntranceCount.
VA_AT(h3maped, 0x004a3244, 0x19)
int TRmgZone::getBoundaryCount() const
{
    return m_boundary.size();
}

// The zone coordinator passes its zone and a closed Voronoi edge ring.
// Retail starts at the zone center, or clips it toward the interior ring
// site with the largest edge clearance. A vector of three-coordinate seeds
// then drives a scanline fill of cells whose signed zone byte is -1.
// Mac 0x23ef84..0x23efb8 copies back() and decrements the vector size with
// no erase call, the inline MSL pop_back; keep that call. Map extents come
// from type_random_map's inline getWidth()/getHeight() accessors. Under /Ob2
// they raise the caller cb while each inlined accessor (cb 24) stays below
// the budget-subtraction threshold; with direct m_mapWidth/m_mapHeight
// fields the final lower-span push_back's insert(n) is rejected and every
// insertion stays a call, while with the accessors it expands with retail's
// nested _Ucopy/_Ufill/size calls (retail's 20-call stream). Assign the
// initial position from the shared owned-result getter; direct
// copy-initialization changes the insertion/erasure expansion.
// Controls: the single-position erase(end() - 1) that pop_back wraps, back(),
// [size() - 1] and *(end() - 1) tops, size()/empty()/size() > 0 loop tests,
// accessors only in the scanline tail and seed lifetimes are flat or lower.
// An isolated erase inline_depth(1) diagnostic is flat and depth zero
// retains the wrong outer boundary; neither pragma is retained.
// The compiled scanline body agrees with an independent BFS on all 13,824
// in-bounds seed/3x3 grid/level/water-mode cases, with address and undefined-
// behavior sanitizers. That oracle covers filling and flags, not seed clipping.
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
// the editor. The zone index is read through getTemplateZone(), which puts
// the pending vector's allocator byte in dl ahead of it as retail has; a
// named slot pointer is equal.
VA(0x0053D380, 0x551)
MAC_ADDRESS(0x23ed74, 0x4a4) // anchor-caller 0x53e050; Complete-only, thiscall ret 8
VA_AT(h3maped, 0x004a325d, 0x2f7)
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

// JoinExtraZones initializes the short distance columns to 32000, zeros
// each original zone's own column, and calls this relaxation after adding
// graph edges. Parallel vectors keep pending zones sorted by distance;
// popping from the back takes the smallest distance. The per-zone short
// table, not the queued priority, supplies the next relaxed distance.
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
// TRmgZone's getZoneDistanceCount and getTemplateZone. The count accessor's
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
// scaled offset (0x40 frame, 99.76 -> 100), where block-scoped locals let
// it share the offset's slot; the game shares it either way and is
// byte-equal. A named zero in the column loop also gave the editor's frame
// but took the same extra home in the game (99.78).
VA(0x0053D8E0, 0x1EC)
MAC_ADDRESS(0x23f218, 0x2f0) // anchor-callee 0x53dcd2/0x53e020; Complete-only, ret 4
VA_AT(h3maped, 0x004a3554, 0x1bc)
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

VA_COMPGEN(0x0054C1E0, 0x1E9, VECTOR_RESIZE, Short)

// The editor's 18-byte copy follows its resize<short> (0x4ae18f) unpadded;
// propagateZoneDistances' entry (0x4a3595) is its only retail caller, since
// the editor's resize expands both size() calls the game's keeps. Every
// editor object currently expands that entry call too, so no COFF symbol
// pairs this claim until the caller's budget decision is recovered.
VA_COMPGEN(0x0054C3D0, 0x12, VECTOR_SIZE, Short)
VA_COMPGEN_AT(h3maped, 0x004ae1eb, 0x12, VECTOR_SIZE, Short)

// BuildZoneBoundaries passes the count from before the radial sites were
// added and its live Voronoi diagram. Extra-to-extra edges become completed
// unguarded connections when their shared boundary intersects the map.
// Extra-to-original edges are admitted only if they do not shorten another
// original-zone distance, then the changed graph is propagated again.
// The connection's four input-filter limits are not initialized here in
// retail; only destination/value and its three policy bytes are assigned.
// The final direct single-element insert restores the retained
// _Construct<TRmgZoneConnection> body; push_back calls instead inline two
// count-insert bodies and omit that construction symbol. Reusing one
// connection per function or outer loop is lower. Both retail images reread
// the destination's template slot after the first extra-to-extra insert
// (game 0x53dc1d, editor 0x4a3859), so no slot pointer outlives it; with the
// record declared per destination, both images keep its field stores ahead
// of that reread (game 93.33 -> 93.86, editor 94.96 -> 99.71). Declaring it
// before the destination is equal; outer-loop scope and dropping the zone
// slot locals are lower.
// Mac 0x23f714 and h3maped 0x4a389b call TRmgZone::initializeDistances from
// a zone loop in this body (Mac reuses the index register), with no
// generator-level wrapper. The direct loop raises this root's cb, and the
// game then expands later connection inserts that retail calls; passing the
// returned level position directly to locate restores the base-point
// conversion and short temporary lifetime, recovering much of that
// expansion decision. Mac 23f5fc..23f62c and 23f810..23f840 explicitly track
// search success. Both native records assign destination, connected, value,
// border policy, then unguarded. Native height-before-width bounds
// initialization and two-exit ring traversal are recovered; const bounds are
// byte-flat.
// Retail tests the clipped point against literal 0 minimums (test/jl) and the
// stored maximums, and the static templateZoneOf accessor at every template
// access plus getX()/getY() in that test raise the cb (85.4 -> 89.3). Lower:
// bounds.contains, const/aggregate bounds, a shared findEdgeToZone helper,
// do-while edge walk, halfEdge accessors, local template pointers, a copied
// reverse connection.
// Residual: the remaining game call difference is inside the fourth
// connection insertion (its _Destroy and one _Ucopy stay calls). Replay: the
// last push_back needs 1439..1550 left and has 1230; the charged sites
// before it are four m_zones.size() (42), six getLevelPosition() (48), three
// inserts (64) and initializeDistances (112). Retail does make all six
// by-value position copies (0x53db1e..0x53db33, 0x53db68..0x53db89), so
// either they are free here or the root is 105..160 larger. With a
// direct-return getter (cost 32) this body compiles to retail's 504
// instructions, calls and blocks, leaving only six scalar frame homes
// permuted (99.91), but positionZone's second append then expands its
// insert in both images (it needs 76 charged before it, and Mac 0x23cacc..
// 0x23cb1c stores the coordinates straight into the zone, so no constructor
// supplies that), as do fillIslandInterior and four later connection
// functions. One getter cannot cost 48 there and nothing here; no second
// copy operation is evidenced. The && and field spellings of the clip test
// are byte-equal apart from that budget (90.71).
// Both passes share their zone, first edge, inner index, destination, walk
// edge, found flag, clipped point, slot and column, declared at function
// scope: the editor then keeps retail's separate index + 1 home and its
// 0x70 frame (99.71 -> 100; game 93.86 -> 93.94). Hoisting the destination
// alone gave 99.86, the inner index 99.75. Preserve the canonical helpers.
VA(0x0053DAD0, 0x57F)
MAC_ADDRESS(0x23f518, 0x40c) // anchor-callee buildZoneBoundaries; Complete-only, ret 8
VA_AT(h3maped, 0x004a3710, 0x2f3)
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

VA_COMPGEN(0x0054DE90, 0x14, STD_CONSTRUCT, TRmgZoneConnection)

// The map-generation driver calls this once per level with its selected
// template. Sites for existing zones seed a subdivision; radial sites add
// water zones on the surface and unowned boundaries underground. Cleanup
// proves one subdivision lifetime and a nested temporary slot/zone pair.
// Retail-only source reconstruction: the original class/method names are
// unavailable in Dreamcast. The retained callees establish their interfaces.
// The selected zone stays live across radial inserts; repeatedly indexing
// zones loses that evidence. Explicit coordinate copies before the radial
// multiplications reproduce retail scheduling.
// A single boolean TraceZoneBoundary argument preserves its ECX-valued
// true/false arms; separate literal calls use push-immediate instead.
// Mac 0x23f990..0x23f9b8, 0x23ff80..0x23ffa4 and 0x24003c..0x240060 pass a
// fresh getLevelPosition() copy straight to addSite/locate (the TRmgPoint
// base), with no constructed or assigned query point; the editor's direct
// pushes of that copy follow. The trace loop holds the zone pointer as the
// fill loop does (Mac reuses r27 in both): its one fewer vector index lets
// the game expand the added slot's point-vector destructor as retail does
// (predict-inline --solve fit). Both images are exact; the earlier shared
// query point and position copies only reproduced the game's budget.
// Bound temporaries live inside their guards, matching retail's x87 stores.
// Retail reuses one counter home across the initial, radial and final loops;
// shadowing it in the radial loop adds a stack home. Reusing it
// completes the exact body. With the getter owning its returned coordinate,
// assign each radial center to its own value before scaling. Copy-initialized
// centers leave two vector destructors out of line; assignment
// preserves all 1613 retail bytes, including the original cleanup sequence.
VA(0x0053E050, 0x64D)
MAC_ADDRESS(0x23f924, 0x798) // anchor-callee 0x549af9; thiscall, ret 8
VA_AT(h3maped, 0x004a3a03, 0x524)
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
#if defined(HOMM3_RMG_HOTFIX)
        // The placement probe has no town.
        memset(testSlot.m_allowedTowns, false, sizeof(testSlot.m_allowedTowns));
#endif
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
                    // Retail leaves m_allowedTowns untouched before the
                    // zone-constructor call at 0x53e45c reads them.
                    // Recycled heap contents therefore affect RNG consumption;
                    // the execution oracle supplies allocation contents explicitly.
                    TRmgTemplateZone* slot = new TRmgTemplateZone;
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
                    addedZone = new TRmgZone(slot);
#if defined(HOMM3_RMG_HOTFIX)
                    // chooseCreatureTownType never runs for added zones.
                    addedZone->m_creatureTownType = eTownNeutral;
#endif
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

// Mac 0x24026c..0x240288 copies the returned zone position before taking
// its level for a distinct working position; 0x2402f4..0x240308 copies that
// working position into the map lookup. Keep its scan lifetime and helper.
// Reject water before constructing the level-map and brush. That loop scope
// recovers retail's terrain reload and coordinate register lifetimes, closing
// all 823 game bytes and 653 editor bytes. A nested painting scope preserves
// the frame but caches terrain across construction.
VA(0x0053E6A0, 0x337)
MAC_ADDRESS(0x2400bc, 0x354)
VA_AT(h3maped, 0x004a3f27, 0x28d)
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

// The midpoint-noise generator passes its work vector in ECX, center sample
// in EDX, then the complete nine-dword region and four edge midpoints by
// value. Center is last in the source signature; putting it before the
// records preserves this ABI/body but changes the caller's argument setup.
// Each nondegenerate quadrant preserves the original variation.
// Retail 0x53ed00 consumes these records as a stack and clamps final samples
// to bytes; the terrain painter at 0x53efa0 consumes the resulting noise.
// Exact 798-byte body: a Y/X midpoint array restores all three scalar stack
// homes and preserves the Y-before-X evaluation; separate coordinates,
// TRmgPoint and quadrant-lifetime alternatives fall short.
// All 32 blocks reproduce. The vector's empty _Destroy is folded with the
// artifact-vector representative at 0x404140; both retained bodies are ret 8.
VA(0x0053E9E0, 0x31E)
MAC_ADDRESS(0x240410, 0x2ac) // anchor-callee 0x53ed91; Complete-only, fastcall ret 0x34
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

// Retained by the subdivision helper's ordinary vector insertion paths.
// The nine-dword copy stride identifies the specialization independently of
// all other 36-byte structures. No source-only emission anchor is required.
VA_COMPGEN(0x0054C670, 0x21, VECTOR_SIZE, TRmgNoiseRegion)

VA_COMPGEN(0x0054D5C0, 0x2E4, VECTOR_INSERT_COUNT, TRmgNoiseRegion)

VA_COMPGEN(0x0054D960, 0x3B, VECTOR_UCOPY, TRmgNoiseRegion)

VA_COMPGEN(0x0054D9A0, 0x31, VECTOR_UFILL, TRmgNoiseRegion)

// The inlined search at 0x53fe7a returns an element pointer and its caller
// then tests that pointer, even on the found arm. Preserve that ordinary
// helper boundary rather than reducing the search to a boolean.
MAC_ADDRESS(0x22f77c, 0x48)
TRmgZoneConnection* TRmgTemplateZone::findConnection(int destinationZone)
{
    for (unsigned int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

// Complete-only island and distance helpers, called at 0x53f81d and 0x53f603.
// Retail 0x53f048 passes the byte mask in ECX, width in EDX and height
// on the stack: the game's /Gr default. This free boundary has no
// Dreamcast counterpart.
// Exact 667-byte body. The subdivision's center is the last source argument:
// fastcall still passes it in EDX, but VC6 prepares it before copying the two
// records and shares the complete argument-pack tail between both calls.
// Center-before-records loses that shared tail.
// Initializing the Y edge pair before X restores the last two zero-register
// choices. Both separate stores and the equivalent assignment chain match.
// Keep each random displacement's range / 2 expression: naming a shared half
// changes its register lifetime. The 798-byte subdivision remains exact.
// Noise bounds use X for raster rows and Y for columns, unlike map XY.
// Therefore the bounds are height by width and the index is X * width + Y.
// The editor retains an unsigned size > 0 test (JBE), not a truth test (JE).
// The explicit comparison closes its 593-byte body and keeps the game exact.
VA(0x0053ED00, 0x29B)
MAC_ADDRESS(0x2406bc, 0x484)
VA_AT(h3maped, 0x004a42d1, 0x251)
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

// Mac 0x240c54 initializes the shared point level before painting;
// 0x240d18..0x240d2c copies that complete point into the map query.
// Keep its lifetime and canonical by-value lookup instead of reconstructing
// another position through the scalar overload.
// The terrain value belongs to the painting scope. Keeping it there prevents
// the editor from reusing its stack slot for the brush and restores the native
// 0x34-byte frame; the shared game body remains exact.
VA(0x0053EFA0, 0x1F2)
MAC_ADDRESS(0x240ba8, 0x270)
VA_AT(h3maped, 0x004a4522, 0x172)
void type_random_map_generator::createWaterZoneIsland(const TRmgZoneBounds& bounds, int level)
{
    int width = bounds.m_maximumX - bounds.m_minimumX;
    int height = bounds.m_maximumY - bounds.m_minimumY;
    unsigned char* mask = new unsigned char[width * height];
    TRmgMapPosition point;
    // Mac 0x240cf0..0x240cfc destroys the painter and its level map
    // before the following pass changes obstacle flags.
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

// Complete's island-spacing flood uses eight neighbours with costs 2/3,
// propagating only into the supplied zone. It resets connection metadata
// as each shorter distance is accepted, without testing terrain or objects.
// Explicit 2/3 cost branches and public pop_back restore the 0x50 frame and
// cost-addition order. Changing both costs to int is byte-identical, so
// retain the original unsigned declarations. Retail reads both direction
// components before the current-position values: operator+'s by-value
// offset is that copy. Mac 0x2410ec..0x241124 copies the table entry once,
// with the full position, before forming a distinct result; a named offset
// ahead of the sum added a second copy there (CodeWarrior 216 instructions
// against 212 without it; retail 214) and is byte-identical in both
// Windows images, so the sum takes the entry directly. The seed appends
// use push_back directly.
// The neighbour bounds read through getX()/getY(), as in the identical
// tests of addObject and the river floods (Mac reads y through the
// neighbour's address in both). The four free accessor sites leave the
// popped position's erase out of line and expand the helper's position
// insert to its count form, as retail does; field reads did the reverse.
VA(0x0053F1A0, 0x2C6)
MAC_ADDRESS(0x240ee4, 0x358)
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

// Retail-only: repeatedly seed islands in water areas at least 20 distance
// units from the current coast. Rebuild the candidate list after each island.
// Mac 0x24125c..0x2412b4 snapshots the bounds, reads the zone index, then
// copies the whole level position into a temporary and keeps only its z:
// placeObjectInZone's level-only getLevelPosition read. The editor's retail
// movsd/z-copy prologue now agrees. Mac's perimeter scan copies the position
// twice before the map formula (0x241438..0x241464), the generator lookup;
// its reset, scan and selection lookups copy once (m_map). Keep the reset and
// selected-cell pointers: dropping either lowers both images.
// The zone index is read through getTemplateZone(), as fillZoneArea reads
// it: retail copies the bounds, then the index, then the position, in
// sequence, where the direct member chain interleaved the three and swapped
// EDX/ECX in the perimeter clamps (96.61 -> 99.94).
// One cell pointer serves the reset, the perimeter scan, the candidate scan
// and the selection, as in markRiverCoastTarget: with it the candidate
// scan multiplies level by height (mov eax,[level]; imul eax,[height], game
// 0x53f6c4, editor 0x4a4b1a) where the reset and selection lookups multiply
// height by level, and the editor adds the cell base to the scaled index
// before the cost read (0x4a4b31), as both retail images do (game 99.94 ->
// 100, editor 99.13 -> 100). Mac copies the whole position once at each of
// these lookups (0x2415f0..0x241604), the by-value position overload.
// Measured before that, with a lookup read in place or a pointer of the
// scan's own: the three-coordinate overload with bare fields, either operand
// spelling of its product, the generator's forwarder and a cost accessor on
// the cell were byte-equal; accessor-read x and y in a three-coordinate
// call or in a by-value cost helper gave the game's product (game 100,
// editor 99.20), and a named scan cell on top the editor's add (editor 100,
// game 95.40). Accessor reads inside the by-value overload's own body turn
// every caller (prepareJunctionZone 75.45, 20 game functions lower).
VA(0x0053F470, 0x409)
MAC_ADDRESS(0x24123c, 0x638)
VA_AT(h3maped, 0x004a4913, 0x37b)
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

// Retail 0x544932 handles dry assigned cells near water or another zone.
// Connection presence, level and guard policy decide whether to separate it.
// The three clipped rectangles follow the source pattern independently
// recovered in repairWaterZoneBorders; Complete has no Dreamcast RMG TU.
// Mac 0x2419ac keeps a separation radius of 1 (r27), reassigned to 1 when a
// dry cell of another zone is seen (0x241a54..0x241a68), and derives the
// cell rectangle (position - radius + 1 .. position + radius) and the
// clearance rectangle (position - radius .. position + radius + 1) from it.
// The zone's template is read through getTemplateZone(): the editor passes
// the neighbour's zone in edx and keeps the second scan's row in ebx only
// with the accessor (93.51 -> 99.92; the game is byte-equal either way).
// One cell pointer serves the three scans (repairWaterZoneBorders has the
// pattern): the editor's third scan then multiplies height by level as
// retail does at 0x4a4f34 (99.92 -> 100; the game stays exact). With a
// pointer per scan the generator's forwarder and the map's own lookup were
// byte-equal at all three scans.
// Game 100.00 (was 92.63): retail keeps the cell's zone index in ebx and the
// row width in edi. The radius reset (a constant 1 that VC6 folds) follows the
// connection guard checks in the other-zone branch; placed before the lookup,
// the width takes ebx and the index stays on the stack, permuting the
// rectangle registers through all three scans. The editor copy's raw bytes are
// unchanged by this placement.
// Mac 0x241874 resets radius (0x241a68) before its connection lookup call
// (0x241a70); the retail Windows bytes are the authority for this order.
// Failed game probes against the 92.63 baseline: moving the zone index, the
// bounds, the radius or the nearby.m_z store (flat); moving found ahead of the
// zone index or the bounds (91.72, 91.84); a bool flag (flat); the
// repairWaterZoneBorders-style bounds blocks (92.57); a separate clearance
// rectangle (92.55); scan-2 operand order (90.32); the guard as an else-if
// (90.41); the progress null check or call removed (91.80, 90.97); getMapItem
// overloads (flat). Native flat-cell tests cover the three scan phases and
// connection policies.
// Preserve the two separate connection-policy tests at 0x53fa3f..0x53fa58;
// the ordinary findConnection helper and progress call remain canonical.
VA(0x0053F880, 0x429)
MAC_ADDRESS(0x241874, 0x628)
VA_AT(h3maped, 0x004a4c8e, 0x337)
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

// Mac terrain push_back 0x251f80 has only this caller and placement-rule
// loading. That caller uses a distinct integer/POD vector for subtypes; the
// terrain vector retains clear 0x252374 with an element-destruction loop.
// Keep the shared terrain enum domain instead of collapsing it to int.
// The enum count-insert body matches retail's folded 0x54d120, including
// both allocation relocations; vector<int>'s separate admitted body is 0x404200.
// The editor's jbe after the per-level position count proves an unsigned
// `> 0` test (the game's /O2 folds it to je either way).
// The first scan's last test is isPassable(): Mac 0x2420cc..0x2420e8
// materialises its byte (passable bit, land != rock, li 1) after the
// obstacle-fill test, and with the direct bit test both Windows images end
// the column loop `jl top; jmp exit` where retail has `jge exit; jmp top`.
// The three rectangles read the extents through getHeight()/getWidth():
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
// level as retail does at +0x3af (99.96 -> 100; the editor stays exact).
// It was recorded as C2's phase flag (docs/vc6/phase-flag.md: compile-m
// gives retail's bytes for phase 0 at every declaration offset); the shared
// pointer reaches the same bytes without it. With a pointer per scan,
// reading the third rectangle's position through getX()/getY() (either Y
// read alone) also gave them; with the shared pointer those reads lower
// the editor (99.95). Flat or lower before that: each setter written out
// (both scans), the three-coordinate lookup, the level read from the outer
// position, a repeated lookup, size() == 0, a reference item, resize(0)
// and clear() outside the test.
VA(0x0053FCB0, 0x5EC)
MAC_ADDRESS(0x241e9c, 0x770)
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
                            terrain = H3_ENUM_DECODE(TTerrainType, item->getLandType());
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

// Provisional Complete-only bookkeeping boundary, the counterpart of
// decrementObjectCount; no separate retained body is known.
void TRmgZone::incrementObjectCount(TAdventureObjectType objectType)
{
    ++m_objectCountByType[objectType];
}

// Derived generator vtable 0x640c44 slot 1; the existing base interface
// fixes the object/by-value-position signature (ret 0x10). Retail expands
// base registration, increments +0x1110's object-type count, and, for a
// trigger-bearing prototype, floods the low-word score from its entrance.
// The descending binary search is written in place, not a call of
// insertRmgWorkItem: Mac 0x242970..0x2429f8 expands it (middle from
// last + first, exit on last <= first) while the road and river floods call
// the helper's body at 0x240e18 (first + last, exit on first >= last), and
// the map editor likewise expands it here but calls its copy 0x4a489d from
// buildRoadCostMap and createRiverToOutlet. Mac 0x242870 adds the step cost
// 2 to the popped cell's distance inside the direction loop, and 0x242674
// reads the trigger cell before constructing the two vectors.
// The neighbour bounds read through the point and map accessors, as in the
// guard fan's identical test. Keep the ordinary base call and the canonical
// position-plus-direction operator recovered with the Mac-supported helpers
// (#111); a field-wise step drops that helper.
// The prototype is read through the object's getProperties(): retail loads
// `this` between the object and its properties and takes both chain loads
// through EAX (mov eax,[ebp+8]; mov ecx,[ebp-0x14]; mov eax,[eax+4];
// mov eax,[eax] at game 0x540301), an inlined getter's result
// (docs/vc6/regalloc.md, 3a-1). The direct m_properties read takes ECX for
// the chain and loads `this` after it, and the map editor then keeps the
// object type in the dead argument slot and zero in ESI where retail keeps
// the type in EDI (editor 91.01 -> 98.91). A type_object::getPrototype()
// holding both loads is byte-equal to the direct read in the game.
// nextPosition is declared beside currentPosition and assigned in the loop:
// Mac's frame order is positions, costs, currentPosition, nextPosition, then
// the step cost (0x98, 0x8c, 0x80, 0x74, 0x70), which CodeWarrior gives
// only for that declaration. The step cost is declared at function scope:
// it then takes retail's own slot at the top of the frame (-0x10) in both
// images. Mac compares the step cost with the cell's distance unsigned
// (cmplw, 0x242960) and with costs[middle] signed (0x242998), as both
// Windows images do; CodeWarrior promotes the 16-bit field and compares
// signed, so one side is unsigned in the original by a spelling not found.
// The zone's count goes through incrementObjectCount, the counterpart of
// removeObject's decrementObjectCount: retail increments the zone's slot in
// place (inc [ecx+4*edx+0x44]) where the written-out increment formed the
// address first (lea, then inc [ecx]).
// Inline budget (game; state oracle 2026-12-07, `homm3 vc6 states rmg --fn
// 0x005402a0 --knob inline --cb-range 740:800:1`): retail expands costs'
// pop_back erase (it calls the mutable int* std::copy and _Destroy) and
// calls positions' erase. Real C2 makes that split at a root cost of
// 752..786 and nowhere else (95.44 below, 94.95 above); the replay reported
// no window. The body costs 763: 728 with field reads and a loop-scope
// nextPosition, +9 for the declaration above, +2 for getProperties(), +12
// for the trigger's x() and y() (the canonical trigger reads, as in
// tryAddObject) and +12 for the position's getX() and getY() beside them.
// Budget-pinned: that last +12. Without it the root is 751, one short; any
// 1..35 tuples would do, and the accessors match this body's own neighbour
// test. The map editor's copy keeps its calls over 740..800. Game 94.96 ->
// 100.
// Residual (map editor, 98.91): retail increments the zone's count as
// mov edx,[slot]; lea ecx,[slot]; inc edx; mov [ecx],edx (0x4a557f) where
// this build emits inc [slot] and a dead lea. The helper's body does not
// move it: a postfix or written-out increment, a returned count (prefix or
// postfix) and a reference local are all the same bytes.
// Earlier probes (before the getter): release checks of object,
// object->m_properties and prototype reach the budget too (cb 753, game
// 99.28) and are not source; !positions.empty() is byte-identical; moving
// the direction declaration, ++/+=/post-increment spellings and an inline
// search helper (frame 0x54) do not move the stack slots; one cell pointer
// for the seed, the popped cell and the neighbour is byte-equal.
VA(0x005402A0, 0x32A)
MAC_ADDRESS(0x24260c, 0x434) // anchor-vtable + generator/map layouts; retail-only
void type_random_map_generator::addObject(type_object* object, TRmgMapPosition position)
{
    t_abstract_random_generator::addObject(object, position);
    TObjectType* prototype = object->getProperties()->m_prototype;
    TAdventureObjectType objectType = prototype->getType();
    ++m_objectCountByType[objectType];
    int nextCost;
    if (prototype->hasTrigger()) {
        TTilePoint trigger = prototype->getTriggerLoc();
        std::vector<TRmgMapPosition> positions;
        std::vector<int> costs;
        TRmgMapPosition currentPosition;
        TRmgMapPosition nextPosition;
        currentPosition.m_x = position.getX() - trigger.x();
        currentPosition.m_y = position.getY() - trigger.y();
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
                nextPosition = currentPosition + g_rmgDirections[direction];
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

// Complete-only connection pass. Reset both costs and predecessor state,
// seed each zone at its first usable gate (or its last empty candidate),
// then connect every remaining dry gate and extend the reachable cost set.
// The resetPosition lifetime inside the cell loop keeps separate cost
// writes and three predecessor registers; hoisting it merges the costs.
// Mac 0x242b28..0x242c78 scans a whole position (level from the zone's
// position), passes it by value to getMapItem, copies it to the seed and
// expands isPassable; the map editor calls isPassable (0x49a1d8) there.
// Comparing the field directly with Water (no sign-extended local) gives
// retail's six-bit mask. Together with the editor's out-of-line zone-path
// setter this matches both images.
VA(0x005405D0, 0x304)
MAC_ADDRESS(0x242a40, 0x448)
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
#if defined(HOMM3_RMG_HOTFIX)
        b8 foundSeed = false;
#endif
        pathPosition.m_z = position.m_z;
        for (pathPosition.m_y = bounds.m_minimumY;
             pathPosition.m_y < bounds.m_maximumY && !found; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                TRmgMapItem* current = m_map.getMapItem(pathPosition);
                if (current->m_zoneState.m_zone == zoneIndex
                    && (current->getLandType() != eTerrainWater || zone->m_terrain == eTerrainWater)
                    && static_cast<int>(current->m_objects.size()) <= 0) {
                    seed = pathPosition;
#if defined(HOMM3_RMG_HOTFIX)
                    foundSeed = true;
#endif
                    if (current->hasPathClearance() && current->isPassable()) {
                        found = true;
                        break;
                    }
                }
            }
        }
#if defined(HOMM3_RMG_HOTFIX)
        // A zone with no eligible cell has no connection paths.
        if (!foundSeed)
            continue;
#endif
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

// Complete's ground connection follows predecessor cells with positive
// movement cost, stopping at the zero-cost seed. It does not change costs:
// it clears border obstacles and marks the route traversable. Decoration
// cells select a BORDER_GUARD by key colour and place the ordinary object.
// Retail retains the first getMapItem and selectObjectPrototype calls, then
// expands later map accesses. After virtual addObject it rechecks present.
// The non-narrow path clears only the obstacle-fill flag in the clipped same-zone 3x3
// neighbourhood; it must not mark all of those neighbours as route cells.
// Mac 0x2430cc..0x243130 scans that neighbourhood with one map position
// (level stored first, then rows and columns) passed whole to getMapItem;
// Windows-flat in both images.
// Retail's one retained getMapItem call (the first lookup, both images) is
// a budget refusal inside the generator's by-value forwarder, not a refused
// direct call: at the floor budget of 1000 the direct lookup (cb 53) always
// expands, and the forwarder's nested lookup is refused once the root has
// six more candidate sites behind it. The sites are the cell's getZone(),
// isConnectionPresent() and getGuardColor() and the position accessors of
// the two maximum bounds; retail accordingly tests the present bit in
// memory and loads the colour apart from it (game +0x5a..+0x60), reads the
// map through `this` without a map reference alias (+0x170), and reloads y
// for the second bound. Mac 0x2431d4 copies the position twice at the last
// lookup too (the forwarder; byte-neutral on Windows) and once at the
// first (0x242eac), where Windows needs the forwarder. Game 80.52 -> 99.90,
// editor 87.55 -> 100.
// Measured (game / editor), with A the accessor sites ahead of the object
// constructor and B those behind it: fewer than five sites 81.92 / 87.76
// (the lookup still expands); five or more with no y accessor 99.30 /
// 99.93 (the scan multiplies level by height in both); both y bounds
// through getY() 99.90 / 95.83 (the editor's bound registers); B = 5
// 95.14 / 95.83 (clearPlacementMarks stays a call). One cell pointer for
// the scan, function-scope bounds/nearby/previous, other bound orders and
// the level store ahead of the bounds are flat or lower.
// Residual (game): after the connection marks are cleared the expanded
// setPathClearance(1) loads the tile data into ecx where retail uses eax
// (+0xd4). The setters testing isConnectionPresent() lower six functions;
// clearing the two marks through an inline helper or in the other order is
// flat.
// 2026-12-07 state oracle: one fewer rotating scratch request before
// request 5 (the second setPathClearance's tile load, +0xd4) gives 100%;
// colouring and priority probes change nothing. So one value ahead of it
// takes a rotating request here that retail's source gets without one (an
// inlined getter's result, regalloc.md 3a-1). setPathClearance testing
// isConnectionPresent() is not it (99.90 -> 99.30, commitTreasureGroup 98.07).
// The shim's request log puts requests 4..6 all in that +0xd4 block: 4 is a
// late pseudo (key 0x275, an inline expansion's temporary by its number) at
// cursor EAX, 5 the tile load (key 0x8b) at ECX; retail's tile load takes
// EAX, as if request 4 were not made. One helper for the three stores this
// arm shares with placeKeyTentGuard and markBorderObjectArea (clear both
// marks, setPathClearance(1)) leaves setPathClearance a depth-2 call here
// (96.56; the other two unchanged), so it is not that either (2026-12-07).
// Also leaving this function at 99.90: setPathClearance taking an int
// (commitTreasureGroup 97.46) and clearing the obstacle fill before storing
// the clearance (89.62); the three requests carry no symbol name, so they
// are compiler temporaries, not an inlined parameter.
// A bool parameter leaves it at 99.90 too (commitTreasureGroup 98.26).
// HOMM3_VC6_ROTATE_DUMP (raw pseudo record and the node the local binding
// walk is binding): request 5 is the tile load (key 0x8b); request 4's node
// carries the same kind words (+0x24 = 0x149, +0x28 = 0x10040001) as the
// prologue's parameter copies (requests 1 and 3), so it is a load-like
// operation whose register the final code never shows. Its defining
// expression is still unnamed.
VA(0x005408E0, 0x23F)
MAC_ADDRESS(0x242e88, 0x380) // anchor-callee createGroundConnection; thiscall, ret 0x10
VA_AT(h3maped, 0x004a5a23, 0x1e4)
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
// count, and the result is a newly allocated guarded object (vtbl 0x640a84).
// Retail fills 145 prototype indices, filters creature traits in reverse,
// then selects in reverse across all 145 slots (also for RoE). Do not clear
// slot 117 in the RoE exclusion or require a prototype in the eligibility
// count: neither extra check occurs in the retail body. The two variation
// draws are ordered; the first remainder is reduced by the second.
// Exact 576-byte body: exclusion and eligibility share the creature counter.
// The RoE exclusion ends at 117; the next predecrement begins eligibility at
// 116 without clearing slot 117. A separate limit leaves setup moves reordered.
// The compound random-difference expression reproduces the count spill and
// first-draw-minus-second-draw sequence; named delta statements and a
// separate reverse pointer/count exclusion fall short. Constructor
// value/reference combinations are neutral; keep its value arguments.
// Editor residual: register choices for the alignment index, the first
// product and the final prototype lookup. Flat there: AI_value-first
// product, signed fill index, no fill-loop properties local, while-form
// predecrement loops; eligibleCount after creature costs the game 0.6% and
// aiValue before properties costs the editor 2.8%.
VA(0x00540B20, 0x240)
MAC_ADDRESS(0x243208, 0x290) // anchor-callee 0x54203b; thiscall, ret 8; retail-only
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
#if defined(HOMM3_RMG_HOTFIX)
    // A rank beyond the loaded prototypes selects no guard.
    if (creature < 0)
        return 0;
#else
    // Retail bug: if the counts disagree, creature can reach -1.
#endif
    TRmgObjectPropertiesRef* properties = m_objectPrototypes[MONSTER][prototypeIndices[creature]];
    int aiValue = akCreatureTypeTraits[creature].AI_value;
    int count = (value + aiValue / 2) / aiValue;
    int variation = count / 4 + 1;
    if (variation > 1) {
        count = count + (rand() % variation - rand() % variation);
    }
    return new type_monster(properties, count, RMG_GUARD_DISPOSITION, m_nextObjectId++);
}

VA(0x00540D60, 0x256)
MAC_ADDRESS(0x24356c, 0x2b8) // anchor-callee createShipyardConnection; thiscall, ret 0x14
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

// Mac 0x2438f0..0x243928 scans one position (level from the argument) and
// passes it by value to getMapItem; the game body is exact. Mac
// 0x243a2c..0x243a40 then stores the predecessor tile into that same scan
// position (-0x2c/-0x28/-0x24) and the editor copies it into the scan slot
// at ebp-0x14, so the scan position is reused for the predecessor.
VA(0x00540FC0, 0x172)
MAC_ADDRESS(0x243824, 0x2d4) // MAC_ABSTRACTION_FROM(tokens1:0a8165f2912d,37.2928): retail Mac 0x243a2c..0x243a40 stores the predecessor tile into the scan position's own slots, which the candidate now does too; the token aligner scores the shifted tail lower (33.8398). Anchor-callee createGroundConnection; thiscall, ret 0x10.
VA_AT(h3maped, 0x004a606b, 0x151)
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

// Native 0x243498 retains this guard-placement helper at all eight sites:
// ground twice, shipyard once, gate twice, monolith twice and mine once.
// The incoming value is r4 and the copied position is r5/r6/r7; preserve
// that argument order. The corrected signature is Windows byte-flat.
MAC_ADDRESS(0x243498, 0xd4)
void type_random_map_generator::placeGuard(int value, TRmgMapPosition position)
{
#if defined(HOMM3_RMG_HOTFIX)
    if (position.m_x < 0 || position.m_x >= m_map.m_mapWidth
        || position.m_y < 0 || position.m_y >= m_map.m_mapHeight)
        return;
#endif
    TRmgMapItem* item = getMapItem(position);
#if defined(HOMM3_RMG_HOTFIX)
    if (item->m_zoneState.m_zone == RMG_NO_ZONE)
        return;
#endif
    TRmgZone* zone = m_zones[item->m_zoneState.m_zone];
    if (static_cast<int>(item->m_objects.size()) > 0)
        return;
    type_object* guard = createGuard(value, zone);
    if (guard)
        addObject(guard, position);
}

// Complete-only ground connection pass.  ConnectZones passes the paired
// boundary item/position vectors.  Retail selects all equally cheap empty
// crossings, opens their predecessor paths, and records both zone entrances
// before choosing border objects or a guard.  There is no Dreamcast RMG
// counterpart; the helper names describe their retained retail bodies.
// Retail preserves coordinate copies before translation; construct the
// ordinary addition helper's result before applying its offset. The two
// size calls preserve retail's count reuse through min. Mac
// 0x243b88..0x243bb8 returns from each of the three entry guards
// separately.
// The guard value is assigned in each arm of an if/else: retail +0x245
// stores zero straight into its home, where a conditional expression joins
// both arms in a register first. Each crossing names its map item (retail
// +0x36a forms the item pointer before reading the direction, and the
// editor needs it) and adds the direction vector straight from the table.
// The source zone index comes through getTemplateZone(), as in
// createSubterraneanGate; the earlier template-slot locals followed Mac's
// 0x243b24..0x243b38 load order and compile to the same Windows bytes, but
// cost eight tuples.
// The early return's vector destructor expands only while the root costs
// 940..965 tuples (now 964); template-slot locals, braces around the guard
// value's arms or a named direction point push it past that and retail's
// out-of-line destructor moves to the wrong return. So does the crossing
// count spelled (n + RMG_BORDER_CELLS_PER_CROSSING - 1) / that constant
// (99.03 -> 95.87): the 39 and 40 stay literals.
// The editor is exact. Game residual (99.03%): both expanded guard
// placements keep the zone in EDX and load the guard value before pushing
// either createGuard argument, where retail keeps the zone in ECX and
// pushes it first (+0x580, +0x5e1); and one reload at the scan loop's
// latch. Lower controls: a separate scan position copy, caller-side
// copy/+= for either addition, entrance or guard-input locals, returning
// the += reference, copy-initializing from a constructed temporary, direct
// range erase, naming candidateCount before the empty test, a connection
// direction getter (game 94.84, editor 98.79), the other position formed
// from the copied position (89.77) and a direction reference (98.46).
// 2026-12-06: single accessor/field toggles of the template, terrain,
// level-position, zone and lookup reads here and in placeGuard are flat or
// lower in the game (the editor loses its exact state with most), and one
// function-scope cell pointer for the scan and the crossings is byte-equal.
// Keep the canonical helper calls.
// 2026-12-07: the build's calls equal retail's (all 20); the residual is
// the registers above. (`vc6 states` reported a destructor difference here
// from a capture compiled without the unit's .pch; that report does not hold
// for the real object.)
VA(0x00541140, 0x63A)
MAC_ADDRESS(0x243af8, 0x53c) // anchor-callee ConnectZones 0x543550; retail-only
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

// Retail uses a LIFO vector of three-dword positions and cardinal directions
// 0/2/4/6. Mark admitted neighbours visited, but enqueue only water; gate-marked
// water cells are traversable. RMG has no Dreamcast counterpart.
// Exact with push_back, returned-position addition and integer land-kind
// accessors. Pass the seed position to getMapItem directly: the scalar
// wrapper retains an extra nested lookup call.
// Copy then += changes coordinate homes; byte terrain adds sign extensions.
// The empty _Destroy body is folded with vector<type_artifact> (ret 8).
VA(0x00541780, 0x18D)
MAC_ADDRESS(0x244034, 0x254) // anchor-callee 0x541f1f; thiscall, ret 0x0c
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

// Retail first checks the six land cells at x-2..x, y..y+1, then searches
// the four signed water offsets for a gate-marked water tile. The opposite
// side must be in bounds and non-water. Footprint x validity is a caller
// precondition: retail checks only y+1 here, and only x for the side offsets.
// Preserve its ordered water/entrance/passability/rock tests and byte queries.
// The native 0x2443cc coordinate copy uses the same returned-offset operation
// as both shipyard water scans. Calling that helper restores all retail bytes;
// splitting the coordinate into assignment and += does not.
static TRmgMapPosition getRmgShipyardWaterPosition(TRmgMapPosition shipyardPosition,
    int waterOffset);

namespace {

// Defined here: retail's initializer (0x541910) sits between
// floodConnectionRegion (0x541780) and canPlaceShipyard (0x541960).
// Shipyards are three tiles wide. The connection repair pass probes beside
// the left and right ends of the bottom footprint row and the row below it
// before flooding the reachable water region.
// North is up; digits are offset indices, P is the shipyard position,
// # the rest of its bottom row and . the row below.
//   0 # # P 1
//   2 . . . 3
DATA(0x0069CE00)
TRmgPoint g_rmgShipyardWaterOffsets[RMG_SHIPYARD_WATER_OFFSET_COUNT] = {
    TRmgPoint(-3, 0),
    TRmgPoint(1, 0),
    TRmgPoint(-3, 1),
    TRmgPoint(1, 1)
};

}  // namespace

VA(0x00541960, 0x16C)
MAC_ADDRESS(0x244288, 0x2f4) // anchor-callee 0x541c94; thiscall, ret 0x0c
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

// Native 0x24457c owns the shipyard's water scan and successful flood.
// Both retained callers pass the generator and the shipyard object. The scan
// sits in this body and adds the offset directly: Windows expands the
// position addition two levels below connectZones and createShipyardConnection
// (retaining only the three-coordinate constructor). A separate find helper,
// or the getRmgShipyardWaterPosition forwarder, pushes that addition a level
// deeper and keeps it out of line in connectZones and createShipyardConnection.
MAC_ADDRESS(0x24457c, 0x130)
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

// Complete-only shipyard connection pass. connectZones calls this at
// 0x54356a and 0x5437f8 after a failed ground connection. Retail selects
// prototype 87 (SHIPYARD), scans the source zone's eligible coastal cells,
// places an ownable object, then opens its water route and entrance guard.
// Names are inferred roles; there is no Dreamcast RMG compiland.
// Keep one nearby coordinate across scanning and placement: retail reuses
// EBP-0x30. The scan initializes only z; copying a whole position extends the
// wrong coordinate lifetimes. Name the prototype index before operator[]
// so the vector base reloads after rand instead of surviving across it.
// Mac 0x2449ec..0x244a24 loads the trigger cell once and subtracts its x and
// y from a copy of the chosen position for the road target; the border guard
// (0x244b54..0x244b74) and the entrance guard (0x244b9c..0x244bd0) subtract
// the same trigger x again from position-based coordinates, with no saved
// entrance column. Mac 0x24488c tests the row below the scanned position.
// Keep the value copy of the chosen candidate (a reference removes
// retail's coordinate value homes) and the shared exit on border success.
// Capture strength before requested value: either input alone leaves the
// table calculation's registers wrong.
// The row-below test reads the map height through getHeight(): the editor
// then loads it before copying the scanned position, as retail does
// (97.80 -> 99.05; the game is exact either way).
// Editor residual: retail pushes both guard inputs straight from memory.
// Passing both fields directly, as the other three callers do, closes the
// editor (100) but lowers the game 100 -> 97.00; the strength local alone
// gives the same pair, the value local alone 99.52 / 98.52.
// No form found serves both (2026-12-06, game / editor): a generator
// wrapper taking the connection 97.61 / 100 or the value 97.74 / 99.52,
// with a strength local inside 94.62 / 100, the whole unguarded test in a
// helper 94.62 / 100, accessors for the strength, the value or both 97.00
// ..97.74 / 99.52..100, const references 97.00 / 100, const locals and
// function-scope locals 100 / 99.05, the value captured first 98.52 /
// 99.52. Retail's game copy snapshots the strength in EBX and rereads the
// value; its editor copy pushes both from memory.
VA(0x00541AD0, 0x5B0)
MAC_ADDRESS(0x2446ac, 0x55c) // anchor-callee connectZones; thiscall, ret 8; retail-only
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

// Complete-only subterranean connection pass.  The caller walks paired
// 0x1c-byte zone-connection records and invokes this method only when the two
// zones are on different levels.  Retail proves the source algorithm through
// the intersection bounds, the vector of equal-best legal positions, two
// type_object constructions from objectPrototypes[103], and the mirrored
// entrance/guard updates.  Dreamcast has no RMG compiland, so the method name
// is role-based while every field and branch below is Windows-retail evidence.
// Retail reloads the source level-position after rand(), so keep the
// returned accessor value at that point rather than reusing the early level
// comparison. Separate entrance-point
// temporaries for each zone, updating the intersection in sourceBounds, a
// short intersection snapshot and coordinates constructed from their used
// components are recovered. Position accessors versus direct reloaded
// members, size() versus empty(), placing score after the zone check and
// returned temporaries for the first level comparison are byte-flat.
// The independent scan oracle checks ordered queries, live level reads and
// both later coordinate projections; the ordinary placement helpers remain.
// The map editor's /O1 copy (0x4a6cf2) clears the guard value in the second
// border arm too (and [ebp+0xc],0 before the column step) and falls into
// the shared guard test; only its non-empty cell path, where the cleared
// value is still known, jumps straight to the return.
// Mac 244e08..244e24 initializes only the scan level from the returned value.
// At 244eb8..244ee0 and 245128..24515c, copy the whole position before
// replacing the destination level; Windows likewise preserves the old Z
// store before that getter. Keep both separate entrance-point temporaries.
// Mac 0x245190..0x2452b8 stores both entrances through setPathClearance(1)
// (path mark, then obstacle clear) and 0x245354..0x245398 marks each guard
// cell with setObstacleFill(1), then present, then colour: the canonical
// helpers in native order, though the guard-cell setters lower the game.
// The editor loads the source zone index before indexing the destination
// zone. Mac 0x245100..0x245124 loads the gate's trigger x and y together
// before subtracting them from the chosen position field by field, as the
// shipyard connection's trigger copy does; both Windows images also load
// both fields before either store, so keep the trigger value copy. Mac
// clears the guard value (li r17,0) before each border column step, as the
// editor does. The template slots are read in place, without the
// unevidenced slot locals: those swap the editor's parameter registers
// (editor 95.97, or 98.40 binding the destination slot first) although
// the game reaches 98.27 with them.
// Retail +0x2b..+0x33 forms the source zone index through one register
// (the getTemplateZone() result; the destination's stays a field read, which
// the editor needs), and reloads the candidate base after rand() while
// keeping the count: the named unsigned selection of the town placers.
// Retail bug: the water test reads the source zone's terrain twice (the
// second was presumably meant for the destination). Mac 0x244c98..0x244ca4
// branches on one compare twice (beq to the return, bne past it), and both
// Windows images load the terrain into a register before the one compare
// (game +0x78, editor 0x4a6d46), which VC6 does for the two getTerrain()
// results and not for one read or a repeated bare field (byte-equal to a
// single test). Editor 99.71 -> 100, game 98.51 -> 98.72.
// The scan reads the source cell's score before copying the position: Mac
// 0x244eb4 loads it ahead of the copy at 0x244eb8..0x244ec0, and the game
// then loads the destination before the old level store as retail does at
// +0x1d1 (98.72 -> 98.99; the editor is byte-equal either way).
// Retail keeps clear()'s erase out of line in the game; its nested budget
// without the closing check is 70 against cb 69, and the solver's only
// source-level fit is two or three free sites behind the last placeGuard.
// The closing release check supplies two (getTemplateZone() twice): game
// 98.99 -> 100, the editor stays exact. Not evidence: Mac 0x245600 goes
// from the second placeGuard straight to the vector's destructor. Three
// free sites (a terrain test added) and a terrain pair fit too; one site
// does not. Failed probes: a
// getLevel() wrapper around getLevelPosition().m_z at any of the six level
// reads is byte-flat; a one-case switch, inline water predicates (byte or
// bool, by member or by value) and separate if statements for the water
// test compile like the single test; trigger x()/y() keep erase a call but
// expand the first guard's map lookup (88.05); empty(), direct range erase,
// a ternary guard value and an unscoped destination bounds copy are flat or
// lower.
// Inline replay (2026-11-29): clear()'s erase needs 68..213 less budget at
// its site; spending that before clear() keeps push_back's insert, both
// placeGuard lookups and the final destructor as retail has them. A static
// chooseRandomPrototype(vector&) for the gate pick does this (game 99.52%,
// all 23 calls agree), but the map editor's /O1 veto rejects its body (16/9)
// and keeps a call its retail image lacks, so it is not adopted. A bounds
// intersection helper drops the root cb to 1387 and refuses the final
// destructor (95.21%); by-reference cppMax/cppMin (Mac's field-address
// selects) give 96.06%; a by-value getBounds() is flat.
// FLAGGED FOR CLEANUP (accepted for 100%): the closing HOMM3_RELEASE_VERIFY,
// two free inline sites behind the last placeGuard (2026-12-06).
VA(0x00542080, 0x8AA)
MAC_ADDRESS(0x244c08, 0xa1c)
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

    HOMM3_RELEASE_VERIFY(source->getTemplateZone() != destination->getTemplateZone());
    return true;
}

// Called by placeBorderGuard at 0x540e81 with a newly created tent and zone.
// Scans the zone bounds for matching cells accepted by canPlaceObject, then
// chooses a candidate through rand and forwards it to virtual addObject.
// Retail copies the four bounds and the zone's level coordinate, offsets
// minimum x/y by the prototype footprint minus one, and walks y then x.
// The chosen candidate is assigned back to that coordinate before the
// virtual call; keep both the real coordinate copy and the placement helper.
// A named unsigned random index restores the selected coordinate's duplicate
// homes and the final success block. All six calls agree.
// The scan position consumes only the level coordinate of getLevelPosition;
// its x/y fields come from the loop bounds. That level-only read restores the
// independent minimum-X/maximum-Y reload order at +0x10c/+0x10f.
// Mac's 0x22dfd8 vector initializer is a two-instruction zero store, not a
// missing game helper. Its canPlaceObject call is already in this source.
// Mac 0x245670..0x24568c snapshots the bounds, and 0x2456c0..0x2456d4
// copies the whole position before consuming its level. Preserve the existing
// getBounds/getLevelPosition path for those aggregate reads.
VA(0x00542930, 0x1C6)
MAC_ADDRESS(0x245624, 0x24c) // anchor-callee 0x540e81; thiscall, ret 8; retail-only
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
// cover the entrance's lower and side neighbors. A reachable positive-cost
// cell uses its path predecessor; a zero-cost cell selects a same-zone open
// neighbor, falling back to the cell directly below. All names are provisional.
// Exact with canonical position addition at the search, fallback and marking
// sites, a copied marking offset, and the byte-valued gate query. The initial
// scalar lookup and named unsigned movement cost recover the level/zone homes.
// Copy then += falls well short. Declaring the result coordinate beside the
// offsets restores the final three-load order.
// Both retained calls, all 466 bytes, and the five local offsets reproduce.
// Editor residual (99.48): an ESI/EDI swap; one direction counter for both
// loops, declared at any of three points, is flat (2026-12-06).
// North is up; digits are offset indices (probe order) around the
// portal position P.
//   2 P 1
//   4 0 3
VA(0x00542B00, 0x1D2)
MAC_ADDRESS(0x245870, 0x364) // anchor-callers 0x542ec5/0x54304f; Complete-only, ret 0x10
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
// zones. Placement failures delete only the failed object and continue.
// The retained border calls, four base-object allocations, property choices
// and placement sequence agree. Preserve the ordinary position, guard and
// value helpers; their bodies are shared with the ground, shipyard and gate
// connections. The map editor's copy 0x4a7605 clears the guard value after
// either border guard succeeds and then tests it separately (je over the
// clear, no else jump); game bytes are unchanged by that spelling. Its
// second two-way push_back stays a call there, so end insertion in that
// registry is not used.
// placeGuard looks its cell up through the generator's by-value getMapItem
// forwarder (nested one level deeper), which keeps the map-position call
// out of line and expands the object-count test as retail does (89.3 ->
// 95.1; also lifts the ground, gate and mine callers).
// Each registry push is an if/else on the exit prototype: Mac
// 0x245cf4..0x245dcc expands two push_backs in the first placement.
// The entrance goes through the zone's by-value addEntrance and the
// position's planar reference. Mac copies the object's x and y into a
// temporary of its own at each of the four sites (0x245dd4 at 0x78,
// 0x245ff0 at 0x5c, 0x246198 at 0x40, 0x246280 at 0x38), the copies of an
// expanded by-value parameter, not one function-scope point. Both Windows
// images load x and y before storing either (game 0x542e76, editor
// 0x4a772f), the order of that parameter copy; the game's eight-byte
// temporary shares [ebp-0x18] with the guard row (frame 0x1c). The two
// calls are also the inline sites retail's budget counts. In the game the
// first placement leaves both registry single-element inserts out of line
// and expands the entrance's, and the second leaves only the two-way
// registry's out of line; the editor expands the first placement's
// push_backs around a retained insert and calls the later ones. With the
// accessor and the helper as two free sites per entrance the root costs
// 949 against a replayed window of 942..956; both images are exact.
// Not known: the two names, and whether the accessor belonged to the
// position or the object. Measured alternatives in the game: a
// function-scope point filled field by field 97.68 (frame 0x24, editor
// 95.06), push_back(TRmgPoint(x, y)) 94.82 (y loaded first), a by-value
// type_object accessor into push_back 97.92 or into addEntrance 97.43
// (every call agrees, the connection and the zero swap ebx/edi), a
// const-reference type_object accessor 98.05 (root 941, one short), this
// accessor returning by value 98.27 (root 961, five over),
// addEntrance(object->m_position) 88.19 (root 953 over one site fewer).
// The ground, shipyard and gate entrances pass TRmgPoint(x, y) to the same
// helper byte-identically; the position accessor there lowers the
// shipyard (game 97.61) and the ground connection (editor 99.80).
VA(0x00542CE0, 0x554)
MAC_ADDRESS(0x245bd4, 0x6e8) // anchor-caller 0x543240; Complete-only, thiscall ret 0xc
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
// ordinary byte operations. Names are inferred; the full RMG corpus is
// absent from Dreamcast. Together with map queries they restore the initial
// constructor and single-element vector calls without an inline-depth pin.
bool TRmgZoneConnection::isConnected() const
{
    return m_connected;
}

void TRmgZoneConnection::setConnected()
{
    m_connected = true;
}

// Complete's connection coordinator has no Dreamcast counterpart.  Retail
// proves the three-stage source shape: collect cross-zone boundary squares,
// try each template connection through the ordinary ground/border/gate
// helpers, then repair every remaining non-water connection with shipyard
// reachability and monolith placement.  Helper spellings are role-based until
// their own bodies are admitted, but the calls and signatures are fixed by
// this function's ABI and retail CFG. Shared zone/counterpart locals,
// connected-state queries and the returned water coordinate match it.
// Both zone passes reuse connectionIndex, including the second pass's
// first-unconnected scan; with separate indices mapItem and the allocator
// byte exchange stack homes despite identical control flow.
// See docs/vc6/regalloc.md for the compiler's equal-priority stack-bin sort.
// The pointer-vector insert keeps retail's int-vector label in strict
// relocation comparisons; its 436-byte retail span, relocation sites and
// all five differently named leaf helpers agree with their retail bodies.
// The shipyard path still floods the successful water coordinate.
// Existing findConnection calls own both reverse-connection searches.
VA(0x00543240, 0x797)
MAC_ADDRESS(0x2462bc, 0x6f4)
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

    // Retail constructs and destroys this empty work vector.  Its element
    // type and abandoned role are not recoverable from the optimized body.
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

// Underground-only terrain pass retained by generation at 0x549c82.
// The floor test spells its three cell predicates; one combined helper is
// lower. One borrowed level-one map and one brush span both scans. The first
// scan closes unused floor with rock; the second restores each zone's
// terrain at its occupied or path-reserved rock cells. Both progress updates
// precede cleanup. Bounds-before-terrain fixes the second scan's registers.
// Reusing a full coordinate for the plane/first scan/zone position restores
// the first row's -0x28 home; its level is consumed by the original scalar
// plane lookup. Passing an explicit TRmgMapPosition to the inner lookup is
// byte-identical. The first scan's bounds read through the map's dimension
// accessors; with them both images are exact.
VA(0x005439E0, 0x283)
MAC_ADDRESS(0x246a34, 0x31c)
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
// gate-marked tile in the 3x3 neighbourhood; the first two steps ignore
// those neighbours. Return the last point before the obstruction.
// Copy the axial step before changing its diagonal component and use one
// mutable map-position value for the scan; the horizontal axial step stores
// X before Y (Mac 0x246df4/0x246e0c; the editor's /O1 schedule follows it);
// the previous point snapshot precedes the error/count updates. A closed-form
// lattice-ray oracle covers zero/axis/diagonal directions, map edges and
// several obstacle patterns.
VA(0x00543C70, 0x1A2)
MAC_ADDRESS(0x246d50, 0x30c) // anchor-callee 0x544226; Complete-only, hidden result, ret 0x18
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

// The eight-byte values are coordinate pairs: midpoint and perpendicular
// arithmetic prove TRmgPoint, independently of the ICF-shared vector labels.
// Pending segments use a vector as a LIFO; deferred branches use a plain
// list as a FIFO: Mac constructs it with no queue copy of a default list
// and calls its push_back/pop_front bodies directly (0x252608, 0x252590),
// and both Windows images then expand its constructor around _Buynode.
// Both containers live within one level, after the seed switch and before
// the level back edge. Hoisting them contradicts retail's cleanup lifetime.
// The point difference supplies SUB/SUB/NEG, and canonical terrain/border
// queries preserve the exact 69-byte range erase.
// The shared bounds query and direct vector operations recover both seed
// single-inserts, both vector erases, the queue cleanup and the 0x6c frame.
// Dimension accessors in the entry product and seed switch restore retail
// load order and shared joins. The item pointer precedes the height/width/level
// product. Mac 0x247098..0x2470f0 and 0x247708..0x247718 store each path mark
// in the setters' order (the set mark, then the cleared one), so both mark
// passes call setObstacleFill/setPathClearance.
// Mac expands both bounds queries with direct compares (0x247338..0x247364,
// 0x2474a8..0x2474d4); writing them out in place lowers the game 96.10 ->
// 89.10, so the ordinary generator query stays.
// Mac 0x2472f0..0x247334 materializes middle == first, then middle == last,
// and lays the patch arm out first (Windows-flat). Mac 0x247548..0x247570
// stores the mirrored branch end field by field, x first, with no constructed
// point (game 96.14 -> 98.25). The traced branch is measured through
// getRmgSquaredDistance(last, first): both images then read the returned end
// straight into the two differences as retail does (game 99.26 -> 99.98,
// editor 98.57 -> 99.01), where dx/dy locals copied the result pointer.
// Mac 0x24761c..0x24763c squares the offset in place, x first, without the
// operand copies its other expansions of that helper show. The level loop
// reads the level count through getNumberLevels(): the editor then loads it
// before the compare (0x4a82db; 99.01 -> 99.86, the game is byte-equal).
// Measured with the helper: the arguments swapped 99.34 / 97.71, y-first
// difference locals 98.39 / 98.49, a TRmgVector difference 97.95 / 98.02.
// Residual: the game reloads the final scan's row before its level after
// markObstacleFillPatch (+0x528); the editor homes the final position
// between the two containers (-0x6c..-0x64, frame 0x70) where this build
// lets it share the loop temporaries' slots (0x68). The position declared
// first, after the cell pointer, after the cell count or ahead of the
// level loop, alone or with every loop local at function scope, is flat
// in both images (2026-12-06); an earlier build measured the function-scope
// position at game 99.12 -> 91.56. Naming an
// extra endpoint copy adds a reload absent from retail. Pair-operation
// helpers lose the container boundaries; shared midpoint and perpendicular
// helpers were recorded as disturbing the three exact path callers; point
// getters alone over-expand cleanup. The by-value getRmgPerpendicular does
// not disturb them (Mac copies the difference at 0x2473c0..0x2473e0; rmg.h
// has the evidence): game 99.12 -> 99.26, the editor flat, the three exact
// path callers unchanged in both images.
VA(0x00543E20, 0x574)
MAC_ADDRESS(0x24705c, 0x750) // anchor-callee 0x544920; Complete-only, thiscall, no arguments
VA_AT(h3maped, 0x004a8260, 0x4c2)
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

// Mac 0x2478f8..0x247940 tests midpoint == from, then == to, each as a
// materialized operator== result, and lays the clamp arm out first, so the
// equality test selects the clamp; Windows-flat in both images.
// Mac 0x247954..0x247b78 clamps a separate cell position in place (x, y and
// the level stored first) and scans with it; that spelling costs the game
// two register choices in the clamps (100 -> 98.84) and the editor 1.2%.
// The zone index is read through getTemplateZone(), as fillZoneArea and the
// gate and water passes read it: the editor then keeps the prologue's zero
// in edx and the template pointer in ecx, as retail does (97.37 -> 100);
// the game is exact either way. Reading the index before the level position
// is lower (98.17).
VA(0x005443A0, 0x2F5)
MAC_ADDRESS(0x247800, 0x59c)
VA_AT(h3maped, 0x004a8722, 0x2b8)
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
#if defined(HOMM3_RMG_HOTFIX)
                // A zone scaled below one cell (two on island coasts) still draws,
                // but leaves the midpoint in place.
                if (limit < 1)
                    limit = 1;
#endif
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
// Retail retains both floodConnectionCosts calls and the separate point-pair
// helper. Complete-only names describe the roles rather than source symbols.
// The seed's predecessor is the explicit (-1,-1,-1) sentinel. Mac
// 0x247fb0..0x248014 copies that value before storing the zero movement cost.
// Mac 0x247de0..0x247e30 separates the returned level position from the
// working position, reused for both the cell scan and entrance floods. Its
// lookup copies retain getMapItem(position). Copy each entrance before
// updating that position; keeping a reference changes its live range. Mac
// 0x247f5c..0x247f7c reads the first entrance once and stores X, Y and the
// level again, so the repeated Z store is native.
VA(0x005446A0, 0x27E)
MAC_ADDRESS(0x247d9c, 0x3e0)
VA_AT(h3maped, 0x004a89da, 0x222)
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

// The map editor keeps this accessor out of line right after the junction
// pass (0x4a8bfc, this in ECX); its only callers are that pass's entry test
// and loop bound. The game expands every use and drops the body.
int TRmgZone::getEntranceCount() const
{
    return m_entrances.size();
}

// Mac 0x248238..0x248250 and the editor's retained isPassable call both
// preserve the final water/rock exclusions. Keep the explicit rock check:
// it is separate from isPassable's own terrain check, even where VC6
// expands that helper and eliminates the repeated test in the game.
VA(0x00544920, 0x124)
MAC_ADDRESS(0x24817c, 0x1ac)
VA_AT(h3maped, 0x004a8c15, 0x117)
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

VA(0x00544A50, 0x90)
MAC_ADDRESS(0x248328, 0xf0)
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

// Retail generation places its primary town before this pass. The first
// nonempty fixed-count category therefore skips one placement. Density
// placement balances four weighted counters until every category fails.
// Complete-only role names; count/density offsets and call order are retail facts.
// Exact 688-byte body: explicit primary-skip initialization restores all
// four fixed-count loops. Starting the density sum/product before the two
// input arrays restores the scheduler's stack homes and register allocation.
// Editor residual (98.72): retail loads the count, multiplies it by the
// step in a second register and stores the step first (0x4a8f29), where the
// game multiplies the step by the count in place. A named step local
// (`int step = product / densities[c]; steps[c] = step; counts[c] *= step;`)
// is the editor's code exactly (100) and lowers the game to 99.06; the
// spelled-out product in either operand order, every declaration order of
// the four arrays and function-scope loop locals are flat or lower.
// Delaying those accumulators or conditional-expression starts fall short;
// reusing sum as spacing and shared density helpers are neutral.
// All 49 blocks and the complete instruction/relocation stream reproduce.
VA(0x00544AE0, 0x2B0)
MAC_ADDRESS(0x248418, 0x414)
VA_AT(h3maped, 0x004a8db2, 0x268)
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

// Additional-town placement picks an allowed alignment when needed, then
// ranks valid sites by spacing score. The trigger's clipped 3x3 neighbourhood
// must remain inside the zone. Retail delegates inactive zones to primary
// placement and retains the normal town constructor and virtual addObject.
// Residual: both CFGs have 61 blocks; the candidate-loop layout and
// compiler-generated cleanup differ.
// Preserve the alignment fallback, full neighbourhood scan and tied-site list.
// Both Windows images form the fallback's town count before calling rand()
// and keep it in alignment's home; Mac 0x248888 branches to 9 or 8 first,
// straight into alignment's register r18 (0x248894/0x24889c), which then
// receives the remainder. Holding the count in alignment itself moves the
// editor's candidate allocator byte and new town into alignment's dead home
// (+0xc), as retail has them (99.98 -> 100; the game is byte-equal); a
// separate count local, an if/else count (both 99.98) and the count inside
// the modulus (97.85) do not.
// Mac 0x248924..0x24893c copies only the level of the returned level
// position into the scan position, scans the trigger's neighbourhood with a
// whole cell position (level from the entrance, 0x248b4c..0x248b5c) and
// looks every cell up by position.
// The neighbourhood cell is a named pointer: the editor then adds the cell
// base to the scaled index before the zone read, as retail does at
// 0x4a9208 (99.39 -> 99.98; the game is byte-equal).
// Residual (game; the editor is exact): the game reloads the column start
// before `this` at the row latch (+0x310).
// The latch order is source, not handle state: compile-m over 64
// declaration offsets gives one assembly (2026-12-06). One function-scope
// item pointer for the candidate, neighbour and final lookups is flat here
// (it moves writeMapHeader's CUR through TU state only).
// FLAGGED FOR CLEANUP (accepted for 100%): the town count held in alignment
// (2026-12-06); a named count is the plainer spelling.
VA(0x00544D90, 0x4B7)
MAC_ADDRESS(0x24882c, 0x5d4)
bool type_random_map_generator::tryPlaceAdditionalTown(TRmgZone* zone,
    int alignment, int player, unsigned char hasFort, int spacing)
{
    TRmgTemplateZone* slot = zone->m_templateZone;
    if ((player == RMG_NEUTRAL_PLAYER && !slot->m_neutralTownsMatchZone)
        || alignment == eTownNeutral) {
        alignment = slot->selectAllowedTown();
        if (alignment == eTownNeutral) {
            alignment = m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE ? kNumTownTypes : TOWN_TYPE_ROE_COUNT;
            alignment = rand() % alignment;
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

// Direct caller 0x544a50 proves four stack arguments and byte success.
// Retail rejects alignment -1, selects a town prototype, tests placement,
// constructs a 0x28-byte object and sets the zone's primary town position.
// Mac 0x2490a4..0x2490c4 subtracts the trigger cell's x and y from the
// chosen position, as addGuard's identical entrance translation
// (entrance -= TRmgPoint(triggerCell.x(), triggerCell.y())) does at
// 0x233088..0x2330b4; a copied trigger value keeps the retained
// type_object constructor. A named unsigned selection restores the chosen
// coordinate copy, and Y-before-X locals recover the distance calculation.
// Mac 0x248e34..0x248e88 loads the template zone and copies the level
// position before constructing the candidate vector, then reads the zone
// index through that template pointer.
// The translation's four free accessor/operator sites leave clear()'s
// range erase out of line, as retail does; field-wise subtraction expanded
// it into copy/_Destroy, and reading getTriggerLoc() twice through x()/y()
// retained erase but split the trigger loads.
VA(0x00545250, 0x324)
MAC_ADDRESS(0x248e00, 0x3b4)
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
#if defined(HOMM3_RMG_HOTFIX)
    // An additional town can supply the first town of an unaligned zone.
    // The faction tally and map header must use its resolved town type.
    if (zone->m_alignment == eTownNeutral)
        zone->m_alignment = static_cast<TTownType>(alignment);
#endif
    return true;
}

// Mac 0x2491b4 precedes mine placement and is called by group assembly.
// A monster-free zone has no guard; other zones shift the map's strength.
// The map editor (/O1, whose inliner applies the post-substitution size
// veto) keeps both calls to its copy 0x4a960a; with the result named the
// substituted body weighs 16 against the 15 a three-argument call allows,
// so both sites stay calls as in retail (assembleTreasureGroup and
// tryPlaceMine). The game inlines it either way.
MAC_ADDRESS(0x2491b4, 0x60)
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

// Site selector called at 0x545aee. Complete-only names are provisional.
// clear() restores all three candidate-reset boundaries;
// canonical town translation, an outline-point snapshot and a named unsigned
// selection recover their value lifetimes. Y-before-X distance locals and
// bounds-before-ranking initialization restore the arithmetic and zero store.
// Preserve the ordered distance, obstacle-fill count and score filters.
// Mac 0x2492ec..0x249308 copies the zone's level position into a temporary
// and keeps only its level for the scan cursor: the getLevelPosition()
// level, which also reproduces the editor's retained self-copy of the
// cursor level before buildOutline and makes the game copy exact.
// The trigger reads go through TPoint's x()/y(); with the extra helper
// expansion that caller mass keeps the editor's third clear() a call.
// Mac 0x249274..0x249298 copies the zone bounds and then reads the zone's
// template index; reading it there, through getTemplateZone() as the other
// zone passes do, gives the editor retail's ebx zero register (93.92 ->
// 98.35) and keeps the game exact. The direct member chain at that point is
// 93.62, and the index first 93.08 (game 96.58); distance before the
// fill count is 97.87 (game 99.99).
// The starting-mine anchor copies the trigger before translating by it, as
// the town placers do: the editor then loads the trigger's x before its y
// (0x4a969d; 98.35 -> 99.19, the game is byte-equal).
// Residual (editor): the ranking-initializer stores in the prologue.
// Mac's outline loop (0x249438..0x249518) translates through
// operator+(TRmgMapPosition, TRmgPoint) and looks the cell up by position;
// that expansion costs the editor 104 inline budget, so its third clear()
// expands where retail keeps the call (93.10). Byte-flat in the game.
// The three _Destroy calls fold to the retail artifact-vector ret-8 body.
VA(0x00545580, 0x401)
MAC_ADDRESS(0x249214, 0x46c)
VA_AT(h3maped, 0x004a9641, 0x2d0)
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
    // Compare candidate anchors after translating the town entrance by the mine trigger.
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

// Retail bug: the entrance and resource strip use the trigger and width of
// the last scanned prototype, not the randomly selected mine prototype.
// Keep the trigger's value snapshot and the separate resourceProperties local.
// Mac 0x2498f8..0x24993c selects the resource value, then calls the shared
// zone-strength helper. The path reservation is the canonical setPathClearance(1) call.
// That complete source model retains retail's first single-element vector
// insertion; duplicating the path stores instead expands count-insertion.
// Mac's retained vector::reserve call proves push_back in both scans.
// Mac 0x249a5c..0x249a74 reloads the mine position into the entrance's own
// slot for the resource strip bounds, and scans the strip with a separate
// position whose level comes from it (0x249b34..0x249b40).
// Every retail placeGuard expansion (ground x2, monolith x2, gate x2, here)
// keeps getMapItem(TRmgMapPosition) out of line; decorateMapCell,
// openConnectionPath and the seer-hut placement also retain one.
VA(0x00545990, 0x466)
MAC_ADDRESS(0x249680, 0x5ac)
bool type_random_map_generator::tryPlaceMine(TRmgZone* zone,
    int resource, bool startingMine, int spacing)
{
    std::vector<TRmgObjectPropertiesRef*> candidates;
    int terrain = zone->m_terrain;
    TRmgObjectPropertiesRef* properties;
    // Const pointer selects the const isRecommendedTerrain overload, which
    // pushes the terrain argument before the mask address as retail does.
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

// The final threshold is an early return: Mac 0x22ced8 returns twice, and the
// game's expansion in assembleTreasureGroup branches (cmp/jl, then the caller's
// test) where a conditional expression would select with setl/dec/and.
VA(0x00545E00, 0x5B)
MAC_ADDRESS(0x22ce7c, 0x74)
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

VA(0x00545E60, 0xFA)
MAC_ADDRESS(0x249c8c, 0x1c4)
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

VA(0x00545F60, 0xD6)
MAC_ADDRESS(0x249e50, 0x110)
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

// Retail 0x546040 filters the object-type vector by subtype, admitting slot
// categories 4/5 on non-water terrain and other categories through the ten-
// terrain recommended mask. It returns null when no candidate survives,
// otherwise rand()%size selects a property reference. The original spelling
// is unavailable: selectObjectPrototype is a Complete-only role name.
// Keep this ordinary boundary: openConnectionPath calls it with terrain 0
// (dirt), object type 9 (BORDER_GUARD) and the cell's guard colour at retail
// 0x540954.
// The const terrain query expands to native bitset::test (0x24a004).
// Loki's const getRecommendedTerrainMask accessor with a direct test keeps
// that expansion in both images; the editor's /O1 budget keeps the
// project-named isRecommendedTerrain wrapper out of line, which retail
// expands. Checked-mask throws and ordered random selection remain.
// Naming the selected pointer is neutral and named random indices/counts
// are lower: preserve the direct result expression.
VA(0x00546040, 0x141)
MAC_ADDRESS(0x249f60, 0x194) // anchor-callee openConnectionPath; thiscall, ret 0x0c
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

// Mac 0x24a0f4 immediately precedes createTreasureObject; its only direct
// caller is that RMG selector. Keep the ordinary source helper and canonical
// passability/trigger queries; the original helper spelling is unknown.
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

// Weighted treasure selection returns a newly generated object and writes
// its value through argument four. Retail tests primary at +0x18, permits
// requiresLinkedPlacement definitions through +0x1c, and enables value-per-cell
// filtering through +0x20. The final three dwords are an optional position.
// Complete-only provisional role names; ret 0x28 proves the full argument ABI.
// Mac 0x24a350 calls the footprint counter, then compares a separate
// value-per-cell quotient. Keep the shared mask queries inside that helper.
// One definition variable serves the scan and the final choice: Mac
// 0x24a238 and 0x24a508 store both into the same stack slot, as both
// Windows images do at [ebp-0x10].
// Retail +0x117..+0x128 loads the definition's subtype and type and the
// zone's terrain before pushing any selectObjectPrototype argument, and
// +0x1b..+0x2a forms the zone index through one register (eax, eax, ecx):
// the inline accessor results getTerrain, getObjectType, getSubtype and
// getTemplateZone. The definition's two accessor names are role-derived.
// Direct field reads push each argument as it is read and take a third
// register for the zone index (game 96.17, editor 94.98); the accessors
// make both images exact.
VA(0x00546190, 0x385)
MAC_ADDRESS(0x24a190, 0x3f4) // anchor-callee 0x546572/0x546663; thiscall, ret 0x28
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
        if (!primary && akAdvObjectTypeTraits[objectType].m_stopOnTrigger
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

// Complete-only group fill. The first object is centered in the temporary
// map; later objects use the fit helper. Generation and fit have independent
// three-attempt limits. Failed fits release the object before retrying;
// accepted values accumulate until the target or a small remainder stops us.
// Mac 0x24a5bc..0x24a5e4 stores the unspecified (-1, -1, -1) position at the
// top of every creation attempt, in a slot apart from the centered position
// (0x60), and 0x24a768 clears the selection after every failed fit, before
// the attempt count is tested; bounds are updated once after all attempts.
// One object pointer serves both phases (Mac keeps it in r31 throughout;
// attempts in r29 and the total, zero from the start and accumulated in both
// phases, in r30), and the centered anchor is a TRmgPoint declared up front
// (no level store; its slot 0x60 lies above the first attempt's position).
// Exact in both Windows images, Mac 55.76 -> 99.28 (left: one load pair of
// the anchor's y sum in the other order). A hoisted position cleared only
// on the third failed fit measured h3maped 97.84.
VA(0x00546520, 0x1B6)
MAC_ADDRESS(0x24a584, 0x22c) // anchor-callee 0x54678a; thiscall, ret 0x10
VA_AT(h3maped, 0x004aa1db, 0x179)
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

// Complete-only assembly: reset the reusable group, generate a value in the
// requested half-open range, then add its scaled guard. A failed guard fit
// destroys both the group's existing objects and the unaccepted guard.
// Success traces and marks the outline before the placement caller uses it.
// Names are provisional retail roles; no Dreamcast RMG counterpart survives.
// The retained Mac calls identify reset, zone guard scaling and failed-fit
// discard as shared operations. Keep all three boundaries in the caller.
VA(0x005466E0, 0x253)
MAC_ADDRESS(0x24a7b0, 0x110) // anchor-callee 0x547594/0x54768c; thiscall, ret 0x14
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

VA(0x00546940, 0x49) // anchor-callers + packed cell fields; thiscall ret 0x10
void TRmgMapItem::setTerrain(int terrain, int frame,
    unsigned char flipX, unsigned char flipY)
{
    m_tile.m_landType = terrain;
    m_tile.m_terrainFrame = frame;
    m_tileData.m_terrainFlipX = flipX;
    m_tileData.m_terrainFlipY = flipY;
}


VA_COMPGEN(0x00404200, 0x209, VECTOR_INSERT, Int)

// The second overload returns an iterator (int*) rather than void.
VA_COMPGEN(0x00422F50, 0x1B1, VECTOR_INSERT_SINGLE, Int)

VA_COMPGEN(0x004347A0, 0x32E, VECTOR_INSERT, TRmgMapPosition)

VA_COMPGEN(0x0054C3F0, 0x21C, VECTOR_INSERT_SINGLE, TRmgMapPosition)

VA_COMPGEN(0x0054DD60, 0x15, STD_CONSTRUCT, TRmgMapPosition)

VA_COMPGEN(0x0054C730, 0x1DD, VECTOR_INSERT_SINGLE, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054C940, 0x23, VECTOR_DESTROY, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054D8B0, 0x38, VECTOR_UCOPY, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054D8F0, 0x29, VECTOR_UFILL, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054DD80, 0x104, STD_CONSTRUCT, TRmgObjectPlacementRule)

// The retained insertion calls these value-assignment loops. Both traverse
// 0x4c-byte rules with the two owned vectors at +0x2c and +0x3c.
VA_COMPGEN(0x0054DA20, 0x19F, STD_FILL, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054DBC0, 0x1A0, STD_COPY_BACKWARD, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054C970, 0x22F, VECTOR_INSERT_SINGLE, TRmgZoneConnection)

VA_COMPGEN(0x005157D0, 0x1B, CLASS_CTOR, vector)

VA_COMPGEN(0x00536BA0, 0x18, DEFAULT_CTOR_CLOSURE, vector)

VA_COMPGEN(0x00536B60, 0x3D, IMPLICIT_DTOR, TRmgObjectPlacementRule)
MAC_COMPGEN_ADDRESS(0x235010, 0x84, IMPLICIT_DTOR, TRmgObjectPlacementRule)

// The recovered generator-base constructor's exception cleanup naturally
// retains the value-vector destructor. Its 0x4c-stride loop and calls to
// TRmgObjectPlacementRule::~TRmgObjectPlacementRule distinguish it from
// the separate pointer-vector destructor emitted by the rule loader.
VA_COMPGEN(0x0054C170, 0x38, VECTOR_DTOR, TRmgObjectPlacementRule)

VA_COMPGEN(0x0054C1B0, 0x23, VECTOR_SIZE, TRmgZoneConnection)

VA_COMPGEN(0x0054CD70, 0x3D, VECTOR_ERASE, TRmgPoint)

// The neighboring 12-byte position worklist retains the same single-element
// erase specialization with TRmgMapPosition's three-dword copy loop.
VA_COMPGEN(0x0054C610, 0x53, VECTOR_ERASE, TRmgMapPosition)

// The reader's two resize shrink arms retain this int-vector erase.
// All 51 raw bytes agree; no calls or data relocations remain unresolved.
VA_COMPGEN(0x0054CDB0, 0x33, VECTOR_ERASE, Int)

VA_COMPGEN(0x0054CDF0, 0x1D3, VECTOR_INSERT, unsigned_char)

VA_COMPGEN(0x0054CFD0, 0x2F, VECTOR_ERASE, unsigned_char)

// FilterZonePositions erases 12-byte positions through this forward copy;
// the retained body copies three dwords and returns the end pointer.
VA_COMPGEN(0x0054D9E0, 0x39, STD_COPY, TRmgMapPosition)

// Canonical int-copy overloads shared with mapcell's BlackBoxData paths.
// They expand there but remain naturally emitted by this TU's int vectors.
// Retail addObject (0x5402a0) calls the mutable form from its costs worklist;
// BlackBoxData assignment and the RMG helper cluster call the const form.
// Each native overload matches all 37 admitted bytes without relocations.
// Keep their distinct retained RVAs even though their machine code agrees.
VA_COMPGEN(0x005093c0, 0x25, STD_COPY, Int)

// bitset<129>::set: the RMG's disabled-artifact copy emits it out of line
// and retail keeps it in the RMG's span (customcampaign expands its sets).
VA_COMPGEN(0x0054ded0, 0x63, BITSET_SET, Bitset129)

VA_COMPGEN(0x0054df40, 0x25, STD_COPY, const_int)

// Group objects use local XY coordinates; committing replaces their level
// and applies group reservations to the destination map. Its earlier flags
// are copied back into the group's scratch map.
// Mac 0x24ab68..0x24abc4 expands two byte-valued land predicates: keep the
// canonical predicates rather than their direct field-test approximations.
// Mac 0x24aa6c..0x24aacc copies the full position and local point before
// translation. Keep the shared position-plus-point operation and live bounds.
// Retail keeps the three-coordinate constructor inside operator+ as a call:
// the inline trace gives it (881 - 56) / remaining sites, below its cost 48
// only with the three source-cell predicate calls spelled here; a combined
// floor predicate helper leaves too few sites. Both copy-backs store the saved byte (Mac 0x24ac28,
// retail +0x225). The object loop indexes the group's vector at both uses,
// as the completion loop does: Mac 0x24a904..0x24a924 keeps no object
// home, and both Windows images then multiply the group width by the row
// (retail +0x16d) where a named object pointer multiplies row by width.
// Residual (game 99.87, editor 99.91): at the outer latch retail reloads
// the inner loop's starting X before the row, receiver and group
// (+0x26e); ours reloads it last. Reusing the first loop's index for the
// completion loop, map and point accessors, the point overload of the
// group lookup and a named destination position compile identically or
// lower.
VA(0x005469B0, 0x2B4)
MAC_ADDRESS(0x24a8c0, 0x44c) // anchor-callee 0x547330; thiscall, ret 0x10
VA_AT(h3maped, 0x004aa3e9, 0x21a)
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

// Complete-only fit test: group, three-coordinate offset, owning zone.
// Returns AL; its cell and object filters are retained independently.
// Point-plus-vector forms the direction join; the post-call guard-point copy
// restores constructor argument loading; the explicit allow arm restores
// policy flow; a three-coordinate guard scan recovers the 0x48 frame, and
// sharing the real object/guard working position restores its initial Z
// home. Native retains objectsAllowEntrances before the caller's guard
// check, which removes any search-exit goto; keep the conjunction as one
// result expression. Mac 0x24b0c8/0x24b1cc preserves two land-predicate
// results; restore the same shared calls and surface-map queries here.
// Native 0x24ae00..0x24ae58 translates the copied position by the guard
// point; preserve that canonical addition. Retail keeps operator+'s
// three-int position constructor as a call at the guard translation; reading
// the guard bounds, the 3x3 scan limits, the entrance and the outline bounds
// through the point and map accessors adds the free /Ob2 sites that refuse
// it. Native 0x24afc8..0x24b018 snapshots the trigger offset before copying
// the object position and replacing its Z. The guard, entrance and outline
// queries copy all three coordinates; preserve the position overload and
// canonical additions throughout. Mac uses A4/A8/AC for both guard and
// direction scans; sharing that position restores the editor's scan-Y
// stores and direction-result copy homes. Native controls check live vector
// bounds, cached bounds/zone, ordered helper arguments and every placement
// veto.
// Residual: the game's later entrance value takes six displacement bytes in
// B19/B24/B25 (entrance at -0x38..-0x30 instead of -0x2c..-0x24, neighbor X
// at -0x28 instead of -0x38), and the trigger snapshot's scheduling;
// declaration moves, shared-coordinate or returned-value references, shorter
// scopes and sharing all three positions do not close them. Editor: the
// first placement's temporary, guard-bound register allocation and one LEA
// operand order. Separate scans, copy-initializing the guard scan, a zeroed
// result assigned conditionally, and byte/bool predicate result forms are
// lower; moving the shared declaration to entry or splitting the X/Y bounds
// checks is editor-flat. One guard y read as a bare field (the bounds test
// or the scan start) raises the editor to 99.99 and leaves the game; both
// lower the game (99.58). One function-scope source cell is byte-equal.
// The editor homes the working position 12 bytes lower than retail (-0x2c
// against -0x20); either declaration order of the two positions is one
// object, and one shared point for the guard, trigger offset and bounds
// scan is lower (98.07) (2026-12-06).
VA(0x00546C70, 0x452)
MAC_ADDRESS(0x24ad0c, 0x6cc) // anchor-callee 0x54721c; thiscall, ret 0x14
VA_AT(h3maped, 0x004aa603, 0x3b4)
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
    if (!akAdvObjectTypeTraits[prototype->getType()].m_approachFromAnyDirection) {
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
// Retail returns AL, retaining a candidate-position vector and random choice.
// Mac 0x24b488..0x24b500 adjusts the maximum X/Y bounds by (extent - 1),
// then the minimum X/Y, forms the centre as maximum + minimum halves, and
// only then starts the scan at the minimum Y; retain the vector, position
// copies, and separate fit/commit helpers. Mac adjusts minimum X (0xa0)
// before minimum Y (0xa4); Y-first is game-flat and lowers the editor
// 93.92 -> 90.72.
// The retained std::copy/_Destroy clear expansion and all nine call sites
// are recovered with public single-element insert. Native
// 0x24b514..0x24b590 copies a 3D position and the center point, then
// queries the translated position: the canonical addition, called directly.
// Native controls cover ordered lookups, live post-fit score reads, cached
// bounds/zone identity and random tie order.
// Retail +0x20..+0x28 forms the zone index through one register, the
// getTemplateZone() result. After rand() it keeps the count from the empty
// test but reloads the candidate base (+0x22f): a named unsigned selection,
// as in the town placers. The translated centre is a named position, which
// gives the lookup retail's height-times-level operand order (+0xf7); the
// unnamed temporary multiplies level by height.
// The game is exact. Editor residual (98.58%): the scan X lives in EAX
// rather than EDI across the inner loop head.
// A candidate position is where the group map's origin O lands, so group cell
// g goes to position + g. Its occupied bounds (#) must fit the zone bounds,
// and the object distance under their centre c must reach the spacing.
// North is up:
//   O . . . . .
//   . . # # # .
//   . . # c # .
//   . . # # # .
VA(0x005470D0, 0x286)
MAC_ADDRESS(0x24b3d8, 0x310) // anchor-callee 0x5475b2/0x5476aa; thiscall, ret 0xc
VA_AT(h3maped, 0x004aa9b7, 0x1c7)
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

// The step loop's active-band test is a free inline site after the early
// return: it divides that path's destructor budget so both vector _Destroy
// calls stay out of line, leaving each discard enough to expand reset. The
// same call in the first loop shrinks this body's budget, as does a
// reference to the selected range (retail re-indexes it for both assembly
// calls). Mac 0x24b844 clears the counts by memset.
VA(0x00547360, 0x460)
MAC_ADDRESS(0x24b6e8, 0x358)
VA_AT(h3maped, 0x004aab7e, 0x210)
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

VA_COMPGEN(0x005477C0, 0xB3, IMPLICIT_DTOR, TRmgTreasureGroup)
MAC_COMPGEN_ADDRESS(0x24ba40, 0x90, IMPLICIT_DTOR, TRmgTreasureGroup)

// Tallies the zones holding a primary town, overall and by alignment, for
// the treasure and connection passes. Mac 0x24bad0 and h3maped 0x4aadd2
// retain this body out of line (bzero/memset, then the count loop) as the
// one call between placeMines and buildZoneConnectionPaths in generate; the
// game expands it there. Role-derived name; no Dreamcast RMG counterpart.
MAC_ADDRESS(0x24bad0, 0x98)
VA_AT(h3maped, 0x004aadd2, 0x5d)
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

// Complete's road-target pass at 0x548290 invokes this flood once for each
// prospective source.  Retail proves the source-level worklist shape: two
// parallel vectors sorted by descending cost, special transitions through
// one-way/two-way monoliths and underground gates, then eight-neighbour road
// relaxation.  The Dreamcast build has no RMG compiland, so the original
// method spelling is unavailable and the role name remains provisional.
// Worklist push_back/pop_back restore the outer container boundaries;
// flattening them into insert/erase is lower. The shared by-value
// predecessor setter restores the separate coordinate snapshot before the
// cost store (its spelling remains provisional), and the shared top-tested
// search follows retail's loop.
// One next position, cell and cost serve the entrance arms and the
// neighbour relaxation, and the two monolith arms share their subtype,
// index and destination, all declared at function scope: retail homes
// every arm's next position in one slot (-0x3c) inside a 0xb0 frame, and
// Mac keeps one home (0xec) and one cost register (r8). Both images are
// exact with the two groups together (game 99.99 -> 100, editor 99.99 ->
// 100); the arms' three alone make the editor exact and lower the game
// (99.96, frame slots), and the next locals alone compile as before.
// Each monolith arm forms its cost between the position copy and the cell
// lookup, as retail schedules it. The entrance test reads one traits
// reference, like the neighbour test. The neighbour step is a separate
// value (Mac r3, then r8 = cost + step) chosen by an if/else; that statement
// mass lets the final neighbour insertion expand both count inserts.
VA(0x00547880, 0x7B1)
MAC_ADDRESS(0x24bbe0, 0x7e4)  // roadTargets caller + monolith vectors; retail-only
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
    // Mac 0x24bcf8..0x24bd50 constructs the invalid predecessor, copies it
    // to a separate parameter home, then stores cost and coordinates. Keep
    // the same by-value setter used by the relaxation arms.
    mapItem->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));

    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();

        mapItem = m_map.getMapItem(position);
        int positionCost = mapItem->m_movement.m_cost;
        // Kept a byte: as bool the game build of this function drops (99.70%).
        unsigned char currentHasRoad = mapItem->m_tile.m_roadType != 0;
        int direction = RMG_DIRECTION_COUNT;
        unsigned char objectEntrance = mapItem->isObjectEntrance();

        if (objectEntrance) {
            int objectType = mapItem->getObjectType();
            const TAdvObjectTraits& traits = akAdvObjectTypeTraits[objectType];
            if (!traits.m_approachFromAnyDirection && !traits.m_clearedOnVisit)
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
                // Mac 0x24c0b0 copies the position, then stores the other
                // level's z into the copy, rather than three field stores.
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
                if (traits.m_stopOnTrigger && !traits.m_clearedOnVisit)
                    continue;
                if (!traits.m_approachFromAnyDirection && !traits.m_clearedOnVisit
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

// Retail's road-target pass 0x548290 passes a position by value followed
// by the road kind (0x5483ed..0x548408). This predecessor walk paints only
// same-level cardinal runs and restarts its map view at a diagonal or level
// transition. Reaching zero movement cost ends the walk and returns whether
// any painter was constructed. The source spelling is a Complete-only role.
// The stack adapter at 0x548120 is the natural construction site for its
// concrete vtable and deleting wrapper; both cleanup exits restore 0x640a20.
// The map editor's /O1 copy (exact) shows the source shape: the existing-road
// walk tests its looked-up cell at the top of a while (1) loop, which VC6
// does not rotate, and the run test compares previous against position.
// The painter points read through the point accessors and the view through
// the map's, as in both river searches.
VA(0x00548040, 0x244)
MAC_ADDRESS(0x24c3c4, 0x2bc) // anchor-callee 0x548408 + adapter/painter vtables; retail-only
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
// those source calls; retail expands both in createRoads but retains them at
// createRiverToJoin +0x2f/+0x3d. RMG has no Dreamcast counterpart, so the
// role name and linkage remain inferred from retail callers.
// The dimensions are read through the map accessors into width and height
// locals before the width * height * levels product (Mac
// 0x24bb78..0x24bb8c multiplies width by height, then by the level count).
// The locals give the river callers retail's early dimension loads and
// spilled height (join 96.80 -> 100, outlet 92.81 -> 93.53) and keep
// createRoads exact in both images; direct field locals leave the join's
// reset copy in swapped registers (99.89), and a product read straight
// from the fields, a level-size or row-count local, or the cell lookup
// before the position leave the river loads folded into the multiplies.
MAC_ADDRESS(0x24bb68, 0x78)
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

// Retail 0x549c98 connects every ordered target pair using one random road
// style. A successful draw changes traversal costs for subsequent targets.
// Exact with a copied destination and the shared scalar-volume reset.
// A destination reference leaves different register homes.
VA(0x00548290, 0x26E)
MAC_ADDRESS(0x24c6d4, 0x1d8)
void type_random_map_generator::createRoads()
{
    int roadType = rand() % RMG_ROAD_TYPE_COUNT + eRoadDirt;
#if defined(HOMM3_RMG_HOTFIX)
    for (unsigned int first = 0; first + 1 < m_roadTargets.size(); ++first)
#else
    // Retail bug: with no road target, size() - 1 wraps.
    for (unsigned int first = 0; first < m_roadTargets.size() - 1; ++first)
#endif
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

// Retail 0x5498de routes from a water-wheel trigger to a river join target,
// then paints the predecessor chain. Role-derived name; no DC RMG counterpart.
// This search omits the outlet search's near-river and direction vetoes.
// Its targets include existing rivers and the natural objects marked as joins.
// Mac 0x24c99c..0x24c9c8 and 0x24cd84..0x24cda8 copy complete positions
// into the by-value map query, as do the two intermediate flood queries.
// At 0x24c9cc..0x24ca28, an invalid position is constructed and then copied
// to a separate formal before the cost/predecessor writes: setMovementCost.
// Keep all four queries, that seed setter and the canonical helper calls.
// The open-list test is size() > 0: the map editor's /O1 copies of both
// river searches branch on it with an unsigned jbe, where empty() emits je
// (the /O2 game folds both spellings to je). The neighbour bounds and
// painter points read through the point accessors, as in
// markRiverCoastTarget. Both images are exact.
VA(0x00548500, 0x533)
MAC_ADDRESS(0x24c8ac, 0x588)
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
#if defined(HOMM3_RMG_HOTFIX)
    // Draw only to a join target the search reached.
    if (!mapItem->isRiverJoinTarget() || mapItem->m_movement.m_cost >= RMG_UNREACHED_COST)
        return;
#else
    // Retail bug: tests the last inspected tile, as in createRiverToOutlet.
    if (!mapItem->isRiverJoinTarget())
        return;
#endif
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

// Retail-only coastal target test: three water cells across the shore,
// three dry entrance-free cells beside them, then four cells inland.
// Preserve retail's asymmetric x > width versus y >= height bounds check.
// The last inland cell gains a river target and an approach-direction bit.
// Separate water/dry/inland counter lifetimes recover the dry loop's memory
// counter and instruction order. Retail refuses operator+'s position
// constructor at both translations: reading the bounds through the map and
// point accessors adds the free /Ob2 sites that bring their nested budgets
// (72 and 81 with direct fields) under its cost of 48, and every call
// matches; a copy-based operator+ removes those calls. The inland start is
// the same free translation, whose constructor both images expand.
// Mac 0x24d114..0x24d138 reloads the step from the inland direction before
// that translation, and the inland walk advances by the step.
// One cell pointer serves the three walks and the final marks: with it the
// water walk forms the cell address before its land read (add eax,[base],
// game +0x9e) and keeps the level in EDI, as both retail images do, where a
// lookup read in place, or a pointer of the walk's own, indexed off a loaded
// base (game 95.67 -> 100, editor 97.40 -> 100). Flat before that: counter
// scopes, coordinate/step lifetimes, receiver locals, a separate inland
// coordinate, an earlier step snapshot, a reference or a land local for the
// water cell and the three-coordinate lookup; the generator's forwarder
// there is 87.23 / 87.44.
VA(0x00548A40, 0x222)
MAC_ADDRESS(0x24ce88, 0x404)
void type_random_map_generator::markRiverCoastTarget(TRmgMapPosition position, int direction)
{
    TRmgMapPosition point = position + g_rmgDirections[(direction + 2) & 7];
    TRmgPoint step = g_rmgDirections[(direction - 2) & 7];
    TRmgMapItem* item;
    for (int waterCount = 0; waterCount < 3; ++waterCount) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.getX() < 0 || point.getX() >= m_map.getWidth()
#else
        if (point.getX() < 0 || point.getX() > m_map.getWidth()
#endif
            || point.getY() < 0 || point.getY() >= m_map.getHeight())
            return;
        item = m_map.getMapItem(point);
        if (item->getLandType() != eTerrainWater)
            return;
        point += step;
    }
    point = position + g_rmgDirections[(direction + 1) & 7];
    for (int dryCount = 0; dryCount < 3; ++dryCount) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.getX() < 0 || point.getX() >= m_map.getWidth()
#else
        if (point.getX() < 0 || point.getX() > m_map.getWidth()
#endif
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
#if defined(HOMM3_RMG_HOTFIX)
        if (point.getX() < 0 || point.getX() >= m_map.getWidth()
#else
        if (point.getX() < 0 || point.getX() > m_map.getWidth()
#endif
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

VA(0x00548C70, 0x17D)
MAC_ADDRESS(0x24d28c, 0x264)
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

// The view-map constructor takes the fourth level-count argument retained by
// Mac 0x24db6c/0x24dba8 (its single-plane default emits identical bytes).
// The bounds test and map view read the dimensions through the map's
// accessors, as createRiverToJoin does: their sites restore the retained
// getMapItem(0, 0) call of the expanded reset.
// The delta prototype filter calls bitset::test, as Mac 0x24dcac does; the
// editor then keeps retail's direct _Xran call, where operator[] leaves
// reference::operator bool vetoed. Reading the neighbour, delta and painter
// coordinates through the point accessors (as markRiverCoastTarget does)
// restores the bounds-loop position constructor; the delta block's drawTo
// back to the outlet keeps fields.
// The river delta is placed at a translated outlet: Mac 0x24dd44..0x24ddac
// copies the outlet and an 8-byte offset entry as operator+'s by-value
// operands and stores the sum back into the outlet's slot (0x188) before
// addObject; its step then translates the saved outlet (`position`, slot
// 0x1ac). The offset table is therefore a TRmgPoint array (a class with a
// constructor and no destructor: VC6 registers the bare-`ret` atexit
// callback 0x549790). That shape makes h3maped's CFG exact (93.04 ->
// 96.44) and names the delta-index tables (const_1409e0/const_1409f0).
// Residual (game): retail retains the delta and step position
// constructors inside the two translations, bitset::test's _Xran and one
// early _Destroy; the inline solver finds no fit within three edits (all
// four need smaller nested budgets). h3maped: the prototype loop keeps the
// terrain mask in a register where retail keeps 1 in edi, and the step's
// table index is scaled differently; the g_rmgDirections loop bound that
// retail labels as the adjacent shipyard offsets and the ICF-folded
// ~vector label (retail names the vector<unsigned char> twin) are labels.
// Mac 0x24d524..0x24d544 stores the three seeds' (-1, -1, -1) predecessor
// in the slot (0x1ac) that later holds the popped and drawn position, and
// 0x24db88/0x24dbc0 read the level map's plane and the painter's start from
// it: one position variable serves both roles.
// Mac 0x24d9b0..0x24d9dc tests the translated position's bounds before the
// tile lookup with a branch per comparison (x read once, y through the
// position's address), as createRiverToJoin's and addObject's in-place
// accessor tests compile. With contains() CodeWarrior materialises the
// partial results (li 1 / clrlwi.) and emits 718 instructions against
// retail's 704; the in-place test gives 702. Not adopted: the in-place
// form measures game 86.34 (caller cb 1616; contains()'s 74 no longer
// charged), editor unchanged, so contains() stays until the budget below is
// explained.
// Game inline state with contains() (cb 1560, 2026-12-04): the call
// sequence differs from retail in two decisions only. type_object's
// constructor must expand clearPlacementMarks (nested budget 51 against cb
// 52) and the delta's operator+ must refuse the position constructor (50
// against 48); the step's already refuses it (47). Replay: with B the
// depth-1 budget at the type_object constructor and n the depth-1 sites
// left there, both hold only for n <= 14 and 96 + 52n <= B < 156 + 48n
// (now n = 19, B = 1069; in-place bounds B = 1206). Retail therefore spends
// about 290 more before the delta (430 with the Mac bounds form) and has
// at least five fewer depth-1 sites after it. unsigned nextCost (Mac
// compares it unsigned, 0x24da8c) adds two tuples and flips the step's
// constructor (84.77).
// The delta and the step follow Mac 0x24dd44..0x24de24: both translations
// copy their by-value operator+ operands and store the sum into
// nextPosition's slot (0x188), the delta before addObject reads it, and the
// step translates position (slot 0x1ac). The explicit TRmgMapPosition(
// nextPosition.m_x + ...) step this replaced (game 93.55, editor 90.53) was
// field arithmetic standing in for that operator; this form measures game
// 86.61, editor 93.65 (2026-12-04). Game residue is the inline budget:
// retail calls the position constructor inside both operator+ sites (our
// nested budgets 55 and 52 against its cb 48) and keeps vector<int>'s
// _Destroy at the early return (63 against 49), which needs about 430 less
// depth-1 budget by then (caller cb 1616, initial budget 3232).
// Retail 0x630000 has seven unwind actions in the same destructor order
// as the reconstructed object. The fourth destroys type_river_map at
// [ebp-0x78]. VC6 placed it at [ebp-0x90] in the measured object, so
// its lea needs a four-byte displacement. This accounts for the entire
// 71 vs. 68 byte difference across the seven actions before the handler.
// Release-evaluated bounds checks (2026-12-05, refuted): the two game
// decisions are joint constraints at type_object's constructor (B the
// depth-1 budget there, n the depth-1 sites from it on): clearPlacementMarks
// expands only if (B - 96) / n >= 52 and the delta's operator+ refuses the
// position constructor only if (B - 204) / (n - 1) < 48, so n <= 14 and
// B <= 828 wherever any charge sits, while the tail's expansions (three
// TPoint, three getMapItem, ~type_random_map with ??_E, two ~vector with
// _Destroy) need B >= ~1100. No root edit fits both ends. Measured with the
// in-place bounds test, game / editor: three HOMM3_RELEASE_VERIFY(contains())
// seed checks 90.79 / flat (only the delta constructor still differs), one
// 86.15 / 93.80, the popped and outlet positions lower; fields for the
// TTilePoint arguments 78.31 / 90.41. CodeWarrior keeps each discarded
// contains() (about 20 instructions; 763 against retail's 704), so Mac
// rules the checks out. The solver's fits all change a shared callee cost
// (TRmgMapPosition(int, int, int) +3 or more), which already breaks
// floodWaterZoneDistances' calls.
// 2026-12-07 state oracle (game): real C2 over root costs 1440..1600 tops
// out at 90.79 (1568..1584; this body 1560, 90.01); the solver's fits all
// change shared callee costs (the position constructor +3).
VA(0x00548DF0, 0x99F)
MAC_ADDRESS(0x24d4f0, 0xb00)  // water-wheel caller + river-delta object; retail-only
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

#if defined(HOMM3_RMG_HOTFIX)
    // Draw only to an outlet target the search reached.
    if (!mapItem->isRiverOutletTarget() || mapItem->m_movement.m_cost >= RMG_UNREACHED_COST)
        return;
#else
    // Retail bug: tests the last inspected tile, even an unreached one.
    if (!mapItem->isRiverOutletTarget())
        return;
#endif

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

        // Construction guard byte 0x69d59c; the four offsets at 0x69ce28 are
        // indexed by eight here (Mac 0x24dc20 stores the same four points). The guarded initializer registers
        // atexit(0x549790), the table's empty cleanup (a bare `ret`) right
        // after this function in rmg's contribution.
        DATA_COMPGEN_GUARD(0x0069d59c, riverDeltaOffsetsGuard, riverDeltaOffsets)

        VA_COMPGEN(0x00549790, 0x1, STATIC_DTOR, riverDeltaOffsets)
        DATA(0x0069ce28)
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

VA(0x005497A0, 0xCE)
MAC_ADDRESS(0x24dff0, 0x18c)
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

VA(0x00549870, 0xB1)
MAC_ADDRESS(0x24e17c, 0x118)  // MAC_ABSTRACTION_FROM(tokens1:f7c5a79a55c8,82.1429): the trigger cell is Loki's TPoint<unsigned int> (queue item 36); CodeWarrior keeps the class copy in registers where retail Mac stores it to the stack (accessor and constructor spellings score the same); Windows stays exact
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

#if defined(HOMM3_RMG_HOTFIX)
// A template seat is not a playable start until a town actually fits there.
bool type_random_map_generator::hasPlayerTowns() const
{
    b8 humanTowns[RMG_PLAYER_COUNT];
    b8 playerTowns[RMG_PLAYER_COUNT];
    memset(humanTowns, 0, sizeof(humanTowns));
    memset(playerTowns, 0, sizeof(playerTowns));
    for (u32 index = 0; index < m_zones.size(); ++index) {
        const TRmgZone* zone = m_zones[index];
        const TRmgTemplateZone* templateZone = zone->m_templateZone;
        if (!zone->m_hasPrimaryTown || templateZone->m_playerIndex < 0)
            continue;
        if (templateZone->m_kind != RMG_TEMPLATE_HUMAN
            && templateZone->m_kind != RMG_TEMPLATE_COMPUTER)
            continue;
        s32 player = m_playerIndexMap[templateZone->m_playerIndex + 1];
        if (player < 0)
            continue;
        // A neutral town must not become the player's serialized main town.
        bool ownsMainTown = false;
        TRmgMapPosition primaryTownEntrance = zone->getPrimaryTownEntrance();
        for (u32 objectIndex = 0; objectIndex < m_objects.size(); ++objectIndex) {
            const type_object* object = m_objects[objectIndex];
            if (object->m_properties->m_prototype->getObjectType() != TOWN)
                continue;
            const type_town* town = static_cast<const type_town*>(object);
            TRmgMapPosition entrance = town->getEntrance();
            if (town->m_player == player && entrance == primaryTownEntrance
                && entrance.m_z == primaryTownEntrance.m_z) {
                ownsMainTown = true;
                break;
            }
        }
        if (!ownsMainTown)
            return false;
        if (templateZone->m_kind == RMG_TEMPLATE_HUMAN)
            humanTowns[player] = playerTowns[player] = true;
        else if (templateZone->m_kind == RMG_TEMPLATE_COMPUTER)
            playerTowns[player] = true;
    }
    s32 humans = 0;
    s32 players = 0;
    for (s32 player = 0; player < RMG_PLAYER_COUNT; ++player) {
        humans += humanTowns[player] != 0;
        players += playerTowns[player] != 0;
    }
    return humans >= m_humanPlayerCount
        && players >= m_humanPlayerCount + m_computerPlayerCount;
}
#endif

// Retail 0x54bf60 calls this Complete-only coordinator. Preserve the player
// ordering, separate town passes, two connection-cost passes, and final
// coastal/decorative/road/river order. No Dreamcast counterpart exists.
// Mac 0x24e37c reloads the selected template through m_templates on each
// loop test; 0x24e320 consumes that same indexed receiver for the town slot.
// Keeping those ordinary indexed accesses (rather than a cached template
// pointer) recovers the selected-index lifetime across string assignment.
// All 69 Windows CFG blocks and ordered calls now reproduce exactly. Slot
// initialization, callbacks and canonical container helpers stay intact.
// The slot arrays are memset calls in h3maped (/O1 has no intrinsic) and
// bzero on Mac; the index map is a counted loop there (rep stos, Mac's
// stw loop) whose index is the player counter, as Mac reuses r29. The
// primary-town tally is its own helper (Mac 0x24bad0, h3maped 0x4aadd2).

VA(0x00549930, 0x37B)
MAC_ADDRESS(0x24e294, 0x41c)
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
    MEMSET(m_playerIndexMap, -1, sizeof(m_playerIndexMap), player);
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
#if defined(HOMM3_RMG_HOTFIX)
    try {
        initializeZones(m_templates[selected]);
    } catch (const TRmgZonePlacementFailure&) {
        return false;
    }
#else
    initializeZones(m_templates[selected]);
#endif
    for (int level = 0; level < m_map.m_numberLevels; ++level)
        buildZoneBoundaries(m_templates[selected], level);
    paintZoneTerrain();
    for (zone = 0; zone < m_zones.size(); ++zone)
        placePrimaryTown(m_zones[zone]);
    for (zone = 0; zone < m_zones.size(); ++zone)
        placeAdditionalTowns(m_zones[zone]);
#if defined(HOMM3_RMG_HOTFIX)
    if (!hasPlayerTowns())
        return false;
#endif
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
// generated terrain/object stream is emitted.  The format switch, description
// fragments, player records, team assignment, and packed availability masks
// are all read directly from retail's stream-write CFG.  The Dreamcast port
// has no RMG compiland, so the method spelling remains provisional while its
// class offsets and serialization order are retail-byte facts.
// Typed scalar/string writes, shared bit encoding and dimension queries
// restore the pre-c_str width/level loads. The hero-flag inversion is an
// std::transform in this body, as Mac 0x24f2c8 expands it here; a separate
// wrapper and the open-coded final zero writes starve the artifact copy's
// retained test/set boundary.
// The retained editor writers now match all six mask sizes independently.
// The name and description are written as a length prefix and payload in
// line: h3maped's /O1 veto (limit 12 for two arguments) refuses a
// two-statement string writer, yet retail expands both, as Mac does with
// its repeated strlen. Mac 0x24eafc and h3maped 0x4acabf clear five arrays
// in this order; the fourth is never read (Mac r1+0x2e4, editor ebp-0x70),
// and the game's /O2 drops its intrinsic fill.
// Mac 0x24f588..0x24f5c8 builds a bitset reference temporary for bits 128
// and 127, as for the loop's assignments, so both are reference
// assignments rather than direct set calls; Mac 0x24f694..0x24f6a4 forms
// the legacy copy's end by adding 129 to a fresh zero-offset iterator,
// which also restores retail's memory-held end owner in the copy loop.
// The seven multibyte scalar writes use the little-endian writer. Mac
// 0x24e840 and 0x24edd8 stage the version and alignment with reversed
// stores. VC6 then expands the artifact proxy's range error and emits
// retail's five string cleanups, including state 1 at 0x54a81d. The fixed
// header uses the same scalar writer for its flags and difficulty. Those
// byte writes recover the final 28-bit exception constructor expansion.
// The empty spell and skill masks are temporaries: h3maped retail homes the
// 28-bit mask where a named local takes a fresh slot (editor 99.88 ->
// 99.99%; the game is byte-flat).
// h3maped retail clears a fifth eight-byte player array at [ebp-0x70]
// between legalAlignments and mainTowns (memset call) and never reads it;
// the game's inline memset of it is dead and dropped. Mac 0x24eb04..0x24eb34
// likewise clears five arrays (five bzero calls). Removing it as dead
// lowered the editor to 97.10. The zone loop and the player-record loop
// share one counter: the editor then gives the zone index retail's -0x14
// home and generatedHumanTowns -0x24 (99.99 -> 100; the game is byte-equal,
// docs/vc6/regalloc.md "One counter for two loops"). Sharing it with the
// description loop as well is equal; adding the artifact loop (99.95) or an
// unsigned counter (99.93) is lower, as were a separate counter declared with
// the arrays or ahead of the loop and a separate surplus count for the
// reverse pass (`int surplusHumanTowns = generatedHumanTowns -
// m_humanPlayerCount;`, 99.07). Game residual: at the computer-slot test
// retail reloads the template zone before the zone; ours the reverse.
VA(0x00549CB0, 0xE90)
MAC_ADDRESS(0x24e7d4, 0x11ac)  // GenerateRandomMap caller chain; retail-only RMG
void type_random_map_generator::writeMapHeader(TAbstractFile* outfile)
{
    int index;
    writeLittleEndianValue<int>(outfile, getSerializedMapVersion());

    writeLittleEndianValue<char>(outfile, 1);

    writeLittleEndianValue<int>(outfile, m_map.getWidth());

    writeLittleEndianValue<char>(outfile, m_map.m_numberLevels > 1);

    std::string mapName(
        DATA_COMPGEN(0x00682900, rmgMapName, "Random Map"));
    writeLittleEndianValue<int>(outfile, mapName.length());
    outfile->write(mapName.c_str(), mapName.length());

    // Retail places description at [ebp-0x324] and mainTowns at
    // [ebp-0x130]; their 0x1f4-byte separation proves the 500-byte extent.
#if defined(HOMM3_RMG_HOTFIX)
    // With the name capped at 255 characters, a description fits in 1024.
    char description[1024];
    const unsigned int maxTemplateNameLength = 255;
    if (m_templateName.size() > maxTemplateNameLength)
        m_templateName.resize(maxTemplateNameLength);
#else
    // Retail bug: unchecked sprintf/strcat can overflow this buffer.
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

    for (int descriptionPlayer = 0; descriptionPlayer < RMG_PLAYER_COUNT;
         ++descriptionPlayer) {
        if (m_fixedHumanPlayers[descriptionPlayer]) {
            strcat(
                description,
                DATA_COMPGEN(0x0066032C, rmgListSeparator, ", "));
            strcat(description, g_rmgPlayerNames[descriptionPlayer]);
            strcat(
                description,
                DATA_COMPGEN(0x00682820, rmgIsHuman, " is human"));
        }

        if (m_townChoices[descriptionPlayer] != -1) {
            strcat(
                description,
                DATA_COMPGEN(0x0066032C, rmgListSeparator, ", "));
            strcat(description, g_rmgPlayerNames[descriptionPlayer]);
            strcat(
                description,
                DATA_COMPGEN(
                    0x0068280C, rmgTownChoiceIs, " town choice is "));
            strcat(
                description,
                // Retail 0x549fba reuses the player-index byte offset for
                // this lookup, as it does for the preceding color name.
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
    for (index = 0; index < m_zones.size(); ++index) {
        TRmgZone* zone = m_zones[index];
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
#if defined(HOMM3_RMG_HOTFIX)
    // A player with both kinds of starting zone belongs to the human team
    // pool. The computer-only mask must agree with the counts below.
    for (s32 teamPlayer = 0; teamPlayer < RMG_PLAYER_COUNT; ++teamPlayer) {
        if (canBeHuman[teamPlayer])
            canBeComputer[teamPlayer] = false;
    }
#endif

    for (index = 0; index < RMG_PLAYER_COUNT; ++index) {
        writeValue<char>(outfile, canBeHuman[index]);

        writeValue<char>(outfile, canBeHuman[index] || canBeComputer[index]);

        writeValue<char>(outfile, 0);

        if (m_mapVersion >= 2) {
            writeValue<char>(outfile, 0);
        }

        if (m_mapVersion >= 1) {
            writeLittleEndianValue<unsigned short>(outfile, legalAlignments[index]);
        } else {
            writeValue<char>(outfile, legalAlignments[index]);
        }

        writeValue<char>(outfile, 0);

        if (!canBeHuman[index]
            && !canBeComputer[index]) {
            writeValue<char>(outfile, 0);
        } else {
            if (canBeHuman[index])
                ++m_humanPlayerCount;
            else
                ++m_computerPlayerCount;

            writeValue<char>(outfile, 1);

            if (m_mapVersion >= 1) {
                writeValue<char>(outfile, 1);
                writeValue<char>(outfile, -1);
            }

            writeValue<char>(outfile, mainTowns[index].m_x);
            writeValue<char>(outfile, mainTowns[index].m_y);
            writeValue<char>(outfile, mainTowns[index].m_z);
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
    // Retail 0x54a78d/0x54a790 sets bit 0 of word 4 and bit 31 of
    // word 3, relative to the bitset base at [ebp-0x64]: IDs 128 and 127.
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

// Retail stream order: header, zero reserved count, every cell, prototype
// indices and records, then placed objects in two trait-ordered passes.
// +0x4a8/+0x7f8 are objectPrototypes[71/124]. Their first entries occupy
// reserved prototype slots 0 and 1; referenced prototypes start at slot 2.
// All names below are provisional Complete-only roles, proved by offsets.
// The final four-byte reserved field goes through a separate encoded slot
// (Mac 0x250028), then the write count is tested before returning a byte.
// Residual: both prototype scans retain the vector owner (+0x34) rather than
// retail's first-pointer address (+0x38); the member accesses compensate.
// All call decisions and branch directions agree. Scalar/coordinate scopes,
// vector reference/pointer bindings, result forms, shared/function-scoped
// wire buffers, shared counter scopes, signedness, public begin/subscript
// access, const vector receivers and property references do not close it;
// no raw vector layout is used.
// The native oracle also appends prototypes during serialization and rejects
// cached loop sizes, so those per-iteration size queries must remain live.
// Explicit bucket cursors with indexed, countdown or end-pointer bounds do
// not recover the receiver bias; no vector-layout access is introduced.
// writeValue<int> for the three counts (Mac 0x24fd40/0x24fe5c byte-swap
// them as typed scalar writes) and a signed bucket index are flat too.
VA(0x0054ABF0, 0x235)
MAC_ADDRESS(0x24fd18, 0x350) // anchor-callee 0x54c05b + WriteMapHeader and map loops; retail-only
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
// the game exact. Editor residual: the bit/x/y stack homes are permuted,
// with the same calls and control flow (retail: bit in outfile's home, x in
// prototype's, y in the frame slot). All six declaration orders of bit, x
// and y are byte-flat in the editor.
VA(0x0054AE30, 0x2C5)
MAC_ADDRESS(0x24f980, 0x398) // MAC_ABSTRACTION_FROM(tokens1:faace9822d6e,22.7371): retail Mac 0x24fa14..0x24fa24 maps each cell as subfic 6-y, slwi 3, subf x, addi -1, the (height - y) * width - x - 1 form of Loki's TObjectType::_getBitPos now in objecttype.h; the candidate emits that sequence with permuted bit/x/y registers. Mac comparison scores 20.5128.
VA_AT(h3maped, 0x004ad3eb, 0x255)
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

VA(0x0054B100, 0x71)
MAC_ADDRESS(0x250068, 0xd4)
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

// Quest-group placement calls this one-zone member at 0x54b33a. The
// template connection vector has 0x1c-byte records; each destination's
// leading index selects the generated zone. +0x40 is the relaxed distance.
// The search compares the live relaxed distance and is spelled here, as in
// propagateZoneDistances: both images expand it before one single-element
// insert. The score goes through TRmgZone's accessors: their four candidate
// sites after the pop leave the seed insert and pop erase as retail's calls
// in the game (nested budget 907/16 and 801/13 against costs 64 and 70) and
// let the editor's seed push_back escape its veto. Mac 0x250284..0x250298
// keeps the queued zone's score address for its test and store, and its
// shape now has retail's 132 instructions and ten calls.
VA(0x0054B180, 0x174)
MAC_ADDRESS(0x25013c, 0x210) // anchor-callee + zone/template layouts; retail-only
VA_AT(h3maped, 0x004ad6a8, 0x14f)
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

// The quest-artifact worker's call at 0x54b6f4 passes its hut group and
// original zone (ret 8). Distances become randomized ascending priorities;
// junction/water/origin zones and unreachable scores are excluded. The
// final loop calls the canonical treasure-group placement with spacing 1.
// Single-element source insertion expands to retail's retained count-insert
// call; direct count insertion expands further.
// Guard scopes and all four signed/unsigned loop-index combinations are
// flat. Sharing one zone pointer across the three phases and naming the
// non-unit-distance priority recovers all 395 bytes. The score accessors
// shared with the distance relaxation also make the editor copy exact. A
// 155,520-case oracle preserves stable ties, exclusions, random calls, live
// bounds and early exit; five corrupted controls fail.
VA(0x0054B300, 0x18B)
MAC_ADDRESS(0x25034c, 0x23c) // anchor-callee + placement call + zone fields; retail-only
VA_AT(h3maped, 0x004ad7f7, 0x150)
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

// Inline-budget note: retail keeps one type_random_map::getMapItem call inside
// the expanded replaceObjectWithTreasure fallback. The caller's front-end size
// (cb 620 here) sets that nested site's budget: cb 625 or more expands it, and
// the by-value getPosition() cell read reaches cb 628 with a cell binding. The
// success path's ~type_random_map expansion, which retail inlines, needs cb
// 636..641 plus one more free top-level site after the fallback (replay of the
// homm3 vc6 predict-inline trace); no natural spelling supplied that site.
// t_quest_artifact::completePlacement calls this member with its wrapper.
// The pending hut, prototype reference counts, artifact traits at 0x660b68,
// and generator masks fix ownership and selection semantics. Failure
// substitutes ordinary treasure; success reserves the artifact and advances
// the seer-hut prototype cursor. Complete-only, original spelling unknown.
// Mac 0x2507c4..0x2507dc retains addObject and all three outline operations.
// On failure, 0x250824 delegates removal and treasure replacement to the
// same helper used by the key-tent fallback.
// Mac 0x25067c saves the chosen artifact before reusing the scan index for
// prototypes; 0x2506f8..0x250730 preserves the getPosition/lookup copies.
// Keep that artifact lifetime: VC6 then reproduces the selection blocks.
// The origin binds its map cell first, so the zone table loads after the cell
// address as in retail and the refcount temporary takes ecx.
// 2026-11-29 (game 94.22 -> 99.05, h3maped 99.88 -> 100.00): three facts that
// only pay off together.
// - The group's centre is two statements, x then y. Retail reads the
//   prototype's width before its height; as constructor arguments VC6
//   evaluates y first. The map editor's copy is exact with them.
// - The cell is looked up through object->getPosition() again (Mac
//   0x2506f8..0x250730 keeps its copies). The direct m_position read scored
//   higher only while the budget below was wrong.
// - replaceObjectWithTreasure reads its zone through TRmgMapItem::getZone().
//   That getter is the free inline site the budget replay asked for after the
//   helper's getMapItem (`homm3 vc6 predict-inline --tu rmg --filter
//   placeSeerHutForArtifact --solve`): with it and the two locals (root cb
//   633 -> 640) retail's nested getMapItem call and the success path's
//   ~type_random_map expansion both come back.
// Measured alone: the locals 79.03 (game), getPosition() 78.19, the getter
// without the locals 94.22, x without y 96.68. Reading the zone through the
// getter in this function's own origin lookup is byte-flat; a folded
// m_zones[getMapItem(...)->...] lookup is 94.16 and a named zone index 97.71.
// Residual (game): the frame is 4 bytes larger than retail's 0x80, and the
// origin's zone index takes edx where retail keeps it in eax. Drawing the
// selection into `available` itself is flat; a plain artifact assignment
// (no chained store) is 93.83 (2026-12-06).
VA(0x0054B490, 0x42E)
MAC_ADDRESS(0x250588, 0x360) // anchor-caller + artifact/group/generator fields; retail-only
bool type_random_map_generator::placeSeerHutForArtifact(t_quest_artifact* object)
{
    type_seer_hut* seerHut = object->m_seerHut;
    int available = 0;
    int index;
    // Only treasure-class artifacts (retail tests bit 2 at 0x54b4db and
    // 0x54b536).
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

// Complete-only helper called by type_key_tent::completePlacement at 0x5338e0.
// Retail reserves the color before filling the group and releases it on failure.
// Failed placement rolls back each group object's reservation before deletion.
// The placement result is a local cleared before the fill: Mac 0x250a90
// zeroes r27 and stores placeQuestGroup's result into it at 0x250b04, and
// the map editor's copy keeps it in a byte home tested after the guard
// delete. Preserve the ordinary reset call and automatic group ownership;
// the standalone color loops remain canonical (a shared color setter, an
// inference from four repeated retail scans, is not adopted). Mac
// 0x250910..0x250944 and 0x250a3c..0x250a7c test the loop bound at the
// bottom and leave on a match: for loops with break, not while (a && b).
// The origin cell is a separate item binding read through the object's
// position getter (Mac 0x250958..0x250998 copies the returned position
// into both nested by-value lookups): the map editor is exact and the game
// loads the cell array before the zone list, as retail does. A folded
// m_zones[getMapItem(...)] lookup or a zone-index local leaves those loads
// reversed; reading the properties before the origin reorders the frame.
// The named objectProperties local (object->m_properties, read at the colour,
// not in the origin binding) gives the m_prototype load its retail temporary
// EAX and puts the index zeroing ahead of it, as in retail: 97.09 -> 97.23
// for the game. The map editor's function instructions are unchanged; only
// its EH label number moves, which the normalized game object canonicalizes
// too. Editor score not re-measured here (its retail targets are absent and
// a full build is not run).
// Failed probes: getPosition() -> m_position in the origin lookup and a named
// TRmgMapPosition local (game codegen unchanged); folded
// m_zones[getMapItem(...)] (93.18, editor changed); a named TObjectType
// prototype local (97.23 game, but the editor's colour leaves ESI); bare or
// const colour declarations (codegen-neutral). Retail's origin order differs
// from placeSeerHutForArtifact's: the cell base loads before the position
// reads and the zone base before the cell scale.
// Residual (game): retail keeps the object in EDI and the colour in EBX, the
// reverse of this build, so its cell base takes EBX after the loop. The outline
// vector's destructor call is the ICF-folded ~vector<widget*> label in retail.
// Also byte-flat: m_disabledKeyTents as the Mac's std::vector<bool>.
VA(0x0054B8C0, 0x385)
MAC_ADDRESS(0x2508e8, 0x334) // anchor-callee 0x5338e0; retail-only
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

// Complete-only removal helper; callers retain ownership of the object.
// Both retail find loops test the returned iterator against null, including
// the end-iterator path (0x54bc95 and 0x54be6d). Preserve that observed test.
// Grid coordinates and the prototype snapshots preserve the footprint walk.
// The ordinary zone bookkeeping helper expands to retail's indexed
// memory DEC; flattening it splits the update.
// VC6 reproduces all 686 bytes with enum/int value or enum-reference
// parameters, but not int-reference. Keep the existing enum domain.
VA(0x0054BC50, 0x2AE)
MAC_ADDRESS(0x250c1c, 0x2ac) // anchor-callee 0x5338e0/0x54b490; retail-only
void type_random_map_generator::removeObject(type_object* object)
{
    TObjectType* prototype = object->m_properties->m_prototype;
    TRmgMapPosition position;
    position = object->m_position;
    std::vector<type_object*>::iterator found = std::find(m_objects.begin(), m_objects.end(), object);
#if defined(HOMM3_RMG_HOTFIX)
    if (found != m_objects.end())
#else
    if (found)
#endif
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

// Mac 0x251014..0x251054 records computer defaults before human defaults,
// then an indexed eight-town initialization. Keep the scalar assignments in
// the body and the town loop: the game lowers it to memset, while the editor
// uses rep stosd. Both retail constructors are exact with this shared source.
VA(0x0054BF00, 0x57)
MAC_ADDRESS(0x250fe0, 0x90) // anchor-callee 0x5862e8; Complete-only, thiscall ret 0xc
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

// Provisional ordinary seat setters: Complete-only worker 0x54bf60 expands
// both calls. These names/boundaries are retail codegen hypotheses, not DC
// recoveries. Flattening both, or keeping only setHumanPlayer (a town-loop
// register rotation), falls short. Both recover the
// complete worker instruction stream without inline keywords or pins.
void type_random_map_generator::setHumanPlayer(int seat)
{
    m_fixedHumanPlayers[seat] = 1;
}

void type_random_map_generator::setTownChoice(int seat, int town)
{
    m_townChoices[seat] = town;
}

#if defined(HOMM3_RMG_HOTFIX)
static s32 getRmgTownTypeCount(s32 mapVersion)
{
    return mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE ? kNumTownTypes : TOWN_TYPE_ROE_COUNT;
}

static bool isRmgSelectablePrototype(const TObjectType& prototype,
    s32 subtype, TTerrainType terrain)
{
    if (prototype.getSubtype() != subtype)
        return false;
    if (prototype.getSlotCategory() == eCategoryArtifact
        || prototype.getSlotCategory() == eCategoryTreasure)
        return terrain != eTerrainWater;
    return prototype.isRecommendedTerrain(terrain) != 0;
}

static inline u32 findRmgPrototypeSubtypeIndex(
    const std::vector<TRmgObjectPropertiesRef*>& prototypes, s32 subtype)
{
    u32 index = 0;
    while (index < prototypes.size()
        && prototypes[index]->m_prototype->getSubtype() != subtype)
        ++index;
    return index;
}

static bool isRmgQuestArtifactEligible(s32 artifact)
{
    return !akArtifactTraits[artifact].m_disabled
        && (akArtifactTraits[artifact].m_artifactClass & 2);
}

// The request settings the lobby can produce. The generator relies on them:
// map arithmetic, the eight player slots and the enum-indexed tables.
bool TRandomMapRequest::isSupported() const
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
        || m_humanPlayerCount > RMG_PLAYER_COUNT
        || m_computerPlayerCount > RMG_PLAYER_COUNT - m_humanPlayerCount)
        return false;
    s32 fixedHumans = 0;
    for (s32 player = 0; player < RMG_PLAYER_COUNT; ++player)
        fixedHumans += m_isHumanSeat[player] != 0;
    s32 repairedHumans = m_humanPlayerCount + m_computerPlayerCount < 2
        ? 1 : m_humanPlayerCount;
    if (fixedHumans > repairedHumans)
        return false;
    // The lobby may pass more teams than players (or 0, one per player);
    // writeMapHeader clamps them to the players it writes.
    if (m_humanTeamCount < 0 || m_humanTeamCount > RMG_PLAYER_COUNT
        || m_computerTeamCount < 0 || m_computerTeamCount > RMG_PLAYER_COUNT)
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
    for (s32 seat = 0; seat < RMG_PLAYER_COUNT; ++seat) {
        if (m_townChoices[seat] < eTownNeutral
            || m_townChoices[seat] >= getRmgTownTypeCount(m_mapVersion))
            return false;
    }
    return true;
}

// selectObjectPrototype's filter, without its random draw.
static bool hasRmgSelectablePrototype(
    const std::vector<TRmgObjectPropertiesRef*>& prototypes, s32 subtype, TTerrainType terrain)
{
    for (u32 index = 0; index < prototypes.size(); ++index) {
        const TObjectType* prototype = prototypes[index]->m_prototype;
        if (isRmgSelectablePrototype(*prototype, subtype, terrain))
            return true;
    }
    return false;
}

// The objects.txt families that generation indexes without checking.
bool type_random_map_generator::hasRequiredPrototypes() const
{
    const std::vector<TRmgObjectPropertiesRef*>* prototypes = m_objectPrototypes;
    // Guards, writeMap's two fixed prototype slots and shipyard connections.
    if (!prototypes[MONSTER].size() || !prototypes[RANDOM_MONSTER].size()
        || !prototypes[TERRAIN_HOLE].size() || !prototypes[SHIPYARD].size())
        return false;
    if (m_map.m_numberLevels > 1 && !prototypes[UNDERGROUND_GATE].size())
        return false;
    // Towns are indexed by town type.
    if (prototypes[TOWN].size() < getRmgTownTypeCount(m_mapVersion))
        return false;
    for (s32 town = 0; town < getRmgTownTypeCount(m_mapVersion); ++town) {
        const TObjectType* prototype = prototypes[TOWN][town]->m_prototype;
        if (prototype->getSubtype() != town || !prototype->hasTrigger())
            return false;
    }
    // Portals cycle through two-way monoliths, then entrance/exit pairs.
    if (!(prototypes[LITH_TWOWAY].size() + prototypes[LITH_ONEWAY_ENTRANCE].size())
        || prototypes[LITH_ONEWAY_EXIT].size() < prototypes[LITH_ONEWAY_ENTRANCE].size())
        return false;
    for (u32 portal = 0; portal < prototypes[LITH_ONEWAY_ENTRANCE].size(); ++portal) {
        if (prototypes[LITH_ONEWAY_ENTRANCE][portal]->m_prototype->getSubtype()
            != prototypes[LITH_ONEWAY_EXIT][portal]->m_prototype->getSubtype())
            return false;
    }
    // A placed tent's border-connection cells take a guard of its colour,
    // selected on dirt.
    for (u32 tent = 0; tent < prototypes[BORDER_TENT].size(); ++tent) {
        if (!hasRmgSelectablePrototype(prototypes[BORDER_GUARD],
                prototypes[BORDER_TENT][tent]->m_prototype->getSubtype(), eTerrainDirt))
            return false;
    }
    // Seer huts carry a random artifact, later replaced by the prototype of
    // a quest artifact.
    if (prototypes[SEER].size()) {
        if (!hasRmgSelectablePrototype(prototypes[RANDOM_ARTIFACT], 0, eTerrainDirt))
            return false;
        for (s32 artifact = eArtifactSpellbook; artifact < kNumArtifacts; ++artifact) {
            if (isRmgQuestArtifactEligible(artifact)
                && findRmgPrototypeSubtypeIndex(prototypes[ARTIFACT], artifact)
                    == prototypes[ARTIFACT].size())
                return false;
        }
    }
    return true;
}
#endif

VA(0x0054BF60, 0x130)
MAC_ADDRESS(0x251070, 0x140)
ERandomMapResult TRandomMapRequest::generateToFile(TAbstractFile* outfile, type_progress_bar* progress)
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
        m_computerTeamCount, m_waterContent, strength,
        static_cast<type_progress_bar*>(progress), m_mapVersion);
#if defined(HOMM3_RMG_HOTFIX)
    if (!generator.hasRequiredPrototypes())
        return RANDOM_MAP_GENERATION_FAILED;
#endif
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

VA(0x0054C090, 0x8C)
MAC_ADDRESS(0x2511b0, 0x98)
ERandomMapResult TRandomMapRequest::generate(const char* fileName, type_progress_bar* progress)
{
    try {
        TGzFile outfile(fileName, "wb6");
        return generateToFile(&outfile, progress);
    } catch (const TGzFile::TOpenFailure&) {
        return RANDOM_MAP_OPEN_FAILED;
    }
}

// The branch queue naturally emits its destructor with list teardown expanded.
// Retail carveBranchingPaths unwind thunk 0x62fdb8 passes its branch list
// at EBP-0x68 to 0x54c6a0: the list destructor itself (77 bytes, delete
// relocations at +0x23/+0x3a), byte-identical to the one the plain
// std::list (718a79313, Mac evidence) emits. The former queue<list>
// destructor claim had the same bytes and no longer has an emitted owner.
// The list member operations below retain their own native owners.
// Eight-byte coordinate values and 16-byte linked nodes identify list<TRmgPoint>;
// erase's iterator result is returned through a hidden stack pointer.
VA_COMPGEN(0x0054C6A0, 0x4D, LIST_DTOR, TRmgPoint)

VA_COMPGEN(0x0054D000, 0x5E, LIST_INSERT_SINGLE, TRmgPoint)

VA_COMPGEN(0x0054D060, 0x36, LIST_ERASE_ITERATOR, TRmgPoint)

// Natural per-level queue cleanup emits all 69 retail bytes, including delete.
VA_COMPGEN(0x0054D0A0, 0x45, LIST_ERASE_RANGE, TRmgPoint)

VA_COMPGEN(0x0054D0F0, 0x2D, LIST_BUYNODE, TRmgPoint)

// Mine's non-const terrain query retains the checked ten-bit test.
// All 52 bytes and the _Xran call agree with retail 0x5166e0.
VA_COMPGEN(0x005166E0, 0x34, BITSET_TEST, Bitset10)

// Retail's 129-bit setter is claimed from its identical canonical COMDAT in
// customcampaign.cpp; this TU expands it after removing the reference pin.
