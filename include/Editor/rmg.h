#ifndef HOMM3_RMG_H
#define HOMM3_RMG_H

#include <algorithm>
#include <bitset>
#include <string>
#include <vector>

// The masks of terrain.h open this header's own declarations: every object
// that reads rmg.h runs the ten mask initializers in all three images
// (docs/reference/link-layout.md, "Sources compiled against a precompiled
// header"), and in rmg's and the terrain-placement object's precompiled
// streams the masks stand directly ahead of objecttype.h's bodies.
#include "terrain.h"
#include "objecttype.h"
#include "advmgr_objects.h"
#include "heroid.h"
#include "terrain_type.h"
#include "progress_bar.h"
#include "rmg_request.h"
#include "heroid.h"
#include "Point.h"
#include "terrainplacement.h"

// Hero ids a map format knows: RoE maps stop before the expansion heroes.
// Prisons in later formats hold only the first RMG_PRISON_HERO_COUNT.
enum ERmgHeroCount {
    RMG_ROE_HERO_COUNT = kNumRoEHeroes, // exported by the Rust data bindings
    RMG_PRISON_HERO_COUNT = 145
};

enum ERmgTreasurePlacementLimits {
    RMG_TREASURE_ATTEMPTS = 3,
    RMG_TREASURE_MINIMUM_REMAINDER = 1500,
    RMG_TREASURE_MINIMUM_VALUE = 100
};

// m_townPlacement slots, read from rmg.txt's zone town fields: player-owned
// and neutral town counts and densities. CASTLE towns start with a fort;
// BASIC towns start without one.
enum ERmgTownPlacementParameter {
    RMG_TOWN_PLAYER_BASIC_COUNT = 0,
    RMG_TOWN_PLAYER_CASTLE_COUNT = 1,
    RMG_TOWN_PLAYER_BASIC_DENSITY = 2,
    RMG_TOWN_PLAYER_CASTLE_DENSITY = 3,
    RMG_TOWN_NEUTRAL_BASIC_COUNT = 4,
    RMG_TOWN_NEUTRAL_CASTLE_COUNT = 5,
    RMG_TOWN_NEUTRAL_BASIC_DENSITY = 6,
    RMG_TOWN_NEUTRAL_CASTLE_DENSITY = 7,
    RMG_TOWN_PLACEMENT_PARAMETER_COUNT = 8
};

// Zone monster strength, from the template letter n, w, a or s.
enum ERmgZoneMonsterStrength {
    RMG_ZONE_MONSTERS_NONE = 0,
    RMG_ZONE_MONSTERS_WEAK = 2,
    RMG_ZONE_MONSTERS_AVERAGE = 3,
    RMG_ZONE_MONSTERS_STRONG = 4
};

// Treasure bands per template zone in rmg.txt (low, medium and high value).
enum ERmgTreasureBandLimits {
    RMG_TREASURE_BAND_COUNT = 3
};

// Town count/density groups by ownership and starting fort.
enum ERmgTownPlacementCategory {
    RMG_TOWN_PLAYER_CASTLE,
    RMG_TOWN_PLAYER_BASIC,
    RMG_TOWN_NEUTRAL_CASTLE,
    RMG_TOWN_NEUTRAL_BASIC,
    RMG_TOWN_CATEGORY_COUNT
};

enum ERmgShipyardConstants {
    RMG_SHIPYARD_WATER_OFFSET_COUNT = 4
};

// Guard limits. RoE maps lack the expansion creature types; their guards
// exclude creatures from kNumRoECreatureTypes (118, armygrp.h) but evaluate
// only those below 117, so 117 slips through (Retail bug).
enum ERmgGuardConstants {
    RMG_GUARD_MAXIMUM_COUNT = 100,
    RMG_GUARD_DISPOSITION = 3
};

// Path costs and zone graph distances start at RMG_UNREACHED_COST. Searches
// treat costs above RMG_REACHED_COST_LIMIT as unreached; some also reject the
// limit itself. Clearing a cell sets its costs and object distance to
// RMG_CLEARED_CELL_COST; removing an object resets the object distance under
// its footprint to it.
enum ERmgPathCostLimits {
    RMG_REACHED_COST_LIMIT = 30000,
    RMG_UNREACHED_COST = 32000,
    RMG_CLEARED_CELL_COST = 32700
};

// Cell bits of scoreObjectPlacement's marks grid: ADJACENT in the 3x3 around
// a blocked footprint cell, OVERLAP on a drawn footprint cell, BLOCKED on a
// blocked one (overwritten there; see its Retail bug note).
enum ERmgObjectPlacementMark {
    RMG_PLACEMENT_ADJACENT = 1,
    RMG_PLACEMENT_OVERLAP = 2,
    RMG_PLACEMENT_BLOCKED = 4
};

enum ERmgObjectPlacementScore {
    RMG_PLACEMENT_INVALID = -5000,
    RMG_PLACEMENT_MINIMUM_TERRAIN_SCORE = -1000,
    RMG_PLACEMENT_NO_TERRAIN_PREFERENCE = -1
};

// Initial segment direction of a carved branching path. Each spans the map;
// North is up and # is the segment.
//   MAIN_DIAGONAL  VERTICAL  ANTI_DIAGONAL  HORIZONTAL
//   # . .          . # .     . . #          . . .
//   . # .          . # .     . # .          # # #
//   . . #          . # .     # . .          . . .
enum ERmgBranchSeedPattern {
    RMG_BRANCH_SEED_MAIN_DIAGONAL = 0,
    RMG_BRANCH_SEED_VERTICAL = 1,
    RMG_BRANCH_SEED_ANTI_DIAGONAL = 2,
    RMG_BRANCH_SEED_HORIZONTAL = 3,
    RMG_BRANCH_SEED_PATTERN_COUNT = 4
};

class TAbstractFile;
class TSpreadsheetResource;
class type_random_map_generator;
struct TRmgTemplateZone;
struct TRmgZone;
struct TRmgTerrainTile;
struct TRmgPoint;
struct TObjectType;
struct TRmgObjectPropertiesRef;
class type_object;

// Complete's random-map object factories share this five-dword prefix. The
// constructor writes the four fields.
class type_treasure_def {
public:
    type_treasure_def(int objectType, int subtype, int value, int density);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
    virtual bool requiresLinkedPlacement();
    int getObjectType() const { return m_objectType; }
    int getSubtype() const { return m_subtype; }
    int getDensity() const { return m_density; }

    int m_objectType;
    int m_subtype;
    int m_value;
    int m_density;
};

class type_shrine_def : public type_treasure_def {
public:
    type_shrine_def(int objectType, int value);
    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_witch_hut_def : public type_treasure_def {
public:
    type_witch_hut_def();
    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_spell_scroll_def : public type_treasure_def {
public:
    int m_spellLevel;

    type_spell_scroll_def(int spellLevel, int value);
    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_black_box_creature_def : public type_treasure_def {
public:
    int m_creatureType;
    int m_creatureCount;

    type_black_box_creature_def(int creatureType);
    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
};

class type_artifact_def : public type_treasure_def {
public:
    type_artifact_def(int objectType, int value);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_black_box_experience_def : public type_treasure_def {
public:
    int m_experience;

    type_black_box_experience_def(int experience);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_black_box_gold_def : public type_treasure_def {
public:
    int m_gold;

    type_black_box_gold_def(int gold);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_black_box_spells_def : public type_treasure_def {
public:
    int m_minimumLevel;
    int m_maximumLevel;
    int m_schoolMask;

    type_black_box_spells_def(
        int value, int minimumLevel, int maximumLevel, int schoolMask);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_key_tent_def : public type_treasure_def {
public:
    type_key_tent_def(int subtype, int value);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
    virtual bool requiresLinkedPlacement();
};

class type_flaggable_def : public type_treasure_def {
public:
    type_flaggable_def(int objectType, int subtype, int value, int density);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_map_dwelling_def : public type_flaggable_def {
public:
    type_map_dwelling_def(int subtype);

    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
};

class type_resource_lump_def : public type_treasure_def {
public:
    type_resource_lump_def(
        int objectType, int subtype, int value, int density);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_prison_def : public type_treasure_def {
public:
    int m_experience;

    type_prison_def(int experience, int value);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_scholar_def : public type_treasure_def {
public:
    type_scholar_def();

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
};

class type_quest_creature_def : public type_black_box_creature_def {
public:
    type_quest_creature_def(int creatureType, int questIndex);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
    virtual bool requiresLinkedPlacement();
};

class type_quest_experience_def : public type_treasure_def {
public:
    int m_experience;

    type_quest_experience_def(int experience, int questIndex);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
    virtual bool requiresLinkedPlacement();
};

class type_quest_gold_def : public type_treasure_def {
public:
    int m_gold;

    type_quest_gold_def(int gold, int questIndex);

    virtual type_object* generate(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, TRmgZone* zone);
    virtual int getValue(TRmgZone* zone, type_random_map_generator* generator);
    virtual bool requiresLinkedPlacement();
};

struct TRmgVector {
    int m_x;
    int m_y;

    TRmgVector() {}
    TRmgVector(int newX, int newY) : m_x(newX), m_y(newY) {}

    int length() const;
    TRmgVector operator+(TRmgVector other) const;
    TRmgVector operator*(int scale) const;
    TRmgVector operator/(int divisor) const;
    int dot(TRmgVector other) const
    {
        return m_x * other.m_x + m_y * other.m_y;
    }
};

// The random map generator's signed geometry point.
struct TRmgPoint {
    int m_x;
    int m_y;

    TRmgPoint() {}
    TRmgPoint(int newX, int newY) : m_x(newX), m_y(newY) {}

    // Windows-flat.
    TRmgPoint& operator+=(TRmgVector offset)
    {
        m_x += offset.m_x;
        m_y += offset.m_y;
        return *this;
    }
    bool operator==(const TRmgPoint& other) const
    {
        return m_x == other.m_x && m_y == other.m_y;
    }
    bool operator!=(const TRmgPoint& other) const
    {
        return m_x != other.m_x || m_y != other.m_y;
    }

    bool operator<(const TRmgPoint& other) const
    {
        return m_y < other.m_y || (m_y == other.m_y && m_x < other.m_x);
    }
    int getX() const { return m_x; }
    int getY() const { return m_y; }
};

// The distance callers pass the position's XY subobject as a TRmgPoint value,
// without constructing another point. This shared base reproduces that
// conversion; the Windows constructor keeps offsets 0/4/8 and the same
// twelve-byte position layout.
struct TRmgMapPosition : TRmgPoint {
    int m_z;

    TRmgMapPosition() {}
    TRmgMapPosition(int newX, int newY, int newZ)
        : TRmgPoint(newX, newY), m_z(newZ)
    {
    }

    // The planar part by reference, for a by-value TRmgPoint parameter:
    // createMonolithConnection's four entrances.
    const TRmgPoint& getPoint() const { return *this; }
    TRmgMapPosition& operator+=(const TRmgPoint& offset);
    TRmgMapPosition& operator-=(const TRmgPoint& offset);
};

TRmgMapPosition operator+(TRmgMapPosition position, TRmgPoint offset);

// Complete's zone-connection records are walked at a 0x1c-byte stride by
// the connection pass.  The first pointer identifies the opposite template
// zone; the three adjacent bytes select guard policy and record completion.
struct TRmgZoneConnection {
    TRmgTemplateZone* m_destination;
    int m_value;
    bool m_unguarded;
    unsigned char m_placeBorderObjects;
    bool m_connected;
    bool isConnected() const;
    void setConnected();
    int m_minimumHumanPlayers;
    int m_maximumHumanPlayers;
    int m_minimumPlayers;
    int m_maximumPlayers;
};

enum ERmgTemplateZoneKind {
    RMG_TEMPLATE_HUMAN = 0,
    RMG_TEMPLATE_COMPUTER = 1,
    RMG_TEMPLATE_TREASURE = 2,
    RMG_TEMPLATE_JUNCTION = 3
};

struct TRmgTreasureRange {
    int m_minimum;
    int m_maximum;
    int m_density;

    bool isActive() const
    {
        return m_maximum >= RMG_TREASURE_MINIMUM_VALUE && m_density > 0;
    }
};

struct TRmgTemplateZone {
    int m_zoneIndex;
    int m_kind;                         // ERmgTemplateZoneKind
    int m_size;
    int m_minimumHumanPlayers;
    int m_maximumHumanPlayers;
    int m_minimumPlayers;
    int m_maximumPlayers;
    int m_playerIndex;
    int m_townPlacement[8];
    // Template column 22: preserve zone alignment for neutral towns.
    bool m_neutralTownsMatchZone;
    unsigned char m_allowedTowns[kNumTownTypes];
    int m_mineCounts[7];
    int m_mineDensities[7];
    bool m_useNativeTerrain;
    unsigned char m_allowedTerrain[8];
    int m_monsterStrength;
    // Template column 56: restrict guards to the zone's town alignment.
    bool m_guardsMatchZone;
    unsigned char m_allowedMonsters[10];
    TRmgTreasureRange m_treasure[3];
    std::vector<TRmgZoneConnection> m_connections;

    int selectAllowedTown();
    TRmgZoneConnection* findConnection(int destinationZone);
};

// The rmg.txt coordinator allocates this 0x38-byte object, assigns its
// name and size limits.
struct TRmgTemplate {
    std::string m_name;
    std::vector<TRmgTemplateZone*> m_zones;
    char m_opaque0020[0x10];
    int m_minimumSize;
    int m_maximumSize;

    TRmgTemplate();
    ~TRmgTemplate();
    TRmgTemplateZone* findZone(int zoneIndex);
    bool hasPlayerSlots(s32 humanPlayers, s32 computerPlayers) const;
};

void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, TRmgTemplate* mapTemplate,
    int firstRow, int endRow, int humanPlayers, int computerPlayers,
    int mapVersion);

int getRmgGuardValue(int value, int strength);

// The eight clockwise neighbors are initialized.

// Voronoi's circumcenter arithmetic separates displacement vectors from
// positions: vector+vector is a member call, point+vector and point-point
// are free calls. All carry two signed dwords.
inline TRmgVector TRmgVector::operator+(TRmgVector other) const
{
    return TRmgVector(m_x + other.m_x, m_y + other.m_y);
}

inline TRmgVector TRmgVector::operator*(int scale) const
{
    return TRmgVector(m_x * scale, m_y * scale);
}

inline TRmgVector TRmgVector::operator/(int divisor) const
{
    return TRmgVector(m_x / divisor, m_y / divisor);
}

// The quarter turn (-y, x) of a displacement.
inline TRmgVector getRmgPerpendicular(TRmgVector vector)
{
    return TRmgVector(-vector.m_y, vector.m_x);
}

inline TRmgPoint operator+(TRmgPoint point, TRmgVector offset)
{
    return TRmgPoint(point.m_x + offset.m_x, point.m_y + offset.m_y);
}

inline TRmgVector operator-(TRmgPoint left, TRmgPoint right)
{
    return TRmgVector(left.m_x - right.m_x, left.m_y - right.m_y);
}

// Native ground, road, object-score and coast callers copy both the full
// position and planar offset before forming the returned coordinate. A free
// by-value addition preserves those operands; the former member did not copy
// its position receiver. The ground, shipyard and road callers improve with
// it.
inline TRmgMapPosition operator+(TRmgMapPosition position, TRmgPoint offset)
{
    return TRmgMapPosition(position.m_x + offset.m_x, position.m_y + offset.m_y, position.m_z);
}

// Explicit sum operands are neutral.
inline TRmgMapPosition& TRmgMapPosition::operator+=(const TRmgPoint& offset)
{
    m_x += offset.m_x;
    m_y += offset.m_y;
    return *this;
}

inline TRmgMapPosition& TRmgMapPosition::operator-=(const TRmgPoint& offset)
{
    m_x -= offset.m_x;
    m_y -= offset.m_y;
    return *this;
}

int getRmgPointOrientation(TRmgPoint first, TRmgPoint second, TRmgPoint third);
// addSite keeps its call. carveBranchingPaths squares its offset in place, not
// through this body. One expression, no difference locals; with dy and dx
// locals it kept all four differences ahead of the edge.
inline int getRmgSquaredDistance(TRmgPoint first, TRmgPoint second)
{
    return (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y);
}

struct TRmgZoneBounds {
    int m_minimumX;
    int m_minimumY;
    int m_maximumX;
    int m_maximumY;
};

TRmgPoint clipRmgBoundaryPoint(
    TRmgPoint point, TRmgPoint toward, const TRmgZoneBounds& bounds);

// Offsets +0..0xc are bounds.
struct TRmgNoiseRegion {
    TRmgZoneBounds m_bounds;
    int m_corners[4];
    int m_variation;
};

// Passed as a four-dword value immediately after the region. Random
// displacements are drawn in minX/minY/maxX/maxY order before the center
// displacement.
struct TRmgNoiseMidpoints {
    int m_minYValue;
    int m_minXValue;
    int m_maxYValue;
    int m_maxXValue;
};

void subdivideRmgNoiseRegion(std::vector<TRmgNoiseRegion>& pending,
    TRmgNoiseRegion region,
    TRmgNoiseMidpoints midpoints,
    int centerValue);

class type_object;

struct TRmgMovementCost {
    unsigned m_cost : 16;
    // Ground-connection selection reads it to rank candidate crossings.
    unsigned m_zonePathCost : 16;
};

// Keeping both fields in one dword reproduces the bitfield loads rather
// than masking raw storage in the algorithm.
struct TRmgZoneCellState {
    unsigned m_objectDistance : 16;
    signed m_zone : 8;
    signed m_connectionZone : 8;
};

struct TRmgGroundTile {
    // All three painter adapters exchange integer kinds.
    signed m_landType : 6;
    signed m_terrainFrame : 8;
    signed m_riverType : 4;
    signed m_riverFrame : 8;
    signed m_roadType : 4;
    unsigned m_unknown30 : 2;
};

struct TRmgGroundTileData {
    signed m_roadFrame : 8;
    // Bit k bars a river from entering through side k. North is up:
    //     3
    //   2 . 0
    //     1
    unsigned m_blockedDirections : 4;
    unsigned m_connectionDirection : 3;
    // Adapter setters store paired flips. The matching getters extract
    // each bit into TRmgTerrainTile's flipX/flipY bytes.
    unsigned m_terrainFlipX : 1;
    unsigned m_terrainFlipY : 1;
    unsigned m_riverFlipX : 1;
    unsigned m_riverFlipY : 1;
    unsigned m_roadFlipX : 1;
    unsigned m_roadFlipY : 1;
    unsigned m_coastal : 1;
    // The first marks an object entrance whose adventure-object traits
    // constrain approach directions; the second admits the tile to the
    // road-cost flood.
    unsigned m_objectEntrance : 1;
    unsigned m_placementOutline : 1;
    unsigned m_connectionVisited : 1;
    unsigned m_passable : 1;
    unsigned m_obstacleFill : 1;
    unsigned m_pathClearance : 1;
    unsigned m_paintZoneTerrain : 1;
    // River adapters set bit 29 for a nonzero river kind. Mountains, lakes and
    // gem mines also mark joins before a river is painted. Coastal and map-edge
    // outlets use the separate flag at bit 30.
    unsigned m_riverJoinTarget : 1;
    unsigned m_riverOutletTarget : 1;
    unsigned m_nearRiver : 1;
};

struct TRmgBorderConnection {
    unsigned m_present : 1;
    // Key colour for a guarded connection; its interpretation needs m_present.
    unsigned m_guardColor : 4;
    unsigned m_unknown05 : 27;
};

// The rand_trn.txt reader appends 0x4c-byte rows. ScoreObjectPlacement
// consumes the ten terrain values and the two vectors indexed by rule id.
struct TRmgObjectPlacementRule {
    int m_index;
    int m_terrainScores[kNumTerrainTypes];
    std::vector<int> m_adjacentScores;
    std::vector<int> m_blockedScores;
};

struct TRmgObjectPropertiesRef {
    TObjectType* m_prototype;
    int m_preferredTerrain;               // rand_trn.txt rule binding
    unsigned m_refCount;
    int m_prototypeIndex;
    TRmgObjectPlacementRule* m_placementRule;
    std::vector<TRmgPoint> m_outline;
    int m_overlapPriorities[8][6];
    bool m_prioritiesInitialized;

    TRmgObjectPropertiesRef(TObjectType* prototype);

    void buildOutline();
    void buildOverlapPriorities();
};

class type_object {
public:
    virtual ~type_object();
    virtual void releaseReservation();
    // The quest-artifact override clears owned state, and its generator
    // callee replaces this object's property reference. These mutable
    // operations reject the earlier const receiver placeholder.
    virtual bool completePlacement();
    virtual void write(TAbstractFile* outfile, int version);

    TRmgObjectPropertiesRef* m_properties;
    TRmgMapPosition m_position;
    bool m_candidateCovers;
    bool m_candidateBehind;
    bool m_adjacentToCandidate;
    bool m_overlapsCandidate;
    bool m_blockedByCandidate;

    type_object(TRmgObjectPropertiesRef* newProperties);
    // Footprint mask cell (column, row) lies at position - (column, row): the
    // mask grows west and north from the object's bottom-right cell P. North
    // is up.
    //   (2,1) (1,1) (0,1)
    //   (2,0) (1,0) (0,0)=P
    TRmgMapPosition getPosition() const { return m_position; }
    TRmgMapPosition getPlacedGroupPosition(const TRmgMapPosition& groupPosition) const;

    void clearPlacementMarks();

    bool isPlacementTouched() const
    {
        return m_adjacentToCandidate || m_blockedByCandidate || m_overlapsCandidate;
    }
};

// Group objects have local XY coordinates; placement replaces the level.
inline TRmgMapPosition type_object::getPlacedGroupPosition(
    const TRmgMapPosition& groupPosition) const
{
    TRmgMapPosition position = getPosition();
    position.m_x += groupPosition.m_x;
    position.m_y += groupPosition.m_y;
    position.m_z = groupPosition.m_z;
    return position;
}

// Slot 3 serializes the id, count and disposition below.
class type_monster : public type_object {
public:
    int m_objectId;
    int m_count;          // serialized as two bytes
    int m_disposition;    // serialized as one byte
    int m_unknown28;

    type_monster(TRmgObjectPropertiesRef* properties, int count,
        int disposition, int objectId);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_town : public type_object {
public:
    int m_objectId;
    int m_player;
    unsigned char m_hasFort;
    type_town(TRmgObjectPropertiesRef* properties, int player,
        unsigned char hasFort, int objectId);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_flaggable : public type_object {
public:
    type_flaggable(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

// Its writer adds one zero byte after type_object's record; no additional
// instance fields are present.
class type_random_artifact : public type_object {
public:
    type_random_artifact(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_resource_lump : public type_random_artifact {
public:
    type_resource_lump(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_black_box : public type_object {
public:
    int m_experience;
    int m_resources[NUM_RESOURCES];
    int m_creatureType;                // -1 means no creature reward
    int m_creatureCount;
    std::vector<int> m_spells;

    type_black_box(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_seer_hut : public type_object {
public:
    int m_artifact;                    // required quest artifact
    int m_experience;
    int m_resourceType;                // defaults to gold (6)
    int m_resourceCount;
    int m_creatureType;                // defaults to -1
    int m_creatureCount;

    type_seer_hut(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

// It owns the pending seer hut until placement transfers it to the map.
class t_quest_artifact : public type_random_artifact {
public:
    type_random_map_generator* m_generator;
    type_seer_hut* m_seerHut;
    type_treasure_def* m_definition;

    t_quest_artifact(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, type_seer_hut* seerHut,
        type_treasure_def* definition);
    virtual ~t_quest_artifact();
    virtual bool completePlacement();
};

// The writable override tries a corresponding guard, then substitutes
// another treasure if that placement fails. Its record uses the ordinary
// object writer.
class type_key_tent : public type_object {
public:
    type_random_map_generator* m_generator;
    int m_value;

    type_key_tent(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, int value);
    virtual bool completePlacement();
};

class type_scholar : public type_object {
public:
    type_scholar(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_shrine : public type_object {
public:
    type_shrine(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_spell_scroll : public type_object {
public:
    int m_spell;
    type_spell_scroll(TRmgObjectPropertiesRef* properties, int spell);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_witch_hut : public type_object {
public:
    type_witch_hut(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

class type_hero : public type_object {
public:
    type_random_map_generator* m_generator;
    int m_objectId;
    int m_heroIndex;
    int m_experience;                       // prison definition experience

    type_hero(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, const int& objectId, int heroIndex,
        int experience);

    virtual void releaseReservation();
    virtual void write(TAbstractFile* outfile, int version);
};

struct TRmgMapItem {
    std::vector<type_object*> m_objects;
    TRmgMapPosition m_previousTile;
    TRmgMovementCost m_movement;
    TRmgZoneCellState m_zoneState;
    TRmgGroundTile m_tile;
    TRmgGroundTileData m_tileData;
    TRmgBorderConnection m_connection;

    // replaceObjectWithTreasure reads the cell's zone through it. Other zone
    // reads stay direct until measured.
    int getZone() const { return m_zoneState.m_zone; }

    // Connection-mark reads of the path opener.
    unsigned char isConnectionPresent() const { return m_connection.m_present; }
    int getGuardColor() const { return m_connection.m_guardColor; }

    TRmgMapItem();
    // Written out in rmg.cpp, behind the constructor.
    ~TRmgMapItem();
    void clear();
    void write(TAbstractFile* outfile);
    void setTerrain(int terrain, int frame,
        unsigned char flipX, unsigned char flipY);
    void setRoad(int roadType, int frame,
        unsigned char flipX, unsigned char flipY);
    void setRiver(int riverType, int frame,
        unsigned char flipX, unsigned char flipY);

    // CreateRiver's predicate reads shift the high tile bits and test a byte
    // result.
    bool isRiverJoinTarget() const { return m_tileData.m_riverJoinTarget != 0; }
    bool isRiverOutletTarget() const { return m_tileData.m_riverOutletTarget != 0; }
    bool isNearRiver() const { return m_tileData.m_nearRiver != 0; }

    // PaintZoneTerrain extracts bit 28 then tests its byte result.
    unsigned char shouldPaintZoneTerrain() const
    {
        return m_tileData.m_paintZoneTerrain;
    }

    unsigned char isObjectEntrance() const
    {
        return m_tileData.m_objectEntrance;
    }

    // ScoreObjectPlacement reads path clearance (bit 27) with shr/test dl.
    // This byte result preserves that narrow test.
    unsigned char hasPathClearance() const
    {
        return m_tileData.m_pathClearance;
    }

    // This class body reproduces that predicate shape; its seven-unit
    // Windows control loses no exact functions. Water remains passable
    // here; callers apply their own water policy.
    bool isPassable() const
    {
        return m_tileData.m_passable && getLandType() != eTerrainRock;
    }

    unsigned char hasObstacleFill() const
    {
        return m_tileData.m_obstacleFill;
    }

    // Border connections protect their cells from changes to path
    // reservations. Setting either mark clears the other.
    void setObstacleFill(unsigned char obstacleFill);
    void setPathClearance(unsigned char pathClearance);

    // Drops a removed object from this cell and frees the cell once it is
    // empty.
    void removeObject(type_object* object);
    int getObjectType() const;
    type_object* const& getObject(int index) const { return m_objects[index]; }

    unsigned char isPlacementOutline() const
    {
        return m_tileData.m_placementOutline;
    }
    // Connection flood: the visited bit is read and written through the
    // same byte boundary the other flag queries use.
    unsigned char isConnectionVisited() const
    {
        return m_tileData.m_connectionVisited;
    }
    void setConnectionVisited()
    {
        m_tileData.m_connectionVisited = 1;
    }
    int getLandType() const
    {
        return m_tile.m_landType;
    }

    void setMovementCost(int cost, TRmgMapPosition previous)
    {
        m_movement.m_cost = cost;
        m_previousTile = previous;
    }

    // Connection-path state: zone path cost, direction and connection zone.
    void setZonePath(int cost, int direction, int connectionZone)
    {
        m_movement.m_zonePathCost = cost;
        m_tileData.m_connectionDirection = direction;
        m_zoneState.m_connectionZone = connectionZone;
    }

    // CreateRiver's reset pass copies a by-value predecessor before a
    // constant 32000 cost write, motivating this ordinary reset helper.
    // A generic cost parameter instead lowers the constant write as
    // XOR.
    void resetMovement(TRmgMapPosition previous)
    {
        m_movement.m_cost = 32000;
        m_previousTile = previous;
    }
};

// Each path mark is stored as the given byte; setting one clears the other.
// carveBranchingPaths keeps the same order. The map editor's random object
// placer calls both.
inline void TRmgMapItem::setObstacleFill(unsigned char obstacleFill)
{
    if (!m_connection.m_present) {
        m_tileData.m_obstacleFill = obstacleFill;
        if (obstacleFill)
            m_tileData.m_pathClearance = 0;
    }
}

inline void TRmgMapItem::setPathClearance(unsigned char pathClearance)
{
    if (!m_connection.m_present) {
        m_tileData.m_pathClearance = pathClearance;
        if (pathClearance)
            m_tileData.m_obstacleFill = 0;
    }
}

inline void TRmgMapItem::removeObject(type_object* object)
{
    std::vector<type_object*>::iterator entry = std::find(m_objects.begin(), m_objects.end(), object);
    if (entry)
    {
        m_objects.erase(entry);
        if (m_objects.empty()) {
            m_tileData.m_objectEntrance = 0;
            m_tileData.m_passable = 1;
        }
        m_zoneState.m_objectDistance = 32700;
    }
}

// The type of the cell's first object.
inline int TRmgMapItem::getObjectType() const
{
    return m_objects[0]->m_properties->m_prototype->getType();
}

class type_random_map : public TTerrainPlacementOp::TAbstractMap {
public:
    bool m_ownsMapItems;
    TRmgMapItem* m_mapItems;
    int m_mapWidth;
    int m_mapHeight;
    int m_numberLevels;

    type_random_map(int width, int height, int levels);

    // The buffer-first view signature preserves the dimension values before
    // GetMapItem computes the plane pointer. Controls: dimensions-first scalar
    // arguments reload fields; a map/level pair stores width early; a separate
    // plane local keeps the wrong multiply operand. Field assignments stay in
    // the body. Other view callers remain partial. Store-order control: items
    // before width/height makes createWaterZoneIsland exact and keeps
    // repairWaterZoneBorders exact. The six orders were scored across all seven
    // header consumers. Paired TRmgPoint/grid-point size arguments, by
    // value/reference and in both orders, leave the underground entry unchanged.
    // Grouping the map's own three dimensions as a position changes retry bodies
    // but closes no further function. Neither interface/layout change is
    // adopted.

    // A one-level view of an existing plane. Written out in rmg.cpp, ahead
    // of the three-argument constructor.
    type_random_map(TRmgMapItem* items, int width, int height, int levels = 1);

    virtual ~type_random_map();

    virtual void setTile(
        const TTilePoint& point, const TRmgTerrainTile& tile);
    virtual void setFrame(const TTilePoint& point, int value);
    virtual TTilePoint& getSize(TTilePoint& output);
    virtual TRmgTerrainTile getTile(const TTilePoint& point);
    virtual int getTerrain(const TTilePoint& point);
    virtual int getFrame(const TTilePoint& point);

    void clear();
    void addObject(type_object& object, TRmgMapPosition position);
    void markCoastalTiles();
    void floodConnectionCosts(TRmgMapPosition position, bool waterZone);

    int getWidth() const { return m_mapWidth; }
    int getHeight() const { return m_mapHeight; }
    int getNumberLevels() const { return m_numberLevels; }

    // 44. The three-coordinate position overload keeps its direct return
    TRmgMapItem* getMapItem(int x, int y)
    {
        int index = y * m_mapWidth + x;
        return &m_mapItems[index];
    }
    TRmgMapItem* getMapItem(TRmgPoint point)
    {
        return getMapItem(point.getX(), point.getY());
    }
    inline TRmgMapItem* getMapItem(int x, int y, int z)
    {
        return m_mapItems + (z * m_mapHeight + y) * m_mapWidth + x;
    }
    // Flatten the level, row and column into one cell index.
    TRmgMapItem* getMapItem(TRmgMapPosition point)
    {
        return &m_mapItems[(point.m_z * m_mapHeight + point.m_y) * m_mapWidth + point.m_x];
    }

    // Names describe the observed cell flags and ray traversal.
    void openPathPatch(int x, int y, int level);
    void markObstacleFillPatch(TRmgMapPosition position);
    TRmgPoint traceBranchEnd(TRmgPoint from, TRmgPoint toward, int level);

    bool hasConnectedOutline(
        const std::vector<TRmgPoint>& outline, TRmgMapPosition position,
        unsigned char allowEntrances, TRmgZone* zone, unsigned char requirePathClearance);
    bool isPlacementBlocked(
        TRmgObjectPropertiesRef* properties, TRmgMapPosition position,
        int zoneIndex, unsigned char rejectObstacleFill);
    bool canPlaceObject(
        TRmgObjectPropertiesRef* properties,
        TRmgMapPosition position,
        TRmgZone* zone);
};

// Complete's treasure retries construct an owned map at +0, then bounds,
// object and outline vectors.
struct TRmgTreasureGroup {
    type_random_map m_map;
    TRmgZoneBounds m_bounds;
    std::vector<type_object*> m_objects;
    std::vector<TRmgPoint> m_outline;
    bool m_hasGuard;                        // cleared by reset
    TRmgPoint m_guardPosition;
    TRmgMapPosition m_position;
    bool m_ready;                           // set after assembly

    // Defined in rmg.cpp after type_key_tent_def::generate.
    TRmgTreasureGroup();
    void reset();
    void discard();
    void markPlacementOutline();
    bool addGuard(type_object* guard);
    bool canFitObject(TRmgObjectPropertiesRef* properties, TRmgMapPosition position);
    bool tryAddObject(type_object* object);
    bool objectsAllowEntrances() const;
    void addObject(type_object* object, TRmgPoint point);
    void updateBounds();
    void traceOutline();
};

#include "lineplacement.h"

class type_road_map : public TRoadOp::TAbstractMap {
public:
    type_random_map* m_map;

    // Written out in rmg.cpp, ahead of setTile.
    type_road_map(type_random_map* map);
    virtual void setTile(const TTilePoint& point, const TRmgTerrainTile& tile);
    virtual void setLineType(const TTilePoint& point, int value);
    virtual TTilePoint getSize();
    virtual TRmgTerrainTile getTile(const TTilePoint& point);
    virtual int getLineType(const TTilePoint& point);
    virtual int getTerrain(const TTilePoint& point);
};

class type_river_map : public TRiverOp::TAbstractMap {
public:
    type_random_map* m_map;

    // Written out in rmg.cpp, ahead of setTile.
    type_river_map(type_random_map* newMap);

    virtual void setTile(
        const TTilePoint& point, const TRmgTerrainTile& tile);
    virtual void setLineType(const TTilePoint& point, int value);
    virtual TTilePoint getSize();
    virtual TRmgTerrainTile getTile(const TTilePoint& point);
    virtual int getLineType(const TTilePoint& point);
    virtual int getTerrain(const TTilePoint& point);
};

struct TRmgZone {
    TRmgTemplateZone* m_templateZone;
    int m_alignment;
    int m_creatureTownType;
    int m_terrain;
    TRmgMapPosition m_levelPosition;
    int m_scaledSize;            // layout-scaled size
    TRmgZoneBounds m_bounds;
    TRmgMapPosition m_primaryTownEntrance; // main town
    bool m_hasPrimaryTown;
    char m_opaque003d[3];
    int m_questPlacementScore;
    int m_objectCountByType[232];
    std::vector<short> m_zoneDistances;
    std::vector<TRmgPoint> m_boundary;    // clipped polygon vertices
    std::vector<TRmgPoint> m_entrances;

    TRmgZone(TRmgTemplateZone* slot);
    void incrementObjectCount(TAdventureObjectType objectType);
    void decrementObjectCount(TAdventureObjectType objectType);
    void chooseCreatureTownType(bool expanded);
    void chooseTerrain();
    ~TRmgZone();
    int getTerrain() const
    {
        return m_terrain;
    }
    void addEntrance(TRmgPoint point) { m_entrances.push_back(point); }
    int getQuestPlacementScore() const
    {
        return m_questPlacementScore;
    }
    void setQuestPlacementScore(int score)
    {
        m_questPlacementScore = score;
    }
    short getZoneDistance(int column) const
    {
        return m_zoneDistances[column];
    }
    void setZoneDistance(int column, int distance)
    {
        m_zoneDistances[column] = distance;
    }
    // propagateZoneDistances bounds its column loop with this count.
    int getZoneDistanceCount() const
    {
        return m_zoneDistances.size();
    }
    // The distance relaxations and joinExtraZones read the template slot
    // through this.
    TRmgTemplateZone* getTemplateZone() const
    {
        return m_templateZone;
    }
    const TRmgZoneBounds& getBounds() const
    {
        return m_bounds;
    }
    // Both the level-occupancy pass and the bounds pass in FilterZonePositions
    // copy the whole coordinate before selecting a component.
    TRmgMapPosition getLevelPosition() const
    {
        TRmgMapPosition result;
        result = m_levelPosition;
        return result;
    }
    void setLevelPosition(TRmgMapPosition position);
    // Mine placement instead consumes the entrance XY components directly.
    // An assigned local result shifts the writer's stack homes.
    TRmgMapPosition getPrimaryTownEntrance() const
    {
        return m_primaryTownEntrance;
    }
    int getBoundaryCount() const;
    int getEntranceCount() const;
    // Template slot radius; the position filter reads it through this
    // accessor, which is what makes its first counting pass call size().
    int getSize() const
    {
        return m_templateZone->m_size;
    }
    void initializeDistances(int originalZones);
    void extendBounds(TRmgMapPosition position);
    bool canConnect(const TRmgZone* other) const;
};

struct TRmgHalfEdge {
    TRmgPoint m_sitePosition;
    TRmgZone* m_zone;
    TRmgHalfEdge* m_twin;
    TRmgHalfEdge* m_next;
    TRmgHalfEdge* m_previous;
    // Constructor clears this byte. buildVertices tests it, writes the
    // computed point, then sets it on three incident edges/89/9e.
    bool m_vertexComputed;
    TRmgPoint m_vertex;

    TRmgHalfEdge(TRmgPoint sitePosition, TRmgZone* zone,
        TRmgPoint twinSitePosition, TRmgZone* twinZone);
    TRmgHalfEdge(TRmgPoint sitePosition, TRmgZone* zone,
        TRmgHalfEdge* twin);
    void initialize();
    void splice(TRmgHalfEdge* other);
    void detach();
    void flip();
    bool isPointOnSegment(TRmgPoint point) const;
    // Quad-edge navigation (Graphics Gems IV Sym/Onext/Oprev/Lnext/Lprev,
    // Org2d/Dest2d). Site positions return by value: addSite's coincidence
    // test loads both coordinates before comparing, as a copied temporary
    // does.
    TRmgHalfEdge* getTwin() const
    {
        return m_twin;
    }
    TRmgHalfEdge* getNext() const
    {
        return m_next;
    }
    TRmgHalfEdge* getPrevious() const
    {
        return m_previous;
    }
    TRmgHalfEdge* getLeftNext() const
    {
        return m_twin->m_previous;
    }
    TRmgHalfEdge* getLeftPrevious() const
    {
        return m_next->m_twin;
    }
    TRmgPoint getSitePosition() const
    {
        return m_sitePosition;
    }
    TRmgPoint getOppositeSitePosition() const
    {
        return m_twin->m_sitePosition;
    }
    TRmgZone* getZone() const
    {
        return m_zone;
    }
    TRmgZone* getOppositeZone() const
    {
        return m_twin->m_zone;
    }
    // Voronoi vertex bookkeeping: the computed flag and the shared vertex.
    bool isPositionComputed() const
    {
        return m_vertexComputed;
    }
    void setPosition(const TRmgPoint& position)
    {
        TRmgPoint copy = position;
        m_vertex = copy;
        m_vertexComputed = true;
    }
};

// The subdivision constructor and destructor own a root edge and a vector of
// allocated edges. The coordinator inserts zone sites, computes dual vertices,
// then looks up an edge for each site.
class TRmgVoronoi {
public:
    TRmgHalfEdge* m_startingEdge;
    std::vector<TRmgHalfEdge*> m_edges;

    TRmgVoronoi();
    ~TRmgVoronoi();
    TRmgHalfEdge* createEdge(TRmgPoint first, TRmgZone* firstZone,
        TRmgPoint second, TRmgZone* secondZone);
    TRmgHalfEdge* connectEdges(TRmgHalfEdge* first,
        TRmgHalfEdge* second);
    void removeEdge(TRmgHalfEdge* edge);
    void addSite(TRmgPoint point, TRmgZone* zone);
    TRmgHalfEdge* locate(TRmgPoint point);
    void buildVertices();
};

// Names describe the endpoint stores.

struct TRmgObjectLimit {
    int m_objectType;
    int m_limit;
};

class t_abstract_random_generator {
public:
    virtual ~t_abstract_random_generator();
    virtual void addObject(type_object* object, TRmgMapPosition position);
    long m_randomSeed;
    int m_mapVersion;
    type_random_map m_map;
    TObjectTypeTable m_objectsTxt;
    std::vector<TRmgObjectPropertiesRef*> m_objectPrototypes[232];
    // Terrain-relation records populated by the loader and used by the scorer.
    std::vector<TRmgObjectPlacementRule> m_placementRules;
    std::vector<type_object*> m_objects;
    type_progress_bar* m_progress;
    t_abstract_random_generator(int width, int height, int levels,
        type_progress_bar* progress, int additionalSteps, int version);
    void loadObjectPrototypes();
    void readObjectPlacementRules();
    int scoreObjectPlacement(
        TRmgObjectPropertiesRef* properties, TRmgMapPosition position);
    void decorateMap();
    void decorateMapCell(TRmgMapPosition position, int progressSteps);
    // Generator-level by-value cell lookup.
    TRmgMapItem* getMapItem(TRmgMapPosition position)
    {
        return m_map.getMapItem(position);
    }
};

class type_random_map_generator : public t_abstract_random_generator {
public:
    unsigned char m_fixedHumanPlayers[RMG_PLAYER_COUNT];
    // Entry zero preserves the unmapped sentinel.
    int m_playerIndexMap[RMG_PLAYER_COUNT + 1];
    char m_opaque0f04[0x20];
    int m_townChoices[RMG_PLAYER_COUNT];
    // The constructor seeds this object-ID counter to 1.
    int m_nextObjectId;
    int m_humanPlayerCount;
    int m_humanTeamCount;
    int m_computerPlayerCount;
    int m_computerTeamCount;
    int m_nextSeerHutPrototypeIndex;
    int m_nextKeyTentColor;
    int m_primaryTownZoneCount;
    int m_primaryTownZoneCountsByAlignment[kNumTownTypes];
    unsigned char m_disabledHeroes[kNumHeroes];
    unsigned char m_usedQuestArtifacts[kNumArtifacts];
    bool m_questArtifactPoolLow;
    // implicit alignment before the next int.
    int m_waterContent;
    int m_monsterStrength;
    std::string m_templateName;
    std::vector<TRmgTemplate*> m_templates;
    std::vector<TRmgZone*> m_zones;
    std::vector<type_treasure_def*> m_objectGenerators;
    std::vector<unsigned char> m_disabledKeyTents;
    int m_objectCountByType[232];
    std::vector<TRmgMapPosition> m_roadTargets;
    std::vector<type_object*> m_monolithsOneWay;
    std::vector<type_object*> m_monolithsTwoWay;

    type_random_map_generator(int width, int height, int levels,
        int humanPlayers, int humanTeams, int computerPlayers, int computerTeams,
        int waterContent, int monsterStrength, type_progress_bar* progress, int version);
    void loadTemplates();
    void placeMines();
    void prepareZoneConnections();
    void markZoneBoundaryObstacles();
    void populateWaterZoneIslands(TRmgZone* zone);
    void createWaterZoneIsland(const TRmgZoneBounds& bounds, int level);
    void floodWaterZoneDistances(TRmgMapPosition position, int zoneIndex);
    void buildZoneConnectionPaths();
    void placeExtraMines(TRmgZone* zone);
    bool placeMineSite(type_object* object, TRmgZone* zone,
        bool startingMine, int spacing);
    bool tryPlaceMine(TRmgZone* zone, int resource,
        bool startingMine, int spacing);
    void placePrimaryTown(TRmgZone* zone);
    bool tryPlacePrimaryTown(TRmgZone* zone, int alignment,
        int player, unsigned char hasFort);
    void initializeZones(TRmgTemplate* mapTemplate);
    void positionZone(TRmgZone* zone, int mapSize);
    void appendZonePositions(TRmgZone* center, TRmgZone* zone,
        std::vector<TRmgMapPosition>& candidates);
    void getInitialZoneBounds(int& minimumY, int& minimumX,
        int& maximumY, int& maximumX) const;
    void paintZoneTerrain();
    void calculateZoneBounds();
    void recenterZone(TRmgZone* zone);
    void insetIslandZone(TRmgZone* zone);
    void fillIslandInterior(TRmgZone* zone);
    void drawIslandBoundary(TRmgPoint from, TRmgPoint to, int zoneIndex, int level, int roughness);
    void placeAdditionalTowns(TRmgZone* zone);
    bool tryPlaceAdditionalTown(TRmgZone* zone, int alignment,
        int player, unsigned char hasFort, int spacing);
    void prepareJunctionZone(TRmgZone* zone);
    void connectJunctionEntrance(TRmgPoint from, TRmgPoint to, TRmgZone* zone);
    void placeZoneTreasures(TRmgZone* zone);
    type_object* createTreasureObject(TRmgZone* zone, int minimum, int maximum,
        int* value, bool primary, bool allowLinkedPlacement,
        bool compact, TRmgMapPosition position);
    int fillTreasureGroup(TRmgZone* zone, TRmgTreasureGroup* group,
        bool compact, int value);
    bool assembleTreasureGroup(TRmgZone* zone, TRmgTreasureGroup* group,
        bool compact, int minimum, int maximum);
    bool placeTreasureGroup(TRmgTreasureGroup* group, TRmgZone* zone, int spacing);
    bool canPlaceTreasureGroup(TRmgTreasureGroup* group,
        TRmgMapPosition position, TRmgZone* zone);
    void commitTreasureGroup(TRmgTreasureGroup* group, TRmgMapPosition position);
    void decorateUnderground();
    bool generate();
    bool writeMap(TAbstractFile* outfile);
    virtual ~type_random_map_generator();
    virtual void addObject(type_object* object, TRmgMapPosition position);

    inline int getSerializedMapVersion() const
    {
        switch (m_mapVersion) {
        case RMG_MAP_RESTORATION_OF_ERATHIA:
            return 14;
        case RMG_MAP_ARMAGEDDONS_BLADE:
            return 21;
        case RMG_MAP_SHADOW_OF_DEATH:
            return 28;
        }
        // Retail bug: another version falls off the end of this function.
    }

    void initializeObjectGenerators();
    int selectPrisonHero();
    bool canPlaceZone(TRmgZone* zone);
    void buildZoneBoundaries(TRmgTemplate* mapTemplate, int level);
    void propagateZoneDistances(TRmgZone* zone);
    void fillZoneArea(TRmgZone* zone, TRmgHalfEdge* first);
    void joinExtraZones(int originalZones, TRmgVoronoi* diagram);
    int countPlacedZoneConnections(TRmgZone* zone) const;
    void filterZonePositions(
        TRmgZone* zone, std::vector<TRmgMapPosition>& candidates, int mapSize);
    void drawIrregularZoneBoundary(
        TRmgPoint from, TRmgPoint to, int zoneIndex, int level, int roughness);
    void drawStraightZoneBoundary(
        TRmgPoint from, TRmgPoint to, int zoneIndex, int level);
    void traceZoneBoundary(TRmgHalfEdge* first, bool irregular);
    bool createGroundConnection(
        TRmgZone* source,
        TRmgZoneConnection* connection,
        std::vector<TRmgMapItem*>* borderItems,
        std::vector<TRmgMapPosition>* borderPositions);
    void floodConnectionRegion(TRmgMapPosition position);
    void floodShipyardWater(type_object* shipyard);
    bool createShipyardConnection(
        TRmgZone* source, TRmgZoneConnection* connection);
    bool canPlaceShipyard(TRmgMapPosition position);
    bool createSubterraneanGate(
        TRmgZone* source, TRmgZoneConnection* connection);
    bool placeMonolithBorderGuard(TRmgMapPosition position, TRmgZone* zone);
    void createMonolithConnection(
        TRmgZone* source,
        TRmgZoneConnection* connection,
        int prototypeIndex);
    void connectZones();
    // Random midpoint displacement, queued side branches, then terrain and
    // border cleanup.
    bool contains(const TRmgPoint& point) const
    {
        return point.getX() >= 0 && point.getX() < m_map.getWidth()
            && point.getY() >= 0 && point.getY() < m_map.getHeight();
    }
    void carveBranchingPaths();
    void repairWaterZoneBorders();
    void openConnectionPath(TRmgMapPosition position, unsigned char narrow);
    void markBorderObjectArea(TRmgMapPosition position, int color);
    int placeBorderGuard(
        TRmgMapPosition position, int count, TRmgZone* zone);
    type_object* createGuard(int value, TRmgZone* zone);
    bool placeObjectInZone(type_object* object, TRmgZone* zone);
    void placeGuard(int value, TRmgMapPosition position);
    int getZoneGuardValue(const TRmgZone* zone, int value) const;
    TRmgObjectPropertiesRef* selectObjectPrototype(
        int terrain, int objectType, int subtype);
    void countPrimaryTownZones();
    void resetMovementCosts();
    void buildRoadCostMap(TRmgMapPosition position);
    void createRoads();
    // It changes the artifact prototype and attempts to place its seer hut;
    // success transfers ownership to the generated map.
    bool placeSeerHutForArtifact(t_quest_artifact* object);
    void calculateQuestZoneDistances(TRmgZone* origin);
    bool placeQuestGroup(TRmgTreasureGroup* group, TRmgZone* origin);
    bool placeKeyTentGuard(type_object* object, int maxValue);
    void setHumanPlayer(int seat);
    void setTownChoice(int seat, int town);
    void removeObject(type_object* object);
    // Shared failure path of the key-tent and quest-artifact placements.
    void replaceObjectWithTreasure(type_object* object, int value);
    bool paintRoad(TRmgMapPosition position, int roadType);
    void createRiverToOutlet(TRmgMapPosition source);
    void markRiverJoinTargets();
    void markRiverOutletTargets();
    void markRiverCoastTarget(TRmgMapPosition position, int direction);
    void createRiverToJoin(TRmgMapPosition source);
    void createRivers();
    void writeMapHeader(TAbstractFile* outfile);
};

extern int g_rmgCreatureValueByLevel[];

#endif
