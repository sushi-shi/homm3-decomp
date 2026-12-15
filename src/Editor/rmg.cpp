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

#if defined(HOMM3_RMG_HOTFIX)
#include <memory>
#include "keycolor.h"
#include "advmgr.h"
#endif

// VC6 merges precompiled and source bodies by offset. Retail has four
// terrain masks before tryAddObject and six after it, which fixes the
// bytes of bodies read ahead of rmg.h's masks to a window of 186. The
// file and map writers ahead of rmg.h give that split; which of the
// source's headers stood there is not decided by any byte
// (docs/reference/header-boundaries.md).
#include "abstractfile.h"
#include "map_io.h"
#include "rmg.h"

#include <algorithm>
#include <bitset>
#include <ctype.h>
#include <functional>
#include <list>
#include <math.h>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <time.h>

#include "bitset_iterator.h"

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

// SoD 3.1 (0x5fd6f0) default-constructs the point, then assigns all
// three coordinates. A base initializer changes the inlining cost from
// 58 to 48 and loses the ground connection and seer hut expansions.
// VC6 keeps a copy behind addGuard in both Windows images. The three
// coordinate operators are defined with TRmgMapPosition in rmg.h.
VA(0x005355C0, 0x1A)
OD_ADDRESS(0x5fd6f0, 0x3a)
inline TRmgMapPosition::TRmgMapPosition(int newX, int newY, int newZ)
{
    m_x = newX;
    m_y = newY;
    m_z = newZ;
}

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


typedef std::set<TRmgPoint> TRmgPointSet;

// Retail constructor defaults and overrides; 0x546257 compares map counts,
// while 0x546270 compares per-zone counts. Names are role-derived and
// chosen for their .bss buckets: the game walks the map table between the
// Snow and Rough masks and the zone table between Swamp and Subterranean;
// no native spelling.
DATA(0x0069CE4C)
int g_rmgMapCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
DATA(0x0069D1F4)
int g_rmgZoneCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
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

// Dead in retail (debug build only; SoD 3.1 /Od 0x5f6590, unconfirmed in
// Complete): the release build compiles the trace and its calls out.
// The generator's own debugger trace: debugTrace's body (game.cpp), under
// the debug build only. The unoptimized SoD 3.1 game keeps it as this
// object's first code (0x5f6590), called from openConnectionPath and
// generate; Complete and every map editor lack its format strings, and
// h3maped's import table has no dropped OutputDebugStringA a release body
// would leave, so the body is compiled out with its calls. Name ours.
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

// Defined ahead of the progress bar: retail's initializer (0x530da0) is the
// object's first code, before type_progress_bar's constructor at 0x530e20.
// The cinit at 0x530da0 writes these eight clockwise neighbours.  The river
// search advances by two entries, selecting only the four cardinal offsets.
// The /Od SoD 3.1 game shows the table's element type: markRiverCoastTarget
// copies an entry into a step built by TRmgVector's default constructor
// (0x5fd7f0, not TRmgPoint's 0x5fd6a0), and addGuard and canFitObject pass
// an entry as operator+(TRmgPoint, TRmgVector)'s second operand. Relative
// offsets (this table, the shipyard and river-delta offsets, the outlines,
// the treasure-group guard offset) are TRmgVectors; positions are points.
// The TRmgVector constructor reproduces all 127 initializer bytes after
// resolving the 16 table references, including repeated constant loads.
DATA(0x0069CDC0)
TRmgVector g_rmgDirections[RMG_DIRECTION_COUNT] = {
    TRmgVector(1, 0),
    TRmgVector(1, 1),
    TRmgVector(0, 1),
    TRmgVector(-1, 1),
    TRmgVector(-1, 0),
    TRmgVector(-1, -1),
    TRmgVector(0, -1),
    TRmgVector(1, -1)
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
    {eTownCastle, eTownRampart, eTownNecropolis, eTownNeutral},   // dirt
    {eTownStronghold, eTownNeutral, 0, 0},                        // sand
    {eTownCastle, eTownRampart, eTownNeutral, 0},                 // grass
    {eTownTower, eTownNeutral, 0, 0},                             // snow
    {eTownFortress, eTownNecropolis, eTownNeutral, 0},            // swamp
    {eTownStronghold, eTownConflux, eTownNeutral, 0},             // rough
    {eTownDungeon, eTownInferno, eTownNecropolis, eTownNeutral},  // subterranean
    {eTownInferno, eTownNeutral, 0, 0},                           // lava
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

// The final threshold is an early return: Mac 0x22ced8 returns twice, and the
// game's expansion in assembleTreasureGroup branches (cmp/jl, then the caller's
// test) where a conditional expression would select with setl/dec/and.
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

// Mac 0x22cef0 retains the shared two-point integer distance calculation.
// Its by-value point arguments are spilled as two adjacent coordinate pairs.
MAC_ADDRESS(0x22cef0, 0x84)
static int getRmgDistance(TRmgPoint first, TRmgPoint second)
{
    return static_cast<int>(sqrt(static_cast<double>(
        (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y))));
}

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
OD_ADDRESS(0x5f6860, 0x62)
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
OD_ADDRESS(0x5f68e0, 0x1b)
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
// SoD 0x5f6910 resets the packed fields individually. Finish each layer's
// frame and flips before the next layer. The connection flag is cleared
// between the terrain paint flag and the river targets.
VA(0x00530F10, 0x6F)
MAC_ADDRESS(0x22d110, 0x15c)
OD_ADDRESS(0x5f6910, 0x250)
void TRmgMapItem::clear()
{
    m_objects.clear();
    m_tile.m_landType = eTerrainWater;
    m_tile.m_terrainFrame = RMG_WATER_BASE_FRAME;
    m_tileData.m_terrainFlipX = 0;
    m_tileData.m_terrainFlipY = 0;
    m_tile.m_riverType = 0;
    m_tile.m_riverFrame = 0;
    m_tileData.m_riverFlipX = 0;
    m_tileData.m_riverFlipY = 0;
    m_tile.m_roadType = 0;
    m_tileData.m_roadFrame = 0;
    m_tileData.m_roadFlipX = 0;
    m_tileData.m_roadFlipY = 0;
    m_tileData.m_objectEntrance = 0;
    m_tileData.m_coastal = 0;
    m_tileData.m_placementOutline = 0;
    m_tileData.m_passable = 1;
    m_tileData.m_obstacleFill = 0;
    m_tileData.m_pathClearance = 1;
    m_tileData.m_paintZoneTerrain = 0;
    m_connection.m_present = 0;
    m_tileData.m_riverJoinTarget = 0;
    m_tileData.m_riverOutletTarget = 0;
    m_tileData.m_nearRiver = 0;
    m_zone = RMG_NO_ZONE;
    m_connectionZone = RMG_NO_ZONE;
    m_cost = RMG_CLEARED_CELL_COST;
    m_zonePathCost = RMG_CLEARED_CELL_COST;
    m_objectDistance = RMG_CLEARED_CELL_COST;
    m_previousTile.m_x = RMG_NO_POSITION;
    m_tileData.m_connectionDirection = 0;
    m_tileData.m_blockedDirections = 0;
}

// Mac and SoD 3.1 put both methods between clear and the map constructor.
// The editor retains this one at 0x499ee8. SoD 3.1 0x5f6c00 calls size
// (0x622f30) after erase and sets passability before clearing the entrance.
// Retail bug: find returns end() for a missing object. That iterator can
// be non-null, so testing it as a pointer can pass end() to erase.
MAC_ADDRESS(0x22d26c, 0x9c)
void TRmgMapItem::removeObject(type_object* object)
{
    std::vector<type_object*>::iterator entry = std::find(m_objects.begin(), m_objects.end(), object);
#if defined(HOMM3_RMG_HOTFIX)
    if (entry != m_objects.end())
#else
    if (entry)
#endif
    {
        m_objects.erase(entry);
        if (m_objects.size() == 0) {
            m_tileData.m_passable = 1;
            m_tileData.m_objectEntrance = 0;
        }
        m_objectDistance = RMG_CLEARED_CELL_COST;
    }
}

// The type of the cell's first object. Mac keeps it out of line after
// removeObject. SoD 3.1 retains it too (0x5f6cb0). Mac floodConnectionCosts (0x22dc10,
// 0x22dd58) and buildRoadCostMap (0x24be20, 0x24c2a0) call it at their
// entrance tests. Windows expands it. Role-derived name.
MAC_ADDRESS(0x22d308, 0x18)
int TRmgMapItem::getObjectType() const
{
    TObjectType* prototype = m_objects[0]->getProperties()->m_prototype;
    return prototype->getType();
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
OD_ADDRESS(0x5f6de0, 0xf7)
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
    TRmgMapItem* mapItem = m_mapItems;
    int mapItemCount = m_mapHeight * m_mapWidth * m_numberLevels;
    while (mapItemCount--) {
        mapItem->clear();
        ++mapItem;
    }
}

VA(0x00531170, 0x19C)
MAC_ADDRESS(0x22d534, 0x244)
OD_ADDRESS(0x5f70e0, 0x218)
bool type_random_map::hasConnectedOutline(
    const std::vector<TRmgVector>& outline, TRmgMapPosition position,
    unsigned char allowEntrances, TRmgZone* zone, unsigned char requirePathClearance)
{
    unsigned int index;
    bool blocked = true;
    bool previouslyBlocked;
    bool foundBoundary = false;
    bool waterZone = zone->getTerrain() == eTerrainWater;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    TRmgMapPosition nearby;
    for (index = 0; index < outline.size() + 1; ++index) {
        previouslyBlocked = blocked;
        nearby = position + outline[index % outline.size()];
        if (nearby.m_x < 0 || nearby.m_x >= m_mapWidth
            || nearby.m_y < 0 || nearby.m_y >= m_mapHeight) {
            blocked = true;
        } else {
            TRmgMapItem* item = getMapItem(nearby);
            if (!allowEntrances && item->isObjectEntrance())
                return false;
            blocked = !item->isPassable() || item->isObjectEntrance();
            if (requirePathClearance && !item->hasPathClearance())
                blocked = true;
            if ((item->getLandType() == eTerrainWater) != waterZone)
                blocked = true;
            if (item->getZone() != zoneIndex)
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

// The clipped 3x3 and 5x5 scans below write their four limits in place
// through min/max; the order differs by author: X minimum first in the map's
// own scans (Mac 0x22e2d8), Y first in the generator's (0x241f44). The map
// and its river adapter clip against the extent members; the generator's
// scans read get_width()/get_height(). Windows decides that only in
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
    TRmgMapPosition nearby;
    for (position.m_z = 0; position.m_z < m_numberLevels; ++position.m_z) {
        nearby.m_z = position.m_z;
        for (position.m_y = 0; position.m_y < m_mapHeight; ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_mapWidth; ++position.m_x, ++item) {
                if (item->getLandType() != eTerrainWater)
                    continue;
                TRmgMapItem* neighbor;
                TRmgZoneBounds bounds;
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_maximumX = min(position.m_x + 2, m_mapWidth);
                bounds.m_maximumY = min(position.m_y + 2, m_mapHeight);
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        neighbor = getMapItem(nearby);
                        if (neighbor->getLandType() != eTerrainWater
                            && neighbor->getLandType() != eTerrainRock)
                            neighbor->setCoastal(true);
                    }
                }
            }
        }
    }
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
// addObject +0x2b9, createRiverToJoin +0x323, drawRiverToOutlet +0x457.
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
// get_width()/get_height(), whose /Ob2 site after the cost pop_back leaves
// erase out of line as retail calls it.
VA(0x00531460, 0x441)
MAC_ADDRESS(0x22d9ac, 0x5cc)
VA_AT(h3maped, 0x0049a318, 0x3e1)
void type_random_map::floodConnectionCosts(TRmgMapPosition position, bool waterZone)
{
    std::vector<int> costs;
    std::vector<TRmgMapPosition> positions;
    TRmgMapItem* item = getMapItem(position);
    int zone = item->getZone();
    int currentZone;
    TRmgMapPosition currentPosition;
    TRmgMapPosition nextPosition;
    int cost;
    int direction;
    int last;
    int currentCost;
    int first;
    int middle;
    int objectType;
    const TAdvObjectTraits* traits;
    positions.push_back(position);
    costs.push_back(0);
    item->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    while (positions.size() > 0) {
        currentPosition = positions.back();
        cost = costs.back();
        item = getMapItem(currentPosition);
        positions.pop_back();
        costs.pop_back();
        currentZone = item->getZone();
        if (currentZone == zone)
            currentCost = item->getMovementCost();
        else
            currentCost = item->getZonePathCost();
        direction = RMG_DIRECTION_COUNT;
        if (item->isObjectEntrance()) {
            objectType = item->getObjectType();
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
            item = getMapItem(nextPosition);
            if (item->getZone() < 0)
                continue;
            if (!item->isPassable())
                continue;
            if (item->isObjectEntrance()) {
                objectType = item->getObjectType();
                traits = &akAdvObjectTypeTraits[objectType];
                if (traits->m_stopOnTrigger && !traits->m_clearedOnVisit)
                    continue;
                if (!traits->m_approachFromAnyDirection
                    && direction > RMG_DIRECTION_EAST && direction < RMG_DIRECTION_WEST)
                    continue;
            }
            if (item->getZone() != zone) {
                cost = currentCost + 10;
                if (currentZone != zone && currentZone != item->getZone())
                    continue;
                if (item->getZonePathCost() <= cost)
                    continue;
                item->setZonePath(cost, (direction + 4) & 7, zone);
            } else {
                if (currentZone != zone)
                    continue;
                if (item->getLandType() == eTerrainWater)
                    cost = currentCost + 10;
                if (item->getMovementCost() <= cost)
                    continue;
                if (currentCost == 0 && item->hasPathClearance()
                    && (item->getLandType() != eTerrainWater || waterZone))
                    cost = 0;
                item->setMovementCost(cost, currentPosition);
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

// Retail checks trigger and blocked-mask cells separately, even when both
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
    type_object_type_link* properties, TRmgMapPosition position,
    int zoneIndex, unsigned char rejectObstacleFill)
{
    TObjectType& prototype = *properties->m_prototype;
    if (position.m_x < static_cast<int>(prototype.getWidth()) - 1 || position.m_x >= m_mapWidth
        || position.m_y < static_cast<int>(prototype.getHeight()) - 1 || position.m_y >= m_mapHeight)
        return true;
    unsigned int x = 0;
    unsigned int y = 0;
    TRmgMapPosition cell;
    cell.m_z = position.m_z;
    for (y = 0; y < prototype.getHeight(); ++y) {
        cell.m_y = position.m_y - y;
        for (x = 0; x < prototype.getWidth(); ++x) {
            cell.m_x = position.m_x - x;
            TRmgMapItem* item = getMapItem(cell);
            if (prototype.getBCellTrigger(x, y)) {
                if (!item->isPassable() || item->isObjectEntrance())
                    return true;
                if (item->getZone() != zoneIndex)
                    return true;
                if (rejectObstacleFill && item->hasObstacleFill())
                    return true;
            }
            if (prototype.getBCellPassable(x, y))
                continue;
            if (!item->isPassable() || item->isObjectEntrance())
                return true;
            if (item->getZone() != zoneIndex)
                return true;
            if (item->getLandType() == eTerrainWater) {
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

// Mac 0x22e284 advances a three-coordinate loop position at -0x24..-0x1c,
// storing the level once, and copies all three coordinates into each
// lookup: the by-value getMapItem(position), as in the obstacle patch. The
// position restores the editor's 0x1c-byte frame; both Windows bodies are
// exact.
VA(0x00531AD0, 0x100)
MAC_ADDRESS(0x22e284, 0x1d0)
VA_AT(h3maped, 0x0049a85d, 0xd5)
OD_ADDRESS(0x5f7e10, 0xfb)
void type_random_map::openPathPatch(int x, int y, int level)
{
    TRmgZoneBounds bounds;
    TRmgMapPosition nearbyPosition;
    getMapItem(x, y, level)->setPathClearance(1);
    bounds.m_minimumX = max(x - 1, 0);
    bounds.m_minimumY = max(y - 1, 0);
    bounds.m_maximumX = min(x + 2, m_mapWidth);
    bounds.m_maximumY = min(y + 2, m_mapHeight);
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
    TRmgZoneBounds bounds;
    TRmgMapPosition nearbyPosition;
    TRmgMapItem* item = getMapItem(position);
    item->setObstacleFill(1);
    bounds.m_minimumX = max(position.m_x - 1, 0);
    bounds.m_minimumY = max(position.m_y - 1, 0);
    bounds.m_maximumX = min(position.m_x + 2, m_mapWidth);
    bounds.m_maximumY = min(position.m_y + 2, m_mapHeight);
    nearbyPosition.m_z = position.m_z;
    for (nearbyPosition.m_y = bounds.m_minimumY; nearbyPosition.m_y < bounds.m_maximumY; ++nearbyPosition.m_y) {
        for (nearbyPosition.m_x = bounds.m_minimumX; nearbyPosition.m_x < bounds.m_maximumX; ++nearbyPosition.m_x) {
            item = getMapItem(nearbyPosition);
            if (!item->isObjectEntrance() && item->isPassable()
                && item->getLandType() != eTerrainWater)
                item->setPathClearance(0);
        }
    }
}

// The footprint/outline helper calls are retained, followed by an expanded
// entrance lookup one row below the trigger. Retail checks a negative zone
// separately from a different zone, then compares water membership as ints.
// The water-membership test is one more early failure return: the map
// editor's /O1 copy then keeps the shared false-return block after the first
// placement query, as retail does. Returning the comparison, directly or
// through a byte local, leaves that block at the end.
// Written as the /Od SoD 3.1 game has it (0x5f80e0): the entrance position
// default-constructed at entry and its coordinates stored from the trigger
// accessors, the zone index through getTemplateZone(), the cell's zone and
// the zone's terrain through their getters, and the entrance object's type
// read through getObject(0)->getProperties() into the same type local (the
// /Od body calls no getObjectType here; the editor's /O1 veto refuses the
// /Od getObjectType body, 10 against 9, where retail expands this chain).
VA(0x00531CF0, 0x1A5)
MAC_ADDRESS(0x22e6a8, 0x270) // anchor-callee 0x541c73; thiscall, ret 0x14; retail-only
OD_ADDRESS(0x5f80e0, 0x23f)
bool type_random_map::canPlaceObject(
    type_object_type_link* properties, TRmgMapPosition position, TRmgZone* zone)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x5f80ec, unconfirmed in Complete):
    // This routine starts with the same two zeroed locals as the footprint
    // loop in isPlacementBlocked. Their names are inferred from that loop.
    unsigned int x = 0;
    unsigned int y = 0;
    TRmgMapPosition entrance;
    TRmgMapItem* item;
    TObjectType* prototype = properties->m_prototype;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    if (isPlacementBlocked(properties, position, zoneIndex, RMG_ALLOW_OBSTACLE_ENTRANCES))
        return false;
    int objectType = prototype->getType();
    properties->buildOutline();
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
    item = getMapItem(entrance);
    if (!item->isPassable())
        return false;
    if (item->getZone() < 0)
        return false;
    if (item->getZone() != zoneIndex)
        return false;
    if (item->isObjectEntrance()) {
        objectType = item->getObject(0)->getProperties()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    if ((item->getLandType() == eTerrainWater) != (zone->getTerrain() == eTerrainWater))
        return false;
    return true;
}

// SoD 3.1 (0x5f83b0) calls getProperties, setPosition and the cell's
// setters. Both paths pass the object pointer to the cell's addObject
// (0x5ff250), which takes the address of its argument for push_back.
// In Complete the expanded call accounts for the pointer at [ebp-4].
// Mac 0x22e96c keeps one position local: its level set once, its row and
// column recomputed from the anchor in each loop before the bounds tests,
// then passed by value to the lookup. Exact in both the game and the map
// editor.
VA(0x00531EA0, 0x2E6)
MAC_ADDRESS(0x22e918, 0x1c4) // anchor-callee 0x5465d9/0x535400; thiscall, ret 0x10; MAC_ABSTRACTION_FROM(tokens1:c64c4bee3e27,33.1731): unchanged body; CodeWarrior collateral of the vptr-first type_object layout proven by Mac constructor 0x2303ec
OD_ADDRESS(0x5f83b0, 0x169)
void type_random_map::addObject(type_object* object, TRmgMapPosition position)
{
    TRmgMapPosition nearby;
    TRmgMapItem* item;
    unsigned int x, y;
    TObjectType* prototype = object->getProperties()->m_prototype;
    object->setPosition(position);
    nearby.m_z = position.m_z;
    for (y = 0; y < prototype->getHeight(); ++y) {
        nearby.m_y = position.m_y - y;
        if (nearby.m_y < 0 || nearby.m_y >= m_mapHeight)
            continue;
        for (x = 0; x < prototype->getWidth(); ++x) {
            nearby.m_x = position.m_x - x;
            if (nearby.m_x < 0 || nearby.m_x >= m_mapWidth)
                continue;
            item = getMapItem(nearby);
            if (prototype->getBCellTrigger(x, y)) {
                item->setObjectEntrance(true);
                item->setPathClearance(1);
                item->addObject(object);
                continue;
            }
            if (prototype->getBCellPassable(x, y))
                continue;
            item->setPassable(false);
            item->addObject(object);
        }
    }
}

// SoD 3.1 /Od 0x5f8580..0x5f9090: every adapter method passes point.x()
// and point.y() to getMapItem. The terrain getter passes four arguments
// to the tile constructor. The line getters default-construct their own
// tiles and fill each field separately.
VA(0x00532190, 0x6D)
MAC_ADDRESS(0x22eadc, 0x70)
OD_ADDRESS(0x5f8580, 0x55)
void type_random_map::setTile(const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgMapItem* item = getMapItem(point.x(), point.y());
    item->setTerrain(tile.m_terrain, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

// Slot 2 updates only the packed eight-bit terrain frame.
VA(0x00532200, 0x3C)
MAC_ADDRESS(0x22eb4c, 0x38)
OD_ADDRESS(0x5f85f0, 0x3a)
void type_random_map::setFrame(const TTilePoint& point, int value)
{
    getMapItem(point.x(), point.y())->setTerrainFrame(value);
}

// SoD 3.1 0x5f8640 constructs the point and copies it into the hidden
// result. Its callers pass unconstructed space for that result.
VA(0x00532240, 0x15)
MAC_ADDRESS(0x22eb84, 0x14)
TTilePoint type_random_map::getSize()
{
    return TTilePoint(m_mapWidth, m_mapHeight);
}

// Slot 4 expands the packed terrain fields into the adapter's three-dword
// value, including the two independent flip bytes.
VA(0x00532260, 0x60)
MAC_ADDRESS(0x22eb98, 0x80)
OD_ADDRESS(0x5f86a0, 0x74)
TRmgTerrainTile type_random_map::getTile(const TTilePoint& point)
{
    TRmgMapItem* item = getMapItem(point.x(), point.y());
    return TRmgTerrainTile(item->getLandType(), item->getTerrainFrame(),
                           item->getTerrainFlipX(), item->getTerrainFlipY());
}

// Vtable 0x6409cc slots 5 and 6 index the 0x30-byte cell array with the
// supplied x/y point. The two signed extracts select the six-bit land kind
// and its adjacent eight-bit terrain frame from TRmgGroundTile.
VA(0x005322C0, 0x2A)
MAC_ADDRESS(0x22ec18, 0x34)
OD_ADDRESS(0x5f8740, 0x3a)
int type_random_map::getTerrain(const TTilePoint& point)
{
    TRmgMapItem* item = getMapItem(point.x(), point.y());
    return item->getLandType();
}

VA(0x005322F0, 0x2A)
MAC_ADDRESS(0x22ec4c, 0x34)
OD_ADDRESS(0x5f8790, 0x36)
int type_random_map::getFrame(const TTilePoint& point)
{
    return getMapItem(point.x(), point.y())->getTerrainFrame();
}

// The road map's implicit destructor: its body is the inline base
// destructor (lineplacement.h), and the deleting wrapper calls it.
VA_COMPGEN(0x00532350, 0x07, IMPLICIT_DTOR, type_road_map)
MAC_COMPGEN_ADDRESS(0x24c680, 0x54, IMPLICIT_DTOR, type_road_map)

VA_COMPGEN(0x00537940, 0x23, SCALAR_DELETING_DTOR, TRoadOp__TAbstractMap)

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
    const TTilePoint& point, const TRoadOp::TTile& tile)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    item->setRoad(tile.m_type, tile.m_frame, tile.m_flipX, tile.m_flipY);
}

VA(0x005323D0, 0x3C)
MAC_ADDRESS(0x22ed4c, 0x3c)
OD_ADDRESS(0x5f8940, 0x41)
void type_road_map::setLineType(const TTilePoint& point, int value)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    item->setRoadType(value);
}

// Mac 0x22ed88 and SoD 3.1 /Od 0x5f89a0 place this between setLineType
// and getTile, in the same order as the river adapter.
// The two concrete adapter vtables share retail 0x532790. Keep both source
// methods; the river method below owns their joint ICF representative.
MAC_ADDRESS(0x22ed88, 0x3c)
TTilePoint type_road_map::getSize()
{
    return m_map->getSize();
}

VA(0x00532410, 0x62)
MAC_ADDRESS(0x22edc4, 0xa0)
TRoadOp::TTile type_road_map::getTile(const TTilePoint& point)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    TRoadOp::TTile tile;
    tile.m_type = item->getRoadType();
    tile.m_frame = item->getRoadFrame();
    tile.m_flipX = item->getRoadFlipX();
    tile.m_flipY = item->getRoadFlipY();
    return tile;
}

// The four line-type and terrain reads name the cell first, as the setters
// do: the /Od SoD 3.1 game keeps a local for it in each (0x5f8a90, 0x5f8ae0,
// 0x5f9040, 0x5f9090) and calls the cell's reader through it.
VA(0x00532480, 0x2D)
MAC_ADDRESS(0x22ee64, 0x38)
int type_road_map::getLineType(const TTilePoint& point)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    return item->getRoadType();
}

VA(0x005324B0, 0x2D)
MAC_ADDRESS(0x22ee9c, 0x38)
int type_road_map::getTerrain(const TTilePoint& point)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    return item->getLandType();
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

// Written out like the road adapter's: retail emits the class's deleting
// destructor (0x5324e0) and destructor (0x532510) here, behind
// type_road_map::getTerrain and ahead of setTile. The /Od SoD 3.1 game
// (0x5f8b30) stores the vptr before the map pointer: assigned in the body.
MAC_ADDRESS(0x22eed4, 0x18)
type_river_map::type_river_map(type_random_map* newMap)
{
    m_map = newMap;
}

// Mac 0x22f09c..0x22f0c0 walks one point (-0x20/-0x1c) through both
// rectangles and copies it as the by-value getMapItem argument; scanning
// that point (rather than separate x/y counters) also gives the editor's
// first row counter its retail stack home. SoD 3.1 reuses one map-item
// pointer for both scans (0x5f8d54, 0x5f8e22). It calls setRiverJoinTarget
// on the initial cell here and in setLineType (0x5f8c7e, 0x5f8f25).
VA(0x00532520, 0x205)
MAC_ADDRESS(0x22ef34, 0x35c)
void type_river_map::setTile(const TTilePoint& point, const TRiverOp::TTile& tile)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    item->setRiver(tile.m_type, tile.m_frame, tile.m_flipX, tile.m_flipY);
    item->setRiverJoinTarget(tile.m_type != 0);
    if (tile.m_type != 0) {
        TRmgZoneBounds bounds;
        TRmgPoint nearby;
        bounds.m_minimumX = max(static_cast<int>(point.x()) - 1, 0);
        bounds.m_minimumY = max(static_cast<int>(point.y()) - 1, 0);
        bounds.m_maximumX = min(static_cast<int>(point.x()) + 2, m_map->get_width());
        bounds.m_maximumY = min(static_cast<int>(point.y()) + 2, m_map->get_height());
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                item = m_map->getMapItem(nearby);
                item->setNearRiver(true);
            }
        }
        bounds.m_minimumX = max(static_cast<int>(point.x()) - 2, 0);
        bounds.m_minimumY = max(static_cast<int>(point.y()) - 2, 0);
        bounds.m_maximumX = min(static_cast<int>(point.x()) + 3, m_map->get_width());
        bounds.m_maximumY = min(static_cast<int>(point.y()) + 3, m_map->get_height());
        for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
            for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                item = m_map->getMapItem(nearby);
                if (item->getRiverType() == 0) {
                    item->setRiverOutletTarget(false);
                }
            }
        }
    }
}

VA(0x00532730, 0x57)
MAC_ADDRESS(0x22f290, 0x54) // anchor-vtable + packed-field evidence; Complete-only
OD_ADDRESS(0x5f8ee0, 0x53)
void type_river_map::setLineType(const TTilePoint& point, int value)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    item->setRiverType(value);
    item->setRiverJoinTarget(value != 0);
}

// Both concrete adapter vtables share this exact size forwarding body.
VA(0x00532790, 0x27)
MAC_ADDRESS(0x22f2e4, 0x3c) // vtable 0x640a3c slot 3, ICF with road slot 3
TTilePoint type_river_map::getSize()
{
    return m_map->getSize();
}

VA(0x005327C0, 0x63)
MAC_ADDRESS(0x22f320, 0xa4) // anchor-vtable + packed-field evidence; Complete-only
TRiverOp::TTile type_river_map::getTile(const TTilePoint& point)
{
    const TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    TRiverOp::TTile tile;
    tile.m_type = item->getRiverType();
    tile.m_frame = item->getRiverFrame();
    tile.m_flipX = item->getRiverFlipX();
    tile.m_flipY = item->getRiverFlipY();
    return tile;
}

// Concrete river-adapter vtable 0x640a3c slots 5 and 6 read the packed river
// kind and underlying land kind from the wrapped map's 0x30-byte cell array.
VA(0x00532830, 0x2D)
MAC_ADDRESS(0x22f3c4, 0x38)
int type_river_map::getLineType(const TTilePoint& point)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    return item->getRiverType();
}

VA(0x00532860, 0x2D)
MAC_ADDRESS(0x22f3fc, 0x38)
int type_river_map::getTerrain(const TTilePoint& point)
{
    TRmgMapItem* item = m_map->getMapItem(point.x(), point.y());
    return item->getLandType();
}

// SoD 3.1 /Od 0x5f90e0 writes the six tile bytes through writeValue and
// keeps one local, the flag byte.
VA(0x00532890, 0x104)
MAC_ADDRESS(0x22f434, 0x1d4)
OD_ADDRESS(0x5f90e0, 0x16e)
void TRmgMapItem::write(TAbstractFile* outfile)
{
    writeValue<char>(outfile, m_tile.m_landType);
    writeValue<char>(outfile, m_tile.m_terrainFrame);
    writeValue<char>(outfile, m_tile.m_riverType);
    writeValue<char>(outfile, m_tile.m_riverFrame);
    writeValue<char>(outfile, m_tile.m_roadType);
    writeValue<char>(outfile, m_tileData.m_roadFrame);
    char flags = 0;
    if (m_tileData.m_terrainFlipX) flags |= RMG_TILE_TERRAIN_FLIP_X;
    if (m_tileData.m_terrainFlipY) flags |= RMG_TILE_TERRAIN_FLIP_Y;
    if (m_tileData.m_riverFlipX) flags |= RMG_TILE_RIVER_FLIP_X;
    if (m_tileData.m_riverFlipY) flags |= RMG_TILE_RIVER_FLIP_Y;
    if (m_tileData.m_roadFlipX) flags |= RMG_TILE_ROAD_FLIP_X;
    if (m_tileData.m_roadFlipY) flags |= RMG_TILE_ROAD_FLIP_Y;
    if (m_tileData.m_coastal) flags |= RMG_TILE_COASTAL;
    writeValue<char>(outfile, flags);
}

// SoD 3.1 (0x5f92b0, 0x5f92f0) and Mac both place these two bodies
// between the tile writer and selectAllowedTown. Only m_connections
// needs construction or destruction. The editor keeps findConnection
// immediately after selectAllowedTown at 0x49b3fb.
MAC_ADDRESS(0x22f608, 0x50)
TRmgTemplateZone::TRmgTemplateZone()
{
}

VA(0x005329A0, 0x32)
MAC_ADDRESS(0x22f660, 0x68)
OD_ADDRESS(0x5f92f0, 0x21)
TRmgTemplateZone::~TRmgTemplateZone()
{
}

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
    available = rand() % available;
    for (town = 0; town < kNumTownTypes; ++town) {
        if (m_allowedTowns[town] && --available < 0)
            return town;
    }
    return eTownNeutral;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5f93f0, unconfirmed in Complete):
// The read-only search precedes the mutable one at 0x5f9480. They call
// the const and mutable subscripts at 0x623950 and 0x623980 respectively.
// Only the latter search has known callers.
OD_ADDRESS(0x5f93f0, 0x6d)
const type_zone_connection* TRmgTemplateZone::findConnection(int destinationZone) const
{
    for (unsigned int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

// The inlined search at 0x53fe7a returns an element pointer and its caller
// then tests that pointer, even on the found arm. Preserve that ordinary
// helper boundary rather than reducing the search to a boolean.
MAC_ADDRESS(0x22f77c, 0x48)
type_zone_connection* TRmgTemplateZone::findConnection(int destinationZone)
{
    for (unsigned int i = 0; i < m_connections.size(); ++i) {
        if (m_connections[i].m_destination->m_zoneIndex == destinationZone)
            return &m_connections[i];
    }
    return NULL;
}

VA(0x005329E0, 0xCF)
MAC_ADDRESS(0x22f7c4, 0xc0) // anchor-callee 0x53e149/0x53e45c; thiscall, ret 4
OD_ADDRESS(0x5f9510, 0x100)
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
// 0x23d1b4. SoD and Complete both scan all four entries.
MAC_ADDRESS(0x22f9d8, 0xcc)
void TRmgZone::chooseCreatureTownType(bool expanded)
{
    if (m_alignment != eTownNeutral) {
        m_creatureTownType = m_alignment;
    } else {
        int count;
        for (count = 0; count < RMG_TERRAIN_TOWN_CHOICE_COUNT; ++count) {
            // Retail bug: no entry can be both neutral and Conflux.
            if (g_rmgTerrainTownChoices[m_terrain][count] == eTownNeutral && !expanded
                && g_rmgTerrainTownChoices[m_terrain][count] == eTownConflux)
                break;
        }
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
OD_ADDRESS(0x5f98b0, 0x6e)
TRmgZone::~TRmgZone()
{
}

// Only the generator uses these zone methods. SoD emits each pair or
// overload after its first caller, which any place ahead of those callers
// gives. Placement inferred: the four terrain initializers between
// canFitObject and tryAddObject that this place once reproduced need less
// IL ahead of tryAddObject than the SoD bodies now carry
// (docs/reference/link-layout.md, "Measured (lane P15, 2026-12-14)").
inline int TRmgZone::getObjectCount(TAdventureObjectType objectType) const
{
    return m_objectCountByType[objectType];
}

inline void TRmgZone::setObjectCount(TAdventureObjectType objectType, int count)
{
    m_objectCountByType[objectType] = count;
}

inline void TRmgZone::setLevelPosition(TRmgMapPosition position)
{
    m_levelPosition = position;
}

inline void TRmgZone::setLevelPosition(int x, int y, int level)
{
    m_levelPosition.m_x = x;
    m_levelPosition.m_y = y;
    m_levelPosition.m_z = level;
}

// The map editor keeps this accessor out of line right after the island
// inset (h3maped 0x4a3244, this in ECX), its only caller; the game expands
// it and drops the body. Role-derived name, after getEntranceCount.
VA_AT(h3maped, 0x004a3244, 0x19)
inline int TRmgZone::getBoundaryCount() const
{
    return m_boundary.size();
}

// The map editor keeps this accessor out of line right after the junction
// pass (0x4a8bfc, this in ECX); its only callers are that pass's entry test
// and loop bound. The game expands every use and drops the body.
inline int TRmgZone::getEntranceCount() const
{
    return m_entrances.size();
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
    if (m_templateZone->m_zoneIndex >= originalZones)
        return;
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
OD_ADDRESS(0x5f9a90, 0xcc)
bool TRmgZone::canConnect(const TRmgZone* other) const
{
    int distance = getRmgDistance(m_levelPosition, other->m_levelPosition);
    int combinedSize = m_templateZone->m_size + other->m_templateZone->m_size;
    if (other->m_levelPosition.m_z != m_levelPosition.m_z) {
        if (combinedSize < distance)
            return false;
        int minimumSize = m_templateZone->m_size;
        if (other->m_templateZone->m_size < minimumSize)
            minimumSize = other->m_templateZone->m_size;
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
OD_ADDRESS(0x5f9bf0, 0x1fa)
void type_object_type_link::buildOutline()
{
    if (m_outline.size() > 0)
        return;
    TRmgVector position(0, 0);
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
    TRmgVector start = position;
    TRmgVector nearby;
    direction = RMG_DIRECTION_NORTH;
    do {
        m_outline.push_back(position);
        for (int attempts = 0; attempts < 4; ++attempts) {
            direction = (direction + 6) & 7;
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x > 0 || static_cast<unsigned int>(-nearby.m_x) >= m_prototype->getWidth()
                || nearby.m_y > 0 || static_cast<unsigned int>(-nearby.m_y) >= m_prototype->getHeight())
                break;
            if (m_prototype->getBCellPassable(-nearby.m_x, -nearby.m_y) && !m_prototype->getBCellTrigger(-nearby.m_x, -nearby.m_y))
                break;
        }
        position = position + g_rmgDirections[direction];
        direction = (direction + 4) & 7;
    } while (start != position);
}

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
OD_ADDRESS(0x5fa0d0, 0xb1)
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
OD_ADDRESS(0x5fa200, 0x66)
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
bool TRmgTemplate::hasPlayerSlots(s32 humanPlayers, s32 computerPlayers)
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
TRmgMapPosition type_object::getEntrance() const
{
    const TTilePoint& trigger = m_properties->m_prototype->getTriggerLoc();
    TRmgMapPosition position = getPosition();
    position.m_x -= trigger.m_x;
    position.m_y -= trigger.m_y;
    return position;
}
#endif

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
OD_ADDRESS(0x5fa450, 0x31)
type_object::~type_object()
{
    --m_properties->m_refCount;
}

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

// Vtable 0x640a74 slots 1 and 2 share 0x5bc690 and 0x484620.
// SoD 3.1 keeps both behind clearPlacementMarks (0x5fa4e0, 0x5fa500).
void type_object::releaseReservation() {}
bool type_object::completePlacement() { return true; }

VA(0x00533170, 0x79)
MAC_ADDRESS(0x2304c8, 0xfc)
OD_ADDRESS(0x5fa520, 0x85)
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
type_monster::type_monster(type_object_type_link* properties, int count,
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
        writeValue<unsigned int>(outfile, m_objectId);
    }
    writeValue<short>(outfile, m_count);
    writeValue<char>(outfile, m_disposition);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<char>(outfile, 0);
    writeValue<short>(outfile, 0);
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
type_town::type_town(type_object_type_link* properties, int player,
    unsigned char hasFort, int objectId)
    : type_object(properties)
{
    m_player = player;
    m_hasFort = hasFort;
    m_objectId = objectId;
}

// SoD 3.1 /Od 0x5fa860 writes the object id and the SoD byte through the
// scalar writers; its only locals are the two zero-filled arrays.
VA(0x005332F0, 0x16A)
MAC_ADDRESS(0x2307d8, 0x20c)
void type_town::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        writeValue<unsigned int>(outfile, m_objectId);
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
    if (version >= RMG_MAP_SHADOW_OF_DEATH)
        writeValue<char>(outfile, -1);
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
type_flaggable::type_flaggable(type_object_type_link* properties)
    : type_object(properties)
{
}

VA(0x00533460, 0xA0)
MAC_ADDRESS(0x230a1c, 0x78) // base serialization plus unowned player and reserved bytes
OD_ADDRESS(0x5faa80, 0x54)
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
type_random_artifact::type_random_artifact(type_object_type_link* properties)
    : type_object(properties)
{
}

VA(0x00533500, 0x8A)
MAC_ADDRESS(0x230acc, 0x50)
OD_ADDRESS(0x5fabb0, 0x33)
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
type_resource_lump::type_resource_lump(type_object_type_link* properties)
    : type_random_artifact(properties)
{
}

VA_COMPGEN(0x00533590, 0x21, SCALAR_DELETING_DTOR, type_flaggable)
MAC_COMPGEN_ADDRESS(0x249c2c, 0x60, SCALAR_DELETING_DTOR, type_flaggable)

VA(0x005335C0, 0xB2)
MAC_ADDRESS(0x230bb4, 0x78) // anchor-vtable 0x640ac4 slot 3; thiscall ret 8
OD_ADDRESS(0x5facb0, 0x41)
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

// SoD 3.1 /Od 0x5fae90 writes every field through the scalar writers.
VA(0x005336F0, 0x1E0)
MAC_ADDRESS(0x230cac, 0x32c)  // MAC_ABSTRACTION_FROM(tokens1:79803ada35cf,40.7635): SoD 3.1 /Od 0x5fae90 writes the spells and creature fields through writeValue with no staging locals; CodeWarrior gives each expanded writer its own slot (37.56).
OD_ADDRESS(0x5fae90, 0x18e)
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
    for (unsigned int i = 0; i < m_spells.size(); ++i)
        writeValue<char>(outfile, m_spells[i]);
    if (m_creatureType == eCreatureNone) {
        writeValue<char>(outfile, 0);
    } else {
        writeValue<char>(outfile, 1);
        if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
            writeValue<short>(outfile, m_creatureType);
        else
            writeValue<char>(outfile, m_creatureType);
        writeValue<short>(outfile, m_creatureCount);
    }
    writeValue<int>(outfile, 0);
    writeValue<int>(outfile, 0);
}

MAC_ADDRESS(0x230fd8, 0x58)
type_key_tent::type_key_tent(type_object_type_link* properties,
    type_random_map_generator* generator, int value)
    : type_object(properties), m_generator(generator), m_value(value)
{
}

VA(0x005338E0, 0xD4)
MAC_ADDRESS(0x231030, 0x68)
OD_ADDRESS(0x5fb160, 0x56)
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
t_quest_artifact::t_quest_artifact(type_object_type_link* properties,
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
OD_ADDRESS(0x5fb280, 0x87)
t_quest_artifact::~t_quest_artifact()
{
    if (m_seerHut)
        delete m_seerHut;
}

// The generator places the seer hut on success and takes ownership. On
// failure the wrapper destroys its pending hut. Both paths clear ownership.
VA(0x00533A50, 0x33)
MAC_ADDRESS(0x2311fc, 0x78) // vtable 0x640af4 slot 2 + retained callee 0x54b490
OD_ADDRESS(0x5fb330, 0x72)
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

// Vtable 0x640b04 serializes the artifact quest followed by exactly one
// reward: experience, creatures, or resources, in that precedence order.
// AB adds the quest kind, artifact count, deadline and three empty strings.
// SoD 3.1 /Od 0x5fb4d0 writes the RoE artifact and creature bytes through
// writeValue as well.
VA(0x00533A90, 0x1E0)
MAC_ADDRESS(0x2312d0, 0x31c)  // MAC_ABSTRACTION_FROM(tokens1:f1626baa7ad9,78.7688): the braced staging scalars are the canonical inline writeValue (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
void type_seer_hut::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
        writeValue<char>(outfile, 5);
        writeValue<unsigned char>(outfile, 1);
        writeValue<short>(outfile, m_artifact);
        writeValue<int>(outfile, -1);
        writeValue<unsigned int>(outfile, 0);
        writeValue<unsigned int>(outfile, 0);
        writeValue<unsigned int>(outfile, 0);
    } else {
        writeValue<char>(outfile, m_artifact);
    }
    if (m_experience > 0) {
        writeValue<char>(outfile, 1);
        writeValue<int>(outfile, m_experience);
    } else if (m_creatureType != eCreatureNone) {
        writeValue<char>(outfile, 10);
        if (version >= RMG_MAP_ARMAGEDDONS_BLADE) {
            writeValue<short>(outfile, m_creatureType);
        } else {
            writeValue<char>(outfile, m_creatureType);
        }
        writeValue<short>(outfile, m_creatureCount);
    } else {
        writeValue<char>(outfile, 5);
        writeValue<char>(outfile, m_resourceType);
        writeValue<int>(outfile, m_resourceCount);
    }
    writeValue<short>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x23119c, 0x60, IMPLICIT_DTOR, type_seer_hut)

// The hero-object factory marks the selected index in disabledHeroes before
// construction. Vtable 0x640b14 slot 1 clears that byte when the reservation
// is released.
MAC_ADDRESS(0x2315ec, 0x58)
type_hero::type_hero(type_object_type_link* properties,
    type_random_map_generator* generator, int heroIndex, int experience,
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
void type_hero::releaseReservation()
{
    m_generator->releaseHero(m_heroIndex);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x2513c8, 0x60, IMPLICIT_DTOR, type_hero)

// SoD 3.1 /Od 0x5fb7d0 writes the object id, experience and spell through
// the scalar writers, with no staging locals.
VA(0x00533C80, 0x1E4)
MAC_ADDRESS(0x23165c, 0x318) // anchor-vtable + ordered versioned H3M writes; ret 8
void type_hero::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        writeValue<unsigned int>(outfile, m_objectId);
    writeValue<char>(outfile, -1);
    writeValue<unsigned char>(outfile, m_heroIndex);
    writeValue<char>(outfile, 0);
    if (version >= RMG_MAP_SHADOW_OF_DEATH) {
        writeValue<char>(outfile, m_experience != 0);
        if (m_experience != 0)
            writeValue<unsigned int>(outfile, m_experience);
    } else {
        writeValue<unsigned int>(outfile, m_experience);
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
            writeValue<char>(outfile, -2);
        }
    }
    char reserved[16];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

MAC_ADDRESS(0x231974, 0x38)
type_scholar::type_scholar(type_object_type_link* properties)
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
    writeValue<int>(outfile, 0);
    writeValue<short>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x251368, 0x60, IMPLICIT_DTOR, type_scholar)

MAC_ADDRESS(0x231a68, 0x38)
type_shrine::type_shrine(type_object_type_link* properties)
    : type_object(properties)
{
}

VA(0x00533F40, 0xAF)
MAC_ADDRESS(0x231aa0, 0x9c) // anchor-vtable + ordered write sizes; ret 8
void type_shrine::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    writeValue<char>(outfile, -1);
    writeValue<short>(outfile, 0);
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
type_spell_scroll::type_spell_scroll(type_object_type_link* properties, int spell)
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
    writeValue<unsigned char>(outfile, m_spell);
    writeValue<short>(outfile, 0);
    writeValue<char>(outfile, 0);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x2512a8, 0x60, IMPLICIT_DTOR, type_spell_scroll)

MAC_ADDRESS(0x231c4c, 0x38)
type_witch_hut::type_witch_hut(type_object_type_link* properties)
    : type_object(properties)
{
}

// SoD 3.1 /Od 0x5fbe40 passes the skill mask to the scalar writer.
VA(0x005340C0, 0x93)
MAC_ADDRESS(0x231c84, 0x68) // anchor-vtable + version guard and mask 0xefdf; ret 8
OD_ADDRESS(0x5fbe40, 0x3c)
void type_witch_hut::write(TAbstractFile* outfile, int version)
{
    type_object::write(outfile, version);
    if (version >= RMG_MAP_ARMAGEDDONS_BLADE)
        writeValue<unsigned int>(outfile, RMG_WITCH_HUT_ALLOWED_SKILLS);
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
OD_ADDRESS(0x5fbe90, 0x45)
type_treasure_def::type_treasure_def(
    int newObjectType, int newSubtype, int newValue, int newDensity)
{
    m_objectType = newObjectType;
    m_subtype = newSubtype;
    m_value = newValue;
    m_density = newDensity;
}

// Vtable 0x640b64 slot 2 shares the false body at 0x484d50. The quest
// and key tent definitions override it with the true body at 0x484620.
// SoD 3.1 keeps the base ahead of getValue (0x5fbef0), each override
// behind it (0x5fcf10, 0x5fd130, 0x5fd340 and 0x5fd7d0).
bool type_treasure_def::requiresLinkedPlacement() { return false; }

VA(0x00534190, 0x06)
MAC_ADDRESS(0x231d10, 0x8)
OD_ADDRESS(0x5fbf10, 0x1b)
int type_treasure_def::getValue(TRmgZone*, type_random_map_generator*)
{
    return m_value;
}

VA(0x005341A0, 0x4D)
MAC_ADDRESS(0x231d18, 0x50)
type_object* type_treasure_def::generate(type_object_type_link* properties,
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
type_object* type_artifact_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_random_artifact(properties);
}

VA(0x00534250, 0xB5)
MAC_ADDRESS(0x231dfc, 0x108)
OD_ADDRESS(0x5fc0d0, 0xdd)
type_black_box_creature_def::type_black_box_creature_def(int newCreatureType)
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

// Creature-definition vtable 0x640b7c slot 1. The zone test reads +8
// (townType2), and the alignment weighting uses the generator's active-zone
// counts. These offsets distinguish both arguments from the old placeholders.
VA(0x00534310, 0x64)
MAC_ADDRESS(0x231f04, 0x6c)
OD_ADDRESS(0x5fc1f0, 0xa2)
int type_black_box_creature_def::getValue(
    TRmgZone* zone, type_random_map_generator* generator)
{
    int alignment = akCreatureTypeTraits[m_creatureType].townType;
    if (alignment != zone->getCreatureTownType())
        return RMG_TREASURE_NOT_OFFERED;
    int value = akCreatureTypeTraits[m_creatureType].AI_value * m_creatureCount;
    int zoneCount = 0;
    int alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator->getPrimaryTownZoneCount(alignment);
    zoneCount = generator->getPrimaryTownZoneCount();
    if (zoneCount > 0)
        value += value * alignmentCount / zoneCount;
    return value;
}

VA(0x00534380, 0x85)
MAC_ADDRESS(0x231f70, 0x6c)
OD_ADDRESS(0x5fc2c0, 0x92)
type_object* type_black_box_creature_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->setCreatureReward(m_creatureType, m_creatureCount);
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
OD_ADDRESS(0x5fc3e0, 0x8b)
type_object* type_black_box_experience_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->setExperienceReward(m_experience);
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
type_object* type_black_box_gold_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    object->addResource(GOLD, m_gold);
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

// SoD 3.1 at 0x5fc600 saves the current spell's traits and checks
// the exclusion flag, level and school separately before addSpell.
VA(0x00534520, 0x267)
MAC_ADDRESS(0x2321ec, 0xc0) // anchor-vtable 0x640ba0 slot 0; object vptr 0x640ad4; ret 0xc
OD_ADDRESS(0x5fc600, 0x107)
type_object* type_black_box_spells_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    type_black_box* object = new type_black_box(properties);
    long spell;
    for (int level = m_maximumLevel; level >= m_minimumLevel; --level) {
        for (spell = 0; spell < kNumSpells; ++spell) {
            const TSpellTraits& traits = akSpellTraits[spell];
            if (traits.m_flags & RMG_SPELL_DISABLED_BY_DEFAULT)
                continue;
            if (traits.m_level != level)
                continue;
            if (!(traits.m_school & m_schoolMask))
                continue;
            object->addSpell(spell);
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
type_object* type_flaggable_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_flaggable(properties);
}

MAC_ADDRESS(0x232334, 0x48)
type_map_dwelling_def::type_map_dwelling_def(int subtype)
    : type_flaggable_def(CREATURE_GENERATOR_1, subtype, -1, 40)
{
}

// SoD 3.1 (0x5fc8c1, 0x5fc8f8, 0x5fc903) reads the zone and
// both counts through the same methods as the creature valuation.
VA(0x005347F0, 0x79)
MAC_ADDRESS(0x23237c, 0x88)
OD_ADDRESS(0x5fc880, 0xc7)
int type_map_dwelling_def::getValue(TRmgZone* zone, type_random_map_generator* generator)
{
    int creatureType = gCreatureGenerator1Types[m_subtype];
    const TCreatureTypeTraits& creature = akCreatureTypeTraits[creatureType];
    int growth = creature.growthRate;
    int alignment = creature.townType;
    if (alignment != zone->getCreatureTownType())
        return RMG_TREASURE_NOT_OFFERED;

    int value = creature.AI_value * growth;
    int zoneCount = 0;
    int alignmentCount = 0;
    if (alignment != eTownNeutral)
        alignmentCount = generator->getPrimaryTownZoneCount(alignment);
    zoneCount = generator->getPrimaryTownZoneCount();
    if (zoneCount > 0)
        value += value * alignmentCount / zoneCount;
    value += creature.AI_value * alignmentCount / 2;
    return value;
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
type_object* type_resource_lump_def::generate(type_object_type_link* properties,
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
// SoD 3.1 passes the result of getNextObjectId() by value as the last
// argument. The constructor at 0x5fb6b0 stores it after experience.
VA(0x005348D0, 0x93)
MAC_ADDRESS(0x2324e4, 0x84) // anchor-definition/object vtables + selectPrisonHero
OD_ADDRESS(0x5fcac0, 0xa3)
type_object* type_prison_def::generate(type_object_type_link* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    int heroIndex = generator->selectPrisonHero();
    if (heroIndex == eHeroNone)
        return NULL;
    return new type_hero(properties, generator,
        heroIndex, m_experience, generator->getNextObjectId());
}

MAC_ADDRESS(0x232568, 0x48)
type_scholar_def::type_scholar_def()
    : type_treasure_def(SCHOLAR, 0, 1500, 100)
{
}

// Scholar-definition table 0x640bdc selects object vtable 0x640b24.
VA(0x00534970, 0x53)
MAC_ADDRESS(0x2325b0, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_scholar_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    return new type_scholar(properties);
}

VA(0x005349D0, 0x29)
MAC_ADDRESS(0x232600, 0x44)
OD_ADDRESS(0x5fcc70, 0x35)
type_shrine_def::type_shrine_def(int newObjectType, int newValue)
    : type_treasure_def(newObjectType, 0, newValue, 100)
{
}

// Shrine-definition table 0x640be8 selects object vtable 0x640b34.
VA(0x00534A00, 0x53)
MAC_ADDRESS(0x232644, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_shrine_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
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

// Witch-hut definition 0x640bf4 selects object vtable 0x640b54.
VA(0x00534A90, 0x53)
MAC_ADDRESS(0x2326dc, 0x50) // anchor-definition and object vtables; ret 0xc
type_object* type_witch_hut_def::generate(type_object_type_link* properties,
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
OD_ADDRESS(0x5fce90, 0x65)
int type_quest_creature_def::getValue(TRmgZone* zone, type_random_map_generator* generator)
{
    if (generator->getNextSeerHutPrototypeIndex() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    int value = type_black_box_creature_def::getValue(zone, generator);
    return (2 * value - 4000) / 3;
}

bool type_quest_creature_def::requiresLinkedPlacement() { return true; }

// The hut's creature reward goes through its setter, as the /Od SoD 3.1
// game has it (0x5fcf30 calls 0x602710; byte-equal at /Od), in place of a
// count local and two field stores.
// Probe (PR #285, 2026-12-14): including <time.h> ahead of includes.h
// gives the game's copy 100 (from 99.73) with no other rmg change. No
// evidence places that header first, so it stays a compiler-state lead.
VA(0x00534B90, 0xE7)
MAC_ADDRESS(0x2327ec, 0xa4) // anchor-vtable + canonical hut/wrapper allocations; ret 0xc
OD_ADDRESS(0x5fcf30, 0xf4)
type_object* type_quest_creature_def::generate(type_object_type_link* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator->selectObjectPrototype(eTerrainDirt, 0x41, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    seerHut->setCreatureReward(m_creatureType, m_creatureCount);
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
    if (generator->getNextSeerHutPrototypeIndex() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_quest_experience_def::requiresLinkedPlacement() { return true; }

VA(0x00534CC0, 0xE1)
MAC_ADDRESS(0x23293c, 0x9c)
OD_ADDRESS(0x5fd150, 0xed)
type_object* type_quest_experience_def::generate(type_object_type_link* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator->selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    seerHut->setExperienceReward(m_experience);
    return object;
}

MAC_ADDRESS(0x2329d8, 0x70)
type_quest_gold_def::type_quest_gold_def(int gold, int questIndex)
    : type_treasure_def(SEER, questIndex, (2 * gold - 4000) / 3, 10)
{
    this->m_gold = gold;
}

MAC_ADDRESS(0x232a48, 0x34)
int type_quest_gold_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->getNextSeerHutPrototypeIndex() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    if (generator->isQuestArtifactPoolLow())
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_quest_gold_def::requiresLinkedPlacement() { return true; }

VA(0x00534DB0, 0xE8)
MAC_ADDRESS(0x232a84, 0xa4)
OD_ADDRESS(0x5fd360, 0xef)
type_object* type_quest_gold_def::generate(type_object_type_link* properties,
    type_random_map_generator* generator, TRmgZone*)
{
    type_seer_hut* seerHut = new type_seer_hut(properties);
    type_object_type_link* artifact = generator->selectObjectPrototype(eTerrainDirt, RANDOM_ARTIFACT, 0);
    t_quest_artifact* object = new t_quest_artifact(artifact, generator, seerHut, this);
    seerHut->setResourceReward(GOLD, m_gold);
    return object;
}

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
type_object* type_spell_scroll_def::generate(type_object_type_link* properties,
    type_random_map_generator*, TRmgZone*)
{
    int count = 0;
    const TSpellTraits* traits;
    int spell;
    for (spell = 0; spell < kNumSpells; ++spell) {
        traits = &akSpellTraits[spell];
        if (traits->m_flags & RMG_SPELL_DISABLED_BY_DEFAULT)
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
        if (traits->m_flags & RMG_SPELL_DISABLED_BY_DEFAULT)
            continue;
        if (traits->m_school == const_invalid_school)
            continue;
        if (traits->m_level != m_spellLevel)
            continue;
        if (count-- <= 0)
            break;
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
OD_ADDRESS(0x5fd790, 0x30)
int type_key_tent_def::getValue(TRmgZone*, type_random_map_generator* generator)
{
    if (generator->getNextKeyTentColor() != m_subtype)
        return RMG_TREASURE_NOT_OFFERED;
    return m_value;
}

bool type_key_tent_def::requiresLinkedPlacement() { return true; }

// Definition vtable 0x640c30 slot 0 constructs the concrete 0x24-byte tent.
// The generator is the second factory argument; +0x20 receives m_value,
// not the definition subtype/color (that is already in its properties).
VA(0x00534FD0, 0x64)
MAC_ADDRESS(0x232cfc, 0x70)
OD_ADDRESS(0x5fd810, 0x81)
type_object* type_key_tent_def::generate(type_object_type_link* properties,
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
    : m_map(RMG_TREASURE_GROUP_MAP_SIZE, RMG_TREASURE_GROUP_MAP_SIZE, 1)
{
    m_hasGuard = false;
    m_ready = false;
    reset();
}

// The treasure-group constructor calls reset after its map and vectors
// are constructed. This clears container entries without deleting objects,
// clears map-cell state, then sets every surface cell to dirt/frame zero.
// Complete-only role and ownership proven by 0x547360 and 0x5466e0.
// Reading the dimensions through get_width()/get_height() gives two more /Ob2
// sites that keep both _Destroy calls out of line here; their product
// without width/height locals costs 130, so discard still expands this body
// in assembleTreasureGroup and placeZoneTreasures. The canonical
// two-coordinate lookup expands here but is called by retail reset copies at
// 0x547625/0x547717. Keep its one ordinary body in this TU. The cell count
// is height * width, outermost extent first, as in the game's
// levels * height * width map buffer sizes.
VA(0x00535040, 0xC6)
MAC_ADDRESS(0x232e70, 0xa8) // anchor-callee 0x5473d2; thiscall, ret 0; retail-only
OD_ADDRESS(0x5fda80, 0x91)
void TRmgTreasureGroup::reset()
{
    int count;
    TRmgMapItem* item;

    m_objects.clear();
    m_outline.clear();
    m_map.clear();
    m_hasGuard = false;
    m_ready = false;
    item = m_map.getMapItem(0, 0);
    count = m_map.get_height() * m_map.get_width();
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

// Dead in retail (never called; SoD 3.1 /Od 0x5fdc50, unconfirmed in Complete):
// The entry at 0x403b11 leads to an empty member. It saves this, takes
// no stack arguments and returns without setting a result. There are no
// other references. Its owner is inferred from the surrounding group
// methods (discard, markPlacementOutline and addGuard). The original
// name and purpose are unknown.
OD_ADDRESS(0x5fdc50, 0x13)
void TRmgTreasureGroup::unusedMember()
{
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
        item->setPlacementOutline(true);
    }
}

// Guard placement around a treasure group. Written as the /Od SoD 3.1 game
// has it (0x5fdd10, byte-equal at /Od): the locals up front in its frame
// order (index, object, entrance, trigger cell, position, scan point,
// direction, prototype, one cell pointer, the guard's properties), the
// entrance and guard point translated by field subtractions, the outline
// filter through the two-coordinate lookup, the guard point and the
// neighbour default-constructed where they are first needed, both point
// additions as point + direction (operator+(TRmgPoint, TRmgVector): the
// direction table is a TRmgVector array), the index reused as the fan
// count and the guard offset stored field by field. Both images are exact
// (game 95.96, editor 96.99 before).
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
OD_ADDRESS(0x5fdd10, 0x591)
bool TRmgTreasureGroup::addGuard(type_object* guard)
{
    traceOutline();

    unsigned int index;
    type_object* object;
    TRmgMapPosition entrance;
    TTilePoint triggerCell;
    TRmgMapPosition position;
    TRmgPoint scanPosition;
    int direction;
    // Retail 0x535150 saves the existing object's prototype; 0x535405
    // still reads that last prototype's trigger after inserting the guard.
    TObjectType* prototype;
    TRmgMapItem* item;
    type_object_type_link* guardProperties;

    for (index = 0; index < m_objects.size(); ++index) {
        object = m_objects[index];
        prototype = object->getProperties()->m_prototype;
        entrance = object->getPosition();
        triggerCell = prototype->getTriggerLoc();
        entrance.m_x -= triggerCell.x();
        entrance.m_y -= triggerCell.y();
        if (akAdvObjectTypeTraits[prototype->getType()].m_approachFromAnyDirection)
            direction = RMG_DIRECTION_COUNT;
        else
            direction = RMG_FIRST_NORTHERN_DIRECTION;
        while (direction--) {
            position = entrance + g_rmgDirections[direction];
            item = m_map.getMapItem(position);
            if (item->isObjectEntrance() || !item->isPassable())
                continue;
            item->setObstacleFill(1);
            for (scanPosition.m_x = position.m_x - 1; scanPosition.m_x <= position.m_x + 1; ++scanPosition.m_x) {
                for (scanPosition.m_y = position.m_y - 1; scanPosition.m_y <= position.m_y + 1; ++scanPosition.m_y) {
                    item = m_map.getMapItem(scanPosition);
                    if (item->isPassable() && !item->isObjectEntrance())
                        item->setPathClearance(0);
                }
            }
        }
    }

    guardProperties = guard->getProperties();
    index = m_outline.size();
    position.m_z = 0;
    while (index--) {
        position.m_x = m_outline[index].m_x;
        position.m_y = m_outline[index].m_y;
        item = m_map.getMapItem(position.m_x, position.m_y);
        if (!item->hasObstacleFill() || !canFitObject(guardProperties, position))
            m_outline.erase(m_outline.begin() + index);
    }
    if (!m_outline.size())
        return false;

    TRmgPoint guardPosition;
    index = rand() % m_outline.size();
    guardPosition.m_x = m_outline[index].m_x;
    guardPosition.m_y = m_outline[index].m_y;
    addObject(guard, guardPosition);
    triggerCell = prototype->getTriggerLoc();
    guardPosition.m_x -= triggerCell.x();
    guardPosition.m_y -= triggerCell.y();

    TRmgPoint point;
    int guardType = guardProperties->m_prototype->getType();
    for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
        point = guardPosition + g_rmgDirections[direction];
        item = m_map.getMapItem(point);
        if (!item->isPassable())
            continue;
        if (guardType == BORDER_GUARD && item->hasObstacleFill())
            continue;
        item->setPathClearance(1);
        int fanDirection;
        if (direction & 1) {
            fanDirection = (direction + 7) & 7;
            index = 3;
        } else {
            fanDirection = direction;
            index = 1;
        }
        while (index--) {
            scanPosition = point + g_rmgDirections[fanDirection];
            if (scanPosition.m_x >= 0 && scanPosition.m_x < m_map.get_width()
                && scanPosition.m_y >= 0 && scanPosition.m_y < m_map.get_height()) {
                item = m_map.getMapItem(scanPosition);
                if (!item->hasObstacleFill() && !item->hasPathClearance() && item->isPassable())
                    item->setPathClearance(1);
            }
            fanDirection = (fanDirection + 1) & 7;
        }
    }
    m_guardPosition.m_x = guardPosition.m_x;
    m_guardPosition.m_y = guardPosition.m_y;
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
// The neighbour's type is read through getObject(0)->getProperties(), the
// chain the /Od canPlaceObject and canPlaceTreasureGroup spell at their
// entrance tests; Mac expands it here (its const vector data() call at
// +0x1b0) where it calls getObjectType out of line elsewhere.
// SoD 3.1 0x5fe885..0x5fe8ca constructs the trigger and two points,
// then subtracts the trigger's x() and y(). All three scans assign
// origin + direction to the same point and pass it to the point overload
// of getMapItem (0x5fe938, 0x5fe9af, 0x5feaba).
VA(0x005355E0, 0x1F9)
MAC_ADDRESS(0x2336d0, 0x374) // anchor-callee 0x535ab9; thiscall, ret 0x10
OD_ADDRESS(0x5fe860, 0x2e6)
bool TRmgTreasureGroup::canFitObject(type_object_type_link* properties,
    TRmgMapPosition position)
{
    TObjectType* prototype = properties->m_prototype;
    int objectType = prototype->getType();
    int direction;
    TTilePoint trigger;
    TRmgPoint origin;
    TRmgPoint nearby;
    type_object* neighbor;
    int neighborType;
    TRmgMapItem* item;

    trigger = prototype->getTriggerLoc();
    origin.m_x = position.m_x - trigger.x();
    origin.m_y = position.m_y - trigger.y();
    if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection) {
        for (direction = RMG_FIRST_NORTHERN_DIRECTION; direction < RMG_DIRECTION_COUNT; ++direction) {
            nearby = origin + g_rmgDirections[direction];
            if (m_map.getMapItem(nearby)->isObjectEntrance())
                return false;
        }
    }
    for (direction = 0; direction < RMG_FIRST_NORTHERN_DIRECTION; ++direction) {
        nearby = origin + g_rmgDirections[direction];
        item = m_map.getMapItem(nearby);
        if (!item->isObjectEntrance())
            continue;
        neighbor = item->getObject(0);
        neighborType = neighbor->getProperties()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[neighborType].m_clearedOnVisit
            || !akAdvObjectTypeTraits[neighborType].m_approachFromAnyDirection)
            return false;
    }
    if (objectType == MONSTER || objectType == BORDER_GUARD) {
        if (m_map.isPlacementBlocked(properties, position, RMG_NO_ZONE, RMG_ALLOW_OBSTACLE_ENTRANCES))
            return false;
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            nearby = origin + g_rmgDirections[direction];
            item = m_map.getMapItem(nearby);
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
    TRmgZoneBounds bounds;
    type_object_type_link* properties = object->getProperties();
    TObjectType* prototype = properties->m_prototype;
    int objectType = prototype->getType();
    TRmgVector trigger;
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
    TRmgMapPosition entrance;
    TRmgMapPosition position;
    int direction;
    int first;
    std::vector<TRmgMapPosition> candidates;
    for (index = 0; index < m_objects.size(); ++index) {
        existing = m_objects[index];
        existingPrototype = existing->getProperties()->m_prototype;
        existingType = existingPrototype->getType();
        entrance = existing->getPosition();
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
            if (!canFitObject(properties, position))
                continue;
            candidates.push_back(position);
        }
    }
    if (candidates.size() == 0)
        return false;
    index = rand() % candidates.size();
    position = candidates[index];
    addObject(object, position);
    return true;
}

// Native 0x233d18 tests each group's object trait before the caller checks
// its separate guard flag. The only retained caller is 0x24b22c.
MAC_ADDRESS(0x233d18, 0x60)
bool TRmgTreasureGroup::objectsAllowEntrances() const
{
    unsigned int index;
    int objectType;
    for (index = 0; index < m_objects.size(); ++index) {
        type_object* object = m_objects[index];
        objectType = object->getProperties()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            return false;
    }
    return true;
}

// Mac keeps this shared group insertion at 0x233d78. Its four callers
// pass one object and a two-dimensional point; map storage uses level zero.
// SoD 0x5ff190 passes the temporary position by value.
MAC_ADDRESS(0x233d78, 0xd4)
void TRmgTreasureGroup::addObject(type_object* object, TRmgPoint point)
{
    m_objects.push_back(object);
    m_map.addObject(object, TRmgMapPosition(point.m_x, point.m_y, 0));
}

VA(0x00535DF0, 0xEA)
MAC_ADDRESS(0x233e4c, 0x16c) // anchor-callee 0x5466c6/0x5355a4; thiscall, ret 0
OD_ADDRESS(0x5ff280, 0x14a)
void TRmgTreasureGroup::updateBounds()
{
    m_bounds.m_minimumX = 32000;
    m_bounds.m_minimumY = 32000;
    m_bounds.m_maximumX = -32000;
    m_bounds.m_maximumY = -32000;
    TRmgPoint point;
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    for (point.m_y = 0; point.m_y < m_map.get_height(); ++point.m_y) {
        for (point.m_x = 0; point.m_x < m_map.get_width(); ++point.m_x, ++item) {
            if (item->isPassable() && !item->isObjectEntrance() && item->hasPathClearance())
                continue;
            m_bounds.m_minimumX = min(m_bounds.m_minimumX, point.m_x);
            m_bounds.m_maximumX = max(m_bounds.m_maximumX, point.m_x + 1);
            m_bounds.m_minimumY = min(m_bounds.m_minimumY, point.m_y);
            m_bounds.m_maximumY = max(m_bounds.m_maximumY, point.m_y + 1);
        }
    }
}

// Start just above the first blocked group cell. Test the final column
// against the width even when the map has zero height. SoD 0x5ff480
// tries four turns per step, just like buildOutline at 0x5f9bf0.
VA(0x00535EE0, 0x18F)
MAC_ADDRESS(0x233fb8, 0x274) // anchor-callee 0x5468ea/0x53511b; thiscall, ret 0
OD_ADDRESS(0x5ff480, 0x231)
void TRmgTreasureGroup::traceOutline()
{
    if (m_outline.size() > 0)
        return;
    TRmgVector position(0, 0);
    TRmgMapItem* item;
    for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
        for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
            item = m_map.getMapItem(position.m_x, position.m_y);
            if (item->isObjectEntrance() || !item->isPassable() || !item->hasPathClearance())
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
    TRmgVector start = position;
    TRmgVector nearby;
    direction = RMG_DIRECTION_SOUTH;
    do {
        m_outline.push_back(position);
        for (int attempts = 0; attempts < 4; ++attempts) {
            direction = (direction + 6) & 7;
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width()
                || nearby.m_y < 0 || nearby.m_y >= m_map.get_height())
                break;
            item = m_map.getMapItem(nearby.m_x, nearby.m_y);
            if (!item->isObjectEntrance() && item->isPassable() && item->hasPathClearance())
                break;
        }
        position = position + g_rmgDirections[direction];
        direction = (direction + 4) & 7;
    } while (start != position);
}

VA(0x00536070, 0xFB)
MAC_ADDRESS(0x23422c, 0xec)
OD_ADDRESS(0x5ff920, 0x120)
t_abstract_random_generator::t_abstract_random_generator(int width, int height, int levels,
    type_progress_bar* progress, int additionalSteps, int version)
    : m_map(width, height, levels)
{
    m_progress = progress;
    m_mapVersion = version;
    if (progress)
        progress->setTotal(progress->getTotal() + additionalSteps + RMG_PROTOTYPE_LOAD_PROGRESS);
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
    s32 mappedType = akAdvObjectTypeTraits[prototype.getObjectType()].m_baseType;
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
        if ((m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && type >= CLOVER_FIELD_2)
            || (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && type >= MAX_EVENT_TYPE))
            continue;
        if (m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && (type == LITH_TWOWAY || type == LITH_ONEWAY_ENTRANCE || type == LITH_ONEWAY_EXIT)
            && m_objectsTxt.m_objectTypes[index].getExtra() >= RMG_PRE_SOD_MONOLITH_SUBTYPE_COUNT)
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
type_object_type_link::type_object_type_link(TObjectType* prototype)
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
    int i;
    int j;
    for (i = 0; i < m_objects.size(); ++i)
        delete m_objects[i];
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i)
        for (j = 0; j < m_objectPrototypes[i].size(); ++j)
            delete m_objectPrototypes[i][j];
}

namespace {

// ReadRmgTemplateZones repeatedly tests a nullable field for a nonempty,
// non-space leading character. Keep the shared predicate as an ordinary
// helper; its original name and declaration are not in the DC corpus.
MAC_ADDRESS(0x23482c, 0x40)
static bool isRmgTemplateFieldSet(const char* value)
{
    return value && value[0] && value[0] != ' ';
}

} // namespace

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

// Mac 0x234998/0x2349a4 use separate object/terrain enum-vector families,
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
// subtype, and the subtype found by a plain indexed backward search. This
// retires the reverse-iterator lookup and the sheet->dispose() spelling
// that had been fitted to the inline budget: game exact, map editor
// 99.86 -> 100, and the game's writeMapHeader 99.99 dip closes with it.

VA(0x00536560, 0x5F2)
MAC_ADDRESS(0x23486c, 0x6a0) // anchor-string rand_trn.txt; thiscall, ret 0; retail-only
OD_ADDRESS(0x600790, 0x6bf)
void t_abstract_random_generator::readObjectPlacementRules()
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
        type_obstacle_weight rule;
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
        while (terrain < kNumTerrainTypes) {
            rule.m_terrainScores[terrain] = RMG_PLACEMENT_INVALID;
            terrain = H3_ENUM_DECODE(TTerrainType, terrain + 1);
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
            sheet->getRow(rule.m_index + RMG_FIRST_DATA_ROW);
        rule.m_adjacentScores.resize(tableRows, 0);
        rule.m_blockedScores.resize(tableRows, 0);
        for (s32 column = 0; column < tableRows; ++column) {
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
        std::vector<type_obstacle_weight*> m_rulesByType[ADVENTURE_OBJECT_TRAIT_COUNT][10];
        std::vector<int> m_subtypesByType[ADVENTURE_OBJECT_TRAIT_COUNT][10];
    };
    TPlacementTables* tables = new TPlacementTables;
    std::vector<type_obstacle_weight*> (&rulesByType)[ADVENTURE_OBJECT_TRAIT_COUNT][10] =
        tables->m_rulesByType;
    std::vector<int> (&subtypesByType)[ADVENTURE_OBJECT_TRAIT_COUNT][10] =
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
         objectType = H3_ENUM_DECODE(TAdventureObjectType, objectType + 1)) {
        for (index = 0; index < m_objectPrototypes[objectType].size(); ++index) {
            properties = m_objectPrototypes[objectType][index];
            prototype = properties->m_prototype;
            properties->m_placementRule = NULL;
            for (terrain = eTerrainDirt; terrain < eTerrainRock;
                 terrain = H3_ENUM_DECODE(TTerrainType, terrain + 1)) {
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
// The name is provisional. The by-value position follows the prototype
// in the 16 argument bytes, as in scoreObjectPlacement. The lookup at
// 0x6016a8 takes the cell by value, after checking against the map at +0xc.
OD_ADDRESS(0x6015c0, 0x15a)
bool t_abstract_random_generator::canPlaceObstacle(
    const TObjectType* prototype, TRmgMapPosition position)
{
    unsigned int column = 0;
    unsigned int row = 0;
    TRmgMapPosition cell;
    TRmgMapItem* item;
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
            item = getMapItem(cell);
            if (!prototype->getTerrainMask()[item->getLandType()])
                return false;
            if (item->hasPathClearance())
                return false;
            if (!item->isPassable())
                continue;
            coversPassableTile = true;
        }
    }
    return coversPassableTile;
}

// Rank a footprint against terrain and already placed objects. The caller
// at 0x5375ff keeps only positive scores in its weighted candidate pool.
// This method temporarily marks affected objects and clears all five marks
// before returning. Names describe retail roles; there is no DC counterpart.
// The 8x6 footprint plus a one-cell border; footprint cell (column, row)
// is marks[column + 1][row + 1].
// marks[c][r] lies at P + (1 - c, 1 - r): c grows west, r north. North is
// up; a 3x2 footprint #, its position P (marks[1][1]) and the border o:
//   c: 4 3 2 1 0
//      o o o o o  r = 3
//      o # # # o  r = 2
//      o # # P o  r = 1
//      o o o o o  r = 0
// Written as the /Od SoD 3.1 game has it (0x6017e0, byte-equal at /Od /ZI
// but for getObject's by-value return, see TRmgMapItem, and the marks):
// every local declared up front in that frame order
// (the neighbour bounds as one rectangle, the neighbour cell a point), the
// marks indexed in place, the terrain test through Loki's const
// getTerrainMask and the bitset's const subscript, the object count and
// the five placement marks through accessors, and the touched test written
// out twice. Both images then exact: game 92.35, map editor 93.48 -> 100.
// That retires the earlier probes (memset versus aggregate zeroing, bound
// orders, the pointer-reduced mark loop, the bitset test budget). The /Od
// frame opens with the three marks as local constants (1, 2, 4 at -0x14..
// -0x1c).
// Mac 0x2351c8..0x235208 keeps one cell position in memory for both scans
// (level stored once, row and column rewritten per iteration) and looks it
// up through the generator's by-value getMapItem; Mac 0x2352fc returns
// -5000 straight after destroying the vector, so the footprint scan is not
// an inlined helper.
VA(0x00536BC0, 0x5F4)
MAC_ADDRESS(0x23515c, 0x7a0) // anchor-callee 0x5375ff; thiscall, ret 0x10; retail-only
VA_AT(h3maped, 0x0049e1bf, 0x50e)
OD_ADDRESS(0x6017e0, 0x8ef)
int t_abstract_random_generator::scoreObjectPlacement(
    type_object_type_link* properties, TRmgMapPosition position)
{
    const unsigned int adjacentMark = 1;
    const unsigned int overlapMark = 2;
    const unsigned int blockedMark = 4;
    TObjectType* prototype = properties->m_prototype;
    unsigned int column = 0;
    unsigned int row = 0;
    TRmgMapPosition cell;
    TRmgMapItem* item;
    std::vector<type_object*> affected;
    unsigned char terrainSeen[kNumTerrainTypes];
    TRmgPoint nearCell;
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
        if (cell.m_y < 0 || cell.m_y >= m_map.get_height())
            continue;
        for (column = 0; column < prototype->getWidth(); ++column) {
            cell.m_x = position.m_x - column;
            if (cell.m_x < 0 || cell.m_x >= m_map.get_width())
                continue;
            if (!prototype->getBCellPlaced(column, row))
                continue;
            marks[column + 1][row + 1] |= overlapMark;
            if (prototype->getBCellPassable(column, row))
                continue;
            marks[column + 1][row + 1] |= blockedMark;
            item = getMapItem(cell);
            if (!prototype->getTerrainMask()[item->getLandType()])
                return RMG_PLACEMENT_INVALID;
            if (item->hasPathClearance())
                return RMG_PLACEMENT_INVALID;
            terrainSeen[item->getLandType()] = 1;
            // Retail bug: the blocked cell's whole mark is overwritten with
            // the adjacent bit, dropping its overlap and blocked bits.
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
        if (cell.m_y < 0 || cell.m_y >= m_map.get_height())
            continue;
        for (column = 0; column < prototype->getWidth() + 2; ++column) {
            cell.m_x = position.m_x - column + 1;
            if (cell.m_x < 0 || cell.m_x >= m_map.get_width())
                continue;
            mark = marks[column][row];
            if (!mark)
                continue;
            item = getMapItem(cell);
            if (item->isPassable())
                continue;
            if (mark & overlapMark)
                priority = properties->m_overlapPriorities[column - 1][row - 1];
            for (index = 0; index < item->getObjectCount(); ++index) {
                object = item->getObject(index);
                wasTouched = object->isAdjacentToCandidate() || object->isBlockedByCandidate()
                    || object->isOverlapsCandidate();
                if (mark & overlapMark) {
                    object->getProperties()->buildOverlapPriorities();
                    objectPriority = object->getOverlapPriority(cell.m_x, cell.m_y);
                    if (objectPriority <= priority)
                        object->setCandidateCovers();
                    else
                        object->setCandidateBehind();
                    object->setOverlapsCandidate();
                }
                if (mark & adjacentMark)
                    object->setAdjacentToCandidate();
                if (mark & blockedMark)
                    object->setBlockedByCandidate();
                if (!wasTouched
                    && (object->isAdjacentToCandidate() || object->isBlockedByCandidate()
                        || object->isOverlapsCandidate()))
                    affected.push_back(object);
                if (object->isCandidateBehind() && object->isCandidateCovers())
                    break;
            }
        }
    }

    for (index = 0; index < affected.size(); ++index) {
        object = affected[index];
        if (object->isBlockedByCandidate()) {
            if (!object->getProperties()->m_placementRule) {
                score = RMG_PLACEMENT_INVALID;
            } else {
                ruleIndex = object->getProperties()->m_placementRule->m_index;
                score += rule->m_blockedScores[ruleIndex];
            }
        } else if (object->isAdjacentToCandidate()) {
            if (object->getProperties()->m_placementRule) {
                ruleIndex = object->getProperties()->m_placementRule->m_index;
                score += rule->m_adjacentScores[ruleIndex];
            }
        }
        if (object->isCandidateBehind() && object->isCandidateCovers())
            score = RMG_PLACEMENT_INVALID;
        object->clearPlacementMarks();
    }
    return score;
}

VA(0x005371C0, 0x1DA)
MAC_ADDRESS(0x2358fc, 0xb8)
OD_ADDRESS(0x602770, 0x4c)
void t_abstract_random_generator::addObject(type_object* object, TRmgMapPosition position)
{
    m_map.addObject(object, position);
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
// The clipped neighbourhood reads the map extents through get_width() and
// get_height(). Inline budget (replay): the positions and weights appends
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
// Written as the /Od SoD 3.1 game has it (0x6027d0, byte-equal at /Od):
// locals in its frame order, the version tests and score test as separate
// continues, the selection reusing totalWeight, the new object through a
// named local declared after bounds. Every if body is braced: with the /Od
// isPassable (cost 44, no longer a free site) retail's expanded bitset
// test in getBCellPassable needs root cost 1120..1140 against 1109 unbraced
// (replay); the braced body costs 1129 and both images are exact. Still
// needed with the cost words folded into the cell (unbraced: game 80.00,
// editor 97.42); buildRoadCostMap no longer needs its braces.
// FLAGGED FOR CLEANUP (accepted for 100%): the braced if bodies, a root-cost
// device without native proof (2026-12-10; docs/cleanup/levers.md).
VA(0x005373A0, 0x53D)
MAC_ADDRESS(0x2359b4, 0x76c)
OD_ADDRESS(0x6027d0, 0x634)
void t_abstract_random_generator::decorateMapCell(TRmgMapPosition position, int progressSteps)
{
    std::vector<TRmgMapPosition> pending;
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        if (m_progress) {
            m_progress->advance(progressSteps);
        }
        TRmgMapItem* item = getMapItem(position);
        if (!item->isPassable()) {
            continue;
        }
        int terrain = item->getLandType();
        std::vector<type_object_type_link*> candidates;
        std::vector<TRmgMapPosition> positions;
        std::vector<int> weights;
        int type;
        // Retail constructs a fourth vector at frame -0x84 and destroys it
        // before weights (-0x48), positions (-0x58), candidates (-0x38).
        // No element use survives. Mac 0x235b84 constructs it with
        // 0x235154, the object-type vector constructor that
        // readObjectPlacementRules (0x2348b0) uses for its objectTypes; the
        // decoration table holds object types. The name is provisional.
        std::vector<TAdventureObjectType> objectTypes;
        type_object_type_link* properties;
        TObjectType* prototype;
        TRmgMapPosition candidatePosition;
        int score;
        int totalWeight = 0;
        unsigned int index;
        unsigned int slot;
        TRmgZoneBounds bounds;
        type_object* object;
        for (index = 0;
            index < sizeof(g_rmgDecorationTypes) / sizeof(g_rmgDecorationTypes[0]); ++index) {
            type = g_rmgDecorationTypes[index];
            for (slot = 0; slot < m_objectPrototypes[type].size(); ++slot) {
                properties = m_objectPrototypes[type][slot];
                prototype = properties->m_prototype;
                if (!properties->m_placementRule) {
                    continue;
                }
                if (properties->m_placementRule->m_terrainScores[terrain] <= RMG_PLACEMENT_INVALID) {
                    continue;
                }
                if ((m_mapVersion < RMG_MAP_SHADOW_OF_DEATH && prototype->getType() >= CLOVER_FIELD_2)
                    || (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE && prototype->getType() >= MAX_EVENT_TYPE)) {
                    continue;
                }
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
                                candidatePosition.m_x - position.m_x, candidatePosition.m_y - position.m_y)) {
                            continue;
                        }
                        score = scoreObjectPlacement(properties, candidatePosition);
                        if (score <= 0) {
                            continue;
                        }
                        totalWeight += score;
                        candidates.push_back(properties);
                        positions.push_back(candidatePosition);
                        weights.push_back(score);
                    }
                }
            }
        }
        if (candidates.size() == 0) {
            continue;
        }
        totalWeight = rand() % totalWeight;
        for (index = 0; index < candidates.size(); ++index) {
            totalWeight -= weights[index];
            if (totalWeight < 0) {
                break;
            }
        }
        properties = candidates[index];
        candidatePosition = positions[index];
        prototype = properties->m_prototype;
        object = new type_object(properties);
        addObject(object, candidatePosition);
        bounds.m_minimumX = max(candidatePosition.m_x - static_cast<int>(prototype->getWidth()), 0);
        bounds.m_minimumY = max(candidatePosition.m_y - static_cast<int>(prototype->getHeight()), 0);
        bounds.m_maximumX = min(candidatePosition.m_x + 2, m_map.get_width());
        bounds.m_maximumY = min(candidatePosition.m_y + 2, m_map.get_height());
        candidatePosition.m_z = position.m_z;
        for (candidatePosition.m_y = bounds.m_minimumY;
            candidatePosition.m_y < bounds.m_maximumY; ++candidatePosition.m_y) {
            for (candidatePosition.m_x = bounds.m_minimumX;
                candidatePosition.m_x < bounds.m_maximumX; ++candidatePosition.m_x) {
                item = getMapItem(candidatePosition);
                if (!item->hasObstacleFill() || !item->isPassable()) {
                    continue;
                }
                item->setObstacleFill(0);
                pending.push_back(candidatePosition);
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
    int progressSteps;
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    int count = 0;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (!item->hasObstacleFill())
                    continue;
                ++count;
            }
        }
    }
    if (count == 0)
        return;
    progressSteps = 276300 / count;
    item = m_map.getMapItem(0, 0);
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (!item->hasObstacleFill())
                    continue;
                if (!item->isPassable()) {
                    if (m_progress)
                        m_progress->advance(progressSteps);
                    continue;
                }
                decorateMapCell(position, progressSteps);
            }
        }
    }
    item = m_map.getMapItem(0, 0);
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->hasPathClearance() || !item->isPassable())
                    continue;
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
            m_disabledHeroes[i] = 1;
        else if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE) {
            if (!akHeroTraits[i].m_availableInExpansion)
                m_disabledHeroes[i] = 1;
        } else if (!akHeroTraits[i].m_availableInOriginal)
            m_disabledHeroes[i] = 1;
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
    int connectionRow;
    TRmgTemplateZone* first;
    TRmgTemplateZone* second;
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
        // column again.
        if (!fields[RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE][0]
            || fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE][0] == ' ')
            continue;
        firstZone = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_FIRST_ZONE]);
        secondZone = atoi(fields[RMG_TEMPLATE_COLUMN_CONNECTION_SECOND_ZONE]);
        first = mapTemplate->findZone(firstZone);
        second = mapTemplate->findZone(secondZone);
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

#if defined(HOMM3_RMG_HOTFIX)
void TRmgTemplate::getPlayerSlots(b8* humanSlots, b8* allSlots) const
{
    std::fill(humanSlots, humanSlots + RMG_PLAYER_COUNT, false);
    std::fill(allSlots, allSlots + RMG_PLAYER_COUNT, false);
    for (u32 index = 0; index < m_zones.size(); ++index) {
        const TRmgTemplateZone* zone = m_zones[index];
        if (zone->m_kind == RMG_TEMPLATE_HUMAN) {
            allSlots[zone->m_playerIndex] = true;
            humanSlots[zone->m_playerIndex] = true;
        } else if (zone->m_kind == RMG_TEMPLATE_COMPUTER) {
            allSlots[zone->m_playerIndex] = true;
        }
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

// Mac counts every fixed-field loop (mines, mine densities, terrain,
// monsters, treasure) in one register, r20 (0x236db0..0x23702c), as it does
// the town countdown: one shared index, which also gives the editor retail's
// operand order in the mine-count load. Exact in both images; separate
// per-loop counters, a mine/density-only share and reversed index sums leave
// the editor at 99.98%.
VA(0x00538480, 0x687)
MAC_ADDRESS(0x236a28, 0x694)
OD_ADDRESS(0x604070, 0x6f4)
static void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, TRmgTemplate* mapTemplate,
    int firstRow, int endRow, int humanPlayers, int computerPlayers,
    int mapVersion)
{
    int row;
    int index;
    bool anyTerrain;
    TRmgTemplateZone* slot;
    for (row = firstRow; row < endRow; ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
#if defined(HOMM3_RMG_HOTFIX)
        if (values.size() <= RMG_TEMPLATE_COLUMN_ZONE_INDEX
#else
        // Retail bug: a row ending before the zone index still reads it.
        if (values.size() < RMG_TEMPLATE_COLUMN_ZONE_INDEX
#endif
            || !isRmgTemplateFieldSet(values[RMG_TEMPLATE_COLUMN_ZONE_INDEX]))
            continue;
        if (values.size() <= RMG_TEMPLATE_COLUMN_LAST_TREASURE_DENSITY)
            continue;

        slot = new TRmgTemplateZone;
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
            index = TOWN_TYPE_ROE_COUNT;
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
        // Retail bug: monster slots are offset by one (neutral first),
        // so this disallows Fortress guards, not Conflux.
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

// Retail-only rmg.txt coordinator. The normalized map volume uses 36*36
// cells per size unit; islands halve it with a minimum of one. Rows 76..84
// describe bidirectional connections after the canonical zone reader.
// Written as the /Od SoD 3.1 game has it (0x603c80, byte-equal at /Od /ZI):
// the row cursor, first and end rows and the template declared up front,
// the volume through the map's accessors, and a delete-and-continue at
// each rejection (size, then player slots), as Mac 0x2372ec also has them.
// Game 98.93 -> 100; the map editor stays exact. The sheet is released
// through ResourceManager::Dispose, as every other spreadsheet loader does.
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
    TRmgTemplate* mapTemplate;
    int mapSize = m_map.get_height() * m_map.get_width() * m_map.getNumberLevels() / 1296;
    if (m_waterContent == RMG_WATER_ISLANDS)
        mapSize = max(mapSize / 2, 1);
    while (row < sheet->GetNumberOfRows()) {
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
        mapTemplate = new TRmgTemplate;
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
//   the seer-hut loop declares its own counter. The /Od SoD 3.1 game
//   (0x604c70) also keeps the first three in one slot ([ebp-0x14]), so they
//   share one counter `i` here. /Od reuses it for the seer-hut subtype
//   and skips negative levels with continue in both creature loops.
// - The game's insert(pos, value) expansion starts one site late at a
//   root cost of 8010. Reusing the counter alone changes the retained
//   calls (96.41%), as do the two continues alone (99.77%). Both together
//   with a reference to the border tent prototypes keep the game's calls
//   and recover the editor's fourth tent store order (subtype, value,
//   type, density). Reading size() directly off the indexed vector had
//   type before value there. Handle and register choices were flat.
// Both creature loops assign the count with if/else straight into the loop
// counter: Mac branches to two separate count loads (unlike the dwelling
// loop's one-armed overwrite), and the retail loop entries (mov/dec/test)
// of both images reject a ternary-plus-copy local. m_disabledKeyTents is an
// MSL vector<bool> on Mac; VC6's std::vector<bool> is the byte vector with
// the same inline costs (compiled).
// Retail calls vector<type_treasure_def*>::insert(pos, n, value) at 0x54d120,
// the pointer-vector body recruit.cpp labels for widget; `homm3 delink`
// admits that fold once this caller matches.
// Open (SoD 0x604c70, 26.88): SoD has no slot for the named tents reference
// (frame 0x830 against 0x834) and reads m_objectPrototypes[BORDER_TENT] in
// place; that form costs this body 96.41 in the game and 88.32 in the map
// editor.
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
    for (; i--;) {
        if (akCreatureTypeTraits[i].level < 0)
            continue;
        m_objectGenerators.push_back(
            new type_black_box_creature_def(i));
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

    const std::vector<type_object_type_link*>& tents = m_objectPrototypes[BORDER_TENT];
    i = tents.size();
    m_disabledKeyTents.resize(i);
    for (; i--;) {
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

    i = RMG_DWELLING_SUBTYPE_COUNT;
    if (m_mapVersion < RMG_MAP_ARMAGEDDONS_BLADE)
        i = RMG_ROE_DWELLING_SUBTYPE_COUNT;
    for (; i--;)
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
        for (; creature--;) {
            if (akCreatureTypeTraits[creature].level < 0)
                continue;
            m_objectGenerators.push_back(
                new type_quest_creature_def(creature, i));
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
OD_ADDRESS(0x6098e0, 0x16c)
bool type_random_map_generator::canPlaceZone(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->getTemplateZone();
    TRmgMapPosition position = zone->getLevelPosition();
    int size = zone->getTemplateZone()->m_size;
    int other;
    if ((slot->m_kind == RMG_TEMPLATE_HUMAN ||
         slot->m_kind == RMG_TEMPLATE_COMPUTER) &&
        position.m_z == RMG_UNDERGROUND_LEVEL && zone->getAlignment() != eTownInferno &&
        zone->getAlignment() != eTownNecropolis && zone->getAlignment() != eTownDungeon)
        return false;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    for (other = 0; other < m_zones.size(); ++other) {
        TRmgZone* otherZone = m_zones[other];
        if (otherZone->getLevelPosition().m_z != position.m_z)
            continue;
        if (otherZone->getTemplateZone()->m_zoneIndex == zoneIndex)
            continue;
        int distance = getRmgDistance(otherZone->getLevelPosition(), position);
        if (10 * distance < 8 * (size + otherZone->getTemplateZone()->m_size))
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
// and keeps y on the stack across the second conversion. SoD passes both
// products to the setter, with a const template lookup at 0x609d60 for
// the center and the mutable one at 0x602fc0 for the zone being placed.
// Each successful probe reads the position back from the zone.
VA(0x0053AE80, 0x36A)
MAC_ADDRESS(0x23bfbc, 0x28c) // anchor-callee 0x53bab9/0x53bb23; thiscall, ret 0xc
VA_AT(h3maped, 0x004a17f5, 0x172)
void type_random_map_generator::appendZonePositions(const TRmgZone* center,
    TRmgZone* zone, std::vector<TRmgMapPosition>& candidates)
{
    int direction;
    int radius = center->getTemplateZone()->m_size + zone->getTemplateZone()->m_size;
    TRmgMapPosition position = center->getLevelPosition();
    for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; ++direction) {
        zone->setLevelPosition(position.m_x + g_rmgDirectionCosines[direction] * radius,
            position.m_y + g_rmgDirectionSines[direction] * radius, position.m_z);
        if (canPlaceZone(zone))
            candidates.push_back(zone->getLevelPosition());
    }
    if (m_map.getNumberLevels() == 1)
        return;
    zone->setLevelPosition(position.m_x, position.m_y, 1 - position.m_z);
    if (canPlaceZone(zone))
        candidates.push_back(zone->getLevelPosition());
    radius = center->getTemplateZone()->m_size;
    if (radius < zone->getTemplateZone()->m_size)
        radius = zone->getTemplateZone()->m_size;
    for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; ++direction) {
        zone->setLevelPosition(position.m_x + g_rmgDirectionCosines[direction] * radius,
            position.m_y + g_rmgDirectionSines[direction] * radius, 1 - position.m_z);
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
// SoD 3.1 at 0x609dc0 reads the template through its const getter and
// uses the mutable subscript for the generator's own zone vector. The
// out-of-range arm at 0x609e2f jumps straight to the loop increment.
MAC_ADDRESS(0x23c248, 0x9c)
int type_random_map_generator::countPlacedZoneConnections(const TRmgZone* zone)
{
    const TRmgTemplateZone* slot = zone->getTemplateZone();
    const TRmgTemplateZone* destination;
    int connection;
    int result = 0;
    for (connection = 0; connection < slot->m_connections.size(); ++connection) {
        destination = slot->m_connections[connection].m_destination;
        if (destination->m_zoneIndex >= m_zones.size())
            continue;
        if (m_zones[destination->m_zoneIndex]->canConnect(zone))
            ++result;
    }
    return result;
}

// The bounds come back top, left, bottom, right (minimum y, minimum x,
// maximum y, maximum x), the order of a QuickDraw Rect. The y-first order is
// the original's: TRmgPoint keeps x at +0 and getMapItem indexes rows by y.
VA(0x0053B1F0, 0xFE)
MAC_ADDRESS(0x23c2e4, 0x170)
OD_ADDRESS(0x609ea0, 0x12c)
void type_random_map_generator::getInitialZoneBounds(int& minimumY, int& minimumX,
    int& maximumY, int& maximumX) const
{
    int zone;
    TRmgMapPosition position;

    minimumY = 0;
    minimumX = 0;
    maximumY = 0;
    maximumX = 0;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        position = m_zones[zone]->getLevelPosition();
        int size = m_zones[zone]->getTemplateZone()->m_size;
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
// connection-vector size calls. Default construction followed by
// assignment of the bounds-pass position fixes the LEA operand order at
// +0x3e5. One function-scope index serves every pass, as Mac 0x23c454 keeps
// every loop counter in r27.
// Written as the /Od SoD 3.1 game has it (0x60a020, byte-equal at /Od):
// the locals up front in that frame order but the bounds-pass position,
// declared after the best size is reset, the second connection pass
// storing its count, the bounds pass skipping the zone with a continue and
// both sizes read through getTemplateZone(). Map editor 98.74 -> 100 (the
// `begin + offset` residue is gone); the game stays exact.
VA(0x0053B2F0, 0x678)
MAC_ADDRESS(0x23c454, 0x62c) // anchor-callee 0x53bb38; thiscall, ret 0xc
OD_ADDRESS(0x60a020, 0x552)
void type_random_map_generator::filterZonePositions(
    TRmgZone* zone, std::vector<TRmgMapPosition>& candidates, int mapSize)
{
    int i;
    int bestConnections = 0;
    int connections;
    unsigned char occupiedLevels[2];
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

    if (m_map.getNumberLevels() > 1) {
        occupiedLevels[0] = 0;
        occupiedLevels[1] = 0;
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
        connections = countPlacedZoneConnections(zone);
        if (connections > bestConnections)
            bestConnections = connections;
    }
    for (i = candidates.size() - 1; i >= 0; --i) {
        zone->setLevelPosition(candidates[i]);
        connections = countPlacedZoneConnections(zone);
        if (connections < bestConnections)
            candidates.erase(candidates.begin() + i);
    }

    bestSize = 32000;
    TRmgMapPosition position;
    minimumY = 0;
    minimumX = 0;
    maximumY = 0;
    maximumX = 0;
    for (i = 0; i < m_zones.size(); ++i) {
        if (m_zones[i] == zone)
            continue;
        position = m_zones[i]->getLevelPosition();
        size = m_zones[i]->getTemplateZone()->m_size;
        minimumY = min(minimumY, position.m_y - size);
        minimumX = min(minimumX, position.m_x - size);
        maximumY = max(maximumY, position.m_y + size + 1);
        maximumX = max(maximumX, position.m_x + size + 1);
    }
    size = zone->getTemplateZone()->m_size;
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

// Complete-only zone-position selector. The first zone starts at the
// origin on either eligible level; later zones sample template neighbors,
// falling back to all placed zones before applying the shared filter.
// Retail retains the candidate append/filter calls and chooses an unsigned
// vector index with rand() % size(). Role-derived name, no DC counterpart.
// Written as the /Od SoD 3.1 game has it (0x60a710): one index for both
// loops and the random pick, the coordinate setter setLevelPosition(x, y,
// level) for the seeds (0x609d80), the slot through getTemplateZone(), and a
// continue for a destination not yet placed. Exact in the game.

VA(0x0053B970, 0x232)
MAC_ADDRESS(0x23ca80, 0x20c) // anchor-callee 0x53bde2/0x53be39; thiscall, ret 8
OD_ADDRESS(0x60a710, 0x20e)
void type_random_map_generator::positionZone(TRmgZone* zone, int mapSize)
{
    int index;
    std::vector<TRmgMapPosition> candidates;
    TRmgTemplateZone* slot;
    TRmgTemplateZone* destination;
    if (m_zones.size() == 0) {
        zone->setLevelPosition(0, 0, RMG_SURFACE_LEVEL);
        candidates.push_back(zone->getLevelPosition());
        if (m_map.getNumberLevels() > 1) {
            zone->setLevelPosition(0, 0, RMG_UNDERGROUND_LEVEL);
            if (canPlaceZone(zone))
                candidates.push_back(zone->getLevelPosition());
        }
    } else {
        slot = zone->getTemplateZone();
        for (index = 0; index < slot->m_connections.size(); ++index) {
            destination = slot->m_connections[index].m_destination;
            if (destination->m_zoneIndex >= m_zones.size())
                continue;
            appendZonePositions(m_zones[destination->m_zoneIndex], zone, candidates);
        }
        if (candidates.size() == 0) {
            for (index = 0; index < m_zones.size(); ++index)
                appendZonePositions(m_zones[index], zone, candidates);
        }
        filterZonePositions(zone, candidates, mapSize);
    }
#if defined(HOMM3_RMG_HOTFIX)
    if (candidates.size() == 0)
        throw TRmgZonePlacementFailure();
#endif
    index = rand() % candidates.size();
    zone->setLevelPosition(candidates[index]);
}

VA(0x0053BBB0, 0xFD)
MAC_ADDRESS(0x23cc8c, 0xf8)
VA_AT(h3maped, 0x004a2105, 0x87)
void type_random_map_generator::calculateZoneBounds()
{
    TRmgMapPosition position;
    TRmgMapItem* item = m_map.getMapItem(0, 0, 0);
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->getZone() >= 0)
                    m_zones[item->getZone()]->extendBounds(position);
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
void type_random_map_generator::initializeZones(const TRmgTemplate* mapTemplate)
{
    m_zones.clear();
    int slotIndex;
    int minimumSize = 32000;
    int mapSize;
    for (slotIndex = 0; slotIndex < mapTemplate->m_zones.size(); ++slotIndex) {
        const TRmgTemplateZone* slot = mapTemplate->m_zones[slotIndex];
        minimumSize = min(minimumSize, slot->m_size);
    }
    mapSize = minimumSize * m_map.get_width();
    mapSize = min(mapSize, minimumSize * m_map.get_height());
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
            && slot->m_playerIndex >= 0) {
            int player = m_playerIndexMap[slot->m_playerIndex + 1];
            if (player >= 0 && m_townChoices[player] != eTownNeutral)
                zone->setAlignment(m_townChoices[player]);
        }
        positionZone(zone, mapSize);
        m_zones.push_back(zone);
#if defined(HOMM3_RMG_HOTFIX)
        pendingZone.release();
#endif
    }
    int pass;
    for (pass = 1; pass < 3; ++pass) {
        for (slotIndex = 0; slotIndex < mapTemplate->m_zones.size(); ++slotIndex)
            positionZone(m_zones[slotIndex], mapSize);
    }
    int minimumY, minimumX, maximumY, maximumX;
    int span;
    int size;
    TRmgMapPosition position;
    getInitialZoneBounds(minimumY, minimumX, maximumY, maximumX);
    span = max(maximumX - minimumX, maximumY - minimumY);
    size = max(m_map.get_width(), m_map.get_height());
    minimumY = (minimumY + maximumY - span) / 2;
    minimumX = (minimumX + maximumX - span) / 2;
    for (slotIndex = 0; slotIndex < m_zones.size(); ++slotIndex) {
        position = m_zones[slotIndex]->getLevelPosition();
        position.m_x = (position.m_x - minimumX) * size / span;
        position.m_y = (position.m_y - minimumY) * size / span;
        m_zones[slotIndex]->setLevelPosition(position);
        m_zones[slotIndex]->setScaledSize(
            m_zones[slotIndex]->getTemplateZone()->m_size * size / span);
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
    TRmgPoint midpoint;
    TRmgVector perpendicular;
    int length;
    int displacement;
    TRmgMapItem* item;
    bool markBoundary = level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_ISLANDS;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            TRmgMapPosition position(from.m_x, from.m_y, level);
            position.m_x = max(position.m_x, 0);
            position.m_x = min(position.m_x, m_map.get_width() - 1);
            position.m_y = max(position.m_y, 0);
            position.m_y = min(position.m_y, m_map.get_height() - 1);
            item = getMapItem(position);
            item->setZone(zoneIndex);
            if (markBoundary)
                item->setPaintZoneTerrain(true);
            from = to;
            continue;
        }
        perpendicular = getRmgPerpendicular(to - from);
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

// The map editor calls abs at all three uses of the vertical distance; the
// game's intrinsic folds them. Both bodies are exact.
// Mac 0x23dafc..0x23db30 copies both endpoints into the point difference,
// each step setup stores its own diagonal X (0x23db60, 0x23dbc4), the loop
// test is the materialized operator!= (0x23dcb8..0x23dce4) and each step
// passes a copied vector to operator+= (0x23dc50..0x23dc7c); all
// Windows-flat.
VA(0x0053C220, 0x16A)
MAC_ADDRESS(0x23da90, 0x2a4)
OD_ADDRESS(0x60b660, 0x1e9)
void type_random_map_generator::drawStraightZoneBoundary(
    TRmgPoint from, TRmgPoint to, int zoneIndex, int level)
{
    if (from.m_x > to.m_x)
        std::swap(from, to);
    TRmgVector delta = to - from;
    TRmgVector straight;
    TRmgVector diagonal;
    int error;
    int minor;
    int major;
    TRmgMapItem* item;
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
        item = getMapItem(from.m_x, from.m_y, level);
        item->setZone(zoneIndex);
        if (markBoundary)
            item->setPaintZoneTerrain(true);
        error += minor;
        if (error < major)
            from += straight;
        else {
            error -= major;
            from += diagonal;
        }
    }
    getMapItem(from.m_x, from.m_y, level)->setZone(zoneIndex);
}

// All seven SoD calls go straight to 0x60c270 within this file, bypassing
// the incremental link table (first call at 0x60ba71).
static TRmgPoint clipRmgBoundaryPoint(
    TRmgPoint point, TRmgPoint toward, const TRmgZoneBounds& bounds);

// The zone coordinator at 0x53e050 calls this with its generator receiver
// and a vertex returned by the Voronoi lookup at 0x5fd6b0. The body clips
// each edge, marks the owning zone's map cells, and records the polygon at
// zone+0x3f4. All names are provisional; Dreamcast has no RMG compiland.
// The found flag folds away, but its do/while plus post-search fallback
// recovers retail's backward jne, rectangle fall-through, and later success
// block; returning from inside the search sinks the rectangle to the end.
// SoD 0x60b970 calls addBoundaryPoint (0x60c180) seven times, passing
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
// SoD 0x60bd3a calls min(roughness, neighbour->getScaledSize()) directly.
// That form matches all 1,645 SoD bytes but leaves an extra _Ufill call
// and changes _Construct and _Destroy in Complete. Naming the two inputs
// preserves the vector expansions at 0x53c390.
// Follow the map border clockwise, one corner at a time.
// North is up:  upperLeft -> upperRight
//                   ^             v
//               lowerLeft <- lowerRight
// Open (SoD 0x60b970, 79.24): SoD has no ownRoughness/neighbourRoughness
// locals and clamps with roughness = min(roughness,
// neighbour->getScaledSize()); that form costs this body 97.10 in the game.
VA(0x0053C390, 0x730)
MAC_ADDRESS(0x23dd34, 0x614) // caller 0x53e5f4/0x53e602, ret 8; retail-only
void type_random_map_generator::traceZoneBoundary(
    TRmgHalfEdge* first, bool irregular)
{
    TRmgHalfEdge* vertex = first;
    TRmgZone* zone = vertex->getZone();
    const TRmgTemplateZone* templateZone = zone->getTemplateZone();
    int zoneIndex = templateZone->m_zoneIndex;
    TRmgMapPosition zonePosition = zone->getLevelPosition();
    int level = zonePosition.m_z;
    TRmgZoneBounds bounds;
    bounds.m_minimumY = 0;
    bounds.m_minimumX = 0;
    bounds.m_maximumY = m_map.get_height();
    bounds.m_maximumX = m_map.get_width();
    TRmgHalfEdge* next;
    TRmgPoint originalFrom;
    TRmgPoint originalTo;
    TRmgPoint from;
    TRmgPoint to;

    bool found = false;
    do {
        next = vertex->getNext();
        originalFrom = vertex->getPosition();
        originalTo = next->getPosition();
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
        drawStraightZoneBoundary(from, to, zoneIndex, level);
        drawStraightZoneBoundary(to, upperLeft, zoneIndex, level);
        drawStraightZoneBoundary(upperLeft, lowerLeft, zoneIndex, level);
        drawStraightZoneBoundary(lowerLeft, from, zoneIndex, level);
        zone->addBoundaryPoint(from);
        zone->addBoundaryPoint(to);
        zone->addBoundaryPoint(upperLeft);
        zone->addBoundaryPoint(lowerLeft);
        return;
    }

    TRmgZone* neighbour = NULL;
    first = vertex;
    do {
        next = vertex->getNext();
        neighbour = next->getTwin()->getZone();
        originalFrom = vertex->getPosition();
        originalTo = next->getPosition();
        from = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
        to = clipRmgBoundaryPoint(originalTo, originalFrom, bounds);
        zone->addBoundaryPoint(from);

        if (!neighbour || neighbour->getTemplateZone()->m_zoneIndex > zoneIndex) {
            int roughness = zone->getScaledSize();
            if (neighbour) {
                int ownRoughness = roughness;
                int neighbourRoughness = neighbour->getScaledSize();
                roughness = min(ownRoughness, neighbourRoughness);
            }
            if (irregular)
                drawIrregularZoneBoundary(from, to, zoneIndex, level, roughness);
            else
                drawStraightZoneBoundary(from, to, zoneIndex, level);
        }

        vertex = next;
        if (to != originalTo) {
            from = to;
            found = false;
            do {
                next = vertex->getNext();
                originalFrom = vertex->getPosition();
                originalTo = next->getPosition();
                to = clipRmgBoundaryPoint(originalFrom, originalTo, bounds);
                if (to.m_x >= bounds.m_minimumX && to.m_x < bounds.m_maximumX
                    && to.m_y >= bounds.m_minimumY && to.m_y < bounds.m_maximumY)
                    found = true;
                else
                    vertex = next;
            } while (!found);
            TRmgPoint corner;
            while (from.m_x != to.m_x && from.m_y != to.m_y) {
                if (from.m_x == bounds.m_minimumX && from.m_y != bounds.m_minimumY)
                    corner = TRmgPoint(bounds.m_minimumX, bounds.m_minimumY);
                else if (from.m_y == bounds.m_minimumY && from.m_x != bounds.m_maximumX - 1)
                    corner = TRmgPoint(bounds.m_maximumX - 1, bounds.m_minimumY);
                else if (from.m_x == bounds.m_maximumX - 1 && from.m_y != bounds.m_maximumY - 1)
                    corner = TRmgPoint(bounds.m_maximumX - 1, bounds.m_maximumY - 1);
                else
                    corner = TRmgPoint(bounds.m_minimumX, bounds.m_maximumY - 1);
                drawStraightZoneBoundary(from, corner, zoneIndex, level);
                zone->addBoundaryPoint(from);
                from = corner;
            }
            drawStraightZoneBoundary(from, to, zoneIndex, level);
            zone->addBoundaryPoint(from);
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
OD_ADDRESS(0x60c270, 0x3a2)
static TRmgPoint clipRmgBoundaryPoint(
    TRmgPoint point, TRmgPoint toward, const TRmgZoneBounds& bounds)
{
    if (point.m_x >= bounds.m_minimumX && point.m_x < bounds.m_maximumX
        && point.m_y >= bounds.m_minimumY && point.m_y < bounds.m_maximumY)
        return point;

    TRmgVector delta = toward - point;
    TRmgPoint clipped = point;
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

VA(0x0053CD30, 0x212)
MAC_ADDRESS(0x23e348, 0x3f0) // anchor-callee 0x53d34e; thiscall, ret 0x1c
void type_random_map_generator::drawIslandBoundary(TRmgPoint from, TRmgPoint to,
    int zoneIndex, int level, int roughness)
{
    std::vector<TRmgPoint> pending;
    TRmgPoint midpoint;
    TRmgVector perpendicular;
    int length;
    int displacement;
    TRmgMapItem* item;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            TRmgMapPosition position(from.m_x, from.m_y, level);
            position.m_x = max(position.m_x, 0);
            position.m_x = min(position.m_x, m_map.get_width() - 1);
            position.m_y = max(position.m_y, 0);
            position.m_y = min(position.m_y, m_map.get_height() - 1);
            item = m_map.getMapItem(position);
            if (item->getZone() == zoneIndex)
                item->setPaintZoneTerrain(true);
            from = to;
            continue;
        }
        perpendicular = getRmgPerpendicular(to - from);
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

// Mac 0x23e7ec..0x23e844 copies the offset and position as by-value
// operands of the shared position translation, then 0x23e878 passes a copy
// of the result to getMapItem. Written as the /Od SoD 3.1 game has it
// (0x60ca80): locals up front in that frame order, the bounds through the
// map's accessors, the cell through getZone() and the paint flag's setter,
// two continue tests. Exact in both images.
VA(0x0053CF50, 0x177)
MAC_ADDRESS(0x23e738, 0x1f0)
VA_AT(h3maped, 0x004a2ec3, 0x137)
OD_ADDRESS(0x60ca80, 0x1cf)
void type_random_map_generator::fillIslandInterior(TRmgZone* zone)
{
    std::vector<TRmgMapPosition> pending;
    TRmgMapPosition position;
    TRmgMapPosition next;
    TRmgMapItem* item;
    int direction;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    position = zone->getLevelPosition();
    pending.push_back(position);
    while (pending.size() > 0) {
        position = pending.back();
        pending.pop_back();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            next = position + g_rmgDirections[direction];
            if (next.m_x < 0 || next.m_x >= m_map.get_width()
                || next.m_y < 0 || next.m_y >= m_map.get_height())
                continue;
            item = m_map.getMapItem(next);
            if (item->shouldPaintZoneTerrain())
                continue;
            if (item->getZone() != zoneIndex)
                continue;
            item->setPaintZoneTerrain(true);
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
    TRmgZoneBounds bounds = zone->getBounds();
    TRmgTemplateZone* slot = zone->getTemplateZone();
    int zoneIndex = slot->m_zoneIndex;
    TRmgMapPosition total;
    TRmgMapPosition cell;
    int count = 0;
    TRmgMapItem* item;
    total.m_z = zone->getLevelPosition().m_z;
    cell.m_z = total.m_z;
    total.m_x = 0;
    total.m_y = 0;
    for (cell.m_y = bounds.m_minimumY; cell.m_y < bounds.m_maximumY; ++cell.m_y) {
        for (cell.m_x = bounds.m_minimumX; cell.m_x < bounds.m_maximumX; ++cell.m_x) {
            item = m_map.getMapItem(cell);
            if (item->getZone() != zoneIndex)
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
    zone->setLevelPosition(total);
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
// 75.89-79.94, editor 93.01-98.54).
// SoD calls getBoundaryPoint at 0x60cf19 and 0x60cff7 and adds both
// displacements with the free operator+= at 0x60cfc4 and 0x60d092.
// The point, previous point, level and displacement span the loop.
VA(0x0053D1C0, 0x1B9)
MAC_ADDRESS(0x23eaac, 0x2b0) // anchor-callee 0x53e70f; thiscall, ret 4
VA_AT(h3maped, 0x004a30c2, 0x182)
OD_ADDRESS(0x60cec0, 0x228)
void type_random_map_generator::insetIslandZone(TRmgZone* zone)
{
    const TRmgTemplateZone* templateZone = zone->getTemplateZone();
    int zoneIndex = templateZone->m_zoneIndex;
    TRmgMapPosition center = zone->getLevelPosition();
    int level = center.m_z;
    int roughness;
    int count = zone->getBoundaryCount();
    TRmgPoint point = zone->getBoundaryPoint(0);
    TRmgPoint previous;
    TRmgVector delta;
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
        point = zone->getBoundaryPoint(count);
        delta.m_x = center.m_x - point.m_x;
        delta.m_y = center.m_y - point.m_y;
        length = delta.length();
        if (length > 0) {
            displacement = max(4, length / 4);
            displacement = min(displacement, length / 2);
            delta = delta * displacement / length;
            point += delta;
        }
        roughness = zone->getScaledSize() / 2;
        drawIslandBoundary(point, previous, zoneIndex, level, roughness);
    }
    fillIslandInterior(zone);
}

// The zone coordinator passes its zone and a closed Voronoi edge ring.
// Retail starts at the zone center, or clips it toward the interior ring
// site with the largest edge clearance. A vector of three-coordinate seeds
// then drives a scanline fill of cells whose signed zone byte is -1.
// Mac 0x23ef84..0x23efb8 copies back() and decrements the vector size with
// no erase call, the inline MSL pop_back; keep that call. Map extents come
// from type_random_map's inline get_width()/get_height() accessors. Under /Ob2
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
// The /Od SoD 3.1 game (0x60d200) reaches the cells above and below by
// subscript: the row above negates the width before scaling it (neg, add).
VA(0x0053D380, 0x551)
MAC_ADDRESS(0x23ed74, 0x4a4) // anchor-caller 0x53e050; Complete-only, thiscall ret 8
VA_AT(h3maped, 0x004a325d, 0x2f7)
void type_random_map_generator::fillZoneArea(TRmgZone* zone, TRmgHalfEdge* first)
{
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    TRmgMapPosition position;
    TRmgMapPosition upper;
    bool upperSpan;
    TRmgMapPosition lower;
    bool lowerSpan;
    std::vector<TRmgMapPosition> pending;
    TRmgMapItem* item;
    position = zone->getLevelPosition();
    if (position.m_x < 0 || position.m_x >= m_map.get_width()
        || position.m_y < 0 || position.m_y >= m_map.get_height()) {
        TRmgPoint point;
        TRmgPoint best;
        int clearance;
        int bestClearance = 0;
        TRmgHalfEdge* edge = first;
        best.m_x = RMG_NO_POSITION;
        do {
            edge = edge->getNext();
            point = edge->getOppositeSitePosition();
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
        item = getMapItem(position);
        while (position.m_x > 0 && (item - 1)->getZone() == RMG_NO_ZONE) {
            --item;
            --position.m_x;
        }
        while (position.m_x < m_map.get_width() && item->getZone() == RMG_NO_ZONE) {
            item->setZone(zoneIndex);
            if (m_waterContent != RMG_WATER_ISLANDS || position.m_z == RMG_UNDERGROUND_LEVEL)
                item->setPaintZoneTerrain(true);
            if (position.m_y > 0) {
                if (item[-m_map.get_width()].getZone() == RMG_NO_ZONE) {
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
                if (item[m_map.get_width()].getZone() == RMG_NO_ZONE) {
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
    TRmgZone* current;
    TRmgTemplateZone* slot;
    TRmgZone* next;
    TRmgTemplateZone* destination;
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
            slot = current->getTemplateZone();
            costs.pop_back();
            distance = current->getZoneDistance(column) + 1;
            for (connection = 0; connection < slot->m_connections.size(); ++connection) {
                destination = slot->m_connections[connection].m_destination;
                next = m_zones[destination->m_zoneIndex];
                if (next->getZoneDistance(column) <= distance)
                    continue;
                next->setZoneDistance(column, distance);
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
// _Construct<type_zone_connection> body; push_back calls instead inline two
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
OD_ADDRESS(0x60db40, 0x4e6)
void type_random_map_generator::joinExtraZones(int originalZones, TRmgVoronoi* diagram)
{
    int index;
    int other;
    int column;
    TRmgZone* zone;
    TRmgZone* destination;
    TRmgHalfEdge* edge;
    TRmgHalfEdge* first;
    TRmgZoneBounds bounds;
    TRmgPoint vertex;
    TRmgPoint previousVertex;
    TRmgPoint clipped;
    bool found;
    bounds.m_minimumX = 0;
    bounds.m_minimumY = 0;
    bounds.m_maximumY = m_map.get_height();
    bounds.m_maximumX = m_map.get_width();
    for (index = originalZones; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        first = diagram->locate(zone->getLevelPosition());
        for (other = index + 1; other < m_zones.size(); ++other) {
            type_zone_connection connection;
            destination = m_zones[other];
            if (destination->getLevelPosition().m_z != zone->getLevelPosition().m_z)
                continue;
            edge = first;
            found = false;
            do {
                edge = edge->getNext();
                if (edge->getTwin()->getZone() == destination) {
                    found = true;
                    break;
                }
            } while (edge != first);
            if (!found)
                continue;
            vertex = edge->getPosition();
            previousVertex = edge->getPrevious()->getPosition();
            clipped = clipRmgBoundaryPoint(vertex, previousVertex, bounds);
            if (clipped.m_x < 0 || clipped.m_x >= bounds.m_maximumX
                || clipped.m_y < 0 || clipped.m_y >= bounds.m_maximumY)
                continue;
            connection.m_destination = destination->getTemplateZone();
            connection.m_connected = true;
            connection.m_value = 0;
            connection.m_placeBorderObjects = 0;
            connection.m_unguarded = true;
            zone->getTemplateZone()->m_connections.push_back(connection);
            connection.m_destination = zone->getTemplateZone();
            destination->getTemplateZone()->m_connections.push_back(connection);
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
            do {
                edge = edge->getNext();
                if (edge->getTwin()->getZone() == destination) {
                    found = true;
                    break;
                }
            } while (edge != first);
            if (!found)
                continue;
            for (column = 0; column < originalZones; ++column) {
                if (column == other)
                    continue;
                if (destination->getZoneDistance(column) > zone->getZoneDistance(column) + 1)
                    break;
            }
            if (column < originalZones)
                continue;
            type_zone_connection connection;
            connection.m_destination = destination->getTemplateZone();
            connection.m_connected = false;
            connection.m_value = 0;
            connection.m_placeBorderObjects = 0;
            connection.m_unguarded = true;
            zone->getTemplateZone()->m_connections.push_back(connection);
            connection.m_destination = zone->getTemplateZone();
            destination->getTemplateZone()->m_connections.push_back(connection);
            propagateZoneDistances(destination);
        }
    }
}

VA_COMPGEN(0x0054DE90, 0x14, STD_CONSTRUCT, type_zone_connection)

// The map-generation driver calls this once per level with its selected
// template. Sites for existing zones seed a subdivision; radial sites add
// water zones on the surface and unowned boundaries underground. Cleanup
// proves one subdivision lifetime and a nested temporary slot/zone pair.
// SoD 0x60e180 reuses one zone pointer and index across all four loops.
// The radial tests repeat the direction products and the width and height
// queries. The water assignment at 0x60e765 calls setTerrain (0x60ec00).
// Mac 0x23f990..0x23f9b8, 0x23ff80..0x23ffa4 and 0x24003c..0x240060 pass a
// fresh getLevelPosition() copy directly to addSite or locate.
VA(0x0053E050, 0x64D)
MAC_ADDRESS(0x23f924, 0x798) // anchor-callee 0x549af9; thiscall, ret 8
VA_AT(h3maped, 0x004a3a03, 0x524)
OD_ADDRESS(0x60e180, 0x85f)
void type_random_map_generator::buildZoneBoundaries(
    TRmgTemplate* mapTemplate, int level)
{
    int zone;
    TRmgZone* current;
    TRmgVoronoi diagram;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->getLevelPosition().m_z != level)
            continue;
        diagram.addSite(current->getLevelPosition(), current);
    }
    int originalZones = m_zones.size();
    if (level == RMG_UNDERGROUND_LEVEL || m_waterContent != RMG_WATER_NONE) {
        int direction;
        int radius;
        TRmgTemplateZone testSlot;
        TRmgTemplateZone* slot;
        TRmgMapPosition position;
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
            current = m_zones[zone];
            if (current->getLevelPosition().m_z != level)
                continue;
            radius = current->getScaledSize();
            testSlot.m_size = radius;
            position = current->getLevelPosition();
            for (direction = 0; direction < RMG_RADIAL_DIRECTION_COUNT; direction += 4) {
                position.m_x = static_cast<int>(current->getLevelPosition().m_x
                    + g_rmgDirectionCosines[direction] * radius * 2);
                position.m_y = static_cast<int>(current->getLevelPosition().m_y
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
                testZone.setLevelPosition(position);
                if (canPlaceZone(&testZone)) {
                    if (position.m_z == RMG_SURFACE_LEVEL) {
                        // Retail leaves m_allowedTowns untouched before the
                        // zone-constructor call at 0x53e45c reads them.
                        // Recycled heap contents therefore affect RNG consumption;
                        // the execution oracle supplies allocation contents explicitly.
                        slot = new TRmgTemplateZone;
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
                        addedZone->setTerrain(eTerrainWater);
                        addedZone->setLevelPosition(position);
                        mapTemplate->m_zones.push_back(slot);
                        m_zones.push_back(addedZone);
                    }
                    diagram.addSite(position, addedZone);
                }
            }
        }
    }
    diagram.buildVertices();
    TRmgHalfEdge* first;
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->getLevelPosition().m_z != level)
            continue;
        first = diagram.locate(current->getLevelPosition());
        traceZoneBoundary(first,
            zone < originalZones && (m_waterContent != RMG_WATER_ISLANDS || level == RMG_UNDERGROUND_LEVEL));
    }
    for (zone = 0; zone < m_zones.size(); ++zone) {
        current = m_zones[zone];
        if (current->getLevelPosition().m_z != level)
            continue;
        first = diagram.locate(current->getLevelPosition());
        fillZoneArea(current, first);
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
OD_ADDRESS(0x60ec30, 0x3b2)
void type_random_map_generator::paintZoneTerrain()
{
    TRmgMapPosition position;
    TRmgZone* zone;
    int zoneIndex;
    TRmgZoneBounds bounds;
    calculateZoneBounds();
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        recenterZone(zone);
        // Dead in retail (redundant; SoD 3.1 /Od 0x60ecbb, unconfirmed in Complete):
        // The game checks for islands twice before shrinking the surface zone.
        if (m_waterContent == RMG_WATER_ISLANDS) {
            if (m_waterContent == RMG_WATER_ISLANDS && zone->getLevelPosition().m_z == RMG_SURFACE_LEVEL)
                insetIslandZone(zone);
        }
    }
    if (m_map.getNumberLevels() > 1) {
        type_random_map levelMap(m_map.getMapItem(0, 0, RMG_UNDERGROUND_LEVEL),
            m_map.get_width(), m_map.get_height());
        TTerrainPlacementOp brush(&levelMap, eTerrainRock, RMG_BRUSH_STRENGTH);
        brush(0, 0, m_map.get_width(), m_map.get_height());
        if (m_progress)
            m_progress->advance(12500);
    }
    {
        TTerrainPlacementOp brush(&m_map, eTerrainWater, RMG_BRUSH_STRENGTH);
        brush(0, 0, m_map.get_width(), m_map.get_height());
    }
    int progressSteps = 15800 / m_zones.size();
    TRmgMapItem* item;
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        bounds = zone->getBounds();
        position.m_z = zone->getLevelPosition().m_z;
        if (zone->getTerrain() == eTerrainWater)
            continue;
        type_random_map levelMap(getMapItem(0, 0, position.m_z),
            m_map.get_width(), m_map.get_height());
        TTerrainPlacementOp brush(&levelMap, zone->getTerrain(), RMG_BRUSH_STRENGTH);
        for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
            for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                item = m_map.getMapItem(position);
                if (item->getZone() == zoneIndex && item->shouldPaintZoneTerrain())
                    brush(position.m_x, position.m_y, 1, 1);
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
// Written as the /Od SoD 3.1 game has it (0x60f0d0): the midpoint is a
// default-constructed map TRmgPoint, so its x is the noise column (bounds Y)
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
    TRmgPoint middle;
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

// Retained by the subdivision helper's ordinary vector insertion paths.
// The nine-dword copy stride identifies the specialization independently of
// all other 36-byte structures. No source-only emission anchor is required.
VA_COMPGEN(0x0054C670, 0x21, VECTOR_SIZE, TRmgNoiseRegion)

VA_COMPGEN(0x0054D5C0, 0x2E4, VECTOR_INSERT_COUNT, TRmgNoiseRegion)

VA_COMPGEN(0x0054D960, 0x3B, VECTOR_UCOPY, TRmgNoiseRegion)

VA_COMPGEN(0x0054D9A0, 0x31, VECTOR_UFILL, TRmgNoiseRegion)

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
    TRmgMapItem* item;
    // Mac 0x240cf0..0x240cfc destroys the painter and its level map
    // before the following pass changes obstacle flags.
    {
        int terrain = rand() % 6;
        type_random_map map(m_map.getMapItem(0, 0, level),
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
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            item = m_map.getMapItem(point);
            if (item->getLandType() != eTerrainWater)
                item->setObstacleFill(1);
        }
    }
    delete[] mask;
    if (m_progress)
        m_progress->advance(1000);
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
// Written as the /Od SoD 3.1 game has it (0x60f910, byte-equal at /Od):
// locals at function scope in its frame order, one cell pointer for the
// seed, the popped cell and the neighbours, the path cost through
// getZonePathCost() and the zone through getZone(), the neighbour bounds
// as field reads. Both images are exact.
// Budget (replay, lanes MR3 and GA): retail expands insertRmgWorkItem's
// position insert (64) only when that helper's nested budget
// (B - insertRmgWorkItem) / 3 reaches 106, B being what the charged sites
// before it leave of 1000: two vector constructors, 3 x getMapItem(position),
// 2 x setZonePath, size(), operator+ and the /Od TRmgMapPosition(x, y, z)
// it expands (58). With the cost words as nested records setZonePath cost
// 64 and B fell 8 short (94.24); as bitfields of the cell it costs 60.
VA(0x0053F1A0, 0x2C6)
MAC_ADDRESS(0x240ee4, 0x358)
OD_ADDRESS(0x60f910, 0x275)
void type_random_map_generator::floodWaterZoneDistances(TRmgMapPosition position, int zoneIndex)
{
    std::vector<TRmgMapPosition> positions;
    std::vector<int> costs;
    unsigned int currentCost;
    unsigned int nextCost;
    TRmgMapItem* item;
    TRmgMapPosition next;
    int direction;
    positions.push_back(position);
    costs.push_back(0);
    item = m_map.getMapItem(position);
    item->setZonePath(0, 0, 0);
    while (positions.size() > 0) {
        position = positions.back();
        costs.pop_back();
        positions.pop_back();
        item = m_map.getMapItem(position);
        currentCost = item->getZonePathCost();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            next = position + g_rmgDirections[direction];
            if (next.m_x < 0 || next.m_x >= m_map.get_width()
                || next.m_y < 0 || next.m_y >= m_map.get_height())
                continue;
            item = m_map.getMapItem(next);
            if (item->getZone() != zoneIndex)
                continue;
            if (direction & 1)
                nextCost = currentCost + 3;
            else
                nextCost = currentCost + 2;
            if (nextCost >= item->getZonePathCost())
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
    if (zone->getTerrain() != eTerrainWater)
        return;
    TRmgZoneBounds bounds = zone->getBounds();
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    TRmgMapItem* item;
    TRmgMapPosition position;
    position.m_z = zone->getLevelPosition().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.getMapItem(position);
            item->setZonePath(RMG_UNREACHED_COST, 0, 0);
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
            item = m_map.getMapItem(position);
            if (item->getZone() == zoneIndex)
                continue;
            floodWaterZoneDistances(position, zoneIndex);
        }
    }
    bounds.m_minimumX = max(bounds.m_minimumX, 3);
    bounds.m_minimumY = max(bounds.m_minimumY, 3);
    bounds.m_maximumX = min(bounds.m_maximumX, m_map.get_width() - 4);
    bounds.m_maximumY = min(bounds.m_maximumY, m_map.get_height() - 4);
    while (true) {
        std::vector<TRmgMapPosition> candidates;
        for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
            for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                item = m_map.getMapItem(position);
                if (item->getZonePathCost() < RMG_ISLAND_CLEARANCE)
                    continue;
                candidates.push_back(position);
            }
        }
        if (candidates.size() == 0)
            break;
        position = candidates[rand() % candidates.size()];
        item = m_map.getMapItem(position);
        radius = item->getZonePathCost() / 3 - 5;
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
    TRmgMapPosition position;
    TRmgMapPosition nearby;
    TRmgZoneBounds bounds;
    TRmgMapItem* current = m_map.getMapItem(0, 0, 0);
    TRmgMapItem* item;
    TRmgZone* zone;
    type_zone_connection* connection;
    int zoneIndex;
    int radius;
    int otherZone;
    bool found;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++current) {
                zoneIndex = current->getZone();
                if (zoneIndex < 0)
                    continue;
                if (current->getLandType() == eTerrainWater)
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
                        item = getMapItem(nearby);
                        otherZone = item->getZone();
                        if (otherZone < 0) {
                            if (item->getLandType() == eTerrainWater)
                                found = true;
                            continue;
                        }
                        if (otherZone == zoneIndex)
                            continue;
                        if (item->getLandType() != eTerrainWater)
                            radius = 1;
                        connection = zone->getTemplateZone()->findConnection(otherZone);
                        if (!connection || position.m_z == RMG_UNDERGROUND_LEVEL)
                            found = true;
                        if (connection && !connection->m_unguarded)
                            found = true;
                    }
                }
                if (!found)
                    continue;
                current->setObstacleFill(1);
                bounds.m_minimumY = max(position.m_y - radius + 1, 0);
                bounds.m_minimumX = max(position.m_x - radius + 1, 0);
                bounds.m_maximumY = min(position.m_y + radius, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + radius, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (item->getLandType() == eTerrainWater)
                            continue;
                        if (item->getObjectCount() > 0)
                            continue;
                        item->setObstacleFill(1);
                    }
                }
                bounds.m_minimumY = max(position.m_y - radius, 0);
                bounds.m_minimumX = max(position.m_x - radius, 0);
                bounds.m_maximumY = min(position.m_y + radius + 1, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + radius + 1, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (item->getObjectCount() > 0)
                            continue;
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
// Written as the /Od SoD 3.1 game has it (0x6107c0): every local declared
// first in that frame order, the findConnection result named, each skip
// its own continue and the map, cell and count reads through accessors.
VA(0x0053FCB0, 0x5EC)
MAC_ADDRESS(0x241e9c, 0x770)
void type_random_map_generator::repairWaterZoneBorders()
{
    TRmgMapPosition position;
    TRmgMapPosition nearby;
    TRmgZoneBounds bounds;
    TRmgMapItem* current = m_map.getMapItem(0, 0, 0);
    TRmgMapItem* item;
    TRmgZone* zone;
    type_zone_connection* connection;
    int zoneIndex;
    int destinationZone;
    bool found;
    std::vector<TRmgMapPosition> positions;
    std::vector<TTerrainType> terrains;
    TTerrainType terrain;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++current) {
                zoneIndex = current->getZone();
                if (zoneIndex < 0)
                    continue;
                if (current->getLandType() != eTerrainWater)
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
                        item = getMapItem(nearby);
                        if (item->getLandType() != eTerrainWater
                            && item->getLandType() != eTerrainRock
                            && !item->hasObstacleFill()
                            && item->isPassable()) {
                            found = true;
                            terrain = H3_ENUM_DECODE(TTerrainType, item->getLandType());
                            break;
                        }
                    }
                }
                if (!found)
                    continue;
                connection = zone->getTemplateZone()->findConnection(destinationZone);
                if (connection)
                    continue;

                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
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
                bounds.m_maximumY = min(position.m_y + 3, m_map.get_height());
                bounds.m_maximumX = min(position.m_x + 3, m_map.get_width());
                for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                    for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                        item = getMapItem(nearby);
                        if (item->getObjectCount() > 0)
                            continue;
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
                m_map.get_width(), m_map.get_height());
            TTerrainPlacementOp brush(&levelMap, lastTerrain, RMG_BRUSH_STRENGTH);
            for (unsigned int i = 0; i < positions.size(); ++i) {
                terrain = terrains[i];
                if (terrain != lastTerrain) {
                    brush.changeTerrain(terrain, RMG_BRUSH_STRENGTH);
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

// Derived generator vtable 0x640c44 slot 1; the existing base interface
// fixes the object/by-value-position signature (ret 0x10). Retail expands
// base registration, increments +0x1110's object-type count, and, for a
// trigger-bearing prototype, floods the low-word score from its entrance.
// The descending binary search is written in place, not a call of
// insertRmgWorkItem: Mac 0x242970..0x2429f8 expands it (middle from
// last + first, exit on last <= first) while the road and river floods call
// the helper's body at 0x240e18 (first + last, exit on first >= last), and
// the map editor likewise expands it here but calls its copy 0x4a489d from
// buildRoadCostMap and drawRiverToOutlet.
// Written as the /Od SoD 3.1 game has it (0x610f70, byte-equal at /Od /ZI):
// an early return without a trigger, the locals declared together in that
// frame order with one cell pointer for the seed, the popped cell and the
// neighbour, the position's and the neighbour's fields read directly, the
// cell's zone and object distance through TRmgMapItem's accessors and the
// zone's count read into a local and stored back through its getter and
// setter (0x6114a0, 0x6114d0). That last pair gives the map editor's
// mov edx,[slot]; lea ecx,[slot]; inc edx; mov [ecx],edx (0x4a557f), and the
// whole shape reaches the game's inline split (costs' pop_back expanded,
// positions' erase called) with no budget pin: game 94.96 and map editor
// 90.99 -> exact. Mac's frame order (positions, costs, currentPosition,
// nextPosition, then the step cost) agrees. Mac compares the step cost with
// the cell's distance unsigned (cmplw, 0x242960) as getObjectDistance's
// unsigned result does, and with costs[middle] signed (0x242998).
VA(0x005402A0, 0x32A)
MAC_ADDRESS(0x24260c, 0x434) // anchor-vtable + generator/map layouts; retail-only
OD_ADDRESS(0x610f70, 0x3c2)
void type_random_map_generator::addObject(type_object* object, TRmgMapPosition position)
{
    t_abstract_random_generator::addObject(object, position);
    TObjectType* prototype = object->getProperties()->m_prototype;
    TAdventureObjectType objectType = prototype->getType();
    ++m_objectCountByType[objectType];
    if (!prototype->hasTrigger())
        return;
    TTilePoint trigger = prototype->getTriggerLoc();
    std::vector<TRmgMapPosition> positions;
    std::vector<int> costs;
    TRmgMapPosition currentPosition;
    TRmgMapPosition nextPosition;
    int direction;
    int cost;
    int nextCost;
    int last;
    int first;
    int middle;
    TRmgMapItem* item;
    int zoneIndex;
    currentPosition.m_x = position.m_x - trigger.x();
    currentPosition.m_y = position.m_y - trigger.y();
    currentPosition.m_z = position.m_z;
    item = m_map.getMapItem(currentPosition);
    zoneIndex = item->getZone();
    if (zoneIndex >= 0) {
        TRmgZone* zone = m_zones[zoneIndex];
        int count = zone->getObjectCount(objectType);
        zone->setObjectCount(objectType, count + 1);
    }
    item->setObjectDistance(0);
    positions.push_back(currentPosition);
    costs.push_back(0);
    while (positions.size() > 0) {
        currentPosition = positions.back();
        positions.pop_back();
        costs.pop_back();
        item = m_map.getMapItem(currentPosition);
        cost = item->getObjectDistance();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; ++direction) {
            nextCost = cost + 2;
            if (direction & 1)
                ++nextCost;
            nextPosition = currentPosition + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;
            item = m_map.getMapItem(nextPosition);
            if (nextCost >= item->getObjectDistance())
                continue;
            item->setObjectDistance(nextCost);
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
// Written as the /Od SoD 3.1 game has it (0x611500).
VA(0x005405D0, 0x304)
MAC_ADDRESS(0x242a40, 0x448)
void type_random_map_generator::buildZoneConnectionPaths()
{
    int i;
    TRmgZone* zone;
    TRmgMapItem* item;
    TRmgMapPosition pathPosition;
    TRmgMapPosition seed;
    bool found;
    TRmgZoneBounds bounds;
#if defined(HOMM3_RMG_HOTFIX)
    b8 foundSeed;
#endif

    i = m_map.get_width() * m_map.get_height() * m_map.getNumberLevels();
    item = m_map.getMapItem(0, 0, 0);
    while (i--) {
        item->setZonePath(RMG_UNREACHED_COST, 0, RMG_NO_ZONE);
        item->setMovementCost(RMG_UNREACHED_COST,
            TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
        ++item;
    }
    for (i = 0; i < m_zones.size(); ++i) {
        zone = m_zones[i];
        bounds = zone->getBounds();
        pathPosition.m_z = zone->getLevelPosition().m_z;
        found = false;
#if defined(HOMM3_RMG_HOTFIX)
        foundSeed = false;
#endif
        for (pathPosition.m_y = bounds.m_minimumY;
             pathPosition.m_y < bounds.m_maximumY && !found; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                item = m_map.getMapItem(pathPosition);
                if (item->getZone() != i)
                    continue;
                if (item->getLandType() == eTerrainWater && zone->getTerrain() != eTerrainWater)
                    continue;
                if (item->getObjectCount() > 0)
                    continue;
                seed = pathPosition;
#if defined(HOMM3_RMG_HOTFIX)
                foundSeed = true;
#endif
                if (item->hasPathClearance() && item->isPassable()) {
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
            item = m_map.getMapItem(seed);
            item->setPathClearance(1);
        }
        m_map.floodConnectionCosts(seed, zone->getTerrain() == eTerrainWater);
        pathPosition = zone->getLevelPosition();
        for (pathPosition.m_y = bounds.m_minimumY; pathPosition.m_y < bounds.m_maximumY; ++pathPosition.m_y) {
            for (pathPosition.m_x = bounds.m_minimumX; pathPosition.m_x < bounds.m_maximumX; ++pathPosition.m_x) {
                item = m_map.getMapItem(pathPosition.m_x, pathPosition.m_y, pathPosition.m_z);
                if (item->getZone() != i)
                    continue;
                if (!item->hasPathClearance() || !item->isPassable())
                    continue;
                if (!item->getMovementCost())
                    continue;
                if (item->getLandType() == eTerrainWater)
                    continue;
                openConnectionPath(pathPosition, RMG_WIDE_CONNECTION_PATH);
                m_map.floodConnectionCosts(pathPosition, zone->getTerrain() == eTerrainWater);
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
// 2026-12-10: written as the /Od SoD 3.1 game has it (0x6119a0), game
// 99.90 -> 100, the editor stays exact. Every local at function scope in
// its frame order (nearby, previous, bounds, item, two costs, zone); the
// costs through getMovementCost(), the predecessor through getPreviousTile(),
// the guard colour through a named local, both marks cleared by
// setConnection(false, 0), the bounds from the position fields, one cell
// pointer for the walk and the scan. The /Od body also reads the cell's
// cost before and after each step into two locals nothing reads (a check
// the release build compiles out, presumably): those two getMovementCost()
// calls are the missing value ahead of the second setPathClearance.
// Dead in retail (debug build only; SoD 3.1 /Od 0x611a20, unconfirmed in Complete):
// RMG_TRACE reports the unconnected cell before the shared early return.
VA(0x005408E0, 0x23F)
MAC_ADDRESS(0x242e88, 0x380) // anchor-callee createGroundConnection; thiscall, ret 0x10
VA_AT(h3maped, 0x004a5a23, 0x1e4)
OD_ADDRESS(0x6119a0, 0x2c4)
void type_random_map_generator::openConnectionPath(
    TRmgMapPosition position, unsigned char narrow)
{
    TRmgMapPosition nearby;
    TRmgMapPosition previous;
    TRmgZoneBounds bounds;
    TRmgMapItem* item;
    int cost;
    int nextCost;
    int zone;
    item = getMapItem(position);
    zone = item->getZone();
    if (item->getMovementCost() >= RMG_REACHED_COST_LIMIT) {
        RMG_TRACE(("(%i,%i,%i) is unconnected.", position.m_x, position.m_y,
                   position.m_z));
        return;
    }
    while (item->getMovementCost() > 0) {
        if (item->isConnectionPresent()) {
            int guardColor = item->getGuardColor();
            type_object_type_link* properties = selectObjectPrototype(
                eTerrainDirt, BORDER_GUARD, guardColor);
            type_object* object = new type_object(properties);
            item->setConnection(false, 0);
            item->setPathClearance(1);
            addObject(object, position);
        }
        item->setPathClearance(1);
        cost = item->getMovementCost();
        previous = item->getPreviousTile();
        if (!narrow) {
            bounds.m_minimumX = max(position.m_x - 1, 0);
            bounds.m_minimumY = max(position.m_y - 1, 0);
            bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
            bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
            nearby.m_z = position.m_z;
            for (nearby.m_y = bounds.m_minimumY; nearby.m_y < bounds.m_maximumY; ++nearby.m_y) {
                for (nearby.m_x = bounds.m_minimumX; nearby.m_x < bounds.m_maximumX; ++nearby.m_x) {
                    item = m_map.getMapItem(nearby);
                    if (item->getZone() == zone)
                        item->setObstacleFill(0);
                }
            }
        }
        position = previous;
        item = getMapItem(position);
        nextCost = item->getMovementCost();
    }
}

// Zone restrictions select a creature, the requested value determines its
// count, and the result is a newly allocated guarded object (vtbl 0x640a84).
// Retail fills 145 prototype indices, filters creature traits in reverse,
// then selects in reverse across all 145 slots (also for RoE). Do not clear
// slot 117 in the RoE exclusion or require a prototype in the eligibility
// count: neither extra check occurs in the retail body. The two variation
// draws are ordered; the first remainder is reduced by the second.
// SoD 3.1 (0x611e20) retrieves the object ID through 0x603400. Locals
// up front in that frame order, the slot through getTemplateZone() and the
// alignment through getAlignment() (0x609af0), the filter's average and
// cost in locals with the rejection first, the drawn rank kept in
// eligibleCount and found by a continue/break walk, the prototype index in
// a local. Map editor 99.18 -> 100, the game stays exact.
VA(0x00540B20, 0x240)
MAC_ADDRESS(0x243208, 0x290) // anchor-callee 0x54203b; thiscall, ret 8; retail-only
OD_ADDRESS(0x611e20, 0x333)
type_object* type_random_map_generator::createGuard(int value, TRmgZone* zone)
{
    TRmgTemplateZone* templateZone;
    int eligibleCount;
    unsigned char allowed[10];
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

    templateZone = zone->getTemplateZone();
    if (templateZone->m_guardsMatchZone && zone->getAlignment() != eTownNeutral) {
        memset(allowed, 0, sizeof(allowed));
        allowed[zone->getAlignment() + 1] = 1;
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
    // Retail bug: if the counts disagree, creature can reach -1.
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
    if (item->getZone() == RMG_NO_ZONE)
        return;
#endif
    int zoneIndex = item->getZone();
    TRmgZone* zone = m_zones[zoneIndex];
    if (item->getObjectCount() > 0)
        return;
    type_object* guard = createGuard(value, zone);
    if (!guard)
        return;
    addObject(guard, position);
}

VA(0x00540D60, 0x256)
MAC_ADDRESS(0x24356c, 0x2b8) // anchor-callee createShipyardConnection; thiscall, ret 0x14
int type_random_map_generator::placeBorderGuard(
    TRmgMapPosition position, int count, TRmgZone* zone)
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
    // Retail quirk: a missing guard prototype returns 0, which is also a
    // colour, so the callers take it for a placed guard.
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return 0;
    type_object_type_link* guardProperties = m_objectPrototypes[BORDER_GUARD][index];
    type_object* tent = new type_object(tentProperties);
    if (!placeObjectInZone(tent, zone)) {
        delete tent;
        return RMG_BORDER_GUARD_NOT_PLACED;
    }

    for (index = 0; index < count; ++index) {
        type_object* guard = new type_object(guardProperties);
        TRmgMapItem* item = m_map.getMapItem(position);
        item->setConnection(false, 0);
        item->setPathClearance(1);
        addObject(guard, position);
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

// Mac 0x2438f0..0x243928 scans one position (level from the argument) and
// passes it by value to getMapItem; the game body is exact. Mac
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
    TRmgMapPosition position, int color)
{
    TRmgZoneBounds bounds;
    TRmgMapPosition cell;
    TRmgMapItem* item;
    bounds.m_minimumX = max(position.m_x - 1, 0);
    bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
    bounds.m_minimumY = max(position.m_y - 1, 0);
    bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
    cell.m_z = position.m_z;
    for (cell.m_y = bounds.m_minimumY; cell.m_y < bounds.m_maximumY; ++cell.m_y) {
        for (cell.m_x = bounds.m_minimumX; cell.m_x < bounds.m_maximumX; ++cell.m_x) {
            item = m_map.getMapItem(cell);
            if (item->getObjectCount() == 0) {
                item->setObstacleFill(1);
                item->setConnection(true, color);
            }
        }
    }
    item = m_map.getMapItem(position);
    cell = item->getPreviousTile();
    if (cell.m_x < 0 || cell.m_x >= m_map.get_width()
        || cell.m_y < 0 || cell.m_y >= m_map.get_height())
        return;
    item = m_map.getMapItem(cell);
    item->setConnection(false, 0);
    item->setPathClearance(1);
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
// 2026-12-10: written as the /Od SoD 3.1 game has it (0x6128f0, byte-equal
// at /Od): function-scope candidates, index, item, cost, other, count,
// selected, position and border colour in its frame order; one index for
// both loops, one item and one other position for the scan and the
// crossings; the cell reads through getZone(), getConnectionZone(),
// getObjectCount(), getConnectionDirection() and getZonePathCost(); the
// destination's template and terrain through their getters; the entrances
// sliced from the positions. The editor stays exact; the game is 95.91 (from
// 99.03): retail's early-return destructor expansion needs root cost
// 886..911 (919 here) or a heavier TRmgMapPosition(x, y, z). The /Od body of
// that constructor (the base default-constructed, then three stores) makes
// this function exact.
VA(0x00541140, 0x63A)
MAC_ADDRESS(0x243af8, 0x53c) // anchor-callee ConnectZones 0x543550; retail-only
OD_ADDRESS(0x6128f0, 0x592)
bool type_random_map_generator::createGroundConnection(
    TRmgZone* source,
    type_zone_connection* connection,
    std::vector<TRmgMapItem*>* borderItems,
    std::vector<TRmgMapPosition>* borderPositions)
{
    int sourceZone = source->getTemplateZone()->m_zoneIndex;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->getTemplateZone()->m_zoneIndex;
    if (source->getLevelPosition().m_z != destination->getLevelPosition().m_z)
        return false;
    if (source->getTerrain() == eTerrainWater)
        return false;
    if (destination->getTerrain() == eTerrainWater)
        return false;

    std::vector<TRmgMapPosition> candidates;
    int index;
    TRmgMapItem* item;
    int cost;
    int eligibleCount = 0;
    int bestCost = RMG_MAXIMUM_CROSSING_COST;
    TRmgMapPosition other;
    for (index = 0; index < borderItems->size(); ++index) {
        item = (*borderItems)[index];
        if (item->getZone() != sourceZone)
            continue;
        if (item->getConnectionZone() != destinationZone)
            continue;
        if (item->getObjectCount() > 0)
            continue;
        other = (*borderPositions)[index] + g_rmgDirections[item->getConnectionDirection()];
        if (m_map.getMapItem(other)->getObjectCount() > 0)
            continue;
        ++eligibleCount;
        cost = item->getZonePathCost();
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
    TRmgMapPosition position;
    int borderColor;
    for (index = 0; index < count; ++index) {
        selected = rand() % candidates.size();
        position = candidates[selected];
        item = getMapItem(position);
        other = position + g_rmgDirections[item->getConnectionDirection()];
        openConnectionPath(position, connection->m_placeBorderObjects);
        source->addEntrance(position);
        openConnectionPath(other, connection->m_placeBorderObjects);
        destination->addEntrance(other);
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
        if (guardValue > 0) {
            if (!(rand() & 1))
                placeGuard(guardValue, position);
            else
                placeGuard(guardValue, other);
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
// Written as the /Od SoD 3.1 game has it (0x613110): the locals declared
// first in that frame order, one cell pointer for the seed and the
// neighbours, the flags and land type tested in place.
VA(0x00541780, 0x18D)
MAC_ADDRESS(0x244034, 0x254) // anchor-callee 0x541f1f; thiscall, ret 0x0c
void type_random_map_generator::floodConnectionRegion(TRmgMapPosition position)
{
    std::vector<TRmgMapPosition> openPositions;
    TRmgMapItem* item;
    int direction;
    TRmgMapPosition nearby;
    openPositions.push_back(position);
    item = m_map.getMapItem(position);
    item->setConnectionVisited(true);
    while (openPositions.size() > 0) {
        position = openPositions.back();
        openPositions.pop_back();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nearby = position + g_rmgDirections[direction];
            if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width()
                || nearby.m_y < 0 || nearby.m_y >= m_map.get_height())
                continue;
            item = m_map.getMapItem(nearby);
            if (item->isConnectionVisited())
                continue;
            if (!item->hasPathClearance() && item->getLandType() == eTerrainWater)
                continue;
            item->setConnectionVisited(true);
            if (item->getLandType() == eTerrainWater)
                openPositions.push_back(nearby);
        }
    }
}

// Retail first checks the six land cells at x-2..x, y..y+1, then searches
// the four signed water offsets for a gate-marked water tile. The opposite
// side must be in bounds and non-water. Footprint x validity is a caller
// precondition: retail checks only y+1 here, and only x for the side offsets.
// Preserve its ordered water/entrance/passability/rock tests and byte queries.
// Written as the /Od SoD 3.1 game has it (0x6134c0): the offset index, the
// probe position and the cell pointer declared first, each test its own
// early return, the water probes added with operator+ (0x5fdc00).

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
TRmgVector g_rmgShipyardWaterOffsets[RMG_SHIPYARD_WATER_OFFSET_COUNT] = {
    TRmgVector(-3, 0),
    TRmgVector(1, 0),
    TRmgVector(-3, 1),
    TRmgVector(1, 1)
};

}  // namespace

VA(0x00541960, 0x16C)
MAC_ADDRESS(0x244288, 0x2f4) // anchor-callee 0x541c94; thiscall, ret 0x0c
bool type_random_map_generator::canPlaceShipyard(TRmgMapPosition position)
{
    int waterOffset;
    TRmgMapPosition nearby;
    TRmgMapItem* item;
    if (position.m_y + 1 >= m_map.get_height())
        return false;
    nearby = position;
    for (nearby.m_y = position.m_y; nearby.m_y <= position.m_y + 1; ++nearby.m_y) {
        for (nearby.m_x = position.m_x - 2; nearby.m_x <= position.m_x; ++nearby.m_x) {
            item = m_map.getMapItem(nearby);
            if (item->getLandType() == eTerrainWater)
                return false;
            if (item->isObjectEntrance())
                return false;
            if (!item->isPassable())
                return false;
        }
    }
    for (waterOffset = 0; waterOffset < RMG_SHIPYARD_WATER_OFFSET_COUNT; ++waterOffset) {
        nearby = position + g_rmgShipyardWaterOffsets[waterOffset];
        if (nearby.m_x < 0 || nearby.m_x >= m_map.get_width())
            continue;
        item = m_map.getMapItem(nearby);
        if (item->getLandType() == eTerrainWater && item->hasPathClearance())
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
    item = m_map.getMapItem(nearby);
    return item->getLandType() != eTerrainWater;
}

// Native 0x24457c owns the shipyard's water scan and successful flood.
// Both retained callers pass the generator and the shipyard object. The scan
// sits in this body and adds the offset directly: Windows expands the
// position addition two levels below connectZones and createShipyardConnection
// (retaining only the three-coordinate constructor). A separate find helper
// or position forwarder pushes that addition a level deeper and keeps it out
// of line in connectZones and createShipyardConnection.
MAC_ADDRESS(0x24457c, 0x130)
void type_random_map_generator::floodShipyardWater(type_object* shipyard)
{
    TRmgMapPosition shipyardPosition = shipyard->getPosition();
    TRmgMapPosition waterPosition;
    int waterOffset;
    TRmgMapItem* item;
    for (waterOffset = 0; waterOffset < RMG_SHIPYARD_WATER_OFFSET_COUNT; ++waterOffset) {
        waterPosition = shipyardPosition + g_rmgShipyardWaterOffsets[waterOffset];
        if (waterPosition.m_x < 0 || waterPosition.m_x >= m_map.get_width())
            continue;
        item = m_map.getMapItem(waterPosition);
        if (item->getLandType() == eTerrainWater)
            break;
    }
    if (waterOffset == RMG_SHIPYARD_WATER_OFFSET_COUNT)
        return;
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
// The row-below test reads the map height through get_height(): the editor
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
// The rest is written as the /Od SoD 3.1 game has it (0x613900): locals up
// front in that frame order, one position for the scan and the pick, the
// cell's zone and connection zone through accessors, continue tests, the
// entrance passed as the position itself. Exact in the game; the editor
// residual above is unchanged. (The /Od build passes both guard inputs as
// fields, the editor's form.)
// 2026-12-10: under the /Od TRmgMapPosition(x, y, z) and placeGuard the
// strength and value locals above (a budget fit; the /Od SoD 3.1 body,
// 0x613900, passes both straight from their fields) drop the game copy to
// 99.63; the direct call is exact in both images.
VA(0x00541AD0, 0x5B0)
MAC_ADDRESS(0x2446ac, 0x55c) // anchor-callee connectZones; thiscall, ret 8; retail-only
OD_ADDRESS(0x613900, 0x574)
bool type_random_map_generator::createShipyardConnection(
    TRmgZone* source, type_zone_connection* connection)
{
    int sourceZone = source->getTemplateZone()->m_zoneIndex;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->getTemplateZone()->m_zoneIndex;
    if (source->getLevelPosition().m_z != destination->getLevelPosition().m_z)
        return false;

    std::vector<TRmgMapPosition> candidates;
    TRmgMapPosition position;
    TRmgMapItem* item;
    TRmgMapPosition nearby;
    TRmgZoneBounds bounds;
    int prototypeIndex = rand() % m_objectPrototypes[SHIPYARD].size();
    type_object_type_link* properties = m_objectPrototypes[SHIPYARD][prototypeIndex];
    TObjectType* prototype = properties->m_prototype;
    type_flaggable* shipyard;
    bounds = source->getBounds();
    position.m_z = source->getLevelPosition().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.getMapItem(position);
            if (item->getZone() != sourceZone)
                continue;
            if (item->getConnectionZone() != destinationZone)
                continue;
            if (item->isConnectionVisited())
                return true;
            if (item->getLandType() == eTerrainWater)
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
    addObject(shipyard, position);

    TTilePoint trigger = prototype->getTriggerLoc();
    nearby = position;
    nearby.m_x -= trigger.x();
    nearby.m_y -= trigger.y();
    m_roadTargets.push_back(nearby);

    nearby = position;
    ++nearby.m_y;
    for (nearby.m_x = position.m_x - prototype->getWidth() + 1; nearby.m_x <= position.m_x;
         ++nearby.m_x) {
        item = m_map.getMapItem(nearby);
        item->setPathClearance(1);
        source->addEntrance(nearby);
    }

    floodShipyardWater(shipyard);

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
// destructor (95.21%); by-reference _cpp_max/_cpp_min (Mac's field-address
// selects) give 96.06%; a by-value getBounds() is flat.
// Written as the /Od SoD 3.1 game has it: separate level and terrain
// tests, its locals, getBounds(), getObjectDistance(), getObjectCount() and
// setConnection(). With that shape and the direct-return getLevelPosition
// retail's out-of-line erase holds without the closing release check the
// notes above needed (it was flagged for cleanup); both images are exact.
VA(0x00542080, 0x8AA)
MAC_ADDRESS(0x244c08, 0xa1c)
OD_ADDRESS(0x613fe0, 0x88a)
bool type_random_map_generator::createSubterraneanGate(
    TRmgZone* source, type_zone_connection* connection)
{
    int sourceZone = source->getTemplateZone()->m_zoneIndex;
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    int destinationZone = destination->getTemplateZone()->m_zoneIndex;
    if (source->getLevelPosition().m_z == destination->getLevelPosition().m_z)
        return false;
    // Retail bug: the source zone's terrain is tested twice; a water
    // destination is not rejected.
    if (source->getTerrain() == eTerrainWater || source->getTerrain() == eTerrainWater)
        return false;

    TRmgMapPosition position;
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
    TRmgMapItem* item;
    TRmgMapPosition otherPosition;
    std::vector<TRmgMapPosition> candidates;
    int score;
    int bestScore = 0;
    position.m_z = source->getLevelPosition().m_z;
    for (position.m_y = sourceBounds.m_minimumY; position.m_y < sourceBounds.m_maximumY; ++position.m_y) {
        for (position.m_x = sourceBounds.m_minimumX; position.m_x < sourceBounds.m_maximumX; ++position.m_x) {
            item = m_map.getMapItem(position);
            if (item->getZone() != sourceZone)
                continue;
            score = item->getObjectDistance();
            otherPosition = position;
            otherPosition.m_z = destination->getLevelPosition().m_z;
            item = m_map.getMapItem(otherPosition);
            if (item->getZone() != destinationZone)
                continue;
            score += item->getObjectDistance();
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
    addObject(new type_object(gateProperties), position);
    otherPosition = position;
    otherPosition.m_z = destination->getLevelPosition().m_z;
    addObject(new type_object(gateProperties), otherPosition);

    TTilePoint trigger = gatePrototype->getTriggerLoc();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    otherPosition = position;
    otherPosition.m_z = destination->getLevelPosition().m_z;
    source->addEntrance(position);
    destination->addEntrance(otherPosition);

    int guardValue;
    if (connection->m_unguarded)
        guardValue = 0;
    else
        guardValue = getRmgGuardValue(connection->m_value, m_monsterStrength);

    ++position.m_y;
    ++otherPosition.m_y;
    item = m_map.getMapItem(position);
    item->setPathClearance(1);
    item = m_map.getMapItem(otherPosition);
    item->setPathClearance(1);

    if (connection->m_placeBorderObjects) {
        int color = placeBorderGuard(position, RMG_SINGLE_BORDER_GUARD, destination);
        if (color >= 0) {
            guardValue = 0;
            --position.m_x;
            item = m_map.getMapItem(position);
            if (item->getObjectCount() == 0) {
                item->setObstacleFill(1);
                item->setConnection(true, color);
            }
            position.m_x += 2;
            item = m_map.getMapItem(position);
            if (item->getObjectCount() == 0) {
                item->setObstacleFill(1);
                item->setConnection(true, color);
            }
        }
        color = placeBorderGuard(otherPosition, RMG_SINGLE_BORDER_GUARD, source);
        if (color >= 0) {
            guardValue = 0;
            --otherPosition.m_x;
            item = m_map.getMapItem(otherPosition);
            if (item->getObjectCount() == 0) {
                item->setObstacleFill(1);
                item->setConnection(true, color);
            }
            otherPosition.m_x += 2;
            item = m_map.getMapItem(otherPosition);
            if (item->getObjectCount() == 0) {
                item->setObstacleFill(1);
                item->setConnection(true, color);
            }
        }
    }

    // Retail quirk: one guard value serves both entrances, so a border guard
    // on either side leaves neither entrance guarded.
    if (guardValue > 0) {
        placeGuard(guardValue, position);
        placeGuard(guardValue, otherPosition);
    }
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
// Written as the /Od SoD 3.1 game has it (0x614a90): the scan position
// declared before the zone index, the properties, template zone and cell
// zone through their accessors, each rejected cell its own continue.
VA(0x00542930, 0x1C6)
MAC_ADDRESS(0x245624, 0x24c) // anchor-callee 0x540e81; thiscall, ret 8; retail-only
bool type_random_map_generator::placeObjectInZone(type_object* object, TRmgZone* zone)
{
    type_object_type_link* properties = object->getProperties();
    TObjectType* prototype = properties->m_prototype;
    std::vector<TRmgMapPosition> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    TRmgMapPosition position;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    bounds.m_minimumY += prototype->getHeight() - 1;
    bounds.m_minimumX += prototype->getWidth() - 1;
    position.m_z = zone->getLevelPosition().m_z;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            if (getMapItem(position)->getZone() != zoneIndex)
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
    addObject(object, position);
    return true;
}

// Monolith placement calls this for either endpoint. The five stack offsets
// cover the entrance's lower and side neighbors. A reachable positive-cost
// cell uses its path predecessor; a zero-cost cell selects a same-zone open
// neighbor, falling back to the cell directly below. All names are provisional.
// Written as the /Od SoD 3.1 game has it (0x614d20, byte-equal at /Od):
// locals up front in that frame order, one direction counter and one cell
// pointer for both loops, the cell read through getZone(),
// getMovementCost() (twice), getPreviousTile() and the by-value map
// lookup, separate continue/break tests, the fallback from offsets[0] and
// the marking through setObstacleFill() and setConnection(). Map editor
// 99.48 -> 100, the game stays exact.
// North is up; digits are offset indices (probe order) around the
// portal position P.
//   2 P 1
//   4 0 3
VA(0x00542B00, 0x1D2)
MAC_ADDRESS(0x245870, 0x364) // anchor-callers 0x542ec5/0x54304f; Complete-only, ret 0x10
OD_ADDRESS(0x614d20, 0x2e4)
bool type_random_map_generator::placeMonolithBorderGuard(
    TRmgMapPosition position, TRmgZone* zone)
{
    TRmgVector offsets[5] = {
        TRmgVector(0, 1), TRmgVector(1, 0), TRmgVector(-1, 0), TRmgVector(1, 1), TRmgVector(-1, 1)
    };
    int direction;
    TRmgMapItem* item;
    TRmgMapPosition borderPosition;
    TRmgMapPosition nearby;
    int zoneIndex;
    int color;

    buildZoneConnectionPaths();
    item = m_map.getMapItem(position);
    zoneIndex = item->getZone();
    if (item->getMovementCost() >= RMG_REACHED_COST_LIMIT)
        return false;
    if (item->getMovementCost() > 0) {
        borderPosition = item->getPreviousTile();
    } else {
        for (direction = 0; direction < 5; ++direction) {
            borderPosition = position + offsets[direction];
            item = m_map.getMapItem(borderPosition);
            if (item->getZone() != zoneIndex)
                continue;
            if (item->hasPathClearance())
                break;
        }
        if (direction == 5)
            borderPosition = position + offsets[0];
    }
    color = placeBorderGuard(borderPosition, RMG_SINGLE_BORDER_GUARD, zone);
    if (color >= 0) {
        for (direction = 0; direction < 5; ++direction) {
            nearby = position + offsets[direction];
            item = m_map.getMapItem(nearby);
            item->setObstacleFill(1);
            item->setConnection(true, color);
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
OD_ADDRESS(0x6150c0, 0x634)
void type_random_map_generator::createMonolithConnection(
    TRmgZone* source, type_zone_connection* connection, int prototypeIndex)
{
    TRmgZone* destination = m_zones[connection->m_destination->m_zoneIndex];
    type_object_type_link* properties;
    type_object* object;
    type_object_type_link* exitProperties = NULL;
    int guardValue;
    if (source->getTerrain() == eTerrainWater || destination->getTerrain() == eTerrainWater)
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
    if (!placeObjectInZone(object, source)) {
        delete object;
    } else {
        if (!exitProperties)
            m_monolithsTwoWay.push_back(object);
        else
            m_monolithsOneWay.push_back(object);
        source->addEntrance(object->getPosition());
        if (connection->m_placeBorderObjects
            && placeMonolithBorderGuard(object->getPosition(), destination))
            guardValue = 0;
        if (guardValue > 0)
            placeGuard(guardValue, object->getPosition() + TRmgVector(0, 1));
    }
    object = new type_object(properties);
    if (!placeObjectInZone(object, destination)) {
        delete object;
    } else {
        if (!exitProperties)
            m_monolithsTwoWay.push_back(object);
        else
            m_monolithsOneWay.push_back(object);
        destination->addEntrance(object->getPosition());
        if (connection->m_placeBorderObjects
            && placeMonolithBorderGuard(object->getPosition(), source))
            guardValue = 0;
        if (guardValue > 0)
            placeGuard(guardValue, object->getPosition() + TRmgVector(0, 1));
    }
    if (!exitProperties)
        return;
    object = new type_object(exitProperties);
    if (!placeObjectInZone(object, source)) {
        delete object;
    } else {
        m_monolithsOneWay.push_back(object);
        source->addEntrance(object->getPosition());
    }
    object = new type_object(exitProperties);
    if (!placeObjectInZone(object, destination)) {
        delete object;
    } else {
        m_monolithsOneWay.push_back(object);
        destination->addEntrance(object->getPosition());
    }
}

// Complete's connection coordinator has no Dreamcast counterpart.  Retail
// proves the three-stage source shape: collect cross-zone boundary squares,
// try each template connection through the ordinary ground/border/gate
// helpers, then repair every remaining non-water connection with shipyard
// reachability and monolith placement.  Helper spellings are role-based until
// their own bodies are admitted, but the calls and signatures are fixed by
// this function's ABI and retail CFG. Shared zone/counterpart locals,
// the connection flags and the returned water coordinate match it.
// Both zone passes reuse connectionIndex, including the second pass's
// first-unconnected scan; with separate indices mapItem and the allocator
// byte exchange stack homes despite identical control flow.
// See docs/vc6/regalloc.md for the compiler's equal-priority stack-bin sort.
// The pointer-vector insert keeps retail's int-vector label in strict
// relocation comparisons; its 436-byte retail span, relocation sites and
// all five differently named leaf helpers agree with their retail bodies.
// The shipyard path still floods the successful water coordinate.
// SoD 3.1 at 0x615890 calls findConnection twice and reads and writes
// m_connected directly (0x615b95, 0x615bfc). The two passes clear the
// map's visited bit through the same setter the flood uses to mark it.
// The cell count and object index share EBP - 0x80.
VA(0x00543240, 0x797)
MAC_ADDRESS(0x2462bc, 0x6f4)
OD_ADDRESS(0x615890, 0x761)
void type_random_map_generator::connectZones()
{
    std::vector<TRmgMapItem*> borderItems;
    std::vector<TRmgMapPosition> borderPositions;

    TRmgMapPosition position;
    TRmgMapItem* mapItem = m_map.getMapItem(0, 0);
    TRmgMapPosition adjacent;
    TRmgMapItem* otherMapItem;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width();
                 ++position.m_x, ++mapItem) {
                if (mapItem->getConnectionZone() < 0)
                    continue;
                if (mapItem->getLandType() == eTerrainWater)
                    continue;
                if (!mapItem->isPassable())
                    continue;

                adjacent = position + g_rmgDirections[mapItem->getConnectionDirection()];
                otherMapItem = m_map.getMapItem(adjacent);
                if (otherMapItem->getLandType() == eTerrainWater)
                    continue;
                if (otherMapItem->getZone() == mapItem->getZone())
                    continue;
                borderItems.push_back(mapItem);
                borderPositions.push_back(position);
            }
        }
    }

    int zoneIndex;
    int prototypeIndex = 0;
    TRmgZone* zone;
    TRmgZone* destination;
    TRmgTemplateZone* zoneTemplate;
    int connectionIndex;

    // Retail constructs and destroys this empty work vector.  Its element
    // type and abandoned role are not recoverable from the optimized body.
    std::vector<TRmgMapPosition> connectionPositionsScratch;
    type_zone_connection* oppositeConnection;
    int i;

    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        zoneTemplate = zone->getTemplateZone();
        if (zone->getTerrain() == eTerrainWater)
            continue;

        mapItem = m_map.getMapItem(0, 0, zone->getLevelPosition().m_z);
        i = m_map.get_height() * m_map.get_width();
        while (i--) {
            mapItem->setConnectionVisited(false);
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
            oppositeConnection =
                destination->getTemplateZone()->findConnection(zoneIndex);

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

            if (destination->getTerrain() == eTerrainWater)
                continue;

            if (createSubterraneanGate(zone, connection)) {
                connection->m_connected = true;
                oppositeConnection->m_connected = true;
            }
        }
    }

    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        zoneTemplate = zone->getTemplateZone();
        if (zone->getTerrain() == eTerrainWater)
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

        mapItem = m_map.getMapItem(0, 0, zone->getLevelPosition().m_z);
        i = m_map.get_height() * m_map.get_width();
        while (i--) {
            mapItem->setConnectionVisited(false);
            ++mapItem;
        }

        for (i = 0; i < m_objects.size(); ++i) {
            object = m_objects[i];
            prototype = object->getProperties()->m_prototype;
            if (prototype->getType() != SHIPYARD)
                continue;
            position = object->getPosition();
            if (m_map.getMapItem(position)->getZone() != zoneIndex)
                continue;
            floodShipyardWater(object);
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
                destination->getTemplateZone()->findConnection(zoneIndex);

            if (createShipyardConnection(zone, connection)) {
                connection->m_connected = true;
                continue;
            }

            if (destination->getTerrain() == eTerrainWater)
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
    TRmgZoneBounds bounds;
    TRmgMapItem* item = m_map.getMapItem(0, 0, RMG_UNDERGROUND_LEVEL);
    type_random_map map(item, m_map.get_width(), m_map.get_height(), 1);
    TTerrainPlacementOp brush(&map, eTerrainRock, RMG_BRUSH_STRENGTH);
    scan.m_z = RMG_UNDERGROUND_LEVEL;
    for (scan.m_y = 0; scan.m_y < m_map.get_height(); ++scan.m_y) {
        for (scan.m_x = 0; scan.m_x < m_map.get_width(); ++scan.m_x, ++item) {
            if (item->hasPathClearance() || !item->isPassable() || item->isObjectEntrance())
                continue;
            brush(scan.m_x, scan.m_y, 1, 1);
        }
    }
    if (m_progress)
        m_progress->advance(1200);
    TRmgZone* zone;
    int terrain;
    int currentTerrain = eTerrainRock;
    unsigned int zoneIndex;
    for (zoneIndex = 0; zoneIndex < m_zones.size(); ++zoneIndex) {
        zone = m_zones[zoneIndex];
        if (zone->getLevelPosition().m_z != RMG_UNDERGROUND_LEVEL)
            continue;
        bounds = zone->getBounds();
        terrain = zone->getTerrain();
        if (currentTerrain == eTerrainRock) {
            brush.changeTerrain(terrain, RMG_BRUSH_STRENGTH);
            currentTerrain = terrain;
        }
        for (scan.m_y = bounds.m_minimumY; scan.m_y < bounds.m_maximumY; ++scan.m_y) {
            for (scan.m_x = bounds.m_minimumX; scan.m_x < bounds.m_maximumX; ++scan.m_x) {
                item = m_map.getMapItem(scan);
                if (item->getLandType() != eTerrainRock)
                    continue;
                if (item->getZone() != zoneIndex)
                    continue;
                if (!item->hasPathClearance() && !item->getObjectCount())
                    continue;
                if (terrain != currentTerrain) {
                    brush.changeTerrain(terrain, RMG_BRUSH_STRENGTH);
                    currentTerrain = terrain;
                }
                brush(scan.m_x, scan.m_y, 1, 1);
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
    TRmgVector axial;
    TRmgVector diagonal;
    TRmgMapPosition nearby;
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
                    if (getMapItem(nearby)->hasPathClearance())
                        return toward;
                }
            }
        }
    }
    return from;
}

// The eight-byte values are coordinate pairs: midpoint and perpendicular
// arithmetic prove TRmgPoint, independently of the ICF-shared vector labels.
// Pending segments use a vector as a LIFO; deferred branches use a plain
// list as a FIFO: Mac constructs it with no queue copy of a default list
// and calls its push_back/pop_front bodies directly (0x252608, 0x252590).
// Mac 0x247098..0x2470f0 and 0x247708..0x247718 store each path mark in the
// setters' order, so both mark passes call setObstacleFill/setPathClearance.
// Written as the /Od SoD 3.1 game has it (0x6168e0, byte-equal at /Od):
// the cell pointer from getMapItem(0, 0), the dimensions and level count
// through the map accessors, the level declared ahead of its loop, the
// segment locals (end points, length, displacement, midpoint, the
// perpendicular) per level, the midpoint built field by field, both map
// bounds tests and the short-length test written out as continues (the
// opened end point continues too: SoD jumps straight back to the test), the
// perpendicular taken straight from last - first, the midpoint displaced
// through the free point += (0x60b4f0), the traced branch's squared
// length written out, the open-list test as size() == 0. Both images are
// exact (game 99.98, editor 99.86 in the earlier fitted shape, which used
// a generator contains() query and getRmgSquaredDistance; neither is
// called by the /Od body).
VA(0x00543E20, 0x574)
MAC_ADDRESS(0x24705c, 0x750) // anchor-callee 0x544920; Complete-only, thiscall, no arguments
VA_AT(h3maped, 0x004a8260, 0x4c2)
void type_random_map_generator::carveBranchingPaths()
{
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    int remaining = m_map.get_height() * m_map.get_width() * m_map.getNumberLevels();
    while (remaining--) {
        if (!item->getObjectCount())
            item->setObstacleFill(1);
        else
            item->setPathClearance(1);
        ++item;
    }
    int level;
    for (level = 0; level < m_map.getNumberLevels(); ++level) {
        TRmgPoint first;
        TRmgPoint last;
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
        TRmgPoint middle;
        TRmgVector perpendicular;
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
                middle.m_x = (first.m_x + last.m_x + 1) / 2;
                middle.m_y = (first.m_y + last.m_y + 1) / 2;
                if (middle == first || middle == last) {
                    if (first.m_x < 0 || first.m_x >= m_map.get_width()
                        || first.m_y < 0 || first.m_y >= m_map.get_height())
                        continue;
                    m_map.openPathPatch(first.m_x, first.m_y, level);
                    continue;
                }
                perpendicular = getRmgPerpendicular(last - first);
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
                    + (last.m_y - first.m_y) * (last.m_y - first.m_y) < 25)
                    continue;
                pending.push_back(last);
                pending.push_back(first);
            }
        }
    }
    item = m_map.getMapItem(0, 0);
    TRmgMapPosition position;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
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
    TRmgPoint midpoint;
    TRmgVector perpendicular;
    int length;
    int displacement;
    int level = zone->getLevelPosition().m_z;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    int roughness = zone->getScaledSize();
    TRmgMapItem* item;
    TRmgZoneBounds bounds;
    pending.push_back(to);
    while (pending.size() > 0) {
        to = pending.back();
        pending.pop_back();
        midpoint.m_x = (from.m_x + to.m_x + 1) / 2;
        midpoint.m_y = (from.m_y + to.m_y + 1) / 2;
        if (midpoint == from || midpoint == to) {
            TRmgMapPosition position(from.m_x, from.m_y, level);
            position.m_x = max(position.m_x, 0);
            position.m_x = min(position.m_x, m_map.get_width() - 1);
            position.m_y = max(position.m_y, 0);
            position.m_y = min(position.m_y, m_map.get_height() - 1);
            item = m_map.getMapItem(position);
            if (item->getZone() == zoneIndex) {
                item->setPathClearance(1);
                bounds.m_minimumX = max(position.m_x - 1, 0);
                bounds.m_minimumY = max(position.m_y - 1, 0);
                bounds.m_maximumX = min(position.m_x + 2, m_map.get_width());
                bounds.m_maximumY = min(position.m_y + 2, m_map.get_height());
                position.m_z = level;
                for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
                    for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
                        item = m_map.getMapItem(position);
                        if (item->getZone() == zoneIndex)
                            item->setObstacleFill(0);
                    }
                }
            }
            from = to;
            continue;
        }
        perpendicular = getRmgPerpendicular(to - from);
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
OD_ADDRESS(0x6175a0, 0x355)
void type_random_map_generator::prepareJunctionZone(TRmgZone* zone)
{
    TRmgZoneBounds bounds = zone->getBounds();
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;
    TRmgMapItem* item;
    TRmgMapPosition position;
    int level = zone->getLevelPosition().m_z;
    position.m_z = level;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = m_map.getMapItem(position);
            if (item->getZone() != zoneIndex)
                continue;
            if (item->getLandType() == eTerrainWater)
                continue;
            item->setMovementCost(RMG_UNREACHED_COST,
                TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
            if (item->getObjectCount() > 0)
                continue;
            item->setObstacleFill(1);
        }
    }
    if (!zone->getEntranceCount())
        return;
    TRmgMapPosition previous;
    TRmgPoint from = zone->getEntrance(0);
    position.m_x = from.m_x;
    position.m_y = from.m_y;
    position.m_z = level;
    item = m_map.getMapItem(position);
    item->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    m_map.floodConnectionCosts(position, false);
    for (int entrance = 1; entrance < zone->getEntranceCount(); ++entrance) {
        from = zone->getEntrance(entrance);
        position.m_x = from.m_x;
        position.m_y = from.m_y;
        item = m_map.getMapItem(position);
        if (!item->getMovementCost())
            continue;
        if (item->getMovementCost() > RMG_REACHED_COST_LIMIT)
            continue;
        previous = position;
        while (item->getMovementCost() > 0) {
            previous = item->getPreviousTile();
            item = m_map.getMapItem(previous);
        }
        connectJunctionEntrance(position, previous, zone);
        m_map.floodConnectionCosts(position, false);
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x617a50, unconfirmed in Complete):
// Counts the cells still marked for obstacle fill and discards the total.
//
// The name is provisional. The body sits between TRmgZone::getEntranceCount
// and prepareZoneConnections. It has one incremental jump (external
// linkage) and no caller.
OD_ADDRESS(0x617a50, 0xc8)
void type_random_map_generator::countObstacleFill()
{
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    int count = 0;
    TRmgMapPosition position;
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (!item->hasObstacleFill())
                    continue;
                ++count;
            }
        }
    }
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
    TRmgMapPosition position;
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->hasObstacleFill() || !item->isPassable() || item->isObjectEntrance()
                    || item->getObjectCount() > 0)
                    continue;
                if (item->getZone() < 0 && item->getLandType() != eTerrainWater
                    && item->getLandType() != eTerrainRock)
                    m_map.markObstacleFillPatch(position);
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

VA(0x00544A50, 0x90)
MAC_ADDRESS(0x248328, 0xf0)
OD_ADDRESS(0x617d70, 0xd7)
void type_random_map_generator::placePrimaryTown(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->getTemplateZone();
    int alignment = zone->getAlignment();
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
// Written as the /Od SoD 3.1 game has it (0x617e80, byte-equal at /Od):
// locals up front in that frame order with one counter for every loop, the
// slot through getTemplateZone() and the alignment through getAlignment(),
// the first category's loop from 1, the others as while loops behind the
// skip test, each clearing skipPrimary, the arrays filled element by
// element, the selection storing the category before its count and a
// failed category marked through `selected`. Map editor 98.72 -> 100, the
// game stays exact.
VA(0x00544AE0, 0x2B0)
MAC_ADDRESS(0x248418, 0x414)
VA_AT(h3maped, 0x004a8db2, 0x268)
OD_ADDRESS(0x617e80, 0x40c)
void type_random_map_generator::placeAdditionalTowns(TRmgZone* zone)
{
    TRmgTemplateZone* slot;
    int alignment;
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

    slot = zone->getTemplateZone();
    alignment = zone->getAlignment();
    player = m_playerIndexMap[slot->m_playerIndex + 1];
    skipPrimary = true;
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT] > 0) {
        for (i = 1; i < slot->m_townPlacement[RMG_TOWN_PLAYER_CASTLE_COUNT]; ++i)
            tryPlaceAdditionalTown(zone, alignment, player, 1, RMG_NO_SPACING);
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT] > 0) {
        i = 0;
        if (skipPrimary)
            i = 1;
        while (i < slot->m_townPlacement[RMG_TOWN_PLAYER_BASIC_COUNT]) {
            tryPlaceAdditionalTown(zone, alignment, player, 0, RMG_NO_SPACING);
            i++;
        }
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT] > 0) {
        i = 0;
        if (skipPrimary)
            i = 1;
        while (i < slot->m_townPlacement[RMG_TOWN_NEUTRAL_CASTLE_COUNT]) {
            tryPlaceAdditionalTown(zone, alignment, -1, 1, RMG_NO_SPACING);
            i++;
        }
        skipPrimary = false;
    }
    if (slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT] > 0) {
        i = 0;
        if (skipPrimary)
            i = 1;
        while (i < slot->m_townPlacement[RMG_TOWN_NEUTRAL_BASIC_COUNT]) {
            tryPlaceAdditionalTown(zone, alignment, -1, 0, RMG_NO_SPACING);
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
            if (!tryPlaceAdditionalTown(zone, alignment, player, 1, spacing))
                finished[selected] = 1;
            break;
        case RMG_TOWN_PLAYER_BASIC:
            if (!tryPlaceAdditionalTown(zone, alignment, player, 0, spacing))
                finished[selected] = 1;
            break;
        case RMG_TOWN_NEUTRAL_CASTLE:
            if (!tryPlaceAdditionalTown(zone, alignment, -1, 1, spacing))
                finished[selected] = 1;
            break;
        case RMG_TOWN_NEUTRAL_BASIC:
            if (!tryPlaceAdditionalTown(zone, alignment, -1, 0, spacing))
                finished[selected] = 1;
            break;
        }
    }
}

// Additional-town placement picks an allowed alignment when needed, then
// ranks valid sites by spacing score. The trigger's clipped 3x3 neighbourhood
// must remain inside the zone. Retail delegates inactive zones to primary
// placement and retains the normal town constructor and virtual addObject.
// Written as the /Od SoD 3.1 game has it (0x618390): the slot through
// getTemplateZone(), the fallback's town count assigned to alignment in
// an if/else and then reduced by rand() in place (which retires the lane-OD
// lever note: that is the original spelling), the primary-town test
// through hasPrimaryTown() (0x618a20), locals up front in that frame order,
// the bounds through getBounds(), the cells through getZone() and
// getObjectDistance(), separate continue tests, the trigger through x()
// and y(). SoD calls getNextObjectId() here too (0x618772). The extra
// inline site leaves 45 for std::copy in clear(), one short of its cost.
// Complete currently needs the direct increment at this one site.
// Mac 0x248924..0x24893c copies only the level of the returned level
// position into the scan position, scans the trigger's neighbourhood with a
// whole cell position (level from the entrance, 0x248b4c..0x248b5c) and
// looks every cell up by position.
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-14): the hand-expanded
// m_nextObjectId++ below. SoD 0x618390 (97.16 with it) takes the object id
// through getNextObjectId(); that call costs this body 96.55 in the game.
VA(0x00544D90, 0x4B7)
MAC_ADDRESS(0x24882c, 0x5d4)
bool type_random_map_generator::tryPlaceAdditionalTown(TRmgZone* zone,
    int alignment, int player, unsigned char hasFort, int spacing)
{
    TRmgTemplateZone* slot = zone->getTemplateZone();
    if ((player == RMG_NEUTRAL_PLAYER && !slot->m_neutralTownsMatchZone)
        || alignment == eTownNeutral) {
        alignment = slot->selectAllowedTown();
        if (alignment == eTownNeutral) {
            if (m_mapVersion >= RMG_MAP_ARMAGEDDONS_BLADE)
                alignment = kNumTownTypes;
            else
                alignment = TOWN_TYPE_ROE_COUNT;
            alignment = rand() % alignment;
        }
    }
    if (!zone->hasPrimaryTown())
        return tryPlacePrimaryTown(zone, alignment, player, hasFort);

    TRmgMapPosition position;
    TRmgMapPosition entrance;
    TRmgZoneBounds bounds;
    TRmgZoneBounds nearby;
    std::vector<TRmgMapPosition> candidates;
    int zoneIndex = slot->m_zoneIndex;
    type_object_type_link* properties = m_objectPrototypes[TOWN][alignment];
    TObjectType* prototype = properties->m_prototype;
    TTilePoint trigger = prototype->getTriggerLoc();
    TRmgMapPosition cell;
    TRmgMapItem* item;
    TRmgMapItem* nearbyItem;
    int otherZone;
    bool valid;
    int score;
    unsigned int selected;
    type_town* object;
    position.m_z = zone->getLevelPosition().m_z;
    bounds = zone->getBounds();
    bounds.m_minimumY += prototype->getHeight();
    bounds.m_minimumX += prototype->getWidth();
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            entrance = position;
            entrance.m_x -= trigger.x();
            entrance.m_y -= trigger.y();
            item = getMapItem(entrance);
            if (item->getZone() != zoneIndex)
                continue;
            score = item->getObjectDistance();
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
                    nearbyItem = getMapItem(cell);
                    otherZone = nearbyItem->getZone();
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
    object = new type_town(properties, player, hasFort, m_nextObjectId++);
    selected = rand() % candidates.size();
    position = candidates[selected];
    addObject(object, position);
    entrance = position;
    entrance.m_x -= trigger.x();
    entrance.m_y -= trigger.y();
    m_roadTargets.push_back(entrance);
    ++entrance.m_y;
    m_map.getMapItem(entrance)->setPathClearance(1);
    return true;
}

// Direct caller 0x544a50 proves four stack arguments and byte success.
// Retail rejects alignment -1, selects a town prototype, tests placement,
// constructs a 0x28-byte object and sets the zone's primary town position.
// Mac 0x2490a4..0x2490c4 subtracts the trigger cell's x and y from the
// chosen position. SoD reads the trigger once, subtracts x then y,
// and reuses the chosen position for the entrance and path clearance.
// Mac 0x248e34..0x248e88 loads the template zone and copies the level
// position before constructing the candidate vector, then reads the zone
// index through that template pointer.
VA(0x00545250, 0x324)
MAC_ADDRESS(0x248e00, 0x3b4)
OD_ADDRESS(0x618a40, 0x373)
bool type_random_map_generator::tryPlacePrimaryTown(
    TRmgZone* zone, int alignment, int player, unsigned char hasFort)
{
    if (alignment == eTownNeutral)
        return false;
    TRmgTemplateZone* slot = zone->getTemplateZone();
    TRmgMapPosition nearby;
    TRmgMapPosition position = zone->getLevelPosition();
    TRmgZoneBounds bounds;
    std::vector<TRmgMapPosition> candidates;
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
            if (getMapItem(nearby)->getZone() != zoneIndex)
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
    addObject(town, position);
    TTilePoint trigger = prototype->getTriggerLoc();
    position.m_x -= trigger.x();
    position.m_y -= trigger.y();
    zone->setPrimaryTownEntrance(position);
    m_roadTargets.push_back(position);
    ++position.m_y;
    m_map.getMapItem(position)->setPathClearance(1);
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
// Written as the /Od SoD 3.1 game has it (0x618ed0): the zone is not const
// (it calls the non-const getTemplateZone()) and the map's strength is the
// left operand of the sum (lea [map + zone - 3]).
MAC_ADDRESS(0x2491b4, 0x60)
int type_random_map_generator::getZoneGuardValue(TRmgZone* zone, int value) const
{
    int strength = zone->getTemplateZone()->m_monsterStrength;
    if (!strength)
        return 0;
    strength = m_monsterStrength + strength - RMG_ZONE_MONSTERS_AVERAGE;
    if (strength > RMG_STRONGEST_GUARD_STRENGTH) strength = RMG_STRONGEST_GUARD_STRENGTH;
    if (strength < 0) strength = 0;
    return getRmgGuardValue(value, strength);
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
// Written as the /Od SoD 3.1 game has it (0x618f60): locals up front in
// that frame order, the properties through getProperties(), the bounds
// through getBounds(), the outline cells through the position-plus-offset
// operator, one distance local for the squared distance and the cell's
// score, one index for the outline and the pick. Map editor 99.19 -> 100;
// the game stays exact.
// Mac's outline loop (0x249438..0x249518) translates through
// operator+(TRmgMapPosition, TRmgPoint) and looks the cell up by position;
// that expansion costs the editor 104 inline budget, so its third clear()
// expands where retail keeps the call (93.10). Byte-flat in the game.
// The three _Destroy calls fold to the retail artifact-vector ret-8 body.
VA(0x00545580, 0x401)
MAC_ADDRESS(0x249214, 0x46c)
VA_AT(h3maped, 0x004a9641, 0x2d0)
OD_ADDRESS(0x618f60, 0x4a4)
bool type_random_map_generator::placeMineSite(type_object* object,
    TRmgZone* zone, bool startingMine, int spacing)
{
    type_object_type_link* properties = object->getProperties();
    TObjectType* prototype = properties->m_prototype;
    std::vector<TRmgMapPosition> candidates;
    TRmgZoneBounds bounds = zone->getBounds();
    TRmgMapPosition position;
    TRmgMapPosition nearby;
    TRmgMapItem* item;
    TRmgTemplateZone* templateZone = zone->getTemplateZone();
    int zoneIndex = templateZone->m_zoneIndex;
    int bestObstacleFillCount = 0;
    int obstacleFillCount = 0;
    unsigned int index;
    int bestDistance = RMG_STARTING_MINE_MAXIMUM_SQUARED_DISTANCE;
    // Candidate anchors are compared with the town entrance translated by
    // the mine trigger.
    TRmgMapPosition targetAnchor;
    int distance;
    if (startingMine) {
        TTilePoint trigger = prototype->getTriggerLoc();
        targetAnchor = zone->getPrimaryTownEntrance();
        targetAnchor.m_x += trigger.x();
        targetAnchor.m_y += trigger.y();
    }
    bounds.m_minimumY += prototype->getHeight() - 1;
    bounds.m_minimumX += prototype->getWidth() - 1;
    position.m_z = zone->getLevelPosition().m_z;
    properties->buildOutline();
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            item = getMapItem(position);
            if (item->getZone() != zoneIndex)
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
            distance = item->getObjectDistance();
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
                item = m_map.getMapItem(nearby);
                if (item->isPassable() && item->hasObstacleFill())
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
    type_object_type_link* properties;
    std::vector<type_object_type_link*> candidates;
    TObjectType* prototype;
    int terrain = zone->getTerrain();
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
    value = getZoneGuardValue(zone, value);
    TRmgMapPosition entrance = mine->getPosition();
    TTilePoint trigger = prototype->getTriggerLoc();
    entrance.m_x -= trigger.x();
    entrance.m_x += 0;
    entrance.m_y = entrance.m_y + 1 - trigger.y();
    m_map.getMapItem(entrance)->setPathClearance(1);
    if (value > 0)
        placeGuard(value, entrance);
    TRmgZoneBounds bounds;
    int placed = 0;
    TRmgMapPosition position;
    type_object_type_link* resourceProperties = selectObjectPrototype(terrain, RESOURCE, resource);
    if (!resourceProperties)
        return true;
    entrance = mine->getPosition();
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
            addObject(new type_resource_lump(resourceProperties), position);
        }
    }
    return true;
}

// Written as the /Od SoD 3.1 game has it (0x619c30): the locals declared
// first in that frame order, each density read in place.
VA(0x00545E60, 0xFA)
MAC_ADDRESS(0x249c8c, 0x1c4)
void type_random_map_generator::placeExtraMines(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->getTemplateZone();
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

// Written as the /Od SoD 3.1 game has it (0x619e60): the locals declared
// first in that frame order.
VA(0x00545F60, 0xD6)
MAC_ADDRESS(0x249e50, 0x110)
void type_random_map_generator::placeMines()
{
    int resource;
    int mine;
    unsigned int index;
    TRmgZone* zone;
    TRmgTemplateZone* slot;
    bool startingMine;
    for (index = 0; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        slot = zone->getTemplateZone();
        for (resource = 0; resource <= GOLD; ++resource) {
            startingMine = false;
            if ((resource == WOOD || resource == ORE)
                && (slot->m_kind == RMG_TEMPLATE_HUMAN || slot->m_kind == RMG_TEMPLATE_COMPUTER)
                && zone->hasPrimaryTown())
                startingMine = true;
            for (mine = 0; mine < slot->m_mineCounts[resource]; ++mine) {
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
// SoD 3.1 calls getRecommendedTerrainMask at 0x61a0ae and the const
// subscript at 0x61a0b5. The editor's /O1 budget would keep a further
// isRecommendedTerrain wrapper out of line.
// Naming the selected pointer is neutral and named random indices/counts
// are lower: preserve the direct result expression.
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
// Written as the /Od SoD 3.1 game has it (0x61a1a0): it keeps the template
// zone in a local, declares every scan local up front, uses one index for
// both loops, counts the weight down in totalWeight, and reads both counts
// and the footprint through getObjectType, getObjectCount and a local.
VA(0x00546190, 0x385)
MAC_ADDRESS(0x24a190, 0x3f4) // anchor-callee 0x546572/0x546663; thiscall, ret 0x28
type_object* type_random_map_generator::createTreasureObject(TRmgZone* zone,
    int minimum, int maximum, int* value, bool primary,
    bool allowLinkedPlacement, bool compact,
    TRmgMapPosition position)
{
    TRmgTemplateZone* templateZone = zone->getTemplateZone();
    int zoneIndex = templateZone->m_zoneIndex;
    unsigned int index;
    int totalWeight = 0;
    type_treasure_def* definition;
    type_object_type_link* candidate;
    std::vector<type_treasure_def*> candidates;
    std::vector<type_object_type_link*> properties;
    int objectValue;
    int objectType;
    int bestValuePerCell = 0;
    int occupied;
    int valuePerCell;
    for (index = 0; index < m_objectGenerators.size(); ++index) {
        definition = m_objectGenerators[index];
        objectType = definition->getObjectType();
        if (!primary && akAdvObjectTypeTraits[objectType].m_stopOnTrigger
            && !akAdvObjectTypeTraits[objectType].m_clearedOnVisit)
            continue;
        if (!allowLinkedPlacement && definition->requiresLinkedPlacement())
            continue;
        if (m_objectCountByType[objectType] >= g_rmgMapCountLimits[objectType])
            continue;
        if (zone->getObjectCount(static_cast<TAdventureObjectType>(objectType))
            >= g_rmgZoneCountLimits[objectType])
            continue;
        objectValue = definition->getValue(zone, this);
        if (objectValue < 0 || objectValue < minimum || objectValue > maximum)
            continue;
        candidate = selectObjectPrototype(
            zone->getTerrain(), definition->getObjectType(), definition->getSubtype());
        if (!candidate)
            continue;
        if (position.m_x >= 0
            && m_map.isPlacementBlocked(candidate, position, zoneIndex, RMG_REJECT_OBSTACLE_ENTRANCES))
            continue;
        if (compact) {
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
        totalWeight += definition->getDensity();
        candidates.push_back(definition);
        properties.push_back(candidate);
    }
    if (!candidates.size())
        return NULL;
    totalWeight = rand() % totalWeight;
    for (index = 0; index < candidates.size(); ++index) {
        totalWeight -= candidates[index]->getDensity();
        if (totalWeight < 0)
            break;
    }
    definition = candidates[index];
    *value = definition->getValue(zone, this);
    return definition->generate(properties[index], this, zone);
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
// phases, in r30), and the centered anchor is a TRmgPoint (no level store).
// Written as the /Od SoD 3.1 game has it (0x61a740): every attempt passes a
// constructed TRmgMapPosition(-1, -1, -1) temporary, the anchor is declared
// once the first object exists, and the map size comes from its accessors.
// A hoisted position cleared only on the third failed fit measured h3maped
// 97.84.
VA(0x00546520, 0x1B6)
MAC_ADDRESS(0x24a584, 0x22c) // anchor-callee 0x54678a; thiscall, ret 0x10
VA_AT(h3maped, 0x004aa1db, 0x179)
int type_random_map_generator::fillTreasureGroup(TRmgZone* zone,
    TRmgTreasureGroup* group, bool compact, int value)
{
    type_object* object;
    int remainder;
    int objectValue = 0;
    int total = 0;
    int attempts;
    int creationAttempts;
    for (attempts = 0; attempts < RMG_TREASURE_ATTEMPTS; ++attempts) {
        object = createTreasureObject(zone, value / 4, value, &objectValue,
            true, true, compact, TRmgMapPosition(-1, -1, -1));
        if (object)
            break;
    }
    if (!object)
        return 0;
    TRmgPoint position;
    TObjectType* prototype = object->getProperties()->m_prototype;
    position.m_x = (group->m_map.get_width() + prototype->getWidth()) / 2;
    position.m_y = (group->m_map.get_height() + prototype->getHeight()) / 2;
    group->addObject(object, position);
    total += objectValue;
    while (total < value) {
        remainder = value - total;
        if (remainder < RMG_TREASURE_MINIMUM_REMAINDER && remainder < total / 2)
            break;
        for (attempts = 0; attempts < RMG_TREASURE_ATTEMPTS; ++attempts) {
            for (creationAttempts = 0; creationAttempts < RMG_TREASURE_ATTEMPTS;
                 ++creationAttempts) {
                object = createTreasureObject(zone, remainder / 4, 5 * remainder / 4,
                    &objectValue, false, true, compact, TRmgMapPosition(-1, -1, -1));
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
// Written as the /Od SoD 3.1 game has it (0x61aa30): one value slot holds
// the drawn target and then the filled total; the draw is an if/else.
VA(0x005466E0, 0x253)
MAC_ADDRESS(0x24a7b0, 0x110) // anchor-callee 0x547594/0x54768c; thiscall, ret 0x14
bool type_random_map_generator::assembleTreasureGroup(TRmgZone* zone,
    TRmgTreasureGroup* group, bool compact, int minimum, int maximum)
{
    group->reset();
    int value;
    if (maximum <= minimum)
        value = maximum;
    else
        value = rand() % (maximum - minimum) + minimum;
    value = fillTreasureGroup(zone, group, compact, value);
    if (!value)
        return false;
    int guardValue = getZoneGuardValue(zone, value);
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

VA_COMPGEN(0x00404200, 0x209, VECTOR_INSERT, Int)

// The second overload returns an iterator (int*) rather than void.
VA_COMPGEN(0x00422F50, 0x1B1, VECTOR_INSERT_SINGLE, Int)

VA_COMPGEN(0x004347A0, 0x32E, VECTOR_INSERT, TRmgMapPosition)

VA_COMPGEN(0x0054C3F0, 0x21C, VECTOR_INSERT_SINGLE, TRmgMapPosition)

VA_COMPGEN(0x0054DD60, 0x15, STD_CONSTRUCT, TRmgMapPosition)

VA_COMPGEN(0x0054C730, 0x1DD, VECTOR_INSERT_SINGLE, type_obstacle_weight)

VA_COMPGEN(0x0054C940, 0x23, VECTOR_DESTROY, type_obstacle_weight)

VA_COMPGEN(0x0054D8B0, 0x38, VECTOR_UCOPY, type_obstacle_weight)

VA_COMPGEN(0x0054D8F0, 0x29, VECTOR_UFILL, type_obstacle_weight)

VA_COMPGEN(0x0054DD80, 0x104, STD_CONSTRUCT, type_obstacle_weight)

// The retained insertion calls these value-assignment loops. Both traverse
// 0x4c-byte rules with the two owned vectors at +0x2c and +0x3c.
VA_COMPGEN(0x0054DA20, 0x19F, STD_FILL, type_obstacle_weight)

VA_COMPGEN(0x0054DBC0, 0x1A0, STD_COPY_BACKWARD, type_obstacle_weight)

VA_COMPGEN(0x0054C970, 0x22F, VECTOR_INSERT_SINGLE, type_zone_connection)

VA_COMPGEN(0x005157D0, 0x1B, CLASS_CTOR, vector)

VA_COMPGEN(0x00536BA0, 0x18, DEFAULT_CTOR_CLOSURE, vector)

VA_COMPGEN(0x00536B60, 0x3D, IMPLICIT_DTOR, type_obstacle_weight)
MAC_COMPGEN_ADDRESS(0x235010, 0x84, IMPLICIT_DTOR, type_obstacle_weight)

// The recovered generator-base constructor's exception cleanup naturally
// retains the value-vector destructor. Its 0x4c-stride loop and calls to
// type_obstacle_weight::~type_obstacle_weight distinguish it from
// the separate pointer-vector destructor emitted by the rule loader.
VA_COMPGEN(0x0054C170, 0x38, VECTOR_DTOR, type_obstacle_weight)

VA_COMPGEN(0x0054C1B0, 0x23, VECTOR_SIZE, type_zone_connection)

VA_COMPGEN(0x0054CD70, 0x3D, VECTOR_ERASE, TRmgPoint)

// The neighboring 12-byte position worklist retains the same single-element
// erase specialization with TRmgMapPosition's three-dword copy loop.
VA_COMPGEN(0x0054C610, 0x53, VECTOR_ERASE, TRmgMapPosition)

// The reader's two resize shrink arms retain this int-vector erase.
// All 51 raw bytes agree; no calls or data relocations remain unresolved.
VA_COMPGEN(0x0054CDB0, 0x33, VECTOR_ERASE, Int)

VA_COMPGEN(0x0054CDF0, 0x1D3, VECTOR_INSERT, bool)

VA_COMPGEN(0x0054CFD0, 0x2F, VECTOR_ERASE, bool)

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
// translation. Both copy-backs store the saved byte (Mac 0x24ac28, retail
// +0x225).
// Written as the /Od SoD 3.1 game has it (0x61ab70, byte-equal at /Od):
// the locals up front in its frame order, one index and one object pointer
// for both object loops, the placed position written out (object position
// plus the offset, the offset's level) into a named position that the
// cell loop reuses for position + point, the extents through get_width()
// and get_height(). Both images are exact (game 99.87, editor 99.91 in the
// earlier shape; 93.50 / 90.77 with this one before the cell's cost words
// and the offsets' vector type were recovered).
VA(0x005469B0, 0x2B4)
MAC_ADDRESS(0x24a8c0, 0x44c) // anchor-callee 0x547330; thiscall, ret 0x10
VA_AT(h3maped, 0x004aa3e9, 0x21a)
OD_ADDRESS(0x61ab70, 0x2ea)
void type_random_map_generator::commitTreasureGroup(TRmgTreasureGroup* group,
    TRmgMapPosition position)
{
    unsigned int index;
    type_object* object;
    TRmgMapPosition placedPosition;
    TRmgMapItem* source;
    TRmgMapItem* destination;

    group->m_position = position;
    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        placedPosition = object->getPosition();
        placedPosition.m_x += position.m_x;
        placedPosition.m_y += position.m_y;
        placedPosition.m_z = position.m_z;
        addObject(object, placedPosition);
    }

    TRmgVector point;
    TRmgZoneBounds bounds;
    unsigned char obstacleFill;
    unsigned char pathClearance;
    bounds.m_minimumX = max(0, -position.m_x);
    bounds.m_minimumY = max(0, -position.m_y);
    bounds.m_maximumX = min(group->m_map.get_width(), m_map.get_width() - position.m_x);
    bounds.m_maximumY = min(group->m_map.get_height(), m_map.get_height() - position.m_y);
    for (point.m_y = bounds.m_minimumY; point.m_y < bounds.m_maximumY; ++point.m_y) {
        for (point.m_x = bounds.m_minimumX; point.m_x < bounds.m_maximumX; ++point.m_x) {
            placedPosition = position + point;
            destination = m_map.getMapItem(placedPosition);
            obstacleFill = destination->hasObstacleFill();
            pathClearance = destination->hasPathClearance();
            source = group->m_map.getMapItem(point.m_x, point.m_y);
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
    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        object->completePlacement();
    }
}

// Complete-only fit test: group, three-coordinate offset, owning zone.
// Returns AL; its cell and object filters are retained independently.
// Mac 0x24b0c8/0x24b1cc preserves two land-predicate results; native
// 0x24ae00..0x24ae58 translates the copied position by the guard offset.
// Written as the /Od SoD 3.1 game has it (0x61af20, byte-equal at /Od):
// the locals in its frame order (the bounds copy and the scan vector up
// front, the scan position after the object loop, the trigger cell and the
// direction range after the guard block), each object's placed position
// written out, one object pointer reused for the last object, one source
// and one destination cell pointer, the water and walkable tests as
// separate continues, the outline's entrance policy passed as the
// expression itself. Both images are exact (game 99.91, editor 99.84 in
// the earlier fitted shape).
VA(0x00546C70, 0x452)
MAC_ADDRESS(0x24ad0c, 0x6cc) // anchor-callee 0x54721c; thiscall, ret 0x14
VA_AT(h3maped, 0x004aa603, 0x3b4)
OD_ADDRESS(0x61af20, 0x617)
bool type_random_map_generator::canPlaceTreasureGroup(TRmgTreasureGroup* group,
    TRmgMapPosition position, TRmgZone* zone)
{
    unsigned int index;
    type_object* object;
    TRmgMapPosition workingPosition;
    TRmgZoneBounds bounds = group->m_bounds;
    TRmgMapItem* source;
    TRmgMapItem* destination;
    TRmgVector point;
    int zoneIndex = zone->getTemplateZone()->m_zoneIndex;

    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        workingPosition = object->getPosition();
        workingPosition.m_x += position.m_x;
        workingPosition.m_y += position.m_y;
        workingPosition.m_z = position.m_z;
        if (m_map.isPlacementBlocked(object->getProperties(), workingPosition, zoneIndex,
                RMG_REJECT_OBSTACLE_ENTRANCES))
            return false;
    }

    TRmgMapPosition scanPosition;
    if (group->m_hasGuard) {
        workingPosition = position + group->m_guardPosition;
        if (workingPosition.m_x < 1 || workingPosition.m_x + 1 >= m_map.get_width()
            || workingPosition.m_y < 1 || workingPosition.m_y + 1 >= m_map.get_height())
            return false;
        scanPosition.m_z = workingPosition.m_z;
        for (scanPosition.m_x = workingPosition.m_x - 1; scanPosition.m_x <= workingPosition.m_x + 1; ++scanPosition.m_x) {
            for (scanPosition.m_y = workingPosition.m_y - 1; scanPosition.m_y <= workingPosition.m_y + 1; ++scanPosition.m_y) {
                destination = m_map.getMapItem(scanPosition);
                if (!destination->isObjectEntrance())
                    continue;
                if (destination->getObject(0)->getProperties()->m_prototype->getType() == MONSTER)
                    return false;
            }
        }
    }

    TTilePoint triggerCell;
    TObjectType* prototype;
    int objectType;
    int direction;
    int firstDirection = 0;
    int lastDirection = RMG_DIRECTION_COUNT;
    bool waterZone = zone->getTerrain() == eTerrainWater;
    object = group->m_objects.back();
    prototype = object->getProperties()->m_prototype;
    objectType = prototype->getType();
    triggerCell = prototype->getTriggerLoc();
    workingPosition = object->getPosition();
    workingPosition.m_x -= triggerCell.x();
    workingPosition.m_y -= triggerCell.y();
    workingPosition.m_z = position.m_z;
    if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection) {
        firstDirection = RMG_DIRECTION_SOUTH_EAST;
        lastDirection = RMG_DIRECTION_SOUTH_WEST + 1;
    }
    for (direction = firstDirection; direction < lastDirection; ++direction) {
        scanPosition = workingPosition + g_rmgDirections[direction];
        source = group->m_map.getMapItem(scanPosition.m_x, scanPosition.m_y);
        if (!source->hasPathClearance() || !source->isPassable() || source->isObjectEntrance()
            || !source->isPlacementOutline())
            continue;
        scanPosition.m_x += position.m_x;
        scanPosition.m_y += position.m_y;
        if (scanPosition.m_x < 0 || scanPosition.m_x >= m_map.get_width()
            || scanPosition.m_y < 0 || scanPosition.m_y >= m_map.get_height())
            continue;
        destination = m_map.getMapItem(scanPosition);
        if ((destination->getLandType() == eTerrainWater) != waterZone)
            continue;
        if (destination->isPassable() && !destination->isObjectEntrance()
            && destination->hasPathClearance())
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
            source = group->m_map.getMapItem(point.m_x, point.m_y);
            if (source->hasPathClearance())
                continue;
            workingPosition = position + point;
            if (workingPosition.m_x >= m_map.get_width() || workingPosition.m_y >= m_map.get_height())
                continue;
            destination = m_map.getMapItem(workingPosition);
            if (destination->isObjectEntrance())
                return false;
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
// Written as the /Od SoD 3.1 game has it (0x61b6f0, byte-equal at /Od /ZI
// but for the centre's type, a TRmgVector there): locals up front in that
// frame order (the template zone and the centre position named), the zone
// bounds through getBounds(), the cell through its accessors and three
// separate continue tests. Editor 98.58 -> 100; the game stays exact.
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
OD_ADDRESS(0x61b6f0, 0x2d6)
bool type_random_map_generator::placeTreasureGroup(TRmgTreasureGroup* group,
    TRmgZone* zone, int spacing)
{
    TRmgTemplateZone* templateZone = zone->getTemplateZone();
    int zoneIndex = templateZone->m_zoneIndex;
    std::vector<TRmgMapPosition> candidates;
    unsigned int selected;
    TRmgZoneBounds bounds = zone->getBounds();
    TRmgZoneBounds groupBounds = group->m_bounds;
    TRmgVector center;
    TRmgMapPosition position;
    TRmgMapPosition centerPosition;
    TRmgMapItem* item;
    position.m_z = zone->getLevelPosition().m_z;
    bounds.m_maximumX -= groupBounds.m_maximumX - 1;
    bounds.m_maximumY -= groupBounds.m_maximumY - 1;
    bounds.m_minimumX -= groupBounds.m_minimumX;
    bounds.m_minimumY -= groupBounds.m_minimumY;
    center.m_x = (groupBounds.m_maximumX + groupBounds.m_minimumX) / 2;
    center.m_y = (groupBounds.m_maximumY + groupBounds.m_minimumY) / 2;
    for (position.m_y = bounds.m_minimumY; position.m_y < bounds.m_maximumY; ++position.m_y) {
        for (position.m_x = bounds.m_minimumX; position.m_x < bounds.m_maximumX; ++position.m_x) {
            centerPosition = position + center;
            item = m_map.getMapItem(centerPosition);
            if (item->getZone() != zoneIndex)
                continue;
            if (item->getObjectDistance() < spacing)
                continue;
            if (!canPlaceTreasureGroup(group, position, zone))
                continue;
            if (item->getObjectDistance() > spacing) {
                spacing = item->getObjectDistance();
                candidates.clear();
            }
            candidates.push_back(position);
        }
    }
    if (candidates.size() == 0)
        return false;
    selected = rand() % candidates.size();
    position = candidates[selected];
    commitTreasureGroup(group, position);
    return true;
}

// SoD 0x61bb03 and 0x61bc47 test the two band limits directly. The band
// loops and both placement retries share the index at [ebp-0xa0].
// getTerrain at 0x61bb9c selects the spacing formula. Mac 0x24b844 clears
// the counts with memset.
VA(0x00547360, 0x460)
MAC_ADDRESS(0x24b6e8, 0x358)
VA_AT(h3maped, 0x004aab7e, 0x210)
OD_ADDRESS(0x61ba80, 0x454)
void type_random_map_generator::placeZoneTreasures(TRmgZone* zone)
{
    TRmgTemplateZone* slot = zone->getTemplateZone();
    TRmgTreasureGroup group;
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
    if (zone->getTerrain() == eTerrainWater)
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
                if (placeTreasureGroup(&group, zone, spacing))
                    break;
                group.discard();
            }
        }
        if (index < RMG_TREASURE_ATTEMPTS)
            continue;
        for (index = 0; index < RMG_TREASURE_ATTEMPTS; ++index) {
            if (assembleTreasureGroup(zone, &group, true, slot->m_treasure[selected].m_minimum,
                    slot->m_treasure[selected].m_maximum)) {
                if (placeTreasureGroup(&group, zone, spacing))
                    break;
                group.discard();
            }
        }
        if (index == RMG_TREASURE_ATTEMPTS)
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
    for (unsigned int index = 0; index < m_zones.size(); ++index) {
        TRmgZone* zone = m_zones[index];
        if (zone->hasPrimaryTown()) {
            ++m_primaryTownZoneCountsByAlignment[zone->getAlignment()];
            ++m_primaryTownZoneCount;
        }
    }
}

// The river and road callers share the invalid-predecessor constructor,
// GetMapItem(0, 0), and whole-map cost reset. This ordinary helper preserves
// those source calls; retail expands both in createRoads but retains them at
// createRiverToJoin +0x2f/+0x3d. RMG has no Dreamcast counterpart, so the
// role name and linkage remain inferred from retail callers.
// Written as the /Od SoD 3.1 game has it (0x61c160, byte-equal at /Od):
// the count declared first, the product of the three map accessors (Mac
// 0x24bb78..0x24bb8c multiplies width by height, then by the level count)
// and each cell reset through setMovementCost(32000, position). The
// earlier width and height locals and the reset helper (cost 118) were
// fitted to the river callers; this body costs 110 and, with the folded
// cost words, keeps createRoads and both river searches exact.
MAC_ADDRESS(0x24bb68, 0x78)
void type_random_map_generator::resetMovementCosts()
{
    int mapItemCount;
    TRmgMapPosition resetPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION);
    TRmgMapItem* mapItem = m_map.getMapItem(0, 0);
    mapItemCount = m_map.get_width() * m_map.get_height() * m_map.getNumberLevels();
    while (mapItemCount--) {
        mapItem->setMovementCost(RMG_UNREACHED_COST, resetPosition);
        ++mapItem;
    }
}

// Complete's road-target pass at 0x548290 invokes this flood once for each
// prospective source.  Retail proves the source-level worklist shape: two
// parallel vectors sorted by descending cost, special transitions through
// one-way/two-way monoliths and underground gates, then eight-neighbour road
// relaxation.  The Dreamcast build has no RMG compiland, so the original
// method spelling is unavailable and the role name remains provisional.
// Written as the /Od SoD 3.1 game has it (0x61c230, byte-equal at /Od):
// every local at function scope in its frame order except the two entrance
// blocks' type and traits; one cell pointer for the current cell, the
// monolith destinations and the neighbours; the monolith tests as nested
// ifs reading the table entry each time; the water and passability tests
// as separate continues; the off-road cost first; the diagonal factor as
// `stepCost += stepCost * 2` (lea, where `*= 3` is an imul). Both images
// are exact. Retail's last insertion expands its count insert: with the
// cost words as nested records setMovementCost cost 41, a charged site,
// and that needed braced if bodies and more (root cost 1143 against 1122);
// as bitfields of the cell it costs 39, a free site, and the plain body
// (1106) fits.
VA(0x00547880, 0x7B1)
MAC_ADDRESS(0x24bbe0, 0x7e4)  // roadTargets caller + monolith vectors; retail-only
OD_ADDRESS(0x61c230, 0x73a)
void type_random_map_generator::buildRoadCostMap(TRmgMapPosition position)
{
    std::vector<TRmgMapPosition> openPositions;
    std::vector<int> openCosts;
    int positionCost;
    int nextCost;
    int stepCost;
    TRmgMapItem* mapItem;
    TRmgMapPosition nextPosition;
    int direction;
    bool currentHasRoad;
    unsigned int i;
    type_object* object;
    int subtype;

    openPositions.push_back(position);
    openCosts.push_back(0);
    mapItem = m_map.getMapItem(position);
    mapItem->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));
    while (openPositions.size() > 0) {
        position = openPositions.back();
        openCosts.pop_back();
        openPositions.pop_back();
        mapItem = m_map.getMapItem(position);
        positionCost = mapItem->getMovementCost();
        currentHasRoad = mapItem->getRoadType() != 0;
        direction = RMG_DIRECTION_COUNT;
        if (mapItem->isObjectEntrance()) {
            int objectType = mapItem->getObjectType();
            const TAdvObjectTraits& traits = akAdvObjectTypeTraits[objectType];
            if (!traits.m_approachFromAnyDirection && !traits.m_clearedOnVisit)
                direction = RMG_FIRST_NORTHERN_DIRECTION;
            switch (objectType) {
            case LITH_ONEWAY_ENTRANCE:
            case LITH_ONEWAY_EXIT:
                object = mapItem->getObject(0);
                subtype = object->getProperties()->m_prototype->getExtra();
                for (i = 0; i < m_monolithsOneWay.size(); ++i) {
                    if (m_monolithsOneWay[i]->getProperties()->m_prototype->getExtra() == subtype) {
                        nextPosition = m_monolithsOneWay[i]->getPosition();
                        nextCost = positionCost + RMG_ROAD_MONOLITH_COST;
                        mapItem = m_map.getMapItem(nextPosition);
                        if (mapItem->getMovementCost() > nextCost) {
                            mapItem->setMovementCost(nextCost, position);
                            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
                        }
                    }
                }
                break;
            case LITH_TWOWAY:
                object = mapItem->getObject(0);
                subtype = object->getProperties()->m_prototype->getExtra();
                for (i = 0; i < m_monolithsTwoWay.size(); ++i) {
                    if (m_monolithsTwoWay[i]->getProperties()->m_prototype->getExtra() == subtype) {
                        nextPosition = m_monolithsTwoWay[i]->getPosition();
                        nextCost = positionCost + RMG_ROAD_MONOLITH_COST;
                        mapItem = m_map.getMapItem(nextPosition);
                        if (mapItem->getMovementCost() > nextCost) {
                            mapItem->setMovementCost(nextCost, position);
                            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
                        }
                    }
                }
                break;
            case UNDERGROUND_GATE:
                nextPosition = position;
                nextPosition.m_z = 1 - position.m_z;
                mapItem = m_map.getMapItem(nextPosition);
                nextCost = positionCost + RMG_ROAD_GATE_COST;
                if (nextCost < mapItem->getMovementCost()) {
                    mapItem->setMovementCost(nextCost, position);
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
            mapItem = m_map.getMapItem(nextPosition);
            if (mapItem->getLandType() == eTerrainWater)
                continue;
            if (!mapItem->isPassable())
                continue;
            if (mapItem->isObjectEntrance()) {
                int objectType = mapItem->getObjectType();
                const TAdvObjectTraits& traits = akAdvObjectTypeTraits[objectType];
                if (traits.m_stopOnTrigger && !traits.m_clearedOnVisit)
                    continue;
                if (!traits.m_approachFromAnyDirection && !traits.m_clearedOnVisit
                    && direction > RMG_DIRECTION_EAST && direction < RMG_DIRECTION_WEST)
                    continue;
            }
            if (!currentHasRoad || !mapItem->getRoadType())
                stepCost = RMG_ROAD_OFF_ROAD_COST;
            else
                stepCost = RMG_ROAD_ALONG_ROAD_COST;
            if (direction & 1)
                stepCost += stepCost * 2;
            nextCost = positionCost + stepCost;
            if (nextCost >= mapItem->getMovementCost())
                continue;
            mapItem->setMovementCost(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);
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
// SoD 0x61cb40 reads movement costs and previous tiles through the item
// accessors. Both TTilePoints take the coordinates directly.
VA(0x00548040, 0x244)
MAC_ADDRESS(0x24c3c4, 0x2bc) // anchor-callee 0x548408 + adapter/painter vtables; retail-only
OD_ADDRESS(0x61cb40, 0x2e3)
bool type_random_map_generator::paintRoad(TRmgMapPosition position, int roadType)
{
    TRmgMapItem* item;
    TRmgMapPosition previous;
    bool painted = false;
    while (1) {
        int level = position.m_z;
        type_random_map levelMap(m_map.getMapItem(0, 0, level),
            m_map.get_width(), m_map.get_height());
        previous = position;
        while (1) {
            item = m_map.getMapItem(position);
            if (item->getRoadType() != roadType)
                break;
            if (item->getMovementCost() == 0)
                return painted;
            previous = position;
            position = item->getPreviousTile();
        }
        if (position.m_z == level) {
            position = previous;
            type_road_map adapter(&levelMap);
            TRoadPlacementOp painter(
                &adapter, roadType, TTilePoint(position.m_x, position.m_y));
            painted = true;
            while (1) {
                item = m_map.getMapItem(position);
                if (item->getMovementCost() == 0)
                    return painted;
                position = item->getPreviousTile();
                if (position.m_z != level)
                    break;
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

// Retail 0x549c98 connects every ordered target pair using one random road
// style. A successful draw changes traversal costs for subsequent targets.
// Exact with a copied destination and the shared scalar-volume reset.
// A destination reference leaves different register homes.
VA(0x00548290, 0x26E)
MAC_ADDRESS(0x24c6d4, 0x1d8)
void type_random_map_generator::createRoads()
{
    unsigned int first;
    unsigned int second;
    TRmgMapPosition source;
    TRmgMapPosition destination;
    TRmgMapItem* item;
    int roadType = rand() % RMG_ROAD_TYPE_COUNT + eRoadDirt;
#if defined(HOMM3_RMG_HOTFIX)
    for (first = 0; first + 1 < m_roadTargets.size(); ++first)
#else
    // Retail bug: with no road target, size() - 1 wraps.
    for (first = 0; first < m_roadTargets.size() - 1; ++first)
#endif
    {
        source = m_roadTargets[first];
        item = m_map.getMapItem(source);
        resetMovementCosts();
        buildRoadCostMap(source);
        for (second = first + 1; second < m_roadTargets.size(); ++second) {
            destination = m_roadTargets[second];
            item = m_map.getMapItem(destination);
            if (item->getMovementCost() > RMG_REACHED_COST_LIMIT)
                continue;
            if (paintRoad(destination, roadType)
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
// (the /O2 game folds both spellings to je).
// Written as the /Od SoD 3.1 game has it (0x61d1b0, byte-equal at /Od),
// as drawRiverToOutlet is: the locals up front in its frame order, the
// cell read through the routing accessors, the bounds and painter points
// from the position fields, the water/rock and snow tests as separate
// continues, the painter through its forwarder. Both images are exact
// (the earlier accessor-read body lost the game copy, 93.09, once the
// movement word's setter became a free site).
VA(0x00548500, 0x533)
MAC_ADDRESS(0x24c8ac, 0x588)
OD_ADDRESS(0x61d1b0, 0x4c5)
void type_random_map_generator::createRiverToJoin(TRmgMapPosition source)
{
    resetMovementCosts();

    TRmgMapPosition position;
    std::vector<TRmgMapPosition> openPositions;
    std::vector<int> openCosts;
    int positionCost;
    int nextCost;
    TRmgMapItem* mapItem;
    TRmgMapPosition nextPosition;
    int direction;
    bool sourceIsSnow;
    int riverType;

    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.getMapItem(source);
    mapItem->setMovementCost(0, TRmgMapPosition(RMG_NO_POSITION, RMG_NO_POSITION, RMG_NO_POSITION));

    if (mapItem->getLandType() == eTerrainSnow) {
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

        mapItem = m_map.getMapItem(position);
        positionCost = mapItem->getMovementCost();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nextPosition = position + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;

            mapItem = m_map.getMapItem(nextPosition);
            if (mapItem->getLandType() == eTerrainWater || mapItem->getLandType() == eTerrainRock)
                continue;
            if ((mapItem->getLandType() == eTerrainSnow) != sourceIsSnow)
                continue;

            nextCost = positionCost + (rand() & 31) + 1;
            if (mapItem->getRoadType())
                nextCost += 30;
            if (nextCost >= mapItem->getMovementCost())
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
    if (!mapItem->isRiverJoinTarget() || mapItem->getMovementCost() >= RMG_UNREACHED_COST)
        return;
#else
    // Retail bug: tests the last inspected tile, as in drawRiverToOutlet.
    if (!mapItem->isRiverJoinTarget())
        return;
#endif

    position = nextPosition;
    type_random_map levelMap(m_map.getMapItem(0, 0, position.m_z),
        m_map.get_width(), m_map.get_height());
    type_river_map mapAdapter(&levelMap);
    TRiverPlacementOp riverPainter(
        &mapAdapter, riverType, TTilePoint(position.m_x, position.m_y));

    while (mapItem->getMovementCost() > 0) {
        position = mapItem->getPreviousTile();
        mapItem = m_map.getMapItem(position);
        riverPainter(TTilePoint(position.m_x, position.m_y));
    }
}

// Retail-only coastal target test: three water cells across the shore,
// three dry entrance-free cells beside them, then four cells inland.
// Preserve retail's asymmetric x > width versus y >= height bounds check.
// The last inland cell gains a river target and an approach-direction bit.
// SoD uses one counter for all three walks. Its two operator+ calls
// construct new positions, while each step updates the position in place
// through the free operator+= at 0x61dc30. Mac 0x24d114..0x24d138
// reloads the step from the inland direction before the last translation.
VA(0x00548A40, 0x222)
MAC_ADDRESS(0x24ce88, 0x404)
OD_ADDRESS(0x61d810, 0x344)
void type_random_map_generator::markRiverCoastTarget(TRmgMapPosition position, int direction)
{
    TRmgMapPosition point;
    TRmgMapItem* item;
    TRmgVector step;
    int i;

    point = position + g_rmgDirections[(direction + 2) & 7];
    step = g_rmgDirections[(direction + 6) & 7];
    for (i = 0; i < 3; ++i) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.m_x < 0 || point.m_x >= m_map.get_width()
#else
        if (point.m_x < 0 || point.m_x > m_map.get_width()
#endif
            || point.m_y < 0 || point.m_y >= m_map.get_height())
            return;
        item = m_map.getMapItem(point);
        if (item->getLandType() != eTerrainWater)
            return;
        point += step;
    }
    point = position + g_rmgDirections[(direction + 1) & 7];
    for (i = 0; i < 3; ++i) {
#if defined(HOMM3_RMG_HOTFIX)
        if (point.m_x < 0 || point.m_x >= m_map.get_width()
#else
        if (point.m_x < 0 || point.m_x > m_map.get_width()
#endif
            || point.m_y < 0 || point.m_y >= m_map.get_height())
            return;
        item = m_map.getMapItem(point);
        if (item->getLandType() == eTerrainWater)
            return;
        if (item->isObjectEntrance())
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
        item = m_map.getMapItem(point);
        if (item->getLandType() == eTerrainWater)
            return;
        if (item->isObjectEntrance())
            return;
        point += step;
    }
    item->blockDirection(((direction + 4) & 7) >> 1);
    item->setRiverOutletTarget(true);
}

// Written as the /Od SoD 3.1 game has it (0x61dcd0): the first cell and the
// extents through the map's accessors, a non-water cell skipped by continue.
VA(0x00548C70, 0x17D)
MAC_ADDRESS(0x24d28c, 0x264)
void type_random_map_generator::markRiverOutletTargets()
{
    TRmgMapPosition position;
    TRmgMapItem* item = m_map.getMapItem(0, 0, 0);
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x, ++item) {
                if (item->getLandType() != eTerrainWater)
                    continue;
                for (int direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP)
                    markRiverCoastTarget(position, direction);
            }
        }
    }
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z) {
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y) {
            item = m_map.getMapItem(0, position.m_y, position.m_z);
            item->setRiverOutletTarget(true);
            item = m_map.getMapItem(m_map.get_width() - 1, position.m_y, position.m_z);
            item->setRiverOutletTarget(true);
        }
        for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
            item = m_map.getMapItem(position.m_x, 0, position.m_z);
            item->setRiverOutletTarget(true);
            item = m_map.getMapItem(position.m_x, m_map.get_height() - 1, position.m_z);
            item->setRiverOutletTarget(true);
        }
    }
    if (m_progress)
        m_progress->advance(1000);
}

// The view-map constructor takes the fourth level-count argument retained by
// Mac 0x24db6c/0x24dba8 (its single-plane default emits identical bytes).
// The river delta is placed at a translated outlet: Mac 0x24dd44..0x24ddac
// copies the outlet and an 8-byte offset entry as operator+'s by-value
// operands. The offset table is therefore a TRmgVector array (a class with
// a constructor and no destructor: VC6 registers the bare-`ret` atexit
// callback 0x549790).
// Written as the /Od SoD 3.1 game has it (0x61dfa0, byte-equal at /Od /ZI):
// the locals declared up front in that frame order, one index for the
// opposite side and the delta choice, the bounds tested in place, the cell
// read through TRmgMapItem's routing accessors, the delta prototype through
// getRecommendedTerrainMask's const subscript, the painter through its
// forwarder, the step's direction doubled by a shift. Both images are
// exact: retail calls the position constructor inside both operator+
// sites, expands type_object's clearPlacementMarks and bitset<10>::test,
// which takes the /Od constructor (0x5fd6f0, the point default-constructed
// and the three coordinates assigned in the body; 95.51 alone), the /Od
// resetMovementCosts and the cost words folded into the cell (2026-12-11).
// Retail 0x630000 has seven unwind actions in the same destructor order
// as the reconstructed object.
VA(0x00548DF0, 0x99F)
MAC_ADDRESS(0x24d4f0, 0xb00)  // water-wheel caller + river-delta object; retail-only
void type_random_map_generator::drawRiverToOutlet(TRmgMapPosition source)
{
    resetMovementCosts();

    TRmgMapPosition position(-1, -1, -1);
    std::vector<TRmgMapPosition> openPositions;
    std::vector<int> openCosts;
    int positionCost;
    int nextCost;
    TRmgMapItem* mapItem;
    TRmgMapPosition nextPosition;
    int direction;
    int index;
    bool sourceIsSnow;
    int riverType;

    openPositions.push_back(source);
    openCosts.push_back(0);
    mapItem = m_map.getMapItem(source);
    mapItem->setMovementCost(0, position);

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
        positionCost = mapItem->getMovementCost();
        for (direction = 0; direction < RMG_DIRECTION_COUNT; direction += RMG_CARDINAL_DIRECTION_STEP) {
            nextPosition = position + g_rmgDirections[direction];
            if (nextPosition.m_x < 0 || nextPosition.m_x >= m_map.get_width()
                || nextPosition.m_y < 0 || nextPosition.m_y >= m_map.get_height())
                continue;

            mapItem = m_map.getMapItem(nextPosition);
            if (mapItem->getLandType() == eTerrainWater || mapItem->getLandType() == eTerrainRock)
                continue;
            if (mapItem->isNearRiver())
                continue;
            if ((mapItem->getLandType() == eTerrainSnow) != sourceIsSnow)
                continue;

            nextCost = positionCost + (rand() & 31) + 1;
            if (mapItem->getRoadType())
                nextCost += 30;
            if (nextCost >= mapItem->getMovementCost())
                continue;

            // The side of the next cell facing this one (cardinal steps).
            index = (direction + 4) & 7;
            index >>= 1;
            if ((1 << index) & mapItem->getBlockedDirections())
                continue;

            mapItem->setMovementCost(nextCost, position);
            insertRmgWorkItem(openPositions, openCosts, nextPosition, nextCost);

            if (mapItem->isRiverOutletTarget()) {
                openPositions.clear();
                break;
            }
        }
    }

#if defined(HOMM3_RMG_HOTFIX)
    // Draw only to an outlet target the search reached.
    if (!mapItem->isRiverOutletTarget() || mapItem->getMovementCost() >= RMG_UNREACHED_COST)
        return;
#else
    // Retail bug: tests the last inspected tile, even an unreached one.
    if (!mapItem->isRiverOutletTarget())
        return;
#endif

    position = nextPosition;
    mapItem->setRiverOutletTarget(true);

    type_random_map levelMap(m_map.getMapItem(0, 0, position.m_z),
        m_map.get_width(), m_map.get_height(), 1);
    type_river_map mapAdapter(&levelMap);
    TRiverPlacementOp riverPainter(
        &mapAdapter, riverType, TTilePoint(position.m_x, position.m_y));

    if (mapItem->getBlockedDirections()) {
        int prototypeIndex;
        TObjectType* prototype;
        type_object* riverDelta;
        int landType;
        for (direction = 0; direction < RMG_CARDINAL_DIRECTION_COUNT; ++direction) {
            if (mapItem->getBlockedDirections() & (1 << direction))
                break;
        }

        // Each cardinal approach places the delta at a fixed offset from
        // the outlet. Mac 0x24dc20 stores the same four points. Only the
        // initializer writes them. The method and table names are provisional
        // (docs/vc6/anonymous-namespace-names.md, random_map.cpp).
        DATA_COMPGEN_GUARD(0x0069d59c, offsetByDirectionGuard, offsetByDirection)

        VA_COMPGEN(0x00549790, 0x1, STATIC_DTOR, offsetByDirection)
        DATA(0x0069ce28)
        static const TRmgVector offsetByDirection[4] = {
            TRmgVector(4, 1),
            TRmgVector(1, 4),
            TRmgVector(-2, 1),
            TRmgVector(1, -2)
        };

        if (sourceIsSnow)
            index = g_rmgSnowRiverDeltaIndex[direction];
        else
            index = g_rmgLandRiverDeltaIndex[direction];
        landType = mapItem->getLandType();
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
        nextPosition = position + offsetByDirection[direction];
        addObject(riverDelta, nextPosition);

        direction <<= 1;
        nextPosition = position + g_rmgDirections[direction];
        riverPainter(TTilePoint(nextPosition.m_x, nextPosition.m_y));
        mapItem = m_map.getMapItem(nextPosition);
        mapItem->setRiverOutletTarget(true);

        riverPainter(TTilePoint(position.m_x, position.m_y));
        mapItem = m_map.getMapItem(position);
    }

    while (mapItem->getMovementCost() > 0) {
        position = mapItem->getPreviousTile();
        mapItem = m_map.getMapItem(position);
        mapItem->setRiverOutletTarget(true);
        riverPainter(TTilePoint(position.m_x, position.m_y));
    }
}

VA(0x005497A0, 0xCE)
MAC_ADDRESS(0x24dff0, 0x18c)
void type_random_map_generator::markRiverJoinTargets()
{
    unsigned int index;
    type_object* object;
    TObjectType* prototype;
    TRmgMapPosition position;
    TTilePoint offset;
    TRmgMapItem* item;
    for (index = 0; index < m_objects.size(); ++index) {
        object = m_objects[index];
        prototype = object->getProperties()->m_prototype;
        if (prototype->getType() != TERRAIN_MOUNTAIN
            && prototype->getType() != TERRAIN_LAKE
            && (prototype->getType() != MINE || prototype->getExtra() != GEMS))
            continue;
        position = object->getPosition();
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
        item = m_map.getMapItem(position);
        item->setRiverJoinTarget(true);
    }
    if (m_progress)
        m_progress->advance(1000);
}

// Written as the /Od SoD 3.1 game has it (0x61ef20): the locals declared
// first in that frame order, other objects skipped by continue.
VA(0x00549870, 0xB1)
MAC_ADDRESS(0x24e17c, 0x118)  // MAC_ABSTRACTION_FROM(tokens1:f7c5a79a55c8,82.1429): the trigger cell is Loki's TPoint<unsigned int> (queue item 36); CodeWarrior keeps the class copy in registers where retail Mac stores it to the stack (accessor and constructor spellings score the same); Windows stays exact
void type_random_map_generator::createRivers()
{
    unsigned int index;
    type_object* object;
    TObjectType* prototype;
    TRmgMapPosition position;
    TTilePoint trigger;
    markRiverJoinTargets();
    markRiverOutletTargets();
    for (index = 0; index < m_objects.size(); ++index) {
        object = m_objects[index];
        prototype = object->getProperties()->m_prototype;
        if (prototype->getType() != WATER_WHEEL)
            continue;
        trigger = prototype->getTriggerLoc();
        position = object->getPosition();
        position.m_x -= trigger.x();
        position.m_y -= trigger.y();
        createRiverToJoin(position);
        position.m_x -= 2;
        drawRiverToOutlet(position);
        if (m_progress)
            m_progress->advance(1000);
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
        if (templateZone->m_kind == RMG_TEMPLATE_HUMAN) {
            playerTowns[player] = true;
            humanTowns[player] = true;
        } else if (templateZone->m_kind == RMG_TEMPLATE_COMPUTER) {
            playerTowns[player] = true;
        }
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
// Written as the /Od SoD 3.1 game has it (0x61f0c0): one index for every
// loop and one counter for the player list and both slot scans.

VA(0x00549930, 0x37B)
MAC_ADDRESS(0x24e294, 0x41c)
bool type_random_map_generator::generate()
{
    int i;
    unsigned int selected;
    TRmgTemplateZone* slot;
    unsigned char humanSlots[RMG_PLAYER_COUNT];
    unsigned char allSlots[RMG_PLAYER_COUNT];
    int j;
    int players[RMG_PLAYER_COUNT];
    TRmgZone* currentZone;

    if (!m_templates.size())
        return false;
    selected = rand() % m_templates.size();
    m_templateName = m_templates[selected]->m_name;
    memset(humanSlots, 0, sizeof(humanSlots));
    memset(allSlots, 0, sizeof(allSlots));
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
    for (i = 0; i < RMG_PLAYER_COUNT; ++i)
        if (m_fixedHumanPlayers[i])
            players[j++] = i;
    for (i = 0; i < RMG_PLAYER_COUNT; ++i)
        if (!m_fixedHumanPlayers[i])
            players[j++] = i;
    j = 0;
    for (i = 0; i < m_humanPlayerCount; ++i) {
        while (j < RMG_PLAYER_COUNT && !humanSlots[j])
            ++j;
        allSlots[j] = 0;
        m_playerIndexMap[++j] = players[i];
    }
    j = 0;
    while (i < m_humanPlayerCount + m_computerPlayerCount) {
        while (j < RMG_PLAYER_COUNT && !allSlots[j])
            ++j;
        m_playerIndexMap[++j] = players[i];
        ++i;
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
    for (i = 0; i < m_map.getNumberLevels(); ++i)
        buildZoneBoundaries(m_templates[selected], i);
    paintZoneTerrain();
    for (i = 0; i < m_zones.size(); ++i)
        placePrimaryTown(m_zones[i]);
    for (i = 0; i < m_zones.size(); ++i)
        placeAdditionalTowns(m_zones[i]);
#if defined(HOMM3_RMG_HOTFIX)
    if (!hasPlayerTowns())
        return false;
#endif
    prepareZoneConnections();
    for (i = 0; i < m_zones.size(); ++i) {
        currentZone = m_zones[i];
        RMG_TRACE(("zone %i (%i,%i,%i) size %i",
                   currentZone->getTemplateZone()->m_zoneIndex,
                   currentZone->getLevelPosition().m_x,
                   currentZone->getLevelPosition().m_y,
                   currentZone->getLevelPosition().m_z,
                   currentZone->getScaledSize()));
        if (currentZone->getTemplateZone()->m_kind == RMG_TEMPLATE_JUNCTION
            && currentZone->getTerrain() != eTerrainWater)
            prepareJunctionZone(currentZone);
    }
    placeMines();
    countPrimaryTownZones();
    buildZoneConnectionPaths();
    for (i = 0; i < m_zones.size(); ++i) {
        placeZoneTreasures(m_zones[i]);
        if (m_progress)
            m_progress->advance(6900 / m_zones.size());
    }
    if (m_map.getNumberLevels() > 1)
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
// retail's five string cleanups, including state 1 at 0x54a81d.
// SoD 0x61f764..0x61f7ae sets a local format number before the by-value
// write. The unused player flags precede legalAlignments in the frame.
// The two arrays are cleared in reverse declaration order.
// SoD uses iterator addition by const reference for the legacy end
// (0x62ba60). Restoring that overload with operator+= drops Complete's
// writeMapHeader to 99.86 and game::GetRandomMonster to 95.93.
// The empty spell and skill masks are temporaries: h3maped retail homes the
// 28-bit mask where a named local takes a fresh slot (editor 99.88 ->
// 99.99%; the game is byte-flat).
// h3maped retail clears a fifth eight-byte player array at [ebp-0x70]
// between legalAlignments and mainTowns (memset call) and never reads it;
// the game's inline memset of it is dead and dropped. Mac 0x24eb04..0x24eb34
// likewise clears five arrays (five bzero calls). Removing it as dead
// lowered the editor to 97.10. SoD reuses [ebp-0x21c] for the description,
// zones, reverse scan and player records (0x61f923, 0x61fb00, 0x61fcb3,
// 0x61fd63). The editor keeps the index at -0x14 and generatedHumanTowns
// at -0x24. The artifact loop has its own counter.
VA(0x00549CB0, 0xE90)
MAC_ADDRESS(0x24e7d4, 0x11ac)  // GenerateRandomMap caller chain; retail-only RMG
void type_random_map_generator::writeMapHeader(TAbstractFile* outfile)
{
    // Retail bug: other versions leave the format number uninitialized.
    int version;
    switch (m_mapVersion) {
    case RMG_MAP_RESTORATION_OF_ERATHIA:
        version = 14;
        break;
    case RMG_MAP_ARMAGEDDONS_BLADE:
        version = 21;
        break;
    case RMG_MAP_SHADOW_OF_DEATH:
#if defined(HOMM3_RMG_HOTFIX)
    default:
#endif
        version = 28;
        break;
    }
    writeValue<int>(outfile, version);

    writeValue<char>(outfile, 1);

    writeValue<int>(outfile, m_map.get_width());

    writeValue<char>(outfile, m_map.getNumberLevels() > 1);

    std::string mapName(
        DATA_COMPGEN(0x00682900, rmgMapName, "Random Map"));
    writeValue<int>(outfile, mapName.length());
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
        m_map.get_width(),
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

    int index;
    for (index = 0; index < RMG_PLAYER_COUNT; ++index) {
        if (m_fixedHumanPlayers[index]) {
            strcat(
                description,
                DATA_COMPGEN(0x0066032C, rmgListSeparator, ", "));
            strcat(description, g_rmgPlayerNames[index]);
            strcat(
                description,
                DATA_COMPGEN(0x00682820, rmgIsHuman, " is human"));
        }

        if (m_townChoices[index] != -1) {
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
                // Retail 0x549fba reuses the player-index byte offset for
                // this lookup, as it does for the preceding color name.
                // Retail bug: preserve that description bug when another town was chosen.
                g_rmgTownNames[index]);
        }
    }

    writeValue<int>(outfile, strlen(description));
    outfile->write(description, strlen(description));

    writeValue<char>(outfile, 1);
    if (m_mapVersion >= 1) {
        writeValue<char>(outfile, 0);
    }

    unsigned char canBeHuman[RMG_PLAYER_COUNT];
    unsigned char canBeComputer[RMG_PLAYER_COUNT];
    unsigned char unusedPlayerFlags[RMG_PLAYER_COUNT];
    int legalAlignments[RMG_PLAYER_COUNT];
    TRmgMapPosition mainTowns[RMG_PLAYER_COUNT];
    memset(canBeHuman, 0, sizeof(canBeHuman));
    memset(canBeComputer, 0, sizeof(canBeComputer));
    memset(legalAlignments, 0, sizeof(legalAlignments));
    memset(unusedPlayerFlags, 0, sizeof(unusedPlayerFlags));
    memset(mainTowns, 0, sizeof(mainTowns));
    TRmgZone* zone;
    TRmgTemplateZone* templateZone;
    int player;
    int generatedHumanTowns = 0;
    for (index = 0; index < m_zones.size(); ++index) {
        zone = m_zones[index];
        templateZone = zone->getTemplateZone();
        if (templateZone->m_playerIndex < 0)
            continue;
        player = m_playerIndexMap[templateZone->m_playerIndex + 1];
        if (player < 0)
            continue;
        if (!zone->hasPrimaryTown())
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

        legalAlignments[player] |= 1 << zone->getAlignment();
    }

    index = RMG_PLAYER_COUNT;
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
#if defined(HOMM3_RMG_HOTFIX)
    // A player with both kinds of starting zone belongs to the human team
    // pool. The computer-only mask must agree with the counts below.
    for (index = 0; index < RMG_PLAYER_COUNT; ++index) {
        if (canBeHuman[index])
            canBeComputer[index] = false;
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
            writeValue<unsigned short>(outfile, legalAlignments[index]);
        } else {
            writeValue<unsigned char>(outfile, legalAlignments[index]);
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
            writeValue<int>(outfile, 0);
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
            bitset_begin(availableHeroes),
            std::logical_not<unsigned char>());

        writePackedBits(outfile, availableHeroes);
    } else {
        std::bitset<kNumRoEHeroes> availableHeroes;
        std::transform(m_disabledHeroes, m_disabledHeroes + kNumRoEHeroes,
            bitset_begin(availableHeroes),
            std::logical_not<unsigned char>());

        writePackedBits(outfile, availableHeroes);
    }

    if (m_mapVersion >= 1) {
        writeValue<unsigned int>(outfile, 0);
    }
    if (m_mapVersion >= 2) {
        writeValue<unsigned char>(outfile, 0);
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
            bitset_begin(disabledArtifacts),
            bitset_begin(disabledArtifacts) + kNumABArtifacts,
            bitset_begin(legacyDisabledArtifacts));

        writePackedBits(outfile, legacyDisabledArtifacts);
    }

    if (m_mapVersion >= 2) {
        writePackedBits(outfile, std::bitset<kNumSpells>());

        writePackedBits(outfile, std::bitset<kNumSecSkills>());

        for (int hero = 0; hero < kNumHeroes; ++hero)
            writeValue<char>(outfile, 0);
    }
}

// Written as the /Od SoD 3.1 game has it (0x620830): one index for the team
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
    int playersPerTeam[RMG_PLAYER_COUNT];

    for (index = 0; index < teamCount; ++index) {
        playersPerTeam[index] =
            playerCount / teamCount + (playerCount % teamCount > index);
    }

    for (index = 0; index < RMG_PLAYER_COUNT; ++index) {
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

// H3M stores each fixed 8x6 footprint in reverse row/column order, packed
// least-significant bit first. On the map that is reading order: North is up,
// numbers are bit indices, byte k holds row k and P is the object's position.
//    0  1 ..  6  7
//    8  9 .. 14 15
//   ..
//   40 41 .. 46  P   (bit 47)
// Both footprint passes restart the bit counter. Written as the /Od SoD 3.1
// game has it (0x620e40, byte-equal at /Od /ZI): the name's length(), the
// locals in that frame order, the terrain scans reusing x through Loki's
// getTerrainMask and the masks' const subscripts. Editor 99.65 -> 100; the
// game stays exact.
VA(0x0054AE30, 0x2C5)
MAC_ADDRESS(0x24f980, 0x398) // MAC_ABSTRACTION_FROM(tokens1:faace9822d6e,22.7371): retail Mac 0x24fa14..0x24fa24 maps each cell as subfic 6-y, slwi 3, subf x, addi -1, the (height - y) * width - x - 1 form of Loki's TObjectType::_getBitPos now in objecttype.h; the candidate emits that sequence with permuted bit/x/y registers. Mac comparison scores 20.5128.
VA_AT(h3maped, 0x004ad3eb, 0x255)
OD_ADDRESS(0x620e40, 0x348)
static void writeRmgObjectPrototype(TAbstractFile* outfile, TObjectType* prototype)
{
    int nameLength = prototype->getImageName().length();
    writeValue<int>(outfile, nameLength);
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
    writeValue<int>(outfile, prototype->getType());
    writeValue<int>(outfile, prototype->getExtra());
    writeValue<char>(outfile, static_cast<char>(prototype->getSlotCategory()));
    writeValue<char>(outfile, prototype->getBUnderlay());
    int reserved[4];
    memset(reserved, 0, sizeof(reserved));
    outfile->write(reserved, sizeof(reserved));
}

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
// Written as the /Od SoD 3.1 game has it (0x620990): the cells walked from
// getMapItem(0, 0) through the size accessors, one type and one index for
// all four loops, the object loops skipping with continue.
VA(0x0054ABF0, 0x235)
MAC_ADDRESS(0x24fd18, 0x350) // anchor-callee 0x54c05b + WriteMapHeader and map loops; retail-only
bool type_random_map_generator::writeMap(TAbstractFile* outfile)
{
    writeMapHeader(outfile);
    writeValue<int>(outfile, 0);
    TRmgMapPosition position;
    TRmgMapItem* item = m_map.getMapItem(0, 0);
    for (position.m_z = 0; position.m_z < m_map.getNumberLevels(); ++position.m_z)
        for (position.m_y = 0; position.m_y < m_map.get_height(); ++position.m_y)
            for (position.m_x = 0; position.m_x < m_map.get_width(); ++position.m_x) {
                item->write(outfile);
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
    writeValue<int>(outfile, prototypeCount);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[RANDOM_MONSTER][0]->m_prototype);
    writeRmgObjectPrototype(outfile, m_objectPrototypes[TERRAIN_HOLE][0]->m_prototype);
    for (type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        for (index = 0; index < m_objectPrototypes[type].size(); ++index) {
            if (static_cast<int>(m_objectPrototypes[type][index]->m_refCount) > 0)
                writeRmgObjectPrototype(outfile, m_objectPrototypes[type][index]->m_prototype);
        }
    writeValue<int>(outfile, m_objects.size());
    int objectType;
    for (type = 0; type < m_objects.size(); ++type) {
        objectType = m_objects[type]->getProperties()->m_prototype->getType();
        if (!akAdvObjectTypeTraits[objectType].m_isDecoration)
            continue;
        m_objects[type]->write(outfile, m_mapVersion);
    }
    for (type = 0; type < m_objects.size(); ++type) {
        objectType = m_objects[type]->getProperties()->m_prototype->getType();
        if (akAdvObjectTypeTraits[objectType].m_isDecoration)
            continue;
        m_objects[type]->write(outfile, m_mapVersion);
    }
    if (m_progress)
        m_progress->advance(2000);
    return writeValue<int>(outfile, 0);
}

VA(0x0054B100, 0x71)
MAC_ADDRESS(0x250068, 0xd4)
OD_ADDRESS(0x621260, 0xd3)
int type_random_map_generator::selectPrisonHero()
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
// Written as the /Od SoD 3.1 game has it (0x621370): all locals up front,
// the connection's destination in its own local, and a continue for a
// zone already as close.
VA(0x0054B180, 0x174)
MAC_ADDRESS(0x25013c, 0x210) // anchor-callee + zone/template layouts; retail-only
VA_AT(h3maped, 0x004ad6a8, 0x14f)
void type_random_map_generator::calculateQuestZoneDistances(TRmgZone* origin)
{
    unsigned int index;
    std::vector<TRmgZone*> pending;
    TRmgZone* current;
    TRmgZone* next;
    TRmgTemplateZone* slot;
    TRmgTemplateZone* destination;
    int last;
    int first;
    int middle;
    int distance;
    for (index = 0; index < m_zones.size(); ++index)
        m_zones[index]->setQuestPlacementScore(RMG_QUEST_UNREACHED_DISTANCE);
    origin->setQuestPlacementScore(0);
    pending.push_back(origin);
    while (pending.size() > 0) {
        current = pending.back();
        pending.pop_back();
        slot = current->getTemplateZone();
        distance = current->getQuestPlacementScore() + 1;
        for (index = 0; index < slot->m_connections.size(); ++index) {
            destination = slot->m_connections[index].m_destination;
            next = m_zones[destination->m_zoneIndex];
            if (next->getQuestPlacementScore() <= distance)
                continue;
            next->setQuestPlacementScore(distance);
            last = pending.size();
            first = 0;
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

// The quest-artifact worker's call at 0x54b6f4 passes its hut group and
// original zone (ret 8). Distances become randomized ascending priorities;
// junction/water/origin zones and unreachable scores are excluded. The
// final loop calls the canonical treasure-group placement with spacing 1.
// Single-element source insertion expands to retail's retained count-insert
// call; direct count insertion expands further.
// Guard scopes and all four signed/unsigned loop-index combinations are
// flat. Sharing one zone pointer across the three phases recovers the
// game's bytes. The score accessors shared with the distance relaxation
// also make the editor copy exact. A 155,520-case oracle preserves stable
// ties, exclusions, random calls, live bounds and early exit; five
// corrupted controls fail.
// Written as the /Od SoD 3.1 game has it (0x621620): the score is read
// again for each use (no distance or priority locals), each exclusion is
// its own test through getTemplateZone()/getTerrain(), and the insertion
// search is a for loop that breaks at the first higher score.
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
        if (sharedZone->getQuestPlacementScore() == 1)
            sharedZone->setQuestPlacementScore(RMG_QUEST_ADJACENT_ZONE_SCORE + rand() % RMG_QUEST_DISTANCE_SCALE);
        else
            sharedZone->setQuestPlacementScore(sharedZone->getQuestPlacementScore()
                * RMG_QUEST_DISTANCE_SCALE + rand() % RMG_QUEST_DISTANCE_SCALE);
    }
    for (index = 0; index < m_zones.size(); ++index) {
        sharedZone = m_zones[index];
        if (sharedZone == origin)
            continue;
        if (sharedZone->getTemplateZone()->m_kind == RMG_TEMPLATE_JUNCTION)
            continue;
        if (sharedZone->getQuestPlacementScore() > RMG_QUEST_MAXIMUM_SCORE)
            continue;
        if (sharedZone->getTerrain() == eTerrainWater)
            continue;
        unsigned int insertion;
        for (insertion = 0; insertion < candidates.size(); ++insertion) {
            if (sharedZone->getQuestPlacementScore() < candidates[insertion]->getQuestPlacementScore())
                break;
        }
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
// 2026-12-10: written as the /Od SoD 3.1 game has it (0x6218f0; byte-equal
// at /Od but for getPosition(), which the /Od body returns by reference):
// the disabled test as its own continue, the countdown reusing available,
// the hut through getSeerHut()/setArtifact(), the property swap through
// setProperties(), the zone through getZone() into a named index, a TRmgPoint
// for the hut's anchor, the treasure value through named definition and value
// locals. Both images 94.77 (from 99.05): the group destructor at the final
// return expands further than retail's. With the /Od TRmgMapPosition(x, y, z)
// body the game is exact (see that constructor for what it lowers).
VA(0x0054B490, 0x42E)
MAC_ADDRESS(0x250588, 0x360) // anchor-caller + artifact/group/generator fields; retail-only
OD_ADDRESS(0x6218f0, 0x393)
bool type_random_map_generator::placeSeerHutForArtifact(t_quest_artifact* object)
{
    int available = 0;
    int index;
    type_seer_hut* seerHut = object->getSeerHut();
    // Only treasure-class artifacts (retail tests bit 2 at 0x54b4db and
    // 0x54b536).
    for (index = 0; index < kNumArtifacts; ++index) {
        if (akArtifactTraits[index].m_disabled)
            continue;
        if (!m_usedQuestArtifacts[index] && (akArtifactTraits[index].m_class & ArtifactClassTreasure))
            ++available;
    }
    if (available < RMG_LOW_QUEST_ARTIFACT_COUNT)
        m_questArtifactPoolLow = true;
    if (available == 0)
        return false;
    available = rand() % available;
    for (index = 0; index < kNumArtifacts; ++index) {
        if (akArtifactTraits[index].m_disabled)
            continue;
        if (!m_usedQuestArtifacts[index] && (akArtifactTraits[index].m_class & ArtifactClassTreasure)
            && available-- <= 0)
            break;
    }
    int artifact = index;
    seerHut->setArtifact(artifact);
    for (index = 0; index < m_objectPrototypes[ARTIFACT].size(); ++index) {
        if (m_objectPrototypes[ARTIFACT][index]->m_prototype->getExtra() == artifact)
            break;
    }
    type_object_type_link* properties = m_objectPrototypes[ARTIFACT][index];
    object->setProperties(properties);
    TRmgMapItem* item = getMapItem(object->getPosition());
    int zone = item->getZone();
    TRmgZone* origin = m_zones[zone];
    TRmgTreasureGroup group;
    TRmgPoint point;
    TObjectType* prototype = seerHut->getProperties()->m_prototype;
    point.m_x = (group.m_map.get_width() + prototype->getWidth()) / 2;
    point.m_y = (group.m_map.get_height() + prototype->getHeight()) / 2;
    group.addObject(seerHut, point);
    group.updateBounds();
    group.traceOutline();
    group.markPlacementOutline();
    if (!placeQuestGroup(&group, origin)) {
        type_treasure_def* definition = object->getDefinition();
        int value = definition->getValue(origin, this);
        replaceObjectWithTreasure(object, value);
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
// The origin cell is read through the object's position getter (Mac
// 0x250958..0x250998 copies the returned position into both nested by-value
// lookups). Written as the /Od SoD 3.1 game has it (0x621e40): the index
// declared before the colour, the properties through getProperties(), the
// cell's zone through getZone() into a named index, and the rejection arm
// (delete the guard) ahead of the placement arm. Game 97.23 -> 99.98; the
// map editor stays exact. Residual (game): one label only, retail's call of
// the group outline's destructor is the ICF-folded ~vector<widget*>, which
// the normalizer does not name because retail keeps other identical copies.
// Also byte-flat: m_disabledKeyTents as the Mac's std::vector<bool>.
VA(0x0054B8C0, 0x385)
MAC_ADDRESS(0x2508e8, 0x334) // anchor-callee 0x5338e0; retail-only
OD_ADDRESS(0x621e40, 0x382)
bool type_random_map_generator::placeKeyTentGuard(type_object* object, int maxValue)
{
    unsigned int index;
    int color = object->getProperties()->m_prototype->getExtra();
    for (index = 0; index < m_objectPrototypes[BORDER_GUARD].size(); ++index) {
        if (m_objectPrototypes[BORDER_GUARD][index]->m_prototype->getExtra() == color)
            break;
    }
    if (index == m_objectPrototypes[BORDER_GUARD].size())
        return false;
    TRmgMapItem* item = getMapItem(object->getPosition());
    int zoneIndex = item->getZone();
    TRmgZone* origin = m_zones[zoneIndex];
    type_object_type_link* properties = m_objectPrototypes[BORDER_GUARD][index];
    TRmgTreasureGroup group;
    type_object* guard = new type_object(properties);
    m_disabledKeyTents[color] = true;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
        ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    bool placed = false;
    if (!fillTreasureGroup(origin, &group, false, maxValue) || !group.addGuard(guard)) {
        delete guard;
    } else {
        group.updateBounds();
        group.traceOutline();
        group.markPlacementOutline();
        placed = placeQuestGroup(&group, origin);
    }
    if (placed)
        return true;
    group.discard();
    m_disabledKeyTents[color] = false;
    for (m_nextKeyTentColor = 0; m_nextKeyTentColor < m_disabledKeyTents.size();
        ++m_nextKeyTentColor) {
        if (!m_disabledKeyTents[m_nextKeyTentColor])
            break;
    }
    return false;
}

// Callers retain ownership of the object.
// Retail bug: the generator and the cell both test the iterator against
// null. A missing object can pass end() to erase (0x54bc95, 0x54be6d).
//
// SoD 3.1 reads the count at 0x6223e3, subtracts one and calls the
// same setter as addObject at 0x6223f9. VC6 expands both calls.
// SoD constructs the vector and two positions before fetching the
// properties and position at 0x6222da and 0x6222e7. With the full
// sequence VC6 also expands std::copy in the pointer vector erase.
VA(0x0054BC50, 0x2AE)
MAC_ADDRESS(0x250c1c, 0x2ac) // anchor-callee 0x5338e0/0x54b490; retail-only
OD_ADDRESS(0x6222b0, 0x2db)
void type_random_map_generator::removeObject(type_object* object)
{
    TObjectType* prototype;
    TRmgVector cell;
    TRmgMapPosition position;
    TRmgMapPosition mapPosition;
    TRmgMapItem* item;
    std::vector<type_object*>::iterator found;

    prototype = object->getProperties()->m_prototype;
    position = object->getPosition();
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
        TRmgZone* zone;
        int zoneIndex;
        int count;
        TAdventureObjectType objectType = prototype->getType();
        item = m_map.getMapItem(position.m_x - trigger.x(),
            position.m_y - trigger.y(), position.m_z);
        zoneIndex = item->getZone();
        if (zoneIndex >= 0) {
            zone = m_zones[zoneIndex];
            count = zone->getObjectCount(objectType);
            zone->setObjectCount(objectType, count - 1);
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
            item = m_map.getMapItem(mapPosition);
            item->removeObject(object);
        }
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x622650, unconfirmed in Complete):
// Undo a placement using the tile flags saved by commitTreasureGroup.
//
// The name is provisional. The group has its objects at +0x28 and the
// placement offset at +0x54. As in removeObject, the first three calls
// construct a vector and two positions. The vector goes unused here.
OD_ADDRESS(0x622650, 0x1e1)
void type_random_map_generator::removeTreasureGroup(TRmgTreasureGroup* group)
{
    unsigned int index;
    type_object* object;
    TRmgVector cell;
    TRmgMapPosition position;
    TRmgMapPosition mapPosition;
    TRmgMapItem* item;
    TRmgZoneBounds bounds;
    TRmgMapItem* source;

    for (index = 0; index < group->m_objects.size(); ++index) {
        object = group->m_objects[index];
        removeObject(object);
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
            item = m_map.getMapItem(mapPosition);
            if (!item->isPassable() || item->isObjectEntrance())
                continue;
            source = group->m_map.getMapItem(mapPosition.m_x - position.m_x,
                mapPosition.m_y - position.m_y);
            item->setObstacleFill(source->hasObstacleFill());
            item->setPathClearance(source->hasPathClearance());
        }
    }
    group->discard();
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
    int actualValue;
    removeObject(object);
    TRmgMapItem* item = getMapItem(position);
    int zoneIndex = item->getZone();
    TRmgZone* zone = m_zones[zoneIndex];
    type_object* replacement = createTreasureObject(
        zone, value, value * 3 / 2, &actualValue, false, false, false, position);
    if (replacement)
        addObject(replacement, position);
}

// Mac 0x251014..0x251054 records computer defaults before human defaults,
// then an indexed eight-town initialization. Keep the scalar assignments in
// the body and the town loop: the game lowers it to memset, while the editor
// uses rep stosd. Both retail constructors are exact with this shared source.
VA(0x0054BF00, 0x57)
MAC_ADDRESS(0x250fe0, 0x90) // anchor-callee 0x5862e8; Complete-only, thiscall ret 0xc
OD_ADDRESS(0x6229d0, 0xb1)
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
    return prototype.getRecommendedTerrainMask()[terrain];
}

static inline u32 findRmgPrototypeSubtypeIndex(
    const std::vector<type_object_type_link*>& prototypes, s32 subtype)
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
    const std::vector<type_object_type_link*>& prototypes, s32 subtype, TTerrainType terrain)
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
    const std::vector<type_object_type_link*>* prototypes = m_objectPrototypes;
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
OD_ADDRESS(0x622ab0, 0x1d0)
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

// Written as the /Od SoD 3.1 game has it (0x622d60): the result is a
// function-scope local returned after the try block.
VA(0x0054C090, 0x8C)
MAC_ADDRESS(0x2511b0, 0x98)
ERandomMapResult TRandomMapRequest::generate(const char* fileName, type_progress_bar* progress)
{
    ERandomMapResult result;
    try {
        TGzFile outfile(fileName, "wb6");
        result = generateToFile(&outfile, progress);
    } catch (const TGzFile::TOpenFailure&) {
        return RANDOM_MAP_OPEN_FAILED;
    }
    return result;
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
