// Complete-only random-map generator declarations.
#ifndef HOMM3_RMG_H
#define HOMM3_RMG_H

#include "va.h"

#include <algorithm>
#include <bitset>
#include <string>
#include <vector>

// The masks of terrain.h open this header's own declarations: every object
// that reads rmg.h runs the ten mask initializers in all three retail images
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


// Hero ids a map format knows: RoE maps stop before the expansion heroes;
// the full roster is THeroID's kNumHeroes. Prisons in later formats hold
// only the first RMG_PRISON_HERO_COUNT.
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


// Original class spellings: the GOG Complete editor h3maped.exe (sha256
// 4480fba1...) compiles the same RMG with /GR. Its RTTI type descriptors and
// vtables appear in the game's vtable order (editor 0x540a04..0x540cbc, game
// 0x6409c0..0x640c44); the editor omits the three abstract map-interface
// tables. Class hierarchy descriptors confirm each base. Previous spellings:
//   type_progress_bar              was TProgressSink (editor vtable 0x540a04)
//   type_random_map                was TRmgMap (editor vtable 0x540a14)
//   type_road_map                  was TRmgRoadMapAdapter (editor vtable 0x540a34)
//   type_river_map                 was TRmgRiverMapAdapter (editor vtable 0x540a54)
//   type_object                    was TRmgObject (editor vtable 0x540a74)
//   type_monster                   was TRmgMonsterObject (editor vtable 0x540a88)
//   type_town                      was TRmgTownObject (editor vtable 0x540a9c)
//   type_flaggable                 was TRmgOwnableObject (editor vtable 0x540ab0)
//   type_random_artifact           was TRmgArtifactObject (editor vtable 0x540ac4)
//   type_resource_lump             was TRmgResourceObject (editor vtable 0x540ad8)
//   type_black_box                 was TRmgBlackBoxObject (editor vtable 0x540aec)
//   type_key_tent                  was TRmgKeyTentObject (editor vtable 0x540b00)
//   t_quest_artifact               was TRmgQuestArtifactObject (editor vtable 0x540b14)
//   type_seer_hut                  was TRmgSeerHutObject (editor vtable 0x540b28)
//   type_hero                      was TRmgHeroObject (editor vtable 0x540b3c)
//   type_scholar                   was TRmgScholarObject (editor vtable 0x540b50)
//   type_shrine                    was TRmgShrineObject (editor vtable 0x540b64)
//   type_spell_scroll              was TRmgSpellScrollObject (editor vtable 0x540b78)
//   type_witch_hut                 was TRmgWitchHutObject (editor vtable 0x540b8c)
//   type_treasure_def              was TRmgTreasureDef (editor vtable 0x540ba0)
//   type_artifact_def              was TRmgArtifactDef (editor vtable 0x540bb0)
//   type_black_box_creature_def    was TRmgBlackBoxCreatureDef (editor vtable 0x540bc0)
//   type_black_box_experience_def  was TRmgBlackBoxExperienceDef (editor vtable 0x540bd0)
//   type_black_box_gold_def        was TRmgBlackBoxGoldDef (editor vtable 0x540be0)
//   type_black_box_spells_def      was TRmgBlackBoxSpellsDef (editor vtable 0x540bf0)
//   type_map_dwelling_def          was TRmgMapDwellingDef (editor vtable 0x540c00)
//   type_resource_lump_def         was TRmgResourceLumpDef (editor vtable 0x540c10)
//   type_prison_def                was TRmgPrisonDef (editor vtable 0x540c20)
//   type_scholar_def               was TRmgScholarDef (editor vtable 0x540c30)
//   type_shrine_def                was TRmgShrineDef (editor vtable 0x540c40)
//   type_witch_hut_def             was TRmgWitchHutDef (editor vtable 0x540c50)
//   type_quest_creature_def        was TRmgQuestCreatureDef (editor vtable 0x540c60)
//   type_quest_experience_def      was TRmgQuestExperienceDef (editor vtable 0x540c70)
//   type_quest_gold_def            was TRmgQuestGoldDef (editor vtable 0x540c80)
//   type_spell_scroll_def          was TRmgSpellScrollDef (editor vtable 0x540c90)
//   type_key_tent_def              was TRmgKeyTentDef (editor vtable 0x540ca0)
//   t_abstract_random_generator    was TRmgGeneratorBase (editor vtable 0x540cb0)
//   type_random_map_generator      was TRmgGenerator (editor vtable 0x540cbc)
//   type_flaggable_def             was TRmgDwellingDef (base of type_map_dwelling_def)
// The map editor's own objects name the placement operations the generator
// shares with it (RTTI vtables and class hierarchy descriptors):
//   TTerrainPlacementOp            was TRmgTerrainBrush (terrainplacement.h)
//   TTerrainPlacementOp::TAbstractMap was TRmgMapInterface (editor vtable 0x53974c)
//   TMapLineFilter                 was TRmgLinePainterInterface (base of both line ops)
//   TRiverOp                       was TRmgRiverLinePainter (editor vtable 0x54183c)
//   TRiverOp::TAbstractMap         was TRmgRiverMapAdapterInterface (editor vtable 0x53952c)
//   TRiverPlacementOp              was TRmgRiverPainter (editor vtable 0x54185c)
//   TRoadOp                        was TRmgRoadLinePainter (editor vtable 0x5419d4)
//   TRoadOp::TAbstractMap          was TRmgRoadMapAdapterInterface (editor vtable 0x53956c)
//   TRoadPlacementOp               was TRmgRoadPainter (editor vtable 0x5419f4)
class TAbstractFile;
class TSpreadsheetResource;
class type_random_map_generator;
struct TRmgTemplateZone;
struct TRmgZone;
struct TRmgTerrainTile;
struct TRmgPoint;
class TObjectType;
struct TRmgObjectPropertiesRef;
class type_object;

// Complete's random-map object factories share this five-dword prefix.  The
// constructor at 0x534160 writes the four fields, while vtable 0x640b64 proves
// three virtual operations: an object factory taking three arguments, a
// two-argument value query, and a parameterless boolean property.  The method
// names remain role descriptions until retail-era source identifies their
// original spelling; their boundaries and arities are retail-byte facts.
// CodeWarrior places the vptr at the first virtual declaration: Mac's
// constructor 0x231cec stores it at +0 and the four fields at +4..+0x10,
// and createTreasureObject reads m_objectType at +4, so the virtuals are
// declared before the fields (MSVC's layout is the same either way).
class type_treasure_def {
public:
    type_treasure_def(int objectType, int subtype, int value, int density);
#if defined(HOMM3_RMG_HOTFIX)
    // Factories are deleted through this base.
    virtual ~type_treasure_def() {}
#endif

    // Shared caller 0x5464cd..0x5464de passes the selected property reference,
    // generator and zone, then consumes the result as a type_object pointer.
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

SIZE(type_treasure_def, 0x14);

// These identities come from the contiguous cross-build vtable roster.  The
// current-image constructor relocations independently fix each table address.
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

// The initializer at 0x538b10 expands these small constructors at their
// source-level `new` sites on Windows. Retail Mac keeps every one out of line
// beside its class's methods (0x231d68 .. 0x232c88) and calls them from the
// roster, so they are ordinary constructors defined in rmg.cpp.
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

// Retail writes both 0x640bac and 0x640bb8 after the retained base call.
// That is direct evidence for this two-level dwelling hierarchy. The
// Complete editor's hierarchy descriptor names the intermediate class:
// type_map_dwelling_def <- type_flaggable_def <- type_treasure_def.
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

SIZE(type_shrine_def, 0x14);
SIZE(type_witch_hut_def, 0x14);
SIZE(type_spell_scroll_def, 0x18);
SIZE(type_black_box_creature_def, 0x1c);
SIZE(type_artifact_def, 0x14);
SIZE(type_black_box_experience_def, 0x18);
SIZE(type_black_box_gold_def, 0x18);
SIZE(type_black_box_spells_def, 0x20);
SIZE(type_key_tent_def, 0x14);
SIZE(type_flaggable_def, 0x14);
SIZE(type_map_dwelling_def, 0x14);
SIZE(type_resource_lump_def, 0x14);
SIZE(type_prison_def, 0x18);
SIZE(type_scholar_def, 0x14);
SIZE(type_quest_creature_def, 0x1c);
SIZE(type_quest_experience_def, 0x18);
SIZE(type_quest_gold_def, 0x18);

struct TRmgVector {
    int m_x;
    int m_y;

    TRmgVector() {}
    TRmgVector(int newX, int newY) : m_x(newX), m_y(newY) {}

    int length() const;
    TRmgVector operator+(TRmgVector other) const;
    // The /Od SoD 3.1 game's comparison (0x5fd9d0), the outline walks'
    // closure test.
    bool operator!=(const TRmgVector& other) const
    {
        return m_x != other.m_x || m_y != other.m_y;
    }
    TRmgVector operator*(int scale) const;
    TRmgVector operator/(int divisor) const;
    // The analogous Graphics Gems vector dot is a tiny header inline. Retail
    // likewise expands both calls in buildVertices and retains no separate
    // body; the by-value operand also recovers that caller's register homes.
    // Mac multiplies the x components first in both circumcenter products
    // (0x25d048..0x25d074, 0x25d088..0x25d098). Byte-neutral in both Windows
    // images once the perpendicular is getRmgPerpendicular's; with the
    // constructed perpendicular, x first lowered the game's buildVertices
    // 96.19 -> 90.92.
    int dot(TRmgVector other) const
    {
        return m_x * other.m_x + m_y * other.m_y;
    }
};

// The random map generator's signed geometry point. Retail's RMG direction
// table (cinit at 0x530da0) and the Voronoi code construct it by value,
// which separates it from the TPoint<int> of the shared placement code
// (Point.h), whose retained TPoint<unsigned int> constructor (0x5b76b0)
// takes its coordinates by reference. The name is provisional. The absence
// of an atexit registration proves that destruction is trivial. The
// comparator is independently used by the RMG set cluster.
struct TRmgPoint {
    int m_x;
    int m_y;

    TRmgPoint() {}
    TRmgPoint(int newX, int newY) : m_x(newX), m_y(newY) {}

    // Retail Mac copies the offset before adding it (connectJunctionEntrance
    // 0x247d28..0x247d54, drawStraightZoneBoundary 0x23dc50): a by-value
    // operand. Windows-flat.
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
    // Retail Mac sets the result on the first unequal component
    // (traceZoneBoundary 0x23de2c, 0x23e0e4): an || of two inequalities,
    // not a negated operator==.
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

// The native distance callers pass the position's XY subobject as a TRmgPoint
// value, without constructing another point. This shared base reproduces
// that conversion; the retained Windows constructor keeps offsets 0/4/8
// and the same twelve-byte position layout.
struct TRmgMapPosition : TRmgPoint {
    int m_z;

    TRmgMapPosition() {}
    // Ordinary map-position constructor, retained immediately before canFitObject.
    // Its three stores and ret 12 prove the value ABI and 12-byte layout. Keeping
    // this body in the former support TU prevented natural expansion of the
    // authored calls in canPlaceObject, createRoads and appendZonePositions.
    // Their matching arithmetic alone does not prove constructor source calls.
    // The four-state ownership
    // control preserves all 26 retained bytes and emits exactly one definition.
    // Exposing the real body also expands calls that other retail callers retain;
    // their natural inlining state remains work. RMG is absent from Dreamcast;
    // original source-file ownership is still an inference under review. Generated
    // link-order tables and a synthetic PDB cannot independently establish it.
    // Retail retains this call through operator+ in addGuard, the river and the
    // treasure-group callers. Defining operator+ before this body is
    // byte-identical, so that boundary is not a source-order effect here.
    // Mac retail expands it where the Mac candidate calls an out-of-line body
    // (createRiverToOutlet, buildRoadCostMap) and claims no body of its own:
    // a header inline that VC6 still refuses at the retained call sites.
    // The /Od SoD 3.1 game's body (0x5fd6f0): the base default-constructed,
    // then x, y and z stored (inline cost 58; the member-initializer form
    // was 48). Adopted 2026-12-10 as the base of the RMG cascade: with it
    // and placeGuard's named zone index, createGroundConnection and
    // placeSeerHutForArtifact are exact in the game; floodWaterZoneDistances,
    // buildRoadCostMap and createRiverToOutlet are exact with it since the
    // cell's cost words are bitfields of TRmgMapItem (2026-12-11). The /Od
    // getMapItem(TRmgMapPosition) spelling (cost 55) still lowers
    // floodWaterZoneDistances, scoreObjectPlacement and fillZoneArea.
    VA(0x005355C0, 0x1A)
    TRmgMapPosition(int newX, int newY, int newZ)
    {
        m_x = newX;
        m_y = newY;
        m_z = newZ;
    }

    // The planar part by reference, for a by-value TRmgPoint parameter:
    // createMonolithConnection's four entrances (rmg.cpp has the evidence
    // and the measured alternatives). Role-derived name.
    const TRmgPoint& getPoint() const { return *this; }
    TRmgMapPosition& operator+=(const TRmgVector& offset);
    TRmgMapPosition& operator-=(const TRmgPoint& offset);
};

// Native callers copy both operands before constructing the translated value.
TRmgMapPosition operator+(TRmgMapPosition position, TRmgVector offset);

// Complete's zone-connection records are walked at a 0x1c-byte stride by
// the connection pass.  The first pointer identifies the opposite template
// zone; the three adjacent bytes select guard policy and record completion.
struct TRmgZoneConnection {
    TRmgTemplateZone* m_destination;             // +0x00
    int m_value;                             // +0x04
    bool m_unguarded;                        // +0x08
    unsigned char m_placeBorderObjects;      // +0x09
    bool m_connected;                        // +0x0a
    bool isConnected() const;
    void setConnected();
    // +0x0b aligns four int limits.
    // Retail connection reader 0x5382c9..0x538304 parses spreadsheet
    // columns 81..84 into +0x0c/+0x10/+0x14/+0x18. At 0x538307..0x53832b
    // it compares the first pair with humanPlayerCount and the second
    // pair with humanPlayerCount + computerPlayerCount before insertion.
    // Role-derived names, consistent with the TRmgTemplateZone limits below.
    int m_minimumHumanPlayers;               // +0x0c
    int m_maximumHumanPlayers;               // +0x10
    int m_minimumPlayers;                    // +0x14
    int m_maximumPlayers;                    // +0x18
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

// ReadRmgTemplateZones allocates 0xd4 bytes and constructs connections at
// +0xc4. ConnectZones reads its _First at +0xc8 and _Last at +0xcc;
// those pointer offsets must not be mistaken for the vector's own offset.
// Unresolved scalar groups retain offset-based names until their consumers
// establish their roles. Other field names are provisional retail roles.
struct TRmgTemplateZone {
    int m_zoneIndex;                    // +0x00
    int m_kind;                         // +0x04: ERmgTemplateZoneKind
    int m_size;                         // +0x08
    int m_minimumHumanPlayers;          // +0x0c
    int m_maximumHumanPlayers;          // +0x10
    int m_minimumPlayers;               // +0x14
    int m_maximumPlayers;               // +0x18
    int m_playerIndex;                  // +0x1c
    int m_townPlacement[8];
    // Template column 22: preserve zone alignment for neutral towns.
    bool m_neutralTownsMatchZone; // +0x40, provisional retail role
    unsigned char m_allowedTowns[kNumTownTypes];    // +0x41
    int m_mineCounts[7];
    int m_mineDensities[7];
    // chooseTerrain 0x532ab0 uses this template byte to prefer the aligned
    // town's native terrain table.
    // Complete-only provisional role name.
    bool m_useNativeTerrain;
    unsigned char m_allowedTerrain[8];  // +0x85
    int m_monsterStrength;              // +0x90
    // Template column 56: restrict guards to the zone's town alignment.
    bool m_guardsMatchZone;             // +0x94, provisional retail role
    unsigned char m_allowedMonsters[10]; // +0x95
    TRmgTreasureRange m_treasure[3];     // +0xa0
    std::vector<TRmgZoneConnection> m_connections; // +0xc4

#if defined(HOMM3_RMG_HOTFIX)
    void getTownCategories(s32* densities, s32* counts) const;
#endif
    int selectAllowedTown();
#if defined(HOMM3_RMG_HOTFIX)
    bool isUsable() const;
#endif
    TRmgZoneConnection* findConnection(int destinationZone);
};
SIZE(TRmgTemplateZone, 0xd4);

// The rmg.txt coordinator allocates this 0x38-byte object, assigns its
// name and size limits, and passes it to the zone reader in edx.
struct TRmgTemplate {
    std::string m_name;                  // +0x00
    std::vector<TRmgTemplateZone*> m_zones;   // +0x10
    char m_opaque0020[0x10];
    int m_minimumSize;                  // +0x30
    int m_maximumSize;                  // +0x34

    TRmgTemplate();
    ~TRmgTemplate();
    TRmgTemplateZone* findZone(int zoneIndex);
#if defined(HOMM3_RMG_HOTFIX)
    void getPlayerSlots(b8* humanSlots, b8* allSlots) const;
#endif
    bool hasPlayerSlots(s32 humanPlayers, s32 computerPlayers) const;
#if defined(HOMM3_RMG_HOTFIX)
    bool isUsable(s32 humanPlayers, s32 computerPlayers) const;
#endif
};
SIZE(TRmgTemplate, 0x38);

void readRmgTemplateZones(
    const TSpreadsheetResource* sheet, TRmgTemplate* mapTemplate,
    int firstRow, int endRow, int humanPlayers, int computerPlayers,
    int mapVersion);

// Retained fastcall helper at 0x545e00, also expanded by zone connections.
int getRmgGuardValue(int value, int strength);

// The eight clockwise neighbors are initialized at 0x530da0; group fit
// 0x5355e0 scans the whole domain when testing for an open neighbor.


// Voronoi's circumcenter arithmetic separates displacement vectors from
// positions: vector+vector is a member call, point+vector and point-point
// are free calls. All carry two signed dwords; names remain provisional.
// Retail rmg.obj expands all five where its callers use them, while their
// retained bodies sit in the Voronoi object after buildVertices: header
// inline definitions, emitted by the object that still calls them.
VA(0x005FDCB0, 0x1E) // caller 0x5fdc49; thiscall, hidden result + eight-byte operand
inline TRmgVector TRmgVector::operator+(TRmgVector other) const
{
    return TRmgVector(m_x + other.m_x, m_y + other.m_y);
}

// One expression: Mac stores both products straight into the returned
// vector (computeRmgCircumcenter 0x25d078..0x25d084); a result local adds
// a second pair of stores there. Byte-neutral on Windows, the retained
// body included.
VA(0x005FDCD0, 0x1D) // caller 0x5fdc2f; thiscall, ret 8
inline TRmgVector TRmgVector::operator*(int scale) const
{
    return TRmgVector(m_x * scale, m_y * scale);
}

VA(0x005FDCF0, 0x25) // callers 0x5fdc36/0x5fdc50; signed division, ret 8
inline TRmgVector TRmgVector::operator/(int divisor) const
{
    return TRmgVector(m_x / divisor, m_y / divisor);
}

// The quarter turn (-y, x) of a displacement. Mac copies the whole vector
// into an eight-byte temporary and builds the turned one from that copy at
// all five sites: computeRmgCircumcenter 0x25d054..0x25d06c,
// drawIrregularZoneBoundary 0x23d978..0x23d998, drawIslandBoundary
// 0x23e618..0x23e638, carveBranchingPaths 0x2473c0..0x2473e0 and
// connectJunctionEntrance 0x247c88..0x247ca8: an inline taking its operand
// by value, like the operators around it. With it CodeWarrior emits
// computeRmgCircumcenter's 488 bytes word for word and the map editor's
// body is exact (90.29 -> 100); the three exact path callers stay exact in
// both images and the game's carveBranchingPaths gains (99.12 -> 99.26).
// Measured alternatives in the circumcenter: a const-reference operand
// (editor 55.06, no Mac copy), a const member (editor flat, the game's
// buildVertices 83.15, no Mac copy), the constructor written in place (the
// former form: editor 90.29). No retained body and no native symbol: the
// name is role-derived, and free function against static member is not
// decided by any byte.
inline TRmgVector getRmgPerpendicular(TRmgVector vector)
{
    return TRmgVector(-vector.m_y, vector.m_x);
}

VA(0x005FDD20, 0x20)
inline TRmgPoint operator+(TRmgPoint point, TRmgVector offset)
{
    return TRmgPoint(point.m_x + offset.m_x, point.m_y + offset.m_y);
}

// The field-built result preserves all 32 retained bytes and improves the
// carveBranchingPaths expansion without adding a second arithmetic helper.
VA(0x005FDD40, 0x20)
inline TRmgVector operator-(TRmgPoint left, TRmgPoint right)
{
    return TRmgVector(left.m_x - right.m_x, left.m_y - right.m_y);
}

// Mac retail expands the three position operations below in every caller
// (createMonolithConnection, canPlaceTreasureGroup, commitTreasureGroup,
// addGuard, buildRoadCostMap, markRiverCoastTarget), where out-of-line
// bodies are called: header inline definitions.
// Native ground (0x243c40), road (0x24c18c), object-score (0x24288c)
// and coast (0x24ced0) callers copy both the full position and planar offset
// before forming the returned coordinate. A free by-value addition preserves
// those operands; the former member did not copy its position receiver.
// Keep the ordinary three-coordinate constructor in the canonical body.
// The ground, shipyard and road callers improve with it; object-score
// propagation still needs its surrounding lowering recovered, so it is
// lower there; do not flatten the addition.
inline TRmgMapPosition operator+(TRmgMapPosition position, TRmgVector offset)
{
    return TRmgMapPosition(position.m_x + offset.m_x, position.m_y + offset.m_y, position.m_z);
}

// Y-before-X leaves the shipyard residual. Explicit sum operands are
// neutral; keep X-before-Y.
inline TRmgMapPosition& TRmgMapPosition::operator+=(const TRmgVector& offset)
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

// Complete-only Voronoi addSite 0x5fd790 passes whole site positions to
// retained integer predicates. Aggregate-by-value arguments occupy the
// stack under /Gr: orientation 0x5fdae0 returns with ret 0x18, distance
// 0x5fdb10 with ret 0x10. Names describe the proven geometry operations.
int getRmgPointOrientation(TRmgPoint first, TRmgPoint second, TRmgPoint third);
// addSite keeps its call. carveBranchingPaths squares its offset in place
// (Mac 0x24761c..0x24763c: x first, no operand copies), not through this body.
// One expression, no difference locals: the map editor's isPointOnSegment
// (0x4cc6f2) computes the edge first and forms each endpoint distance at its
// own test, which VC6 /O1 does only when the whole distance is a single-use
// expression; with dy and dx locals it kept all four differences ahead of
// the edge (59.01). The retained game body and addSite's three calls are
// byte-identical either way, and Mac 0x25c3b4 adds the x square to the y
// square as written here; the y term first lowers the retained body (99.71).
VA(0x005FDB10, 0x21)
MAC_ADDRESS(0x25c3b4, 0x38) // anchor-callee addSite; Complete-only, ret 0x10; MAC_ABSTRACTION_FROM(tokens1:311342e68a5c,100.0000): aa93e92de's retail object split makes the squared distance a header inline body that carveBranchingPaths expands; CodeWarrior emits no out-of-line copy for addSite's call.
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

// The terrain noise generator 0x53ed00 keeps a vector of nine-dword regions.
// Its subdivision helper 0x53e9e0 copies each complete region, halves both
// coordinate intervals, and replaces three corner samples for each quadrant.
// Offsets +0..0xc are bounds; +0x10/+0x14/+0x18/+0x1c correspond to
// (minX,minY)/(minX,maxY)/(maxX,minY)/(maxX,maxY); +0x20 controls the random
// displacement range. These Complete-only role names have no DC counterpart.
struct TRmgNoiseRegion {
    TRmgZoneBounds m_bounds;
    int m_corners[4];
    int m_variation;
};
SIZE(TRmgNoiseRegion, 0x24);

// Passed as a four-dword value immediately after the region. 0x53ed00
// passes averages of corners 0/2, 0/1, 1/3 and 2/3 in these four slots.
// Random displacements are drawn in minX/minY/maxX/maxY order before the
// center displacement; the field order preserves the by-value call ABI.
struct TRmgNoiseMidpoints {
    int m_minYValue;
    int m_minXValue;
    int m_maxYValue;
    int m_maxXValue;
};
SIZE(TRmgNoiseMidpoints, 0x10);

void subdivideRmgNoiseRegion(std::vector<TRmgNoiseRegion>& pending,
    TRmgNoiseRegion region,
    TRmgNoiseMidpoints midpoints,
    int centerValue);

class type_object;

// The six-bit signed land field is fixed by retail's `shl 26; sar 26`
// extraction in the river-delta path.  The four-bit field at bit 26 is
// tested as a unit when river routing prices an already decorated tile.
struct TRmgGroundTile {
    // All three painter adapters exchange integer kinds. The terrain setter
    // 0x532190 writes that generic integer directly, and getter 0x5322c0
    // sign-extends six bits. No Dreamcast enum declaration exists here.
    // Signed storage remains provisional: the existing TTerrainType field
    // plus casts in both integer setters emits identical setter/getter and
    // connection-pass bytes in eight field/local models. Integer setter
    // parameters alone do not distinguish those source declarations.
    signed m_landType : 6;
    // Retail terrain adapter 0x532190 stores an eight-bit frame at bit 6;
    // getter 0x532288 sign-extends it. River adapter 0x532520 writes the
    // four-bit type at 14 and eight-bit frame at 18; 0x5327c0 sign-extends
    // both. Role-derived names; original spellings unknown.
    signed m_terrainFrame : 8;
    signed m_riverType : 4;
    signed m_riverFrame : 8;
    // Road adapter 0x532360 writes this at bit 26; getter
    // 0x532447..0x532450 sign-extends four bits.
    signed m_roadType : 4;
    unsigned m_unknown30 : 2;
};

struct TRmgGroundTileData {
    // Road adapter 0x532360 writes all eight low bits; 0x53244a/0x532453
    // sign-extends the frame.
    signed m_roadFrame : 8;
    // Bit k bars a river from entering through side k. North is up:
    //     3
    //   2 . 0
    //     1
    unsigned m_blockedDirections : 4;
    unsigned m_connectionDirection : 3;
    // Adapter setters store paired flips: terrain 0x5321e6 (bits 15/16),
    // river 0x532587 (17/18), road 0x5323bd (19/20). The matching getters
    // extract each bit into TRmgTerrainTile's flipX/flipY bytes.
    unsigned m_terrainFlipX : 1;
    unsigned m_terrainFlipY : 1;
    unsigned m_riverFlipX : 1;
    unsigned m_riverFlipY : 1;
    unsigned m_roadFlipX : 1;
    unsigned m_roadFlipY : 1;
    unsigned m_coastal : 1;
    // BuildRoadCostMap proves these two Complete-only routing flags at bits
    // 22 and 25.  The first marks an object entrance whose adventure-object
    // traits constrain approach directions; the second admits the tile to
    // the road-cost flood.
    unsigned m_objectEntrance : 1;
    // 0x535ee0 traces a closed placement perimeter into the point vector
    // at +0x38 (append 0x535fb2, closure 0x536051..0x536062). Accepted
    // placement 0x5468e8 calls it, then marks these points with bit 23
    // at 0x546923; 0x54b6df and 0x54bad5 mark the same outline in the
    // quest placement paths. Checker 0x546ed5 requires the marked bit.
    unsigned m_placementOutline : 1;
    unsigned m_connectionVisited : 1;
    unsigned m_passable : 1;
    unsigned m_obstacleFill : 1;
    unsigned m_pathClearance : 1;
    unsigned m_paintZoneTerrain : 1;
    // River adapters set bit 29 for a nonzero river kind (0x532769..0x532780).
    // Mountains, lakes and gem mines also mark joins before a river is painted.
    // Coastal and map-edge outlets use the separate flag at bit 30.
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
// These are Complete-only role names; no Dreamcast RMG records survive.
struct TRmgObjectPlacementRule {
    int m_index;                         // +0x00
    int m_terrainScores[kNumTerrainTypes];             // +0x04
    std::vector<int> m_adjacentScores;    // +0x2c
    std::vector<int> m_blockedScores;     // +0x3c
};





// The prototype is the existing objects.txt TObjectType, whose 0x4c layout
// and masks are independently recovered in the object-type compiland.
// 0x532c80 owns the outline vector; 0x532e40 lazily fills the 8x6 priorities.
struct TRmgObjectPropertiesRef {
    TObjectType* m_prototype;              // +0x00
    // Retail 0x536560 binds the first recommended terrain.
    int m_preferredTerrain;               // +0x04, rand_trn.txt rule binding
    unsigned m_refCount;                   // +0x08
    int m_prototypeIndex;
    // Lazy builder 0x532c80 owns outline; 0x532e40
    // initializes overlapPriorities and the +0xe4 flag. +0xe5..e7 aligns the tail.
    TRmgObjectPlacementRule* m_placementRule; // +0x10
    std::vector<TRmgVector> m_outline;        // +0x14
    int m_overlapPriorities[8][6];         // +0x24
    bool m_prioritiesInitialized; // +0xe4

    TRmgObjectPropertiesRef(TObjectType* prototype);

    void buildOutline();
    void buildOverlapPriorities();
};

// Mac's constructor 0x2303ec stores the vptr at +0 and m_properties at +4;
// CodeWarrior places the vptr at the first virtual declaration.
class type_object {
public:
    virtual ~type_object();
    virtual void releaseReservation();
    // The quest-artifact override at 0x533a50 clears owned state, and its
    // generator callee replaces this object's property reference. These
    // mutable operations reject the earlier const receiver placeholder.
    virtual bool completePlacement();
    virtual void write(TAbstractFile* outfile, int version);

    TRmgObjectPropertiesRef* m_properties; // +0x04
    TRmgMapPosition m_position;             // +0x08
    // Placement scorer 0x536bc0 marks this relation.
    bool m_candidateCovers;
    // Placement scorer 0x536bc0 marks this relation.
    bool m_candidateBehind;
    // Placement scorer 0x536bc0 marks this relation.
    bool m_adjacentToCandidate;
    // Placement scorer 0x536bc0 marks this relation.
    bool m_overlapsCandidate;
    // Placement scorer 0x536bc0 marks this relation.
    bool m_blockedByCandidate;

    type_object(TRmgObjectPropertiesRef* newProperties);
    // Footprint mask cell (column, row)
    // lies at position - (column, row): the mask grows west and north from the
    // object's bottom-right cell P. North is up.
    //   (2,1) (1,1) (0,1)
    //   (2,0) (1,0) (0,0)=P
    // Shipyard water probing copies all three fields from the object before
    // adding offsets; this value accessor models that copy boundary. The
    // name is inferred from the Complete-only retail use. Mac retail expands
    // it in every caller (createMonolithConnection, placeSeerHutForArtifact,
    // addGuard) where an out-of-line body is called: a header inline.
    const TRmgMapPosition& getPosition() const { return m_position; }
    // The property reference by value. addObject reads its prototype through
    // it: retail takes the object, its properties and the prototype through
    // one register there, an inlined getter's result (rmg.cpp has the
    // evidence). Role-derived name; other property reads stay direct until
    // measured.
    TRmgObjectPropertiesRef* getProperties() const { return m_properties; }
    // The /Od SoD 3.1 game's property swap (0x621de0, from
    // placeSeerHutForArtifact): release the old reference, take the new.
    // Role-derived name.
    void setProperties(TRmgObjectPropertiesRef* properties)
    {
        m_properties->m_refCount--;
        m_properties = properties;
        m_properties->m_refCount++;
    }
    TRmgMapPosition getPlacedGroupPosition(const TRmgMapPosition& groupPosition) const;
#if defined(HOMM3_RMG_HOTFIX)
    TRmgMapPosition getEntrance() const;
#endif

    void clearPlacementMarks();

    // The footprint scorer's marks, each read and set through its own
    // accessor in the /Od SoD 3.1 game (0x602340..0x6024b0, behind the
    // scorer). Role-derived names.
    bool isAdjacentToCandidate() const { return m_adjacentToCandidate; }
    bool isCandidateBehind() const { return m_candidateBehind; }
    bool isCandidateCovers() const { return m_candidateCovers; }
    bool isBlockedByCandidate() const { return m_blockedByCandidate; }
    bool isOverlapsCandidate() const { return m_overlapsCandidate; }
    // This object's overlap priority at map cell (x, y) of its footprint.
    int getOverlapPriority(int x, int y) const
    {
        return m_properties->m_overlapPriorities[m_position.m_x - x][m_position.m_y - y];
    }
    void setAdjacentToCandidate() { m_adjacentToCandidate = true; }
    void setCandidateBehind() { m_candidateBehind = true; }
    void setCandidateCovers() { m_candidateCovers = true; }
    void setBlockedByCandidate() { m_blockedByCandidate = true; }
    void setOverlapsCandidate() { m_overlapsCandidate = true; }
};

// Group objects have local XY coordinates; placement replaces the level.
// Mac canPlaceTreasureGroup and commitTreasureGroup expand it where the Mac
// candidate called an out-of-line body: a header inline.
inline TRmgMapPosition type_object::getPlacedGroupPosition(
    const TRmgMapPosition& groupPosition) const
{
    TRmgMapPosition position = getPosition();
    position.m_x += groupPosition.m_x;
    position.m_y += groupPosition.m_y;
    position.m_z = groupPosition.m_z;
    return position;
}

// Provisional Complete-only role: createGuard (0x540b20) allocates 0x2c and
// installs vtable 0x640a84. Slot 3 (0x5331f0) serializes the id, count and
// disposition below; +0x28 is neither initialized nor read by those bodies.
class type_monster : public type_object {
public:
    int m_objectId;       // +0x1c
    int m_count;          // +0x20, serialized as two bytes
    int m_disposition;    // +0x24, serialized as one byte
    int m_unknown28;      // +0x28

    type_monster(TRmgObjectPropertiesRef* properties, int count,
        int disposition, int objectId);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_monster, 0x2c);

// Complete town vtable 0x640a94; constructor expansion at 0x54543d
// stores owner/fort/id in the 0x28-byte allocation. Names are role-derived.
// Value/reference argument combinations and an ordinary out-of-class body
// leave both placement callers unchanged; neither model improves their residual.
class type_town : public type_object {
public:
    int m_objectId;
    int m_player;
    unsigned char m_hasFort;
    type_town(TRmgObjectPropertiesRef* properties, int player,
        unsigned char hasFort, int objectId);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_town, 0x28);

// Provisional Complete-only role. The shipyard path allocates 0x1c bytes,
// calls type_object's constructor, then replaces its vptr with 0x640aa4.
// That table shares the base's middle slots and overrides serialization:
// 0x533460 appends an unowned player byte and three reserved bytes.
class type_flaggable : public type_object {
public:
    type_flaggable(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};

// Artifact factory 0x5341f0 allocates the base 0x1c extent and installs
// vtable 0x640ab4. Its writer adds one zero byte after type_object's record;
// no additional instance fields are present. Complete-only role spelling.
class type_random_artifact : public type_object {
public:
    type_random_artifact(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_random_artifact, 0x1c);

// These four factories allocate the same 0x1c base extent and change only
// the writer vptr. Their distinct default H3M payloads prove separate classes;
// the Complete-only class spellings below describe those roles.
// Retail vtable 0x640ac4. The editor's class hierarchy descriptor lists
// type_resource_lump <- type_random_artifact <- type_object.
class type_resource_lump : public type_random_artifact {
public:
    type_resource_lump(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_resource_lump, 0x1c);

// Pandora's Box factories 0x534380/0x534410/0x534490 allocate 0x54 bytes
// and install vtable 0x640ad4. Writer 0x5336f0 identifies each payload field;
// the spell factory 0x534520 appends integer spell indices to the vector.
// The vector begins at +0x44 (its allocator byte), with _First at +0x48.
// These are provisional Complete-only role names, not Dreamcast identities.
class type_black_box : public type_object {
public:
    int m_experience;                  // +0x1c
    int m_resources[NUM_RESOURCES];                // +0x20, gold at +0x38
    int m_creatureType;                // +0x3c, -1 means no creature reward
    int m_creatureCount;               // +0x40
    std::vector<int> m_spells;         // +0x44

    type_black_box(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_black_box, 0x54);

// Seer-hut factories 0x534b90/0x534cc0/0x534db0 allocate this 0x34-byte
// reward object (vtable 0x640b04). Writer 0x533a90 proves the field roles.
// Complete-only names are provisional; no Dreamcast RMG class is available.
class type_seer_hut : public type_object {
public:
    int m_artifact;                    // +0x1c, required quest artifact
    int m_experience;                  // +0x20
    int m_resourceType;                // +0x24, defaults to gold (6)
    int m_resourceCount;               // +0x28
    int m_creatureType;                // +0x2c, defaults to -1
    int m_creatureCount;               // +0x30

    type_seer_hut(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
    // The /Od SoD 3.1 game's creature-reward setter (0x602710), called by
    // the creature quest definition's generate. Role-derived name.
    // The /Od SoD 3.1 game's quest-artifact setter (0x621d70). Role-derived
    // name.
    void setArtifact(int artifact) { m_artifact = artifact; }
    void setCreatureReward(int creatureType, int creatureCount)
    {
        m_creatureType = creatureType;
        m_creatureCount = creatureCount;
    }
};
SIZE(type_seer_hut, 0x34);

// Artifact wrapper vtable 0x640af4 shares the ordinary artifact writer at
// 0x533500. It owns the pending seer hut until placement transfers it to
// the map; 0x533a50 clears that pointer on both success and failure.
class t_quest_artifact : public type_random_artifact {
public:
    type_random_map_generator* m_generator; // +0x1c
    type_seer_hut* m_seerHut;             // +0x20
    type_treasure_def* m_definition;        // +0x24

    t_quest_artifact(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, type_seer_hut* seerHut,
        type_treasure_def* definition);
    virtual ~t_quest_artifact();
    virtual bool completePlacement();
    // The /Od SoD 3.1 game's getters (0x621dc0, 0x621da0). Role-derived
    // names.
    type_seer_hut* getSeerHut() const { return m_seerHut; }
    type_treasure_def* getDefinition() const { return m_definition; }
};
SIZE(t_quest_artifact, 0x28);

// Key-tent definition factory 0x534fd0 allocates 0x24 bytes, installs
// vtable 0x640ae4, and supplies its generator and value. The writable
// override tries a corresponding guard, then substitutes another treasure
// if that placement fails. Its record uses the ordinary object writer.
// Complete-only class and method spellings describe the recovered roles.
class type_key_tent : public type_object {
public:
    type_random_map_generator* m_generator; // +0x1c
    int m_value;                           // +0x20

    type_key_tent(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, int value);
    virtual bool completePlacement();
};
SIZE(type_key_tent, 0x24);

// Retail vtable 0x640b24.
class type_scholar : public type_object {
public:
    type_scholar(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_scholar, 0x1c);

// Retail vtable 0x640b34.
class type_shrine : public type_object {
public:
    type_shrine(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_shrine, 0x1c);

// Complete-only spell-scroll object. Factory 0x534ed0 allocates 0x20
// bytes, stores its selected spell at +0x1c and installs vtable 0x640b44.
// Writer 0x533ff0 emits that spell as one byte. Original class name unknown.
class type_spell_scroll : public type_object {
public:
    int m_spell; // +0x1c, role-derived name
    type_spell_scroll(TRmgObjectPropertiesRef* properties, int spell);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_spell_scroll, 0x20);

// Retail vtable 0x640b54.
class type_witch_hut : public type_object {
public:
    type_witch_hut(TRmgObjectPropertiesRef* properties);
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_witch_hut, 0x1c);

// Factory 0x5348d0 allocates this 0x2c-byte derived object after reserving a
// hero. Vtable 0x640b14 slot 1 releases that reservation through the generator
// at +0x1c; the original Complete-only class spelling is unavailable.
class type_hero : public type_object {
public:
    type_random_map_generator* m_generator; // +0x1c
    int m_objectId;                         // +0x20
    int m_heroIndex;                        // +0x24
    int m_experience;                       // +0x28, prison definition experience

    type_hero(TRmgObjectPropertiesRef* properties,
        type_random_map_generator* generator, const int& objectId, int heroIndex,
        int experience);

    virtual void releaseReservation();
    virtual void write(TAbstractFile* outfile, int version);
};
SIZE(type_hero, 0x2c);

struct TRmgMapItem {
    std::vector<type_object*> m_objects;    // +0x00
    TRmgMapPosition m_previousTile;         // +0x10
    // The two cost words are bitfields of the cell itself, not members of
    // nested records: every access in the /Od SoD 3.1 game is a plain
    // field mask either way, but a nested record costs each access two
    // more IL tuples, and retail's inline decisions need the lighter
    // accessors (setMovementCost at 39, a free site; setZonePath at 60):
    // with them buildRoadCostMap, floodWaterZoneDistances and
    // createRiverToOutlet are exact under the /Od TRmgMapPosition(x, y, z)
    // (lane GA, 2026-12-11). The tile, tile-data and connection words stay
    // records: TRmgMapItem::clear copies two of them whole.
    unsigned m_cost : 16;                   // +0x1c
    // Zone flood 0x53f1a0 clears this high word at the seed (0x53f242),
    // stays in the supplied zone (0x53f339), and relaxes it with step
    // costs 2/3 (0x53f34a..0x53f377). Ground-connection selection reads
    // it at 0x5412e9..0x5412ef to rank candidate crossings.
    unsigned m_zonePathCost : 16;
    // The connection pass extracts the signed zone id from bits 16..23
    // with `shl 8; sar 24` while ranking candidate squares by the low word.
    unsigned m_objectDistance : 16;         // +0x20
    signed m_zone : 8;
    signed m_connectionZone : 8;
    TRmgGroundTile m_tile;                  // +0x24
    TRmgGroundTileData m_tileData;          // +0x28
    TRmgBorderConnection m_connection;  // +0x2c

    // Inferred helper; no native record. replaceObjectWithTreasure reads the
    // cell's zone through it: the inline site restores retail's call set in
    // placeSeerHutForArtifact (game 94.22 -> 99.05 with that function's other
    // two facts). Other zone reads stay direct until measured.
    int getZone() const { return m_zone; }
    // The /Od SoD 3.1 game's setter (0x60b610). Role-derived name.
    void setZone(int zone) { m_zone = zone; }
    // The /Od SoD 3.1 game's getter (0x610f40). Role-derived name.
    int getConnectionZone() const { return m_connectionZone; }

    // The object-distance flood's cost word. The /Od SoD 3.1 game keeps
    // both out of line (0x611430, 0x611460, behind addObject, their first
    // caller). Role-derived names.
    unsigned int getObjectDistance() const { return m_objectDistance; }
    void setObjectDistance(int distance) { m_objectDistance = distance; }

    // Routing reads of the /Od SoD 3.1 game (movement cost 0x5ff450, road
    // type 0x5ff800, blocked sides 0x61ec30, predecessor 0x611d20, outlet
    // mark 0x601150). Role-derived names.
    unsigned int getMovementCost() const { return m_cost; }
    // The /Od SoD 3.1 game's zone-crossing reads (path cost 0x5ff420,
    // direction 0x6130b0, both in createGroundConnection). Role-derived names.
    unsigned int getZonePathCost() const { return m_zonePathCost; }
    unsigned int getConnectionDirection() const { return m_tileData.m_connectionDirection; }
    int getRoadType() const { return m_tile.m_roadType; }
    unsigned int getBlockedDirections() const { return m_tileData.m_blockedDirections; }
    TRmgMapPosition getPreviousTile() const { return m_previousTile; }
    void setRiverOutletTarget(bool target) { m_tileData.m_riverOutletTarget = target; }

    // Connection-mark reads of the path opener (openConnectionPath has the
    // evidence): retail tests the present bit in memory and loads the key
    // colour separately, and the two inline sites are part of the count
    // that leaves its first map lookup a call. Role-derived names.
    unsigned char isConnectionPresent() const { return m_connection.m_present; }
    // The /Od SoD 3.1 game's setter (0x611dc0). Role-derived name.
    void setConnection(bool present, int guardColor)
    {
        m_connection.m_present = present;
        m_connection.m_guardColor = guardColor;
    }
    int getGuardColor() const { return m_connection.m_guardColor; }

    TRmgMapItem();
    // Written out in rmg.cpp, behind the constructor.
    ~TRmgMapItem();
    void clear();
    void write(TAbstractFile* outfile);
    // Retained cell writer 0x546940; four scalar inputs, terrain fields only.
    void setTerrain(int terrain, int frame,
        unsigned char flipX, unsigned char flipY);
    void setRoad(int roadType, int frame,
        unsigned char flipX, unsigned char flipY);
    void setRiver(int riverType, int frame,
        unsigned char flipX, unsigned char flipY);

    // CreateRiver's predicate reads shift the high tile bits and test a
    // byte result. These queries recover that boundary; direct field tests
    // instead use dword masks. Names remain provisional without RMG symbols.
    bool isRiverJoinTarget() const { return m_tileData.m_riverJoinTarget != 0; }
    bool isRiverOutletTarget() const { return m_tileData.m_riverOutletTarget != 0; }
    bool isNearRiver() const { return m_tileData.m_nearRiver != 0; }

    // PaintZoneTerrain extracts bit 28 then tests its byte result. The
    // direct field condition instead folds to a dword mask. The /Od SoD 3.1
    // game's body (0x60ccd0) converts the bit to bool (neg/sbb/neg), as do
    // the other flag queries below (0x5ffb70, 0x5ff860, 0x5ff830, 0x61b6c0,
    // 0x613370); byte-neutral in both images against an unsigned char result.
    // isObjectEntrance and isConnectionVisited keep the bare read (below).
    bool shouldPaintZoneTerrain() const
    {
        return m_tileData.m_paintZoneTerrain != 0;
    }
    // The /Od SoD 3.1 game's setter (0x60b5c0). Role-derived name.
    void setPaintZoneTerrain(bool paint) { m_tileData.m_paintZoneTerrain = paint; }

    // Placement helpers 0x531170/0x5318b0/0x531cf0 all shift bit 22 and
    // test the truncated byte. Direct bitfield conditions fold to a dword
    // mask; keep this same ordinary query at each recovered boundary.
    // FLAGGED FOR CLEANUP (accepted for 100%): the /Od body (0x5ffb70)
    // converts with an explicit compare (`!= 0`, `!!` and `0 !=` are all
    // byte-identical there); each of them, and an unsigned char result,
    // moves the map editor's buildRoadCostMap 100 -> 99.06 (the operands
    // of the last cost store's bitfield merge swap). The bare bit read
    // keeps it exact (docs/cleanup/levers.md).
    bool isObjectEntrance() const
    {
        return m_tileData.m_objectEntrance;
    }

    // ScoreObjectPlacement reads path clearance (bit 27) with shr/test dl.
    // This byte result preserves that narrow test; a direct bitfield
    // condition instead folds to test dword ptr [item+0x28],imm.
    bool hasPathClearance() const
    {
        return m_tileData.m_pathClearance != 0;
    }

    // Native Mac group callers expand this byte-valued predicate. The
    // ordinary source-defined control retains calls; direct field tests
    // omit its Boolean result. This class body reproduces that predicate
    // shape; its seven-unit Windows control loses no exact functions.
    // Water remains passable here; callers apply their own water policy.
    // The /Od SoD 3.1 game's body (0x5ffb10) reads the land type field
    // directly, with no getLandType() call. That costs 44 (not free, against
    // 39 through the getter): placeMineSite then keeps retail's third clear()
    // a call (98.38 -> 100 with the direct-return getLevelPosition), and the
    // /Od-shaped decorateMapCell and buildRoadCostMap need their braced
    // bodies (rmg.cpp has the measurements).
    bool isPassable() const
    {
        return m_tileData.m_passable && m_tile.m_landType != eTerrainRock;
    }

    // RepairWaterZoneBorders tests this flag after truncating it to a byte
    // at 0x53fe30, then isPassable(), whose rock test folds into the
    // caller's own and leaves the dword bit test.
    bool hasObstacleFill() const
    {
        return m_tileData.m_obstacleFill != 0;
    }

    // Border connections protect their cells from changes to path
    // reservations. Setting either mark clears the other.
    void setObstacleFill(unsigned char obstacleFill);
    void setPathClearance(unsigned char pathClearance);

    // Drops a removed object from this cell and frees the cell once it is
    // empty. The game's generator expands it in removeObject (0x54bc50);
    // the map editor keeps it out of line (h3maped 0x499ee8), called by its
    // generator's removeObject and by the random object placer.
    void removeObject(type_object* object);
    int getObjectType() const;
    // Mac footprint scoring (0x235640) and both monolith arms of the road
    // flood (0x24be74, 0x24bf94) keep the const vector data() call that
    // CodeWarrior retains one inline level below a const accessor, as in
    // getObjectType's expansions; direct subscripts expand it. The /Od
    // SoD 3.1 game's body (0x5ff740) returns the pointer by value.
    // Role-derived name.
    type_object* getObject(int index) const { return m_objects[index]; }
    // The /Od SoD 3.1 game's object count (0x602310). Role-derived name.
    int getObjectCount() const { return m_objects.size(); }

    // Group fit 0x546ed5 shifts bit 23 and tests the byte result.
    bool isPlacementOutline() const
    {
        return m_tileData.m_placementOutline != 0;
    }
    // Connection flood: the visited bit is read and written through the
    // same byte boundary the other flag queries use.
    // FLAGGED FOR CLEANUP (accepted for 100%): the /Od body (0x613370)
    // converts with an explicit compare; with it the game's
    // createShipyardConnection is 97.61 (the expanded getRmgGuardValue
    // takes other registers). The bare bit read keeps it exact
    // (docs/cleanup/levers.md).
    bool isConnectionVisited() const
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

    // Retail road/river relaxation copies the predecessor to a separate
    // parameter home before storing cost and coordinates. The by-value
    // boundary is inferred from those repeated x86 copies; the name is
    // provisional because Dreamcast contains no RMG compiland. Keeping
    // the scalar cost write and struct assignment directly in each caller
    // loses that snapshot in BuildRoadCostMap. The /Od SoD 3.1 game
    // (0x6000d0) also resets cells through it with the constant 32000
    // (resetMovementCosts, buildZoneConnectionPaths, prepareJunctionZone).
    // The cost is unsigned, the bitfield's own type: with an int the map
    // editor's resetMovementCosts writes the constant as an xor (98.21)
    // and the game's createRoads and createRiverToJoin fall below 100.
    void setMovementCost(unsigned int cost, TRmgMapPosition previous)
    {
        m_cost = cost;
        m_previousTile = previous;
    }

    // Connection-path state: zone path cost, direction and connection zone.
    // The map editor keeps it out of line in buildZoneConnectionPaths
    // (h3maped 0x4a59e2, thiscall, ret 0xc) and expands it in both floods
    // and the island reset; the game expands it everywhere. Retail Mac
    // expands the same three stores in this order wherever it is used
    // (0x242a70..0x242a8c, floodWaterZoneDistances 0x241014..0x241024),
    // so it is an in-class inline.
    VA_AT(h3maped, 0x004a59e2, 0x41)
    void setZonePath(int cost, int direction, int connectionZone)
    {
        m_zonePathCost = cost;
        m_tileData.m_connectionDirection = direction;
        m_connectionZone = connectionZone;
    }

};

// Each path mark is stored as the given byte; setting one clears the other.
// Mac commit 0x24abfc..0x24ac24 stores the obstacle fill before clearing the
// path clearance, and its copy-back (0x24ac28) inserts the saved byte as the
// bit. Retail group commit 0x5469b0 stores both saved bytes the same way.
// Mac addGuard (0x2331d8, 0x233504, 0x233648) keeps the same per-setter
// store order: the set mark first, then the cleared one.
// carveBranchingPaths (Mac 0x247098, 0x247708) keeps the same order.
// The map editor's random object placer calls both (h3maped 0x4af463).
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
#if defined(HOMM3_RMG_HOTFIX)
    if (entry != m_objects.end())
#else
    if (entry)
#endif
    {
        m_objects.erase(entry);
        if (m_objects.empty()) {
            m_tileData.m_objectEntrance = 0;
            m_tileData.m_passable = 1;
        }
        m_objectDistance = 32700;
    }
}

// The type of the cell's first object. Mac keeps it out of line after
// removeObject (0x22d308), called by floodConnectionCosts (0x22dc10,
// 0x22dd58) and buildRoadCostMap (0x24be20, 0x24c2a0) at their entrance
// tests; Windows expands it. Role-derived name.
MAC_ADDRESS(0x22d308, 0x18)
inline int TRmgMapItem::getObjectType() const
{
    TObjectType* prototype = m_objects[0]->getProperties()->m_prototype;
    return prototype->getType();
}

class type_random_map : public TTerrainPlacementOp::TAbstractMap {
public:
    bool m_ownsMapItems;                    // +0x04
    // The ownership flag is a byte at +4 after the vptr, and mapItems starts
    // at +8.
    TRmgMapItem* m_mapItems;                // +0x08
    int m_mapWidth;                         // +0x0c
    int m_mapHeight;                        // +0x10
    int m_numberLevels;                     // +0x14

    // Owning constructor retained at 0x530fb0, called by the generator base
    // and temporary treasure-group maps. Three dimensions, thiscall ret 0xc.
    type_random_map(int width, int height, int levels);

    // The buffer-first view signature preserves the dimension values before
    // GetMapItem computes the plane pointer. In RepairWaterZoneBorders the
    // constructor/painting range 0x540124..0x54020c matches all 232 bytes after
    // relocation resolution and segment placement.
    // Controls: dimensions-first scalar arguments reload fields; a map/level
    // pair stores width early; a separate plane local keeps the wrong multiply
    // operand. Field assignments stay in the body: an all-member initializer
    // list moves the vptr store past them. Other view callers remain partial.
    // Store-order control: items before width/height makes createWaterZoneIsland
    // (0x53efa0) exact and keeps repairWaterZoneBorders exact. The six
    // orders were scored across all seven header consumers. Restoring the old
    // width/height/items order loses the island's constructor scheduling;
    // the separate caller-only control does not recover it.
    // Paired TRmgPoint/grid-point size arguments, by value/reference and in both
    // orders, leave the underground entry unchanged. Grouping the map's own
    // three dimensions as a position changes retry bodies but closes no further
    // function. Neither interface/layout change is adopted.

    // A one-level view of an existing plane. Mac 0x22d320 stores its fourth
    // argument (r7) as numberLevels and all eight view callers pass 1, so
    // the level count defaults to a single plane; Windows folds it into
    // the expanded body.
    // Written out in rmg.cpp, ahead of the three-argument constructor.
    type_random_map(TRmgMapItem* items, int width, int height, int levels = 1);

    virtual ~type_random_map();

    virtual void setTile(
        const TTilePoint& point, const TRmgTerrainTile& tile);
    virtual void setFrame(const TTilePoint& point, int value);
#if defined(HOMM3_TARGET_MAC)
    virtual TTilePoint getSize();  // Mac 0x22eb84: hidden value result
#else
    virtual TTilePoint& getSize(TTilePoint& output);
#endif
    virtual TRmgTerrainTile getTile(const TTilePoint& point);
    virtual int getTerrain(const TTilePoint& point);
    virtual int getFrame(const TTilePoint& point);

    void clear();
    // Retail insertion supplies pointer prvalues to both STL reference
    // parameters; source reference contract inferred at 0x531ea0.
    void addObject(type_object& object, TRmgMapPosition position);
    void markCoastalTiles();
    void floodConnectionCosts(TRmgMapPosition position, bool waterZone);

    int getWidth() const { return m_mapWidth; }
    int getHeight() const { return m_mapHeight; }
    int getNumberLevels() const { return m_numberLevels; }

    // Retail keeps this lookup out of line inside nested reset, discard and
    // outline expansions, so its /Ob2 cost exceeds the free threshold of 40:
    // the subscript return costs 39 and always expanded. Written as the /Od
    // SoD 3.1 game has it (0x6014c0: the column added to the base, then the
    // scaled row), cost 41; the named index it replaces (44) was
    // replay-neutral and byte-neutral in every rmg unit of both images.
    // The three-coordinate position overload keeps its direct return
    // (cost 53): any 55..58 spelling loses connectZones' floodShipyardWater
    // expansion. Mac retail expands it in canPlaceTreasureGroup and
    // commitTreasureGroup where the Mac candidate called it: a header inline.
    VA(0x00546990, 0x1E) // anchor-callee reset expansions; Complete-only helper
    TRmgMapItem* getMapItem(int x, int y)
    {
        return m_mapItems + x + y * m_mapWidth;
    }
    // Mac addGuard copies a complete XY argument at 0x233228, 0x233490 and
    // 0x2335cc before the surface indexing expansion, and expands this
    // point-valued lookup where it calls nothing: a header inline through the
    // canonical scalar lookup. The retained ret-8 scalar body's ABI alone does
    // not establish whether the original interface took two integers.
    // The /Od SoD 3.1 game's body (0x601330) is the scalar lookup's own
    // arithmetic on the point's fields, with no nested call; written so.
    TRmgMapItem* getMapItem(TRmgPoint point)
    {
        return m_mapItems + point.m_x + point.m_y * m_mapWidth;
    }
    // The /Od SoD 3.1 game's body (0x601540): the column added to the
    // base, then the scaled row of the level.
    inline TRmgMapItem* getMapItem(int x, int y, int z)
    {
        return m_mapItems + x + (y + z * m_mapHeight) * m_mapWidth;
    }
    // Flatten the level, row and column into one cell index. A direct index
    // return preserves all 39 retained bytes and restores
    // repairWaterZoneBorders' expansion; a named index blocks it.
    // Delegating the three-coordinate overload through a position temporary
    // nests this body under each caller and keeps calls out of line where
    // retail expands them (decorateUnderground, removeObject,
    // canPlaceTreasureGroup). Mac expands this lookup in every RMG
    // caller, as a class-body inline; Windows emits its only copy right after
    // decorateMapCell, the first caller that retains a call. Byte-neutral on
    // Windows; eight more Mac pairs resolve.
    // Retail keeps ten calls in seven callers (decorateMapCell,
    // openConnectionPath, the ground, gate and monolith connections,
    // tryPlaceMine and the seer hut). decorateMapCell's two now come from the
    // generator lookup below, which emits this copy. Five others sit in
    // expanded placeGuard copies, where
    // retail refuses this lookup but expands the cell's objects.size():
    // their nested budgets are 42..52 in retail, 54..107 here.
    // Mac scales the column and the row index separately and adds the base
    // last (addObject 0x242708..0x24271c: mulli x,44; mulli rows,44; add;
    // add), which CodeWarrior emits only for
    // `m_mapItems + point.m_x + (z * height + y) * width` (over the 194 rmg
    // and Voronoi pairs 46 gain aligned instructions, stack offsets masked,
    // and 3 lose; the index forms and `m_mapItems + rows + x` do not). That
    // spelling leaves both retained Windows bodies byte-identical but costs
    // cb 55, not 53: the game's connectZones (floodShipyardWater's nested
    // lookup has budget 53) and floodWaterZoneDistances (its helper's
    // position insert needs all of its budget at 53) lose their exact
    // state; the editor is unchanged. Not adopted until those two budgets
    // are explained.
    VA(0x005378E0, 0x27)
    VA_AT(h3maped, 0x0049eb6d, 0x20)
    TRmgMapItem* getMapItem(TRmgMapPosition point)
    {
        return &m_mapItems[(point.m_z * m_mapHeight + point.m_y) * m_mapWidth + point.m_x];
    }

    // Complete-only path carving at 0x543e20 calls these retained map
    // helpers. Names describe the observed cell flags and ray traversal.
    void openPathPatch(int x, int y, int level);
    void markObstacleFillPatch(TRmgMapPosition position);
    TRmgPoint traceBranchEnd(TRmgPoint from, TRmgPoint toward, int level);

    bool hasConnectedOutline(
        const std::vector<TRmgVector>& outline, TRmgMapPosition position,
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
// object and outline vectors. There is no derived vptr store: this group
// contains the map. 0x547360 proves the 0x64-byte stack object and cleanup;
// 0x5470d0 reads its bounds at +0x18. Names are provisional retail roles.
struct TRmgTreasureGroup {
    type_random_map m_map;                  // +0x00
    TRmgZoneBounds m_bounds;                // +0x18
    std::vector<type_object*> m_objects;    // +0x28
    std::vector<TRmgVector> m_outline;          // +0x38
    // addGuard 0x535575 sets this flag with the guard's local coordinates;
    // canPlaceTreasureGroup checks them.
    bool m_hasGuard;                        // +0x48, cleared by reset
    // addGuard stores x/y at 0x53556f.
    // canPlaceTreasureGroup reads x/y
    // from +0x4c/+0x50 before translating the guard's neighborhood.
    TRmgVector m_guardPosition;                // +0x4c
    // Retail commitTreasureGroup 0x5469ca stores the selected map offset.
    TRmgMapPosition m_position;             // +0x54
    bool m_ready;                           // +0x60, set after assembly

    // Defined in rmg.cpp after type_key_tent_def::generate (Mac order).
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
SIZE(TRmgTreasureGroup, 0x64);

#include "lineplacement.h"

// Complete-only road adapter, provisional role name. Vtable 0x640a04 has
// the seven-slot road interface; 0x548120 constructs the eight-byte object
// with the address of a type_random_map view at +4. Its methods independently
// index that map's 0x30-byte cells and read/write the road packed fields.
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

// Retail retains these support bodies outside CreateRiver while the adapter
// and map-view construction remains expanded at the call site.  Keeping the
// class definitions shared but the retained bodies in rmg_river.cpp and
// rmg_road.cpp reproduces that ordinary translation-unit visibility boundary.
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

// A generated zone owns both its template metadata and the Complete-only
// connection state.  WriteMapHeader proves the player/town fields through
// +0x3c; the connection pass independently proves the bounding rectangle and
// entrance vector at +0x404.  The 0x1c-stride connection vector belongs to
// the template record reached through `m_templateZone`, not to this generated zone.
struct TRmgZone {
    TRmgTemplateZone* m_templateZone;              // +0x00
    int m_alignment;                   // +0x04
    // H3API H3RmgZoneGenerator::townType2, INT32 at +08, commit
    // 92255ab18da784a5842ecc2b8bc0ce00e19a0c56. The surrounding town/terrain,
    // coordinates, object-count array and three vectors match this layout.
    // Retail type_map_dwelling_def::getValue at 0x5347f0 compares this
    // field with the dwelling creature's town type before valuing it.
    // Retail creature reward value 0x534324 compares this with the creature's
    // town alignment before weighting the reward by active-zone counts.
    int m_creatureTownType;
    // chooseTerrain 0x532ab0 stores the integer ordinal from its 0..7
    // selection loop; tryPlaceMine uses the same ordinal as a bitset index.
    // There is no DC enum ABI for this Complete-only field. Keep the field
    // and its local consumer consistent instead of casting into an inferred
    // enum after every selection. Named terrain constants share the encoding.
    int m_terrain;                      // +0x0c
    TRmgMapPosition m_levelPosition;   // +0x10
    int m_scaledSize;            // +0x1c: layout-scaled size
    TRmgZoneBounds m_bounds;           // +0x20
    TRmgMapPosition m_primaryTownEntrance; // +0x30: main town
    bool m_hasPrimaryTown;                     // +0x3c
    char m_opaque003d[3];              // +0x3d..+0x3f
    // Retail 0x54b180 relaxes graph
    // distances here; 0x54b300 converts them into randomized quest-zone
    // priorities, penalizing immediately adjacent zones. Role-derived name.
    int m_questPlacementScore;         // +0x40
    // Retail ctor 0x5329e0 clears 232 dwords beginning at +0x44.
    // Placement 0x54039a increments by object type, removal 0x54bd30
    // decrements it, and 0x546270 checks the per-zone object-type limit.
    // Role-derived name, matching the generator's global counterpart.
    int m_objectCountByType[232];      // +0x44
    // Retail +0x3e4 has vector construction/destruction. 0x53dc84 resizes
    // to the zone count; +0x53dc98 fills signed shorts with 32000 and
    // +0x53dcb1 sets this zone's own index to zero. 0x53d9ae reads a
    // distance, adds one and relaxes connected zones. Role-derived name.
    std::vector<short> m_zoneDistances;// +0x3e4
    std::vector<TRmgPoint> m_boundary;    // +0x3f4: clipped polygon vertices
    std::vector<TRmgPoint> m_entrances;   // +0x404

    TRmgZone(TRmgTemplateZone* slot);
    void decrementObjectCount(TAdventureObjectType objectType);
    // The /Od SoD 3.1 game keeps both out of line (0x6114a0, 0x6114d0,
    // emitted behind addObject, their first caller): addObject sets the
    // zone's count to its read count plus one. Role-derived names.
    int getObjectCount(TAdventureObjectType objectType) const
    {
        return m_objectCountByType[objectType];
    }
    void setObjectCount(TAdventureObjectType objectType, int count)
    {
        m_objectCountByType[objectType] = count;
    }
    void chooseCreatureTownType(bool expanded);
    void chooseTerrain();
    ~TRmgZone();
    // The /Od SoD 3.1 game's getter (0x618a20). Role-derived name.
    bool hasPrimaryTown() const { return m_hasPrimaryTown; }
    int getTerrain() const
    {
        return m_terrain;
    }
    // Mac copies each entrance into a temporary of its own before the
    // out-of-line push_back (createMonolithConnection 0x245dd4, 0x245ff0,
    // 0x246198, 0x246280): an expanded by-value parameter. Role-derived
    // name; the ground, shipyard and gate connections call it too.
    void addEntrance(TRmgPoint point) { m_entrances.push_back(point); }
    // Quest distance relaxation and placement read and store +0x40 through
    // these; see calculateQuestZoneDistances. Role-derived names.
    int getQuestPlacementScore() const
    {
        return m_questPlacementScore;
    }
    void setQuestPlacementScore(int score)
    {
        m_questPlacementScore = score;
    }
    // Mac propagateZoneDistances reads both distances through 0x23f510 and
    // stores through 0x23f508, the const and non-const vector<short> data()
    // calls CodeWarrior keeps one inline level below an accessor; the
    // distance check in joinExtraZones (0x23f858, 0x23f870) reads the same
    // way, while initializeDistances' own subscripts expand. Role-derived.
    // The /Od SoD 3.1 game's body (0x60dac0) sign-extends into an int result.
    int getZoneDistance(int column) const
    {
        return m_zoneDistances[column];
    }
    void setZoneDistance(int column, int distance)
    {
        m_zoneDistances[column] = distance;
    }
    // propagateZoneDistances bounds its column loop with this count; retail
    // keeps the nested vector<short>::size() call (0x54c3d0) at that entry,
    // which a direct size() never does. Role-derived name.
    int getZoneDistanceCount() const
    {
        return m_zoneDistances.size();
    }
    // The distance relaxations and joinExtraZones read the template slot
    // through this; Mac expands it at every site. Role-derived name.
    TRmgTemplateZone* getTemplateZone() const
    {
        return m_templateZone;
    }
    // Only generate's debug trace reads it (the /Od SoD 3.1 game's body
    // 0x60c1b0 returns the member). Role-derived name.
    int getScaledSize() const
    {
        return m_scaledSize;
    }
    const TRmgZoneBounds& getBounds() const
    {
        return m_bounds;
    }
    // Both the level-occupancy pass and the bounds pass in
    // FilterZonePositions copy the whole coordinate before selecting a
    // component; no DC name is known. Retail Mac expands it in
    // joinExtraZones (0x23f578, 0x23f5b0) where an ordinary member would
    // stay a call, so it is an in-class inline. The /Od SoD 3.1 game's body
    // (0x609ab0) returns the member directly, Mac's single copy. With the
    // /Od shapes of appendZonePositions, fillZoneArea, joinExtraZones,
    // createSubterraneanGate, decorateMapCell, placeGuard and buildRoadCostMap
    // every game RMG function exact before stays exact (joinExtraZones
    // 93.94 -> 100); an owned result copy lowers those reshaped callers.
    TRmgMapPosition getLevelPosition() const
    {
        return m_levelPosition;
    }
    void setLevelPosition(TRmgMapPosition position);
    // The /Od SoD 3.1 game's coordinate setter (0x609d80, behind
    // appendZonePositions, its first caller).
    void setLevelPosition(int x, int y, int level)
    {
        m_levelPosition.m_x = x;
        m_levelPosition.m_y = y;
        m_levelPosition.m_z = level;
    }
    // Mac WriteMapHeader copies the primary-town coordinate through a
    // separate value at 0x24ebbc and 0x24ec20 before assigning each player
    // entrance, with no call: a header-inline value query. Mine placement
    // instead consumes the entrance XY components directly (Mac
    // 0x2492a4/0x2492b0). An assigned local result shifts the writer's stack
    // homes; keep the direct member result for these whole-value reads.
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

// Partial Voronoi topology recovered from TraceZoneBoundary and its caller
// at 0x53e050. The twin's owning zone identifies the region across an edge;
// following next traverses a closed polygon. Names are provisional.
struct TRmgHalfEdge {
    // The paired-edge constructor 0x5fcef0
    // copies a by-value point into +0/+4 and its zone into +8.
    // buildVertices 0x5fdb40 subtracts these site coordinates while
    // calculating the boundary point at +0x1c. Role-derived name.
    TRmgPoint m_sitePosition;               // +0x00
    TRmgZone* m_zone;                   // +0x08
    TRmgHalfEdge* m_twin;        // +0x0c
    TRmgHalfEdge* m_next;        // +0x10
    // Constructor 0x5fcef0 initializes both
    // ring links to self; splice 0x5fcf60 swaps next->previous together
    // with next, preserving the backward link. Role-derived name.
    TRmgHalfEdge* m_previous;     // +0x14
    // Constructor clears this byte. buildVertices tests it at 0x5fdb7a,
    // writes the computed point, then sets it on three incident edges at
    // 0x5fdc7d/89/9e. +0x19..1b is natural alignment before the point.
    bool m_vertexComputed;  // +0x18
    TRmgPoint m_vertex;                  // +0x1c

    // The 0x5fcef0 retained constructor takes two by-value point/zone
    // pairs (ret 0x18), allocating the opposite half-edge at +0x0c.
    // Its expanded twin constructor takes the existing edge pointer.
    TRmgHalfEdge(TRmgPoint sitePosition, TRmgZone* zone,
        TRmgPoint twinSitePosition, TRmgZone* twinZone);
    TRmgHalfEdge(TRmgPoint sitePosition, TRmgZone* zone,
        TRmgHalfEdge* twin);
    // Role-derived names: 0x5fcf60 exchanges forward/backward ring links;
    // 0x5fcfa0 applies it to each half-edge and its predecessor.
    // Ordinary; both constructors expand it (see rmg_voronoi.cpp).
    void initialize();
    void splice(TRmgHalfEdge* other);
    void detach();
    void flip();
    bool isPointOnSegment(TRmgPoint point) const;
    bool isRightOf(TRmgPoint point) const;
    // Quad-edge navigation (Graphics Gems IV Sym/Onext/Oprev/Lnext/Lprev,
    // Org2d/Dest2d): these inline accessors are candidate sites for the
    // /Ob2 inliner, and their count is what makes retail refuse the fan
    // splices, distance and orientation calls in addSite, the twin splice
    // in removeEdge and the fifth createEdge in the diagram constructor.
    // Site positions return by value: addSite's coincidence test loads both
    // coordinates before comparing, as a copied temporary does.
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
    // The /Od SoD 3.1 game's vertex getter (0x60c210, by value).
    TRmgPoint getPosition() const
    {
        return m_vertex;
    }
    void setPosition(const TRmgPoint& position)
    {
        // A named snapshot gives buildVertices retail's final two-coordinate
        // transfer before each of its three expanded stores.
        TRmgPoint copy = position;
        m_vertex = copy;
        m_vertexComputed = true;
    }
};
SIZE(TRmgHalfEdge, 0x24);

// The retained subdivision constructor and destructor own a root edge and
// a vector of allocated edges. The coordinator inserts zone sites, computes
// dual vertices, then looks up an edge for each site. All names are provisional.
class TRmgVoronoi {
public:
    TRmgHalfEdge* m_startingEdge;                 // +0x00
    std::vector<TRmgHalfEdge*> m_edges;  // +0x04

    TRmgVoronoi();
    ~TRmgVoronoi();
    // Retained 0x5fd390 creates and owns both halves; two point/zone pairs.
    TRmgHalfEdge* createEdge(TRmgPoint first, TRmgZone* firstZone,
        TRmgPoint second, TRmgZone* secondZone);
    TRmgHalfEdge* connectEdges(TRmgHalfEdge* first,
        TRmgHalfEdge* second);
    void removeEdge(TRmgHalfEdge* edge);
    void addSite(TRmgPoint point, TRmgZone* zone);
    TRmgHalfEdge* locate(TRmgPoint point);
    void buildVertices();
};
SIZE(TRmgVoronoi, 0x14);

SIZE(TRmgMapPosition, 0xc);
SIZE(TRmgZoneConnection, 0x1c);
SIZE(TRmgZoneBounds, 0x10);
SIZE(TRmgZone, 0x414);



// Complete-only 0x543e20 chooses one of these four initial branch segments.
// Names describe the endpoint stores; the original source spelling is unknown.


// The Complete-only map-header writer extends the object-factory evidence
// into the late generator state.  Each named field below is read or written
// at its annotated offset by retail 0x549cb0; opaque spans preserve all
// unobserved state without guessing at its source identity.
// Retail 0x537b10 reads two-int records from 0x640718 and 0x640808.
// Role-derived names; no Dreamcast RMG counterpart survives.
struct TRmgObjectLimit {
    int m_objectType;
    int m_limit;
};

// Constructor 0x536070 and destructor 0x5363b0 own the prefix through
// the progress pointer at +0xed4. Their vtable is 0x640c3c; the derived
// constructor/destructor replace it with 0x640c44. The old flat model hid
// this retained base boundary. t_abstract_random_generator is a provisional name.
// Mac's constructor 0x23422c stores the vptr at +0 before the map at +0xc;
// CodeWarrior places the vptr at the first virtual declaration.
class t_abstract_random_generator {
public:
    virtual ~t_abstract_random_generator();
    virtual void addObject(type_object* object, TRmgMapPosition position);
    // time(&m_randomSeed) at 0x536140 proves VC6 time_t (long).
    long m_randomSeed;                                 // +0x004
    int m_mapVersion;                                  // +0x008
    type_random_map m_map;                             // +0x00c
    // 0x536213 calls TObjectTypeTable::load with this complete member.
    TObjectTypeTable m_objectsTxt;                     // +0x024
    std::vector<TRmgObjectPropertiesRef*> m_objectPrototypes[232]; // +0x034
    // Terrain-relation records populated by the loader and used by the scorer.
    std::vector<TRmgObjectPlacementRule> m_placementRules; // +0xeb4
    std::vector<type_object*> m_objects;             // +0xec4
    type_progress_bar* m_progress;                          // +0xed4
    t_abstract_random_generator(int width, int height, int levels,
        type_progress_bar* progress, int additionalSteps, int version);
    // Retained 0x536200 loads object records, builds the per-type vectors,
    // then calls the placement-rule loader. Both bodies are in rmg.cpp.
    void loadObjectPrototypes();
    void readObjectPlacementRules();
    int scoreObjectPlacement(
        TRmgObjectPropertiesRef* properties, TRmgMapPosition position);
    void decorateMap();
    void decorateMapCell(TRmgMapPosition position, int progressSteps);
    // Generator-level by-value cell lookup. Mac generator callers copy the
    // position twice before the map formula, one copy dead: CodeWarrior's
    // expansion of this nested by-value forwarder, where type_random_map's
    // own callers copy it once. Role-derived name; the original is unknown.
    // The two spellings give the same Windows bytes at most sites, so the
    // Mac copy count decides each one. A scan of the claimed rmg.cpp bodies
    // for the interleaved double store ahead of the cell formula
    // (2026-12-06) finds it at this forwarder's callers and at
    // openConnectionPath's last lookup (Mac 0x2431d4), nowhere else.
    TRmgMapItem* getMapItem(TRmgMapPosition position)
    {
        return m_map.getMapItem(position);
    }
};
SIZE(t_abstract_random_generator, 0xed8);

// Four fixed-count/density groups consumed by 0x544ae0 distinguish player and
// neutral towns, each with or without a starting fort.


class type_random_map_generator : public t_abstract_random_generator {
public:
    unsigned char m_fixedHumanPlayers[RMG_PLAYER_COUNT]; // +0x0ed8
    // Retail 0x5499fb clears nine integers at +0xee0; slot +1 is used
    // at 0x549a75/0x549ab8. Entry zero preserves the unmapped sentinel.
    int m_playerIndexMap[RMG_PLAYER_COUNT + 1];       // +0x0ee0
    char m_opaque0f04[0x20];                          // +0x0f04
    int m_townChoices[RMG_PLAYER_COUNT];              // +0x0f24
    // The constructor seeds this object-ID counter to 1. Creation paths
    // 0x534902, 0x540cfa, 0x545104 and
    // 0x54543d take then increment the counter, storing the taken ID in
    // the new object's derived data (+0x20 for the first, +0x1c for others).
    int m_nextObjectId;                               // +0x0f44
    int m_humanPlayerCount;                            // +0x0f48
    int m_humanTeamCount;                              // +0x0f4c
    int m_computerPlayerCount;                         // +0x0f50
    int m_computerTeamCount;                           // +0x0f54
    // Role-derived names; original spellings unknown.
    // 0x54b834 advances +0xf58 modulo objectPrototypes[83].size();
    // seer-hut value paths 0x534af0/0x534c80 require this prototype index.
    int m_nextSeerHutPrototypeIndex;                   // +0x0f58
    // 0x540d6d selects the key-tent subtype using +0xf5c. After placing
    // it, 0x540f68 marks its color disabled and scans for the next free one.
    // The retail constructor/roster does not initialize this field: its
    // first value comes from the caller's stack. Preserve that behavior;
    // execution comparisons must supply identical initial stack contents.
    int m_nextKeyTentColor;                            // +0x0f5c
    // 0x549bae clears nine alignment counts; 0x549be0..0x549c05 counts
    // zones with a primary town, both by their alignment (+4) and in the total.
    int m_primaryTownZoneCount;                        // +0x0f60
    int m_primaryTownZoneCountsByAlignment[kNumTownTypes];          // +0x0f64
    unsigned char m_disabledHeroes[kNumHeroes];               // +0x0f88
    // Role-derived names; original spellings unknown.
    // Ctor 0x537cc6 clears 144 bytes. Quest selection 0x54b490 excludes
    // marked artifacts; successful placement 0x54b813 marks the chosen ID.
    unsigned char m_usedQuestArtifacts[kNumArtifacts];           // +0x1024
    // 0x54b4f1 latches this when fewer than 20 eligible artifacts remain;
    // seer-hut value paths 0x534b0c/0x534c9c reject further candidates.
    bool m_questArtifactPoolLow;                       // +0x10b4
    // +0x10b5..0x10b7: implicit alignment before the next int.
    int m_waterContent;                                // +0x10b8
    int m_monsterStrength;                             // +0x10bc
    // Retail ctor 0x537b10 initializes a Dinkumware string at +0x10c0.
    // 0x54999c calls basic_string::assign with the selected template's
    // leading name string; 0x537fcc destroys it with basic_string::_Tidy.
    // The pointer at +0x10c4 is its buffer member.
    std::string m_templateName;                        // +0x10c0
    // Retail 0x538450 inserts TRmgTemplate pointers into this vector;
    // 0x537e84 destroys its elements with TRmgTemplate::~TRmgTemplate,
    // and 0x537fbc destroys the vector itself. Role-derived name.
    std::vector<TRmgTemplate*> m_templates;            // +0x10d0
    std::vector<TRmgZone*> m_zones;                    // +0x10e0
    std::vector<type_treasure_def*> m_objectGenerators; // +0x10f0
    // Retail Mac resizes an MSL vector<bool> here and calls its set()
    // (0x252468, 0xe73b8); on VC6 a std::vector<bool> is the byte vector
    // retail uses. Switching needs a bool owner for the shared
    // VECTOR_INSERT/VECTOR_ERASE compgen claims, which the label tooling
    // does not yet spell, so the byte element type stays for now.
    std::vector<unsigned char> m_disabledKeyTents;     // +0x1100
    int m_objectCountByType[232];                      // +0x1110
    std::vector<TRmgMapPosition> m_roadTargets;        // +0x14b0
    std::vector<type_object*> m_monolithsOneWay;       // +0x14c0
    std::vector<type_object*> m_monolithsTwoWay;       // +0x14d0

    // Retail 0x537b10 forwards dimensions/progress/version to the base,
    // then initializes the derived template, zone and object-generator state.
    type_random_map_generator(int width, int height, int levels,
        int humanPlayers, int humanTeams, int computerPlayers, int computerTeams,
        int waterContent, int monsterStrength, type_progress_bar* progress, int version);
    void loadTemplates();
    // Role-derived from generation coordinator 0x549b30 and placement 0x545250.
    void placeMines();
    // Provisional roles from the Complete-only connection coordinator.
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
    // Complete-only 0x53cf50 marks the inset island interior; provisional name.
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
#if defined(HOMM3_RMG_HOTFIX)
        // Unknown request versions are written as Shadow of Death maps.
        return 28;
#else
        // Retail bug: another version falls off the end of this function.
#endif
    }

    void initializeObjectGenerators();
    int selectPrisonHero();
    bool canPlaceZone(TRmgZone* zone);
    void buildZoneBoundaries(TRmgTemplate* mapTemplate, int level);
    // Complete-only 0x53d8e0 propagates each signed-short distance column
    // from one zone through the template connection graph.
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
    // Earlier provisional name: CreateBorderConnection/createBorderConnection.
    // Retail 0x541ad0 selects objectPrototypes[SHIPYARD] and places it beside
    // reachable water. No Dreamcast RMG name is available.
    bool createShipyardConnection(
        TRmgZone* source, TRmgZoneConnection* connection);
    bool canPlaceShipyard(TRmgMapPosition position);
    bool createSubterraneanGate(
        TRmgZone* source, TRmgZoneConnection* connection);
    // Complete-only 0x542b00 places and marks a monolith entrance border.
    bool placeMonolithBorderGuard(TRmgMapPosition position, TRmgZone* zone);
    void createMonolithConnection(
        TRmgZone* source,
        TRmgZoneConnection* connection,
        int prototypeIndex);
    void connectZones();
    // Retail 0x543e20: random midpoint displacement, queued side branches,
    // then terrain and border cleanup. No Dreamcast RMG names survive.
    // Complete-only live map-domain query shared by both branch checks.
    // Retail tests X before loading the generator receiver, then reads its
    // map dimensions and forms the map address only for openPathPatch.
    // Owning this query on the generator reproduces that sequence; a
    // map-owned query forms its receiver too early. The name is provisional.
    // Mac carveBranchingPaths expands both queries (0x247338..0x247364,
    // 0x2474a8..0x2474d4) where an out-of-line body is called: header inline.
    bool contains(const TRmgPoint& point) const
    {
        return point.getX() >= 0 && point.getX() < m_map.getWidth()
            && point.getY() >= 0 && point.getY() < m_map.getHeight();
    }
    void carveBranchingPaths();
    void repairWaterZoneBorders();
    // Complete-only roles proved by the predecessor walk at 0x5408e0 and
    // the surrounding connection-cell updates at 0x540fc0.
    void openConnectionPath(TRmgMapPosition position, unsigned char narrow);
    void markBorderObjectArea(TRmgMapPosition position, int color);
    int placeBorderGuard(
        TRmgMapPosition position, int count, TRmgZone* zone);
    type_object* createGuard(int value, TRmgZone* zone);
    bool placeObjectInZone(type_object* object, TRmgZone* zone);
    void placeGuard(int value, TRmgMapPosition position);
    int getZoneGuardValue(const TRmgZone* zone, int value) const;
    // Complete-only prototype/subtype/terrain filter at retail 0x546040.
    TRmgObjectPropertiesRef* selectObjectPrototype(
        int terrain, int objectType, int subtype);
    void countPrimaryTownZones();
    void resetMovementCosts();
    // Provisional Complete-only spelling: the 0x548290 road-target pass is
    // the sole direct caller, and the body builds the road traversal costs.
    void buildRoadCostMap(TRmgMapPosition position);
    void createRoads();
    // Retail 0x54b490, called by the quest-artifact writable override.
    // It changes the artifact prototype and attempts to place its seer hut;
    // success transfers ownership to the generated map. Retained thiscall
    // boundary with one mutable artifact argument.
    bool placeSeerHutForArtifact(t_quest_artifact* object);
    // Retained Complete-only helpers at 0x54b180 and 0x54b300. The quest
    // artifact caller supplies its origin zone and the prepared hut group.
    // Original names are unavailable; the graph and placement roles are proven.
    void calculateQuestZoneDistances(TRmgZone* origin);
    bool placeQuestGroup(TRmgTreasureGroup* group, TRmgZone* origin);
    // Retained helpers used by the key-tent override at 0x5338e0.
    // 0x54b8c0 finds objectPrototypes[9] of the same color and tries a
    // guarded treasure group; 0x54bc50 removes the old object's map marks,
    // counts and list entry without deleting the object itself.
    bool placeKeyTentGuard(type_object* object, int maxValue);
#if defined(HOMM3_RMG_HOTFIX)
    bool hasRequiredPrototypes() const;
    bool hasPlayerTowns() const;
#endif
    void setHumanPlayer(int seat);
    void setTownChoice(int seat, int town);
    void removeObject(type_object* object);
    // Shared failure path of the key-tent and quest-artifact placements.
    void replaceObjectWithTreasure(type_object* object, int value);
    // Retail 0x548040 walks predecessor runs for the caller at 0x548408.
    // The Complete-only name is provisional; the by-value ABI is proven.
    bool paintRoad(TRmgMapPosition position, int roadType);
    // Provisional spelling: retail's water-wheel caller and the river-delta
    // object selection prove the role; the Dreamcast build has no RMG TU.
    void createRiverToOutlet(TRmgMapPosition source);
    void markRiverJoinTargets();
    void markRiverOutletTargets();
    void markRiverCoastTarget(TRmgMapPosition position, int direction);
    void createRiverToJoin(TRmgMapPosition source);
    void createRivers();
    void writeMapHeader(TAbstractFile* outfile);
};

SIZE(TRmgMapPosition, 0x0c);
SIZE(TRmgPoint, 0x08);
SIZE(TTilePoint, 0x08);
SIZE(TRmgGroundTile, 0x04);
SIZE(TRmgGroundTileData, 0x04);
SIZE(TRmgBorderConnection, 0x04);
SIZE(TRmgObjectPlacementRule, 0x4c);
SIZE(TRmgObjectPropertiesRef, 0xe8);
SIZE(type_object, 0x1c);
SIZE(type_flaggable, 0x1c);
SIZE(TRmgMapItem, 0x30);
SIZE(type_random_map, 0x18);
SIZE(TTerrainPlacementOp::TAbstractMap, 0x04);
SIZE(TRiverOp::TAbstractMap, 0x04);
SIZE(TRoadOp::TAbstractMap, 0x04);
SIZE(type_river_map, 0x08);
SIZE(TMapLineFilter, 0x0c);
SIZE(TRiverOp, 0x10);
SIZE(TRoadOp, 0x10);
SIZE(TRmgLineWalker, 0x10);
SIZE(TRiverPlacementOp, 0x20);
SIZE(TRoadPlacementOp, 0x20);
SIZE(type_random_map_generator, 0x14e0);

// Retail 0x6824e0 is indexed by the creature-traits level dword before
// type_black_box_creature_def divides by that creature's AI value.
DATA(0x006824e0) extern int g_rmgCreatureValueByLevel[];

#endif  // HOMM3_RMG_H
