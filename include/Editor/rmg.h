// Random-map generator declarations.
#ifndef HOMM3_RMG_H
#define HOMM3_RMG_H

#include "va.h"

#include <string>
#include <vector>

// Order of this block, from the unoptimized SoD 3.1 generator object
// (docs/reference/header-boundaries.md, "The generator's precompiled
// part"): its precompiled bodies come out in the order of their place in
// the header stream, which puts the geometry types ahead of terrain.h's
// ten masks, objecttype.h's members behind the masks, the terrain tile
// ahead of the terrain map's destructor, and the map cell directly behind
// that. Every object that reads rmg.h runs the ten mask initializers in
// all three retail images. The generator itself reads the geometry and
// terrain headers before the request.
#include "rmg_request.h"
#include "rmg_point.h"
#include "terrainplacement.h"
#include "terrain.h"
#include "objecttype.h"
#include "heroid.h"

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

// Monster levels. Templates supply n, w, a or s. The lobby's modifier
// gives the generator an effective level between 1 and 5.
enum type_monster_level {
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
class TSpreadsheetResource;
class type_random_map_generator;
class type_zone_def;
class type_map_zone;
class TObjectType;
struct type_object_type_link;
class type_object;

struct TRmgZoneBounds {
    int m_minimumX;
    int m_minimumY;
    int m_maximumX;
    int m_maximumY;
};

// The six-bit signed land field is fixed by retail's `shl 26; sar 26`
// extraction in the river-delta path.  The four-bit field at bit 26 is
// tested as a unit when river routing prices an already decorated tile.
struct TRmgGroundTile {
    // The adapter and cell interfaces use TTerrainType. The setter at
    // 0x532190 stores the low six bits and the getter at 0x5322c0 sign
    // extends them. Signed storage is provisional. An enum bitfield gave
    // the same code in the getter, setter and connection pass.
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

struct TRmgBorderConnection {
    unsigned m_present : 1;
    // Key colour for a guarded connection; its interpretation needs m_present.
    unsigned m_guardColor : 4;
    unsigned m_unknown05 : 27;
};

class type_map_square {
public:
    std::vector<type_object*> m_objects;    // +0x00
    type_3d_point m_previousTile;         // +0x10
    // The cost words and the flags at +0x28 are bitfields of the cell.
    // SoD 0x600040 updates all three by masking dwords. VC6 charges two
    // extra tuples per access through a nested record. Direct fields put
    // set_distance_to_center at 39 and set_distance_to_border at 56.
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
    // Road adapter 0x532360 writes all eight low bits; 0x53244a/0x532453
    // sign-extends the frame.
    signed m_roadFrame : 8;                // +0x28
    // Bit k bars a river from entering through side k. North is up:
    //     3
    //   2 . 0
    //     1
    unsigned m_blockedDirections : 4;
    unsigned m_connectionDirection : 3;
    // Adapter setters store paired flips: terrain 0x5321e6 (bits 15/16),
    // river 0x532587 (17/18), road 0x5323bd (19/20). The matching getters
    // extract each bit into the corresponding tile's flipX/flipY bytes.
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
    TRmgBorderConnection m_connection;  // +0x2c

    type_map_square();
    // Written out in rmg.cpp, behind the constructor.
    ~type_map_square();
    void clear();
    void save(TAbstractFile* outfile);

    // SoD 0x5ff250..0x6011a0 emits the cell operations in header order
    // between the terrain map and the prototype link constructor.
    void add_object(type_object* object) { m_objects.push_back(object); }
    // Drops a removed object from this cell and frees the cell once it is
    // empty. The game's generator expands it in remove_object (0x54bc50);
    // the map editor keeps it out of line (h3maped 0x499ee8), called by its
    // generator's remove_object and by the random object placer.
    void remove(type_object* object);
    TAdventureObjectType get_trigger_type() const;

    // The /Od SoD 3.1 game's zone-crossing reads (path cost 0x5ff420,
    // direction 0x6130b0, both in createGroundConnection). Role-derived names.
    unsigned int get_distance_to_border() const { return m_zonePathCost; }
    // Routing reads of the /Od SoD 3.1 game (movement cost 0x5ff450, road
    // type 0x5ff800, blocked sides 0x61ec30, predecessor 0x611d20, outlet
    // mark 0x601150). Role-derived names, except the predecessor's and the
    // cost's.
    //
    // Evidence: the SoD jumps fit get_previous_point,
    // get_distance_to_center and get_direction_to_border.
    unsigned int get_distance_to_center() const { return m_cost; }
    // The /Od SoD 3.1 game's getter (0x610f40). Role-derived name.
    int getConnectionZone() const { return m_connectionZone; }
    unsigned int get_direction_to_border() const
    {
        return m_connectionDirection;
    }
    // The object-distance flood's cost word. The /Od SoD 3.1 game keeps
    // both out of line (0x611430, 0x611460, behind add_object, their first
    // caller). The setter's name is role-derived.
    //
    // Evidence: the SoD jump fits get_distance_to_trigger.
    unsigned int get_distance_to_trigger() const { return m_objectDistance; }
    unsigned int getBlockedDirections() const
    {
        return m_blockedDirections;
    }
    type_3d_point get_previous_point() const { return m_previousTile; }
    // Connection-mark reads of the path opener (openConnectionPath has the
    // evidence): retail tests the present bit in memory and loads the key
    // colour separately, and the two inline sites are part of the count
    // that leaves its first map lookup a call. The colour's name is
    // role-derived.
    //
    // Evidence: is_connected returning bool fits the SoD jump.
    int getGuardColor() const { return m_connection.m_guardColor; }
    bool is_connected() const { return static_cast<bool>(m_connection.m_present); }
    // Mac footprint scoring (0x235640) and both monolith arms of the road
    // flood (0x24be74, 0x24bf94) keep the const vector data() call that
    // CodeWarrior retains one inline level below a const accessor, as in
    // get_trigger_type's expansions; direct subscripts expand it. The /Od
    // SoD 3.1 game's body (0x5ff740) returns the pointer by value.
    type_object* get_object(int index) const { return m_objects[index]; }
    // The /Od SoD 3.1 game's object count (0x602310).
    int get_object_count() const { return m_objects.size(); }
    // The map adapters read these fields through separate accessors.
    // SoD 3.1 0x5ff770..0x5ff800, 0x5ff8c0, 0x5ffab0..0x5ffae0
    // and 0x5fff30..0x5fffc0. Names inferred.
    int get_river_tile() const
    {
        return m_tile.m_riverFrame;
    }
    TRiverType get_river_type() const
    {
        return static_cast<TRiverType>(m_tile.m_riverType);
    }
    int get_road_tile() const
    {
        return m_roadFrame;
    }
    TRoadType get_road_type() const
    {
        return static_cast<TRoadType>(m_tile.m_roadType);
    }

    // SoD 3.1 jump targets for bits 26, 27 and 28 fit three pairs of
    // get_should_* and set_should_* methods with bool results and inputs.
    // The getters are at 0x5ff830, 0x5ff860 and 0x60ccd0, respectively.
    // RepairWaterZoneBorders tests this flag after truncating it to a byte
    // at 0x53fe30, then is_passable(), whose rock test folds into the
    // caller's own and leaves the dword bit test.
    bool get_should_be_blocked() const
    {
        return m_obstacleFill != 0;
    }
    // ScoreObjectPlacement reads path clearance (bit 27) with shr/test dl.
    // This byte result preserves that narrow test; a direct bitfield
    // condition instead folds to test dword ptr [item+0x28],imm.
    bool get_should_be_passable() const
    {
        return m_pathClearance != 0;
    }
    TTerrainType get_terrain() const
    {
        return static_cast<TTerrainType>(m_tile.m_landType);
    }
    int get_tile_number() const
    {
        return m_tile.m_terrainFrame;
    }
    // SoD 3.1 calls this signed zone getter (0x5ff8f0) from the outline
    // walk and both footprint checks. Name inferred.
    int get_zone_number() const { return m_zone; }
    // PaintZoneTerrain extracts bit 28 then tests its byte result. The
    // direct field condition instead folds to a dword mask. The /Od SoD 3.1
    // game's body (0x60ccd0) converts the bit to bool (neg/sbb/neg), as do
    // the other flag queries below (0x5ffb70, 0x5ff860, 0x5ff830, 0x61b6c0,
    // 0x613370); byte-neutral in both images against an unsigned char result.
    bool get_should_fill() const
    {
        return m_paintZoneTerrain != 0;
    }
    // Group fit 0x546ed5 shifts bit 23 and tests the byte result.
    bool is_perimeter() const
    {
        return m_placementOutline != 0;
    }
    // Connection flood: the visited bit is read and written through the
    // same byte boundary the other flag queries use; the flood marks the
    // water a shipyard reaches.
    // Evidence: the /Od body (0x613370) converts with an explicit compare.
    // Probe (PR #285, 2026-12-14): static_cast<bool> of the bit gives SoD
    // 91.89 (no compare). The SoD jumps fit is_connected_to_shipyard and
    // set_connected_to_shipyard.
    // With m_connectionVisited on this class, the same comparison
    // preserves the strength load in createShipyardConnection (0x541ad0).
    bool is_connected_to_shipyard() const
    {
        return m_connectionVisited != 0;
    }

    // The /Od SoD 3.1 game's setter (0x60b5c0).
    void set_should_fill(bool paint)
    {
        m_paintZoneTerrain = paint;
    }
    // The /Od SoD 3.1 game's setter (0x60b610).
    void set_zone(int zone) { m_zone = zone; }
    // Evidence: the six flip queries' names fit the SoD jumps.
    bool is_flipped_horizontal() const
    {
        return m_terrainFlipX != 0;
    }
    bool is_flipped_vertical() const
    {
        return m_terrainFlipY != 0;
    }

    // Native Mac group callers expand this byte-valued predicate. The
    // ordinary source-defined control retains calls; direct field tests
    // omit its Boolean result. This class body reproduces that predicate
    // shape; its seven-unit Windows control loses no exact functions.
    // Water remains passable here; callers apply their own water policy.
    // The /Od SoD 3.1 game's body (0x5ffb10) reads the land type field
    // directly, with no get_terrain() call. The direct m_passable field
    // and the land type in m_tile give this predicate a cost of 42.
    // A nested passability flag costs 44 and changes place_mine in the
    // editor. Moving the land type out of m_tile as well drops the cost
    // to 40 and changes the game's place_obstacle and creature quest.
    bool is_passable() const
    {
        return m_passable && m_tile.m_landType != eTerrainRock;
    }
    // Placement helpers 0x531170/0x5318b0/0x531cf0 all shift bit 22 and
    // test the truncated byte. Direct bitfield conditions fold to a dword
    // mask; keep this same ordinary query at each recovered boundary.
    // Evidence: the /Od body (0x5ffb70) converts with an explicit compare.
    bool is_trigger() const
    {
        return m_objectEntrance != 0;
    }
    // SoD 3.1 at 0x61dc70 marks one of the four cardinal directions.
    void blockDirection(int direction)
    {
        m_blockedDirections |= 1 << direction;
    }
    // The /Od SoD 3.1 game's setter (0x611dc0). Role-derived name.
    void setConnection(bool present, int guardColor)
    {
        m_connection.m_present = present;
        m_connection.m_guardColor = guardColor;
    }
    void set_connected_to_shipyard(bool visited)
    {
        m_connectionVisited = visited;
    }
    // CreateRiver's predicate reads shift the high tile bits and test a
    // byte result. These queries recover that boundary; direct field tests
    // instead use dword masks.
    //
    // Evidence: the SoD jumps fit is_water_source, is_water_sink,
    // river_is_adjacent and the four flip queries.
    bool is_water_source() const
    {
        return m_riverJoinTarget != 0;
    }
    bool is_water_sink() const
    {
        return m_riverOutletTarget != 0;
    }
    bool river_is_adjacent() const
    {
        return m_nearRiver != 0;
    }
    bool river_is_flipped_horizontal() const
    {
        return m_riverFlipX != 0;
    }
    bool river_is_flipped_vertical() const
    {
        return m_riverFlipY != 0;
    }
    bool road_is_flipped_horizontal() const
    {
        return m_roadFlipX != 0;
    }
    bool road_is_flipped_vertical() const
    {
        return m_roadFlipY != 0;
    }

    // SoD 3.1 writes individual packed fields at 0x5ffff0, 0x600130, 0x6003c0,
    // 0x6004d0, 0x6005d0, 0x6010b0, 0x601100, 0x601150 and 0x6011a0.
    //
    // Evidence: the SoD jump fits set_beach_border.
    void set_beach_border(bool coastal)
    {
        m_coastal = coastal;
    }
    // Connection-path state: zone path cost, direction and connection zone.
    // The map editor keeps it out of line in buildZoneConnectionPaths
    // (h3maped 0x4a59e2, thiscall, ret 0xc) and expands it in both floods
    // and the island reset; the game expands it everywhere. Retail Mac
    // expands the same three stores in this order wherever it is used
    // (0x242a70..0x242a8c, floodWaterZoneDistances 0x241014..0x241024),
    // so it is an in-class inline.
    //
    // Evidence: the SoD jump fits set_distance_to_border with unsigned cost
    // and direction (the signed-cost form fits too).
    VA_AT(h3maped, 0x004a59e2, 0x41)
    void set_distance_to_border(unsigned int cost, unsigned int direction,
                                int connectionZone)
    {
        m_zonePathCost = cost;
        m_connectionDirection = direction;
        m_connectionZone = connectionZone;
    }
    // Retail road/river relaxation copies the predecessor to a separate
    // parameter home before storing cost and coordinates. The by-value
    // boundary is inferred from those repeated x86 copies; the name is
    // provisional because Dreamcast contains no RMG compiland. Keeping
    // the scalar cost write and struct assignment directly in each caller
    // loses that snapshot in BuildRoadCostMap. The /Od SoD 3.1 game
    // (0x6000d0) also resets cells through it with the constant 32000
    // (resetMovementCosts, buildZoneConnectionPaths, fill_junction_zone).
    // The cost is unsigned, the bitfield's own type: with an int the map
    // editor's resetMovementCosts writes the constant as an xor (98.21)
    // and the game's createRoads and createRiverToJoin fall below 100.
    void set_distance_to_center(unsigned int cost, type_3d_point previous)
    {
        m_cost = cost;
        m_previousTile = previous;
    }
    void set_passable(bool passable)
    {
        m_passable = passable;
    }
    void set_perimeter(bool outline)
    {
        m_placementOutline = outline;
    }
    // Evidence: the SoD jump fits set_distance_to_trigger with an unsigned
    // distance (short and unsigned long fit too).
    void set_distance_to_trigger(unsigned int distance) { m_objectDistance = distance; }
    inline void set_river_adjacent(bool nearRiver);
    inline void set_river_tile(TRiverType riverType, int frame,
        bool flipX, bool flipY);
    inline void set_river_type(TRiverType type);
    inline void set_road_tile(TRoadType roadType, int frame,
        bool flipX, bool flipY);
    inline void set_road_type(TRoadType type);
    inline void set_should_be_blocked(bool obstacleFill);
    inline void set_should_be_passable(bool pathClearance);
    inline void set_terrain(TTerrainType terrain, int frame,
        bool flipX, bool flipY);
    inline void set_tile(int frame);
    inline void set_trigger(bool entrance);
    inline void set_water_sink(bool target);
    inline void set_water_source(bool target);
};

// The templates follow the cell's object vector (SoD 0x622e20),
// the rule's vector<int> (0x623110) and the prototype's outline
// (0x623210), in that order.
// The rand_trn.txt reader appends 0x4c-byte rows. ScoreObjectPlacement
// consumes the ten terrain values and the two vectors indexed by rule id.
// These are Complete-only role names; no Dreamcast RMG records survive.
struct type_obstacle_weight {
    int m_index;                         // +0x00
    int m_terrainScores[kNumTerrainTypes]; // +0x04
    std::vector<int> m_adjacentScores;    // +0x2c
    std::vector<int> m_blockedScores;     // +0x3c
};

// SoD 0x6011f0..0x6012f0 puts the prototype link constructor and
// the object's property and position methods before the map accessors.
// The prototype is the existing objects.txt TObjectType, whose 0x4c layout
// and masks are independently recovered in the object-type compiland.
// 0x532c80 owns the outline vector; 0x532e40 lazily fills the 8x6 priorities.
struct type_object_type_link {
    TObjectType* m_prototype;              // +0x00
    // Retail 0x536560 binds the first recommended terrain.
    int m_preferredTerrain;               // +0x04, rand_trn.txt rule binding
    unsigned m_refCount;                   // +0x08
    int m_prototypeIndex;
    // Lazy builder 0x532c80 owns outline; 0x532e40
    // initializes overlapPriorities and the +0xe4 flag. +0xe5..e7 aligns the tail.
    type_obstacle_weight* m_placementRule; // +0x10
    std::vector<type_2d_vector> m_outline;        // +0x14
    int m_overlapPriorities[8][6];         // +0x24
    bool m_prioritiesInitialized; // +0xe4

    inline type_object_type_link(TObjectType* prototype);
    // Evidence: the SoD jump fits update_perimeter.
    void update_perimeter();
    void buildOverlapPriorities();
};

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
    type_treasure_def(TAdventureObjectType objectType, int subtype, int value, int weight);
#if defined(HOMM3_RMG_HOTFIX)
    // Factories are deleted through this base.
    virtual ~type_treasure_def() {}
#endif

    // Shared caller 0x5464cd..0x5464de passes the selected property reference,
    // generator and zone, then consumes the result as a type_object pointer.
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
    // Evidence: the SoD jump fits get_type returning the enum.
    TAdventureObjectType get_type() const { return m_objectType; }
    int getSubtype() const { return m_subtype; }
    int get_weight() const { return m_weight; }

    TAdventureObjectType m_objectType;
    int m_subtype;
    int m_value;
    int m_weight;
};

SIZE(type_treasure_def, 0x14);

// SoD interleaves these tile writers with the generator destructor
// and the two prototype link destructors. The factory interface above
// and the inline definitions below reproduce that order. Their exact
// location in the original headers is inferred.
inline void type_map_square::set_river_adjacent(bool nearRiver)
{
    m_nearRiver = nearRiver;
}

// The editor emits each writer immediately after the adapter's
// tile writer (0x49acf6, 0x49ae79, 0x49b170). The game expands those
// calls. Its retained set_terrain precedes get_square at 0x546990.
// Mac preserves the road stores at 0x22ed20..0x22ed44 and the river
// stores at 0x22ef78..0x22efa4 before the separate join-target update.
// SoD 3.1 has set_river_tile and set_road_tile together at 0x600410/0x600510,
// with set_terrain at 0x601000 in the same run of map-item helpers.
VA_AT(h3maped, 0x0049b170, 0x4c)
inline void type_map_square::set_river_tile(TRiverType riverType, int frame,
    bool flipX, bool flipY)
{
    m_tile.m_riverType = riverType;
    m_tile.m_riverFrame = frame;
    m_riverFlipX = flipX;
    m_riverFlipY = flipY;
}

inline void type_map_square::set_river_type(TRiverType type)
{
    m_tile.m_riverType = type;
}
VA_AT(h3maped, 0x0049ae79, 0x4c)
inline void type_map_square::set_road_tile(TRoadType roadType, int frame,
    bool flipX, bool flipY)
{
    m_tile.m_roadType = roadType;
    m_roadFrame = frame;
    m_roadFlipX = flipX;
    m_roadFlipY = flipY;
}

inline void type_map_square::set_road_type(TRoadType type)
{
    m_tile.m_roadType = type;
}

// Border connections protect their cells from changes to path
// reservations. Setting either mark clears the other.
// Each path mark is stored as the given byte; setting one clears the other.
// Mac commit 0x24abfc..0x24ac24 stores the obstacle fill before clearing the
// path clearance, and its copy-back (0x24ac28) inserts the saved byte as the
// bit. Retail group commit 0x5469b0 stores both saved bytes the same way.
// Mac place_monster (0x2331d8, 0x233504, 0x233648) keeps the same per-setter
// store order: the set mark first, then the cleared one.
// carveBranchingPaths (Mac 0x247098, 0x247708) keeps the same order.
// The map editor's random object placer calls both (h3maped 0x4af463).
// A connection cell keeps its marks: the SoD 3.1 /Od setters (0x600660,
// 0x600710) return early for it.
VA_AT(h3maped, 0x0049aa63, 0x30)
inline void type_map_square::set_should_be_blocked(bool obstacleFill)
{
    if (m_connection.m_present)
        return;
    m_obstacleFill = obstacleFill;
    if (obstacleFill)
        m_pathClearance = 0;
}

VA_AT(h3maped, 0x0049a932, 0x30)
inline void type_map_square::set_should_be_passable(bool pathClearance)
{
    if (m_connection.m_present)
        return;
    m_pathClearance = pathClearance;
    if (pathClearance)
        m_obstacleFill = 0;
}

VA(0x00546940, 0x49) // anchor-callers + packed cell fields; thiscall ret 0x10
inline void type_map_square::set_terrain(TTerrainType terrain, int frame,
    bool flipX, bool flipY)
{
    m_tile.m_landType = terrain;
    m_tile.m_terrainFrame = frame;
    m_terrainFlipX = flipX;
    m_terrainFlipY = flipY;
}

inline void type_map_square::set_tile(int frame)
{
    m_tile.m_terrainFrame = frame;
}

inline void type_map_square::set_trigger(bool entrance)
{
    m_objectEntrance = entrance;
}

inline void type_map_square::set_water_sink(bool target)
{
    m_riverOutletTarget = target;
}

inline void type_map_square::set_water_source(bool target)
{
    m_riverJoinTarget = target;
}

// The game loader inlines construction of each reference. Its owned outline
// vector is constructed before the scalar stores below; the 8x6 priority
// table is left uninitialized until the lazy builder sets its flag.
inline type_object_type_link::type_object_type_link(TObjectType* prototype)
{
    m_prototype = prototype;
    m_placementRule = NULL;
    m_refCount = 0;
    m_prototypeIndex = 0;
    m_preferredTerrain = eTerrainNone;
    m_prioritiesInitialized = false;
}

// Mac's constructor 0x2303ec stores the vptr at +0 and m_properties at +4;
// CodeWarrior places the vptr at the first virtual declaration.
class type_object {
public:
    virtual ~type_object();
    virtual void destroy();
    // The quest-artifact override at 0x533a50 clears owned state, and its
    // generator callee replaces this object's property reference. These
    // mutable operations reject the earlier const receiver placeholder.
    virtual bool finalize();
    virtual void write(TAbstractFile* outfile, type_release_version version);

    type_object_type_link* m_properties; // +0x04
    type_3d_point m_position;             // +0x08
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

    type_object(type_object_type_link* newProperties);
    // The property reference by value. place_object reads its prototype through
    // it: retail takes the object, its properties and the prototype through
    // one register there, an inlined getter's result (rmg.cpp has the
    // evidence). The get_link jump at 0x601270 has only bucket 1514.
    type_object_type_link* get_link() const { return m_properties; }
    // Footprint mask cell (column, row)
    // lies at position - (column, row): the mask grows west and north from the
    // object's bottom-right cell P. North is up.
    //   (2,1) (1,1) (0,1)
    //   (2,0) (1,0) (0,0)=P
    // Shipyard water probing copies all three fields from the object before
    // adding offsets; this value accessor models that copy boundary. Mac
    // retail expands it in every caller (createMonolithConnection,
    // create_quest, place_monster) where an out-of-line body is
    // called: a header inline.
    //
    // Evidence: the SoD jumps fit get_location and set_location.
    const type_3d_point& get_location() const { return m_position; }
    void set_location(type_3d_point position) { m_position = position; }
#if defined(HOMM3_RMG_HOTFIX)
    type_3d_point getEntrance() const;
#endif

    void clearPlacementMarks();

    // The footprint scorer's marks, each read and set through its own
    // accessor in the /Od SoD 3.1 game (0x602340..0x6024b0, behind the
    // scorer).
    //
    // Evidence: the SoD jumps fit all ten names (set_physical_overlap and
    // set_built_on both fit the last setter).
    bool is_adjacent() const { return m_adjacentToCandidate; }
    bool is_drawn_after() const { return m_candidateBehind; }
    bool is_drawn_before() const { return m_candidateCovers; }
    bool is_physically_overlapped() const { return m_blockedByCandidate; }
    bool is_visually_overlapped() const { return m_overlapsCandidate; }
    // This object's overlap priority at map cell (x, y) of its footprint.
    int getOverlapPriority(int x, int y) const
    {
        return m_properties->m_overlapPriorities[m_position.m_x - x][m_position.m_y - y];
    }
    void set_adjacent() { m_adjacentToCandidate = true; }
    void set_drawn_after() { m_candidateBehind = true; }
    void set_drawn_before() { m_candidateCovers = true; }
    void set_physical_overlap() { m_blockedByCandidate = true; }
    void set_visual_overlap() { m_overlapsCandidate = true; }
};

// Partial Voronoi topology recovered from TraceZoneBoundary and its caller
// at 0x53e050. The twin's owning zone identifies the region across an edge;
// following next traverses a closed polygon. Names are provisional.
// Both constructor signatures (SoD 0x725650 and 0x725740) and
// the vector of edge pointers support type_edge as a class. Several
// spellings fit the reverse link at 0x60c1f0. Its name is provisional.
class type_edge {
public:
    // The paired-edge constructor 0x5fcef0
    // copies a by-value point into +0/+4 and its zone into +8.
    // compute_voronoi_vertices 0x5fdb40 subtracts these site coordinates while
    // calculating the boundary point at +0x1c. Role-derived name.
    type_2d_point m_sitePosition;               // +0x00
    type_map_zone* m_zone;                   // +0x08
    type_edge* m_twin;        // +0x0c
    type_edge* m_next;        // +0x10
    // Constructor 0x5fcef0 initializes both
    // ring links to self; splice 0x5fcf60 swaps next->previous together
    // with next, preserving the backward link. Role-derived name.
    type_edge* m_previous;     // +0x14
    // Constructor clears this byte. compute_voronoi_vertices tests it at 0x5fdb7a,
    // writes the computed point, then sets it on three incident edges at
    // 0x5fdc7d/89/9e. +0x19..1b is natural alignment before the point.
    bool m_vertexComputed;  // +0x18
    type_2d_point m_vertex;                  // +0x1c

    // The 0x5fcef0 retained constructor takes two by-value point/zone
    // pairs (ret 0x18), allocating the opposite half-edge at +0x0c.
    // Its expanded twin constructor takes the existing edge pointer.
    type_edge(type_2d_point sitePosition, type_map_zone* zone,
        type_2d_point twinSitePosition, type_map_zone* twinZone);
protected:
    type_edge(type_2d_point sitePosition, type_map_zone* zone,
        type_edge* twin);
    // Role-derived names: 0x5fcf60 exchanges forward/backward ring links;
    // 0x5fcfa0 applies it to each half-edge and its predecessor.
    // Ordinary; both constructors expand it (see rmg_voronoi.cpp).
    void initialize();

public:
    void splice(type_edge* other);
    void disconnect();
    void rotate();
    bool point_on_edge(type_2d_point point) const;
    bool point_is_right(type_2d_point point) const;
    // SoD 0x60c1d0..0x60c26f orders next, twin, vertex and zone.
    // Quad-edge navigation (Graphics Gems IV Sym/Onext/Oprev/Lnext/Lprev,
    // Org2d/Dest2d): these inline accessors are candidate sites for the
    // /Ob2 inliner, and their count is what makes retail refuse the fan
    // splices, distance and orientation calls in insert, the twin splice
    // in delete_edge and the fifth create_edge in the diagram constructor.
    // Site positions return by value: insert's coincidence test loads both
    // coordinates before comparing, as a copied temporary does.
    inline type_edge* get_next() const;
    inline type_edge* get_reverse_edge() const;
    type_edge* get_previous() const
    {
        return m_previous;
    }
    type_edge* getLeftNext() const
    {
        return m_twin->m_previous;
    }
    type_edge* getLeftPrevious() const
    {
        return m_next->m_twin;
    }
    type_2d_point get_start_point() const
    {
        return m_sitePosition;
    }
    type_2d_point get_end_point() const
    {
        return m_twin->m_sitePosition;
    }
    // The /Od SoD 3.1 game's vertex getter (0x60c210, by value).
    inline type_2d_point get_voronoi_vertex() const;
    inline type_map_zone* get_zone();
    // The /Od SoD 3.1 game's setter (0x7277f0) takes the point by value.
    void set_voronoi_vertex(type_2d_point position)
    {
        m_vertex = position;
        m_vertexComputed = true;
    }
    // Voronoi vertex bookkeeping: the computed flag and the shared vertex.
    bool voronoi_vertex_is_set() const
    {
        return m_vertexComputed;
    }
};
SIZE(type_edge, 0x24);

class type_random_map : public TTerrainPlacementOp::TAbstractMap {
public:
    bool m_ownsMapItems;                    // +0x04
    // The ownership flag is a byte at +4 after the vptr, and mapItems starts
    // at +8.
    type_map_square* m_mapItems;                // +0x08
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
    // Paired type_2d_point/grid-point size arguments, by value/reference and in both
    // orders, leave the underground entry unchanged. Grouping the map's own
    // three dimensions as a position changes retry bodies but closes no further
    // function. Neither interface/layout change is adopted.

    // A one-level view of an existing plane. Mac 0x22d320 stores its fourth
    // argument (r7) as numberLevels and all eight view callers pass 1, so
    // the level count defaults to a single plane; Windows folds it into
    // the expanded body.
    // Written out in rmg.cpp, ahead of the three-argument constructor.
    type_random_map(type_map_square* items, int width, int height, int levels = 1);

    virtual ~type_random_map();

    virtual void setTileInfo(
        const TTilePoint& point, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& point, unsigned int value);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& point) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& point) const;
    virtual unsigned int getTileNum(const TTilePoint& point) const;

    void clear();
    void place_object(type_object* object, type_3d_point position);
    void mark_beach();
    void floodConnectionCosts(type_3d_point position, bool waterZone);

    int get_height() const { return m_mapHeight; }
    int get_width() const { return m_mapWidth; }
    int get_levels() const { return m_numberLevels; }

    inline type_map_square* get_square(type_2d_point point) const;
    inline type_map_square* get_square(type_3d_point point) const;
    inline type_map_square* get_square(int x, int y) const;
    inline type_map_square* get_square(int x, int y, int z) const;

    // Evidence: clear_point and mark_obstacle fit the SoD 3.1 jumps.
    void clear_point(int x, int y, int level);
    void mark_obstacle(type_3d_point position);
    type_2d_point traceBranchEnd(type_2d_point from, type_2d_point toward, int level);

    bool hasConnectedOutline(
        const std::vector<type_2d_vector>& outline, type_3d_point position,
        unsigned char allowEntrances, type_map_zone* zone, unsigned char requirePathClearance);
    bool isPlacementBlocked(
        type_object_type_link* properties, type_3d_point position,
        int zoneIndex, unsigned char rejectObstacleFill);
    bool canPlaceObject(
        type_object_type_link* properties,
        type_3d_point position,
        type_map_zone* zone);
};

// SoD 3.1 first instantiates the prototype and placement-rule vectors
// (0x6234b0 and 0x623680), then template connections and zone pointers
// (0x623820 and 0x6239f0), then the generated zone's distances and points.
// The generator base owns the first two. SoD emits its position
// overload of get_terrain_ptr after the map lookups and before the
// river and road interfaces (0x601790, 0x6024d0, 0x602570).
//
// Constructor 0x536070 and destructor 0x5363b0 own the prefix through
// the progress pointer at +0xed4. Their vtable is 0x640c3c; the derived
// constructor/destructor replace it with 0x640c44. The old flat model hid
// this retained base boundary. t_abstract_random_generator is a provisional name.
// Mac's constructor 0x23422c stores the vptr at +0 before the map at +0xc;
// CodeWarrior places the vptr at the first virtual declaration.
class t_abstract_random_generator {
public:
    virtual ~t_abstract_random_generator();
protected:
    virtual void place_object(type_object* object, type_3d_point position);
public:
    // time(&m_randomSeed) at 0x536140 proves VC6 time_t (long).
    long m_randomSeed;                                 // +0x004
    type_release_version m_mapVersion;                 // +0x008
    type_random_map m_map;                             // +0x00c
    // 0x536213 calls TObjectTypeTable::load with this complete member.
    TObjectTypeTable m_objectsTxt;                     // +0x024
    std::vector<type_object_type_link*> m_objectPrototypes[232]; // +0x034
    // Terrain-relation records populated by the loader and used by the scorer.
    std::vector<type_obstacle_weight> m_placementRules; // +0xeb4
    std::vector<type_object*> m_objects;             // +0xec4
    type_progress_bar* m_progress;                          // +0xed4
    t_abstract_random_generator(int width, int height, int levels,
        type_progress_bar* progress, int additionalSteps, type_release_version version);
    // Retained 0x536200 loads object records, builds the per-type vectors,
    // then calls the placement-rule loader. Both bodies are in rmg.cpp.
    void loadObjectPrototypes();
protected:
    // Evidence: the five obstacle helpers' names fit the SoD 3.1 jumps as
    // protected members; obstacle_fits takes a mutable prototype.
    void read_weights();
    bool obstacle_fits(TObjectType* prototype, type_3d_point position);
    int obstacle_weight(
        type_object_type_link* properties, type_3d_point position);
    void place_obstacles();
    void place_obstacle(type_3d_point position, int progressSteps);
    // Both SoD jumps (0x60b930 and 0x601790) fit protected const
    // overloads of get_terrain_ptr. The map returns a mutable cell.
    type_map_square* get_terrain_ptr(int x, int y, int z) const
    {
        return m_map.get_square(x, y, z);
    }
    // Generator-level by-value cell lookup. Mac generator callers copy the
    // position twice before the map formula, one copy dead: CodeWarrior's
    // expansion of this nested by-value forwarder, where type_random_map's
    // own callers copy it once.
    // The two spellings give the same Windows bytes at most sites, so the
    // Mac copy count decides each one. A scan of the claimed rmg.cpp bodies
    // for the interleaved double store ahead of the cell formula
    // (2026-12-06) finds it at this forwarder's callers and at
    // openConnectionPath's last lookup (Mac 0x2431d4), nowhere else.
    type_map_square* get_terrain_ptr(type_3d_point position) const
    {
        return m_map.get_square(position);
    }
};
SIZE(t_abstract_random_generator, 0xed8);

// SoD interleaves these four lookups with the obstacle weight
// constructor and destructor and two vector helpers (0x601330..0x601590).
// The definitions follow both classes in this header. See
// docs/reference/header-boundaries.md for the placement evidence.
//
// Mac place_monster copies a complete XY argument at 0x233228, 0x233490 and
// 0x2335cc before the surface indexing expansion, and expands this
// point-valued lookup where it calls nothing: a header inline.
// The /Od SoD 3.1 game's body (0x601330) is the scalar lookup's own
// arithmetic on the point's fields, with no nested call; written so.
inline type_map_square* type_random_map::get_square(type_2d_point point) const
{
    return m_mapItems + point.m_x + point.m_y * m_mapWidth;
}

// Complete retains this header inline behind place_obstacle (0x5378e0).
// A named index prevents expansion in repairWaterZoneBorders. Delegating
// the coordinate overload through a point keeps unwanted calls in
// mark_rock, remove_object and canPlaceTreasureGroup.
//
// SoD 3.1 at 0x601400 adds the column to the base before scaling the
// row within its level. Mac independently scales the two offsets in
// place_object (0x242708) and the water zone flood (0x241004). The
// three other get_square overloads use the same order.
//
// Grouping the whole index before adding the base shortens the /Od
// body from 62 to 59 bytes. Both forms give the same optimized lookup.
// The direct expression costs 55. With the direction and passability
// bits on the cell, both floodWaterZoneDistances in the game and
// place_mine in the editor retain the original vector expansions.
VA(0x005378E0, 0x27)
VA_AT(h3maped, 0x0049eb6d, 0x20)
inline type_map_square* type_random_map::get_square(type_3d_point point) const
{
    return m_mapItems + point.m_x + (point.m_y + point.m_z * m_mapHeight) * m_mapWidth;
}

// Retail keeps this lookup out of line inside nested clear, destroy and
// outline expansions, so its /Ob2 cost exceeds the free threshold of 40:
// the subscript return costs 39 and always expanded. Written as the /Od
// SoD 3.1 game has it (0x6014c0: the column added to the base, then the
// scaled row), cost 41; the named index it replaces (44) was
// replay-neutral and byte-neutral in every rmg unit of both images.
// Mac expands this lookup in canPlaceTreasureGroup and commitTreasureGroup.
VA(0x00546990, 0x1E) // anchor-callee reset expansions; Complete-only helper
inline type_map_square* type_random_map::get_square(int x, int y) const
{
    return m_mapItems + x + y * m_mapWidth;
}

// The /Od SoD 3.1 game's body (0x601540): the column added to the
// base, then the scaled row of the level.
inline type_map_square* type_random_map::get_square(int x, int y, int z) const
{
    return m_mapItems + x + (y + z * m_mapHeight) * m_mapWidth;
}

// Complete-only path carving at 0x543e20 calls these retained map
// helpers. Names describe the observed cell flags and ray traversal.
// Generated objects need NUM_RESOURCES, kNumTownTypes and kNumArtifacts.
// The game map format is read separately by the writer in rmg.cpp.
#include "armygrp.h"

// These identities come from the contiguous cross-build vtable roster.  The
// current-image constructor relocations independently fix each table address.
class type_shrine_def : public type_treasure_def {
public:
    type_shrine_def(TAdventureObjectType objectType, int value);
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_witch_hut_def : public type_treasure_def {
public:
    type_witch_hut_def();
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_spell_scroll_def : public type_treasure_def {
public:
    int m_spellLevel;

    type_spell_scroll_def(int spellLevel, int value);
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_black_box_creature_def : public type_treasure_def {
public:
    TCreatureType m_creatureType;
    int m_creatureCount;

    type_black_box_creature_def(TCreatureType creatureType);
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
};

// The initializer at 0x538b10 expands these small constructors at their
// source-level `new` sites on Windows. Retail Mac keeps every one out of line
// beside its class's methods (0x231d68 .. 0x232c88) and calls them from the
// roster, so they are ordinary constructors defined in rmg.cpp.
class type_artifact_def : public type_treasure_def {
public:
    type_artifact_def(TAdventureObjectType objectType, int value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_black_box_experience_def : public type_treasure_def {
public:
    int m_experience;

    type_black_box_experience_def(int experience);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_black_box_gold_def : public type_treasure_def {
public:
    int m_gold;

    type_black_box_gold_def(int gold);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_black_box_spells_def : public type_treasure_def {
public:
    int m_minimumLevel;
    int m_maximumLevel;
    TSpellSchool m_schoolMask;

    type_black_box_spells_def(
        int value, int minimumLevel, int maximumLevel, TSpellSchool schoolMask);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_key_tent_def : public type_treasure_def {
public:
    type_key_tent_def(int subtype, int value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

// Retail writes both 0x640bac and 0x640bb8 after the retained base call.
// That is direct evidence for this two-level dwelling hierarchy. The
// Complete editor's hierarchy descriptor names the intermediate class:
// type_map_dwelling_def <- type_flaggable_def <- type_treasure_def.
class type_flaggable_def : public type_treasure_def {
public:
    type_flaggable_def(TAdventureObjectType objectType, int subtype, int value, int weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_map_dwelling_def : public type_flaggable_def {
public:
    type_map_dwelling_def(int subtype);

    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
};

class type_resource_lump_def : public type_treasure_def {
public:
    type_resource_lump_def(
        TAdventureObjectType objectType, int subtype, int value, int weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_prison_def : public type_treasure_def {
public:
    int m_experience;

    type_prison_def(int experience, int value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_scholar_def : public type_treasure_def {
public:
    type_scholar_def();

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_quest_creature_def : public type_black_box_creature_def {
public:
    type_quest_creature_def(TCreatureType creatureType, int questIndex);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

class type_quest_experience_def : public type_treasure_def {
public:
    int m_experience;

    type_quest_experience_def(int experience, int questIndex);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

class type_quest_gold_def : public type_treasure_def {
public:
    int m_gold;

    type_quest_gold_def(int gold, int questIndex);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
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

// Provisional Complete-only role: make_monster (0x540b20) allocates 0x2c and
// installs vtable 0x640a84. Slot 3 (0x5331f0) serializes the id, count and
// disposition below; +0x28 is neither initialized nor read by those bodies.
class type_monster : public type_object {
public:
    int m_objectId;       // +0x1c
    int m_count;          // +0x20, serialized as two bytes
    int m_disposition;    // +0x24, serialized as one byte
    int m_unknown28;      // +0x28

    type_monster(type_object_type_link* properties, int count,
        int disposition, int objectId);
    virtual void write(TAbstractFile* outfile, type_release_version version);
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
    bool m_hasFort;
    type_town(type_object_type_link* properties, int player,
        bool hasFort, int objectId);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_town, 0x28);

// Provisional Complete-only role. The shipyard path allocates 0x1c bytes,
// calls type_object's constructor, then replaces its vptr with 0x640aa4.
// That table shares the base's middle slots and overrides serialization:
// 0x533460 appends an unowned player byte and three reserved bytes.
class type_flaggable : public type_object {
public:
    type_flaggable(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

// Artifact factory 0x5341f0 allocates the base 0x1c extent and installs
// vtable 0x640ab4. Its writer adds one zero byte after type_object's record;
// no additional instance fields are present. Complete-only role spelling.
class type_random_artifact : public type_object {
public:
    type_random_artifact(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_random_artifact, 0x1c);

// These four factories allocate the same 0x1c base extent and change only
// the writer vptr. Their distinct default H3M payloads prove separate classes;
// the Complete-only class spellings below describe those roles.
// Retail vtable 0x640ac4. The editor's class hierarchy descriptor lists
// type_resource_lump <- type_random_artifact <- type_object.
class type_resource_lump : public type_random_artifact {
public:
    type_resource_lump(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_resource_lump, 0x1c);

// Pandora's Box factories 0x534380/0x534410/0x534490 allocate 0x54 bytes
// and install vtable 0x640ad4. Writer 0x5336f0 identifies each payload field;
// the spell factory 0x534520 appends SpellID values. SoD 0x5fad4e and
// 0x5fae4e use the same vector constructor and destructor as BlackBoxData.
// The 0x6026c6 call goes to push_back<SpellID> at 0x52a320 and the
// name add_spell(SpellID) fits the jump at 0x6026b0.
// The vector begins at +0x44 (its allocator byte), with _First at +0x48.
// These are provisional Complete-only role names, not Dreamcast identities.
class type_black_box : public type_object {
public:
    int m_experience;                  // +0x1c
    int m_resources[NUM_RESOURCES];                // +0x20, gold at +0x38
    TCreatureType m_creatureType;      // +0x3c, -1 means no creature reward
    int m_creatureCount;               // +0x40
    std::vector<SpellID> m_spells;         // +0x44

    type_black_box(type_object_type_link* properties);
    inline void add_experience(long experience);
    inline void add_creatures(TCreatureType creatureType, int creatureCount);
    inline void addResource(int resource, int amount);
    inline void add_spell(SpellID spell);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_black_box, 0x54);

// Seer-hut factories 0x534b90/0x534cc0/0x534db0 allocate this 0x34-byte
// reward object (vtable 0x640b04). Writer 0x533a90 proves the field roles.
// Complete-only names are provisional; no Dreamcast RMG class is available.
class type_seer_hut : public type_object {
public:
    TArtifact m_artifact;              // +0x1c, required quest artifact
    int m_experience;                  // +0x20
    int m_resourceType;                // +0x24, defaults to gold (6)
    int m_resourceCount;               // +0x28
    TCreatureType m_creatureType;      // +0x2c, defaults to -1
    int m_creatureCount;               // +0x30

    type_seer_hut(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
    void set_artifact(TArtifact artifact) { m_artifact = artifact; }
    inline void add_experience(long experience);
    inline void add_creatures(TCreatureType creatureType, int creatureCount);
    inline void setResourceReward(int resource, int amount);
};
SIZE(type_seer_hut, 0x34);

// Artifact wrapper vtable 0x640af4 shares the ordinary artifact writer at
// 0x533500. It owns the pending seer hut until placement transfers it to
// the map; 0x533a50 clears that pointer on both success and failure.
class t_quest_artifact : public type_random_artifact {
public:
    type_random_map_generator* m_generator; // +0x1c
    type_seer_hut* m_seerHut;             // +0x20
    const type_treasure_def* m_definition;        // +0x24

    t_quest_artifact(type_object_type_link* properties,
        type_random_map_generator* generator, type_seer_hut* seerHut,
        const type_treasure_def* definition);
    virtual ~t_quest_artifact();
    virtual bool finalize();
    // SoD 0x621da0, 0x621dc0 and 0x621de0 follow the seer hut's
    // set_artifact. The set_type jump selects this class, and the
    // placement of the body after the getters agrees.
    // The SoD jumps support a const definition at construction (0x5fb1d0)
    // and a mutable pointer from this getter (0x621da0). The caller only
    // queries the definition's value.
    type_treasure_def* get_treasure_ptr() const
    {
        return const_cast<type_treasure_def*>(m_definition);
    }
    type_seer_hut* get_seer() { return m_seerHut; }
    void set_type(type_object_type_link* properties)
    {
        m_properties->m_refCount--;
        m_properties = properties;
        m_properties->m_refCount++;
    }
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

    type_key_tent(type_object_type_link* properties,
        type_random_map_generator* generator, int value);
    virtual bool finalize();
};
SIZE(type_key_tent, 0x24);

// Retail vtable 0x640b24.
class type_scholar : public type_object {
public:
    type_scholar(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_scholar, 0x1c);

// Retail vtable 0x640b34.
class type_shrine : public type_object {
public:
    type_shrine(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_shrine, 0x1c);

// Complete-only spell-scroll object. Factory 0x534ed0 allocates 0x20
// bytes, stores its selected spell at +0x1c and installs vtable 0x640b44.
// Writer 0x533ff0 emits that spell as one byte. Original class name unknown.
class type_spell_scroll : public type_object {
public:
    SpellID m_spell; // +0x1c, role-derived name
    type_spell_scroll(type_object_type_link* properties, SpellID spell);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_spell_scroll, 0x20);

// Retail vtable 0x640b54.
class type_witch_hut : public type_object {
public:
    type_witch_hut(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_witch_hut, 0x1c);

// Factory 0x5348d0 allocates this 0x2c-byte derived object after reserving a
// hero. Vtable 0x640b14 slot 1 releases that reservation through the generator
// at +0x1c; the original Complete-only class spelling is unavailable.
class type_hero : public type_object {
public:
    type_random_map_generator* m_generator; // +0x1c
    int m_objectId;                         // +0x20
    THeroID m_heroIndex;                    // +0x24
    int m_experience;                       // +0x28, prison definition experience

    type_hero(type_object_type_link* properties,
        type_random_map_generator* generator, THeroID heroIndex, int experience,
        int objectId);

    virtual void destroy();
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_hero, 0x2c);

// SoD emits the river and road tile constructors at 0x6024d0 and
// 0x602570, after obstacle_weight and before the reward setters.
// The position of the adapter declarations is inferred.
#include "lineplacement.h"

// The road adapter. Vtable 0x640a04 has
// the seven-slot road interface; 0x548120 constructs the eight-byte object
// with the address of a type_random_map view at +4. Its methods independently
// index that map's 0x30-byte cells and read/write the road packed fields.
class type_road_map : public TRoadOp::TAbstractMap {
public:
    type_random_map* m_map;

    // Written out in rmg.cpp, ahead of setTileRoadInfo.
    type_road_map(type_random_map* map);
    virtual void setTileRoadInfo(const TTilePoint& point, const TTileInfo& tile);
    virtual void setTileRoadType(const TTilePoint& point, TRoadType value);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRoadInfo(const TTilePoint& point) const;
    virtual TRoadType getTileRoadType(const TTilePoint& point) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& point) const;
};

// Retail retains these support bodies outside CreateRiver while the adapter
// and map-view construction remains expanded at the call site.  Keeping the
// class definitions shared but the retained bodies in rmg_river.cpp and
// rmg_road.cpp reproduces that ordinary translation-unit visibility boundary.
class type_river_map : public TRiverOp::TAbstractMap {
public:
    type_random_map* m_map;

    // Written out in rmg.cpp, ahead of setTileRiverInfo.
    type_river_map(type_random_map* newMap);

    virtual void setTileRiverInfo(
        const TTilePoint& point, const TTileInfo& tile);
    virtual void setTileRiverType(const TTilePoint& point, TRiverType value);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRiverInfo(const TTilePoint& point) const;
    virtual TRiverType getTileRiverType(const TTilePoint& point) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& point) const;
};

// SoD 3.1 emits these four reward helpers together at 0x602610,
// 0x602640, 0x602670 and 0x6026b0. Names inferred.
inline void type_black_box::add_experience(long experience)
{
    m_experience = experience;
}

inline void type_black_box::add_creatures(TCreatureType creatureType, int creatureCount)
{
    m_creatureType = creatureType;
    m_creatureCount = creatureCount;
}

inline void type_black_box::addResource(int resource, int amount)
{
    m_resources[resource] += amount;
}

inline void type_black_box::add_spell(SpellID spell)
{
    m_spells.push_back(spell);
}

// SoD 3.1 emits the three reward setters at 0x6026e0, 0x602710
// and 0x602740. The quest artifact setter follows at 0x621d70.
inline void type_seer_hut::add_experience(long experience)
{
    m_experience = experience;
}

inline void type_seer_hut::add_creatures(TCreatureType creatureType, int creatureCount)
{
    m_creatureType = creatureType;
    m_creatureCount = creatureCount;
}

inline void type_seer_hut::setResourceReward(int resource, int amount)
{
    m_resourceType = resource;
    m_resourceCount = amount;
}

// Complete's treasure retries construct an owned map at +0, then bounds,
// object and outline vectors. There is no derived vptr store: this group
// contains the map. 0x547360 proves the 0x64-byte stack object and cleanup;
// 0x5470d0 reads its bounds at +0x18. Names are provisional retail roles.
class type_treasure_block {
public:
    type_random_map m_map;                  // +0x00
    TRmgZoneBounds m_bounds;                // +0x18
    std::vector<type_object*> m_objects;    // +0x28
    std::vector<type_2d_vector> m_outline;          // +0x38
    // place_monster 0x535575 sets this flag with the guard's local coordinates;
    // canPlaceTreasureGroup checks them.
    bool m_hasGuard;                        // +0x48, cleared by clear()
    // place_monster stores x/y at 0x53556f.
    // canPlaceTreasureGroup reads x/y
    // from +0x4c/+0x50 before translating the guard's neighborhood.
    type_2d_vector m_guardPosition;                // +0x4c
    // Retail commitTreasureGroup 0x5469ca stores the selected map offset.
    type_3d_point m_position;             // +0x54
    bool m_ready;                           // +0x60, set after assembly

    // Defined in rmg.cpp after type_key_tent_def::create_object (Mac order).
    type_treasure_block();
    void clear();
    void destroy();
    void unusedMember();
    void mark_perimeter();
    bool place_monster(type_object* guard);
    bool object_fits(type_object_type_link* properties, type_3d_point position);
    bool place_treasure(type_object* object);
    bool objectsAllowEntrances() const;
    void place_object(type_object* object, type_2d_point point);
    void update_extents();
    void update_perimeter();
};
SIZE(type_treasure_block, 0x64);

// Complete's zone-connection records are walked at a 0x1c-byte stride by
// the connection pass.  The first pointer identifies the opposite template
// zone; the three adjacent bytes select guard policy and record completion.
struct type_zone_connection {
    type_zone_def* m_destination;             // +0x00
    int m_value;                             // +0x04
    bool m_unguarded;                        // +0x08
    unsigned char m_placeBorderObjects;      // +0x09
    bool m_connected;                        // +0x0a
    // +0x0b aligns four int limits.
    // Retail connection reader 0x5382c9..0x538304 parses spreadsheet
    // columns 81..84 into +0x0c/+0x10/+0x14/+0x18. At 0x538307..0x53832b
    // it compares the first pair with humanPlayerCount and the second
    // pair with humanPlayerCount + computerPlayerCount before insertion.
    // Role-derived names, consistent with the type_zone_def limits below.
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

#if defined(HOMM3_RMG_HOTFIX)
    bool isActive() const
    {
        return m_maximum >= RMG_TREASURE_MINIMUM_VALUE && m_density > 0;
    }
#endif
};

// ReadRmgTemplateZones allocates 0xd4 bytes and constructs connections at
// +0xc4. ConnectZones reads its _First at +0xc8 and _Last at +0xcc;
// those pointer offsets must not be mistaken for the vector's own offset.
// Unresolved scalar groups retain offset-based names until their consumers
// establish their roles. Other field names are provisional retail roles.
class type_zone_def {
public:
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
    // choose_terrain 0x532ab0 uses this template byte to prefer the aligned
    // town's native terrain table.
    // Complete-only provisional role name.
    bool m_useNativeTerrain;
    unsigned char m_allowedTerrain[8];  // +0x85
    int m_monsterStrength;               // +0x90
    // Template column 56: restrict guards to the zone's town alignment.
    bool m_guardsMatchZone;             // +0x94, provisional retail role
    unsigned char m_allowedMonsters[10]; // +0x95
    TRmgTreasureRange m_treasure[3];     // +0xa0
    std::vector<type_zone_connection> m_connections; // +0xc4

#if defined(HOMM3_RMG_HOTFIX)
    void getTownCategories(s32* densities, s32* counts) const;
#endif
    type_zone_def();
    ~type_zone_def();
    // Evidence: choose_town returning TTownType fits the SoD 3.1 jump.
    TTownType choose_town();
#if defined(HOMM3_RMG_HOTFIX)
    bool isUsable() const;
#endif
    const type_zone_connection* find_connection(int destinationZone) const;
    type_zone_connection* find_connection(int destinationZone);
};
SIZE(type_zone_def, 0xd4);

// The rmg.txt coordinator allocates this 0x38-byte object, assigns its
// name and size limits, and passes it to the zone reader in edx.
class type_map_def {
public:
    std::string m_name;                  // +0x00
    std::vector<type_zone_def*> m_zones;   // +0x10
    char m_opaque0020[0x10];
    int m_minimumSize;                  // +0x30
    int m_maximumSize;                  // +0x34

    type_map_def();
    ~type_map_def();
    type_zone_def* find_zone(int zoneIndex);
#if defined(HOMM3_RMG_HOTFIX)
    void getPlayerSlots(b8* humanSlots, b8* allSlots) const;
#endif
#if defined(HOMM3_RMG_HOTFIX)
    bool hasPlayerSlots(s32 humanPlayers, s32 computerPlayers) const;
    bool isUsable(s32 humanPlayers, s32 computerPlayers) const;
#else
    // SoD 3.1 /Od 0x5fa280 indexes the zones through the mutable
    // subscript, so the query is not a const member.
    bool hasPlayerSlots(int humanPlayers, int computerPlayers);
#endif
};
SIZE(type_map_def, 0x38);

// A generated zone owns both its template metadata and the Complete-only
// connection state.  WriteMapHeader proves the player/town fields through
// +0x3c; the connection pass independently proves the bounding rectangle and
// entrance vector at +0x404.  The 0x1c-stride connection vector belongs to
// the template record reached through `m_templateZone`, not to this generated zone.
class type_map_zone {
public:
    type_zone_def* m_templateZone;              // +0x00
    int m_alignment;                   // +0x04
    // H3API H3RmgZoneGenerator::townType2, INT32 at +08, commit
    // 92255ab18da784a5842ecc2b8bc0ce00e19a0c56. The surrounding town/terrain,
    // coordinates, object-count array and three vectors match this layout.
    // Retail type_map_dwelling_def::get_value at 0x5347f0 compares this
    // field with the dwelling creature's town type before valuing it.
    // Retail creature reward value 0x534324 compares this with the creature's
    // town alignment before weighting the reward by active-zone counts.
    int m_creatureTownType;
    // choose_terrain 0x532ab0 stores the integer ordinal from its 0..7
    // selection loop; tryPlaceMine uses the same ordinal as a bitset index.
    // There is no DC enum ABI for this Complete-only field. Keep the field
    // and its local consumer consistent instead of casting into an inferred
    // enum after every selection. Named terrain constants share the encoding.
    TTerrainType m_terrain;                      // +0x0c
    type_3d_point m_levelPosition;   // +0x10
    int m_scaledSize;            // +0x1c: layout-scaled size
    TRmgZoneBounds m_bounds;           // +0x20
    type_3d_point m_primaryTownEntrance; // +0x30: main town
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
    std::vector<type_2d_point> m_boundary;    // +0x3f4: clipped polygon vertices
    std::vector<type_2d_point> m_entrances;   // +0x404

    type_map_zone(type_zone_def* slot);
    ~type_map_zone();
    // The /Od SoD 3.1 game keeps both out of line (0x6114a0, 0x6114d0,
    // emitted behind place_object, their first caller): place_object sets the
    // zone's count to its read count plus one. Role-derived names.
    int get_object_count(TAdventureObjectType objectType) const
    {
        return m_objectCountByType[objectType];
    }
    void set_object_count(TAdventureObjectType objectType, int count)
    {
        m_objectCountByType[objectType] = count;
    }
    void add_vertex(type_2d_point point) { m_boundary.push_back(point); }
    // Mac copies each entrance into a temporary of its own before the
    // out-of-line push_back (createMonolithConnection 0x245dd4, 0x245ff0,
    // 0x246198, 0x246280): an expanded by-value parameter. The ground,
    // shipyard and gate connections call it too.
    //
    // Evidence: the SoD jump fits this spelling.
    void add_connection(type_2d_point point) { m_entrances.push_back(point); }
    // SoD 0x60d180 and 0x6179d0 both call vector::operator[] at
    // 0x623ef0. It uses the const begin (0x626050), distinct from
    // the mutable begin (0x6289f0) that insert calls twice.
    type_2d_point get_vertex(int index) const { return m_boundary[index]; }
    // The map editor keeps this accessor out of line right after the island
    // inset (h3maped 0x4a3244, this in ECX), its only caller; the game expands
    // it and drops the body.
    //
    // Evidence: the SoD jump fits this spelling.
    VA_AT(h3maped, 0x004a3244, 0x19)
    int get_vertex_count() const
    {
        return m_boundary.size();
    }
    type_2d_point get_connection(int index) const { return m_entrances[index]; }
    // The map editor keeps this accessor out of line right after the junction
    // pass (0x4a8bfc, this in ECX); its only callers are that pass's entry test
    // and loop bound. The game expands every use and drops the body.
    int get_connection_count() const
    {
        return m_entrances.size();
    }
    // Quest distance relaxation and placement read and store +0x40 through
    // these; see calculateQuestZoneDistances.
    //
    // Evidence: the SoD jumps fit this pair of spellings.
    int get_zone_distance() const
    {
        return m_questPlacementScore;
    }
    void set_zone_distance(int score)
    {
        m_questPlacementScore = score;
    }
    // update_zone_distances bounds its column loop with this count; retail
    // keeps the nested vector<short>::size() call (0x54c3d0) at that entry,
    // which a direct size() never does. Role-derived name.
    int getZoneDistanceCount() const
    {
        return m_zoneDistances.size();
    }
    // Mac update_zone_distances reads both distances through 0x23f510 and
    // stores through 0x23f508, the const and non-const vector<short> data()
    // calls CodeWarrior keeps one inline level below an accessor; the
    // distance check in joinExtraZones (0x23f858, 0x23f870) reads the same
    // way, while init_zone_distances' own subscripts expand. Role-derived.
    // The /Od SoD 3.1 game's body (0x60dac0) sign-extends into an int result.
    int get_zone_distance(int column) const
    {
        return m_zoneDistances[column];
    }
    void set_zone_distance(int column, int distance)
    {
        m_zoneDistances[column] = distance;
    }
    // SoD 3.1 passes the position by value at 0x618d3a. The setter at
    // 0x618e90 copies it to +0x30 and sets the flag at +0x3c. Mac
    // 0x2490c8..0x249108 also copies the three words before both stores.
    void set_town_location(type_3d_point position)
    {
        m_primaryTownEntrance = position;
        m_hasPrimaryTown = true;
    }
    // Mac WriteMapHeader copies the primary-town coordinate through a
    // separate value at 0x24ebbc and 0x24ec20 before assigning each player
    // entrance, with no call: a header-inline value query. Mine placement
    // instead consumes the entrance XY components directly (Mac
    // 0x2492a4/0x2492b0). An assigned local result shifts the writer's stack
    // homes; keep the direct member result for these whole-value reads.
    type_3d_point get_town_location() const
    {
        return m_primaryTownEntrance;
    }
    // Only make_map's debug trace reads it (the /Od SoD 3.1 game's body
    // 0x60c1b0 returns the member). Role-derived name.
    int get_size() const
    {
        return m_scaledSize;
    }
    const TRmgZoneBounds& getBounds() const
    {
        return m_bounds;
    }
    // Both the level-occupancy pass and the bounds pass in
    // FilterZonePositions copy the whole coordinate before selecting a
    // component. Retail Mac expands it in
    // joinExtraZones (0x23f578, 0x23f5b0) where an ordinary member would
    // stay a call, so it is an in-class inline. The /Od SoD 3.1 game's body
    // (0x609ab0) returns the member directly, Mac's single copy. With the
    // /Od shapes of add_locations, fillZoneArea, joinExtraZones,
    // createSubterraneanGate, place_obstacle, make_monster and mark_road_distances
    // every game RMG function exact before stays exact (joinExtraZones
    // 93.94 -> 100); an owned result copy lowers those reshaped callers.
    //
    // Evidence: the SoD jump fits this spelling.
    type_3d_point get_center() const
    {
        return m_levelPosition;
    }
    // The /Od SoD 3.1 game's body (0x609af0, emitted right behind get_center)
    // returns the member; make_monster reads the zone's alignment through it.
    //
    // Evidence: get_town, set_town_type and get_dwelling_type, all typed
    // TTownType, fit the SoD 3.1 jumps.
    TTownType get_town() const
    {
        return TTownType(m_alignment);
    }
    // place_zones calls these at 0x60acb9 and 0x60aea3 in SoD 3.1.
    void set_town_type(TTownType town) { m_alignment = town; }
    void set_size(int size) { m_scaledSize = size; }
    // SoD 3.1 at 0x602fa0, called by both dwelling and creature valuations.
    TTownType get_dwelling_type() const { return TTownType(m_creatureTownType); }
    // The distance relaxations and joinExtraZones read the template slot
    // through this; Mac expands it at every site. Role-derived name.
    // SoD 3.1 uses 0x609d60 for the fixed center in add_locations
    // and 0x602fc0 for the zone being moved.
    const type_zone_def* get_definition() const
    {
        return m_templateZone;
    }
    type_zone_def* get_definition()
    {
        return m_templateZone;
    }
    void choose_dwelling_type(bool expanded);
    void choose_terrain();
    // The /Od SoD 3.1 game's getter (0x618a20). Role-derived name.
    bool has_town() const { return m_hasPrimaryTown; }
    void set_terrain(TTerrainType terrain) { m_terrain = terrain; }
    TTerrainType get_terrain() const
    {
        return m_terrain;
    }
    // SoD 3.1 emits the by-value setter at 0x60a6d0 after
    // filterZonePositions, the first user of this overload.
    void set_location(type_3d_point position)
    {
        m_levelPosition = position;
    }
    // The /Od SoD 3.1 game's coordinate setter (0x609d80, behind
    // add_locations, its first caller).
    void set_location(int x, int y, int level)
    {
        m_levelPosition.m_x = x;
        m_levelPosition.m_y = y;
        m_levelPosition.m_z = level;
    }
    void init_zone_distances(int originalZones);
    void update_extent(type_3d_point position);
    // Evidence: is_adjacent taking a reference fits the SoD 3.1 jump.
    bool is_adjacent(const type_map_zone& other) const;
};

// These are the four edge queries used by the zone boundary walk.
// SoD emits them together at 0x60c1d0..0x60c26f after the zone's
// add_vertex and get_size. The subdivision also uses this header.
inline type_edge* type_edge::get_next() const
{
    return m_next;
}

inline type_edge* type_edge::get_reverse_edge() const
{
    return m_twin;
}

inline type_2d_point type_edge::get_voronoi_vertex() const
{
    return m_vertex;
}

inline type_map_zone* type_edge::get_zone()
{
    return m_zone;
}

// SoD 3.1's jumps for both special members and all six operations
// support type_triangle_map. The generator inserts zone centers and
// reads the dual vertices. Only the subdivision edits its edge pairs.
class type_triangle_map {
public:
    type_edge* m_startingEdge;        // +0x00
    std::vector<type_edge*> m_edges;  // +0x04

    type_triangle_map();
    ~type_triangle_map();
    void insert(type_2d_point point, type_map_zone* zone);
    type_edge* locate_edge(type_2d_point point);
    void compute_voronoi_vertices();

protected:
    type_edge* create_edge(type_2d_point first, type_map_zone* firstZone,
                           type_2d_point second, type_map_zone* secondZone);
    void delete_edge(type_edge* edge);
    type_edge* connect(type_edge* first, type_edge* second);
};
SIZE(type_triangle_map, 0x14);

SIZE(type_zone_connection, 0x1c);
SIZE(TRmgZoneBounds, 0x10);
SIZE(type_map_zone, 0x414);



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

// Four fixed-count/density groups consumed by 0x544ae0 distinguish player and
// neutral towns, each with or without a starting fort.


class type_random_map_generator : public t_abstract_random_generator {
public:
    unsigned char m_fixedHumanPlayers[RMG_PLAYER_COUNT]; // +0x0ed8
    // Retail 0x5499fb clears nine integers at +0xee0; slot +1 is used
    // at 0x549a75/0x549ab8. Entry zero preserves the unmapped sentinel.
    int m_playerIndexMap[RMG_PLAYER_COUNT + 1];       // +0x0ee0
    char m_opaque0f04[0x20];                          // +0x0f04
    TTownType m_townChoices[RMG_PLAYER_COUNT];        // +0x0f24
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
    // Evidence: the header writer's logical_not<bool> and its two
    // transforms over this array fit the SoD 3.1 jumps.
    bool m_disabledHeroes[kNumHeroes];                         // +0x0f88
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
    // Retail 0x538450 inserts type_map_def pointers into this vector;
    // 0x537e84 destroys its elements with type_map_def::~type_map_def,
    // and 0x537fbc destroys the vector itself. Role-derived name.
    std::vector<type_map_def*> m_templates;            // +0x10d0
    std::vector<type_map_zone*> m_zones;                    // +0x10e0
    std::vector<type_treasure_def*> m_objectGenerators; // +0x10f0
    // SoD 3.1 /Od constructs this member with the vector<bool> bodies the
    // campaign code uses (0x4f6f00), and retail Mac resizes an MSL
    // vector<bool> here and calls its set() (0x252468, 0xe73b8). On VC6 a
    // std::vector<bool> is a plain byte vector.
    std::vector<bool> m_disabledKeyTents;              // +0x1100
    int m_objectCountByType[232];                      // +0x1110
    std::vector<type_3d_point> m_roadTargets;        // +0x14b0
    std::vector<type_object*> m_monolithsOneWay;       // +0x14c0
    std::vector<type_object*> m_monolithsTwoWay;       // +0x14d0

    // Retail 0x537b10 forwards dimensions/progress/version to the base,
    // then initializes the derived template, zone and object-generator state.
    type_random_map_generator(int width, int height, int levels,
        int humanPlayers, int humanTeams, int computerPlayers, int computerTeams,
        type_map_water waterContent, type_monster_level monsterStrength,
        type_progress_bar* progress, type_release_version version);
    // SoD 3.1 at 0x603000, 0x6033a0, 0x6033d0 and 0x603440..0x6034a0.
    //
    // Evidence: get_castle_count (both), get_border_tent_index and
    // set_hero_available fit the SoD 3.1 jumps; the other two names are
    // inferred.
    int get_castle_count() const { return m_primaryTownZoneCount; }
    inline int get_castle_count(TTownType town) const;
    inline int get_border_tent_index() const;
    inline int getNextObjectId();
    inline int get_seer_hut_index() const;
    inline bool isQuestArtifactPoolLow() const;
    inline void set_hero_available(THeroID hero);
    void loadTemplates();
protected:
    // Role-derived from generation coordinator 0x549b30 and placement 0x545250.
    //
    // Evidence: the generator's internal steps fit the SoD 3.1 jumps as
    // protected members, with the names below.
    void place_mines();
public:
    // Provisional roles from the Complete-only connection coordinator.
    // SoD 3.1 /Od 0x617a50; never called there. Name provisional.
    void countObstacleFill();
    void prepareZoneConnections();
    void markZoneBoundaryObstacles();
    void populateWaterZoneIslands(type_map_zone* zone);
    void createWaterZoneIsland(const TRmgZoneBounds& bounds, int level);
    void floodWaterZoneDistances(type_3d_point position, int zoneIndex);
    void buildZoneConnectionPaths();
protected:
    void place_extra_mines(type_map_zone* zone);
    bool place_mine(type_object* object, type_map_zone* zone,
        bool startingMine, int spacing);
public:
    bool tryPlaceMine(type_map_zone* zone, int resource,
        bool startingMine, int spacing);
protected:
    void place_first_town(type_map_zone* zone);
    bool place_first_town(type_map_zone* zone, TTownType town,
        int player, bool hasFort);
    // SoD 3.1 /Od 0x60aae0 indexes the template's zones through the const
    // subscript in both loops.
    void place_zones(const type_map_def& mapTemplate);
    void place_zone(type_map_zone* zone, int mapSize);
    void add_locations(const type_map_zone* center, type_map_zone* zone,
        std::vector<type_3d_point>& candidates);
public:
    void getInitialZoneBounds(int& minimumY, int& minimumX,
        int& maximumY, int& maximumX) const;
    void paintZoneTerrain();
    void calculateZoneBounds();
    void compute_center(type_map_zone* zone);
    void insetIslandZone(type_map_zone* zone);
    // Complete-only 0x53cf50 marks the inset island interior; provisional name.
    void fillIslandInterior(type_map_zone* zone);
protected:
    void mark_island_edge(type_2d_point from, type_2d_point to, int zoneIndex, int level, int roughness);
    void place_towns(type_map_zone* zone);
    bool place_town(type_map_zone* zone, TTownType town,
        int player, bool hasFort, int spacing);
    void fill_junction_zone(type_map_zone* zone);
public:
    void connectJunctionEntrance(type_2d_point from, type_2d_point to, type_map_zone* zone);
protected:
    void place_treasures(type_map_zone* zone);
public:
    type_object* createTreasureObject(type_map_zone* zone, int minimum, int maximum,
        int* value, bool primary, bool allowLinkedPlacement,
        bool compact, type_3d_point position);
    int fillTreasureGroup(type_map_zone* zone, type_treasure_block* group,
        bool compact, int value);
    bool assembleTreasureGroup(type_map_zone* zone, type_treasure_block* group,
        bool compact, int minimum, int maximum);
protected:
    bool place_block(type_treasure_block& group, type_map_zone* zone, int spacing);
public:
    bool canPlaceTreasureGroup(type_treasure_block* group,
        type_3d_point position, type_map_zone* zone);
    void commitTreasureGroup(type_treasure_block* group, type_3d_point position);
    void mark_rock();
    bool make_map();
    bool save(TAbstractFile* outfile);
    virtual ~type_random_map_generator();
protected:
    virtual void place_object(type_object* object, type_3d_point position);
public:

    void initializeObjectGenerators();
    THeroID pick_hero();
    bool canPlaceZone(type_map_zone* zone);
    void create_zones(type_map_def* mapTemplate, int level);
protected:
    // Complete-only 0x53d8e0 propagates each signed-short distance column
    // from one zone through the template connection graph.
    void update_zone_distances(type_map_zone* zone);
public:
    void fillZoneArea(type_map_zone* zone, type_edge* first);
    void joinExtraZones(int originalZones, type_triangle_map* diagram);
    int countPlacedZoneConnections(const type_map_zone* zone);
    void filterZonePositions(
        type_map_zone* zone, std::vector<type_3d_point>& candidates, int mapSize);
    void drawIrregularZoneBoundary(
        type_2d_point from, type_2d_point to, int zoneIndex, int level, int roughness);
protected:
    void mark_line(
        type_2d_point from, type_2d_point to, int zoneIndex, int level);
public:
    void traceZoneBoundary(type_edge* first, bool irregular);
    bool createGroundConnection(
        type_map_zone* source,
        type_zone_connection* connection,
        std::vector<type_map_square*>* borderItems,
        std::vector<type_3d_point>* borderPositions);
    void floodConnectionRegion(type_3d_point position);
protected:
    void mark_shipyard_connection(type_object* shipyard);
public:
    // Earlier provisional name: CreateBorderConnection/createBorderConnection.
    // Retail 0x541ad0 selects objectPrototypes[SHIPYARD] and places it beside
    // reachable water. No Dreamcast RMG name is available.
    bool createShipyardConnection(
        type_map_zone* source, type_zone_connection* connection);
    bool canPlaceShipyard(type_3d_point position);
    bool createSubterraneanGate(
        type_map_zone* source, type_zone_connection* connection);
    // Complete-only 0x542b00 places and marks a monolith entrance border.
    bool placeMonolithBorderGuard(type_3d_point position, type_map_zone* zone);
    void createMonolithConnection(
        type_map_zone* source,
        type_zone_connection* connection,
        int prototypeIndex);
    void connectZones();
    // Retail 0x543e20: random midpoint displacement, queued side branches,
    // then terrain and border cleanup. No Dreamcast RMG names survive.
    void carveBranchingPaths();
    void repairWaterZoneBorders();
    // Complete-only roles proved by the predecessor walk at 0x5408e0 and
    // the surrounding connection-cell updates at 0x540fc0.
    void openConnectionPath(type_3d_point position, unsigned char narrow);
    void markBorderObjectArea(type_3d_point position, int color);
    int placeBorderGuard(
        type_3d_point position, int count, type_map_zone* zone);
protected:
    type_object* make_monster(int value, type_map_zone* zone);
    bool place_object(type_object* object, type_map_zone* zone);
    void make_monster(int value, type_3d_point position);
    int get_guard_value(type_map_zone* zone, int value);
public:
    // Complete-only prototype/subtype/terrain filter at retail 0x546040.
    type_object_type_link* selectObjectPrototype(
        int terrain, int objectType, int subtype);
    void count_castles();
    void resetMovementCosts();
protected:
    // The 0x548290 road-target pass is the sole direct caller, and the body
    // builds the road traversal costs.
    void mark_road_distances(type_3d_point position);
public:
    void createRoads();
    // Retail 0x54b490, called by the quest-artifact writable override.
    // It changes the artifact prototype and attempts to place its seer hut;
    // success transfers ownership to the generated map. Retained thiscall
    // boundary with one mutable artifact argument.
    bool create_quest(t_quest_artifact* object);
    // Retained Complete-only helpers at 0x54b180 and 0x54b300. The quest
    // artifact caller supplies its origin zone and the prepared hut group.
    // Original names are unavailable; the graph and placement roles are proven.
    void calculateQuestZoneDistances(type_map_zone* origin);
    bool placeQuestGroup(type_treasure_block* group, type_map_zone* origin);
    // Retained helpers used by the key-tent override at 0x5338e0.
    // 0x54b8c0 finds objectPrototypes[9] of the same color and tries a
    // guarded treasure group; 0x54bc50 removes the old object's map marks,
    // counts and list entry without deleting the object itself.
    bool placeKeyTentGuard(type_object* object, int maxValue);
#if defined(HOMM3_RMG_HOTFIX)
    bool hasRequiredPrototypes() const;
    bool hasPlayerTowns() const;
#endif
    // SoD 3.1 emits both setters immediately after make_map
    // at 0x622d00 and 0x622d30. The town setter's name is inferred.
    //
    // Evidence: the SoD jump fits set_human.
    void set_human(int seat)
    {
        m_fixedHumanPlayers[seat] = 1;
    }
    void set_town(int seat, TTownType town)
    {
        m_townChoices[seat] = town;
    }
protected:
    void remove_object(type_object* object);
public:
    void remove_block(type_treasure_block* group);
    // Shared failure path of the key-tent and quest-artifact placements.
    void replaceObjectWithTreasure(type_object* object, int value);
    // Retail 0x548040 walks predecessor runs for the caller at 0x548408.
    // The by-value ABI is proven.
protected:
    bool make_road(type_3d_point position, TRoadType roadType);
    // Provisional spelling: retail's water-wheel caller and the river-delta
    // object selection prove the role; the Dreamcast build has no RMG TU.
    void routeRiverBedTowardExit(type_3d_point source);
    void mark_water_sources();
    void mark_river_sinks();
public:
    void markRiverCoastTarget(type_3d_point position, int direction);
    void createRiverToJoin(type_3d_point source);
    void createRivers();
protected:
    void write_header(TAbstractFile* outfile);
};

inline int type_random_map_generator::get_castle_count(TTownType town) const
{
    return m_primaryTownZoneCountsByAlignment[town];
}

inline int type_random_map_generator::get_border_tent_index() const
{
    return m_nextKeyTentColor;
}

// SoD 3.1 at 0x603400 returns the old id to a prison, guard or town.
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

SIZE(type_3d_point, 0x0c);
SIZE(TTilePoint, 0x08);
SIZE(TRmgGroundTile, 0x04);
SIZE(TRmgBorderConnection, 0x04);
SIZE(type_obstacle_weight, 0x4c);
SIZE(type_object_type_link, 0xe8);
SIZE(type_object, 0x1c);
SIZE(type_flaggable, 0x1c);
SIZE(type_map_square, 0x30);
SIZE(type_random_map, 0x18);
SIZE(TTerrainPlacementOp::TAbstractMap, 0x04);
SIZE(TRiverOp::TAbstractMap, 0x04);
SIZE(TRoadOp::TAbstractMap, 0x04);
SIZE(type_river_map, 0x08);
SIZE(TMapLineFilter, 0x0c);
SIZE(TRiverOp, 0x10);
SIZE(TRoadOp, 0x10);
SIZE(TLinePlacementOp, 0x10);
SIZE(TRiverPlacementOp, 0x20);
SIZE(TRoadPlacementOp, 0x20);
SIZE(type_random_map_generator, 0x14e0);

// Retail 0x6824e0 is indexed by the creature-traits level dword before
// type_black_box_creature_def divides by that creature's AI value.
DATA(0x006824e0) extern int g_rmgCreatureValueByLevel[];

#endif  // HOMM3_RMG_H
