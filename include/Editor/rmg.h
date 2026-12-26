// Random map generation. A template describes the zones to build.
// Each attempt lays out the zones, adds towns and connects them before
// placing treasure, obstacles, roads and rivers.
//
// rmg.txt      type_map_def                 one template
//                  |
//              type_zone_def  ------------> type_zone_def
//                  |        connection          |
//           choose a site                choose a site
//                  v                            v
//              type_map_zone                type_map_zone
//                  |                            |
//                  +------ type_random_map -----+
//                            |           |
//                       terrain cells   objects
#ifndef HOMM3_RMG_H
#define HOMM3_RMG_H

#include "va.h"

#include <string>
#include <vector>

// Evidence: SoD 3.1 emits the geometry, ten masks, object types and
// map adapters in this order. See docs/reference/header-boundaries.md.
#include "rmg_request.h"
#include "rmg_point.h"
#include "terrainplacement.h"
#include "terrain.h"
#include "objecttype.h"
#include "artifact_type.h"
#include "heroid.h"
#include "objnames.h"

// Prisons can hold any of the first 128 heroes in the original game.
// The expansions extend the pool through Sir Mullich, at index 144.
enum ERmgHeroCount {
    RMG_PRISON_HERO_COUNT = eHeroSirMullich + 1
};

enum ERmgTreasurePlacementLimits {
    RMG_TREASURE_ATTEMPTS = 3,
    RMG_TREASURE_MINIMUM_REMAINDER = 1500,
    RMG_TREASURE_MINIMUM_VALUE = 100
};

// Each zone has two groups of town settings in rmg.txt.
// Basic towns start without a fort. Castle towns start with one.
//
//                  fixed count    density
//                 basic  castle  basic  castle
// player towns      0      1       2      3
// neutral towns     4      5       6      7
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

// The template supplies n, w, a or s. The lobby's strength modifier
// moves weak, average and strong into the range 1 through 5.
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

// A search starts with every distance at 32000. Individual searches
// use either < 30000 or <= 30000 to recognize a route. Clearing a cell
// or removing the object over it resets the object distance to 32700.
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

// The four starting cuts for a branching path. North is up.
//
//   main diagonal   vertical    other diagonal   horizontal
//      # . .         . # .          . . #          . . .
//      . # .         . # .          . # .          # # #
//      . . #         . # .          # . .          . . .
enum ERmgBranchSeedPattern {
    RMG_BRANCH_SEED_MAIN_DIAGONAL = 0,
    RMG_BRANCH_SEED_VERTICAL = 1,
    RMG_BRANCH_SEED_ANTI_DIAGONAL = 2,
    RMG_BRANCH_SEED_HORIZONTAL = 3,
    RMG_BRANCH_SEED_PATTERN_COUNT = 4
};

// Evidence: The map editor's RTTI identifies the generator classes
// and their bases. Its tables at 0x540a04..0x540cbc follow the game's
// order at 0x6409c0..0x640c44, apart from the abstract map interfaces.
class TSpreadsheetResource;
class type_random_map_generator;
class type_zone_def;
class type_map_zone;
class TObjectType;
struct type_object_type_link;
class type_object;

// A rectangle of cells; the maxima are one past the last column and row.
struct TRmgZoneBounds {
    int m_minimumX;
    int m_minimumY;
    int m_maximumX;
    int m_maximumY;
};

// One square carries three superimposed pictures. Each has a kind,
// a frame within that kind, and its own horizontal and vertical flips.
// The road frame and all six flips are in the next word.
//
//  bit   31 30 29   26 25       18 17  14 13        6 5     0
//       +-----+-------+-----------+------+-----------+-------+
//       |     | road  | river     |river | terrain   | land  |
//       |     | kind  | frame     |kind  | frame     | kind  |
//       +-----+-------+-----------+------+-----------+-------+
//
// Evidence: The terrain, river and road adapters sign extend their
// packed values at 0x532288, 0x5322c0, 0x5327c0 and 0x532447.
// The original choice of signed integer or enum bitfields is open.
struct TRmgGroundTile {
    signed m_landType : 6;
    signed m_terrainFrame : 8;
    signed m_riverType : 4;
    signed m_riverFrame : 8;
    signed m_roadType : 4;
};

// A cell fenced round a border guard (markBorderObjectArea) and the
// guard's key colour. Such a cell keeps its obstacle request: the cell
// requests below ignore it.
struct TRmgBorderConnection {
    unsigned m_present : 1;
    // Read the key colour only if the connection exists.
    unsigned m_guardColor : 4;
};

// One cell of the map being generated: the objects on it, its ground
// tile, its zone and requests, and the state of the searches that pass
// over it.
class type_map_square {
public:
    std::vector<type_object*> m_objects;              // +0x00
    type_3d_point m_previousTile;                     // +0x10
    // The map reuses the cell for several searches. Road and river paths
    // follow m_previousTile towards a source. The zone flood instead stores
    // a direction and zone, so both costs can coexist.
    //
    //       high 16 bits       low 16 bits
    //     +-----------------+-----------------+
    //     | zone path cost  | movement cost   |
    //     +--------+--------+-----------------+
    //     | target | zone   | trigger distance|
    //     +--------+--------+-----------------+
    //
    // Evidence: SoD 0x600040 updates the words with masks. The zone
    // flood at 0x53f1a0 adds 2 or 3 per step. The crossing selection
    // at 0x5412e9 reads the upper cost.
    unsigned m_cost : 16;                             // +0x1c
    unsigned m_zonePathCost : 16;
    unsigned m_objectDistance : 16;                   // +0x20
    signed m_zone : 8;
    signed m_connectionZone : 8;
    TRmgGroundTile m_tile;                            // +0x24
    signed m_roadFrame : 8;                           // +0x28
    // Bit k bars a river from entering through side k. The direction
    // to the border has eight choices, including the diagonals.
    //
    //       3
    //     2 . 0
    //       1
    unsigned m_blockedDirections : 4;
    unsigned m_connectionDirection : 3;
    // Evidence: Flip pairs occupy bits 15..20 in terrain, river, road
    // order. See 0x5321e6, 0x532587 and 0x5323bd.
    unsigned m_terrainFlipX : 1;
    unsigned m_terrainFlipY : 1;
    unsigned m_riverFlipX : 1;
    unsigned m_riverFlipY : 1;
    unsigned m_roadFlipX : 1;
    unsigned m_roadFlipY : 1;
    unsigned m_coastal : 1;
    // The entrance cell can restrict the direction of approach.
    // The outline follows the outside of the object's footprint.
    unsigned m_objectEntrance : 1;
    unsigned m_placementOutline : 1;
    unsigned m_connectionVisited : 1;
    unsigned m_passable : 1;
    unsigned m_obstacleFill : 1;
    unsigned m_pathClearance : 1;
    unsigned m_paintZoneTerrain : 1;
    // A river can join another river or an object such as a lake.
    // Coast and map-edge outlets have their own mark.
    unsigned m_riverJoinTarget : 1;
    unsigned m_riverOutletTarget : 1;
    unsigned m_nearRiver : 1;
    TRmgBorderConnection m_connection;                // +0x2c

    type_map_square();
    ~type_map_square();
    void clear();
    void save(TAbstractFile* outfile);

    // Evidence: Chinese SoD 0x5ff250..0x6011a0 preserves the cell
    // accessors in header order. Names without a unique jump-table
    // match describe the operation.
    void add_object(type_object* object) { m_objects.push_back(object); }
    // Removing the last object frees this square.
    //
    // Evidence: Complete expands remove in 0x54bc50. The map editor
    // keeps it at 0x499ee8 and calls it from the random object placer.
    void remove(type_object* object);
    TAdventureObjectType get_trigger_type() const;

    // Evidence: SoD 0x5ff420 and 0x5ff450 read different halves of
    // the cost word. The border direction is at 0x6130b0.
    unsigned int get_distance_to_border() const { return m_zonePathCost; }
    unsigned int get_distance_to_center() const { return m_cost; }
    int getConnectionZone() const { return m_connectionZone; }
    unsigned int get_direction_to_border() const
    {
        return m_connectionDirection;
    }
    unsigned int get_distance_to_trigger() const { return m_objectDistance; }
    unsigned int getBlockedDirections() const
    {
        return m_blockedDirections;
    }
    type_3d_point get_previous_point() const { return m_previousTile; }
    int getGuardColor() const { return m_connection.m_guardColor; }
    bool is_connected() const { return static_cast<bool>(m_connection.m_present); }
    // Evidence: SoD 0x5ff740 returns a pointer by value. Mac 0x235640,
    // 0x24be74 and 0x24bf94 retain the nested const vector access.
    type_object* get_object(int index) const { return m_objects[index]; }
    int get_object_count() const { return m_objects.size(); }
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

    // These are requests for later passes. An obstacle request can
    // mark a square that is still passable, and a path request reserves
    // an open route before the obstacles are placed.
    //
    // Evidence: SoD 0x5ff830, 0x5ff860 and 0x60ccd0 convert the
    // respective bits to bool.
    bool get_should_be_blocked() const
    {
        return m_obstacleFill != 0;
    }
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
    int get_zone_number() const { return m_zone; }
    bool get_should_fill() const
    {
        return m_paintZoneTerrain != 0;
    }
    bool is_perimeter() const
    {
        return m_placementOutline != 0;
    }
    // The shipyard flood marks each water square it can reach.
    //
    // Evidence: SoD 0x613370 compares the bit explicitly.
    bool is_connected_to_shipyard() const
    {
        return m_connectionVisited != 0;
    }

    void set_should_fill(bool paint)
    {
        m_paintZoneTerrain = paint;
    }
    void set_zone(int zone) { m_zone = zone; }
    bool is_flipped_horizontal() const
    {
        return m_terrainFlipX != 0;
    }
    bool is_flipped_vertical() const
    {
        return m_terrainFlipY != 0;
    }

    // Water is passable here. Each caller decides whether it can use water.
    //
    // Evidence: SoD 3.1 at 0x5ffb10 reads the land type directly.
    bool is_passable() const
    {
        return m_passable && m_tile.m_landType != eTerrainRock;
    }
    // Evidence: The comparisons at 0x531170, 0x5318b0 and 0x531cf0
    // match the boolean getter at SoD 0x5ffb70.
    bool is_trigger() const
    {
        return m_objectEntrance != 0;
    }
    void blockDirection(int direction)
    {
        m_blockedDirections |= 1 << direction;
    }
    void setConnection(bool present, int guardColor)
    {
        m_connection.m_present = present;
        m_connection.m_guardColor = guardColor;
    }
    void set_connected_to_shipyard(bool visited)
    {
        m_connectionVisited = visited;
    }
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

    void set_beach_border(bool coastal)
    {
        m_coastal = coastal;
    }
    // Record a cheaper route to the zone border and its first step.
    //
    // Evidence: The map editor keeps this setter at 0x4a59e2. Mac
    // 0x242a70 and 0x241014 expand the same three stores. Both signed
    // and unsigned cost fit the Chinese jump entry.
    VA_AT(h3maped, 0x004a59e2, 0x41)
    void set_distance_to_border(unsigned int cost, unsigned int direction,
                                int connectionZone)
    {
        m_zonePathCost = cost;
        m_connectionDirection = direction;
        m_connectionZone = connectionZone;
    }
    // Evidence: SoD 0x6000d0 and the movement reset use an unsigned
    // cost and a copy of the previous position. Inline field assignments
    // lose that copy in the road search.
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

// Each row of rand_trn.txt scores the ground under an obstacle
// and its neighbours. The last two lists have one entry per rule.
struct type_obstacle_weight {
    int m_index;                                      // +0x00
    int m_terrainScores[kNumTerrainTypes];            // +0x04
    std::vector<int> m_adjacentScores;                // +0x2c
    std::vector<int> m_blockedScores;                 // +0x3c
};

// All instances of a template share one rule, outline and table of
// drawing priorities. The outline and priorities are built on demand.
//
// Evidence: SoD 0x6011f0 precedes the instance accessors. Complete
// 0x532c80 and 0x532e40 build the two caches.
struct type_object_type_link {
    TObjectType* m_prototype;                         // +0x00
    int m_preferredTerrain;                           // +0x04, rand_trn.txt rule binding
    unsigned m_refCount;                              // +0x08
    int m_prototypeIndex;
    type_obstacle_weight* m_placementRule;            // +0x10
    std::vector<type_2d_vector> m_outline;            // +0x14
    int m_overlapPriorities[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    bool m_prioritiesInitialized;                     // +0xe4

    inline type_object_type_link(TObjectType* prototype);
    // Evidence: the SoD jump fits update_perimeter.
    void update_perimeter();
    void buildOverlapPriorities();
};

// A treasure definition is a candidate for the generator to draw.
// A draw uses its weight. The resulting object spends part of the
// zone's treasure allowance and may require a second, linked placement.
//
// Evidence: The three virtual operations follow the vtable at
// 0x640b64. Mac 0x231cec places the vptr before the four fields.
class type_treasure_def {
public:
    type_treasure_def(TAdventureObjectType objectType, int subtype, int value, int weight);
#if defined(HOMM3_RMG_HOTFIX)
    // Factories are deleted through this base.
    virtual ~type_treasure_def() {}
#endif

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
    TAdventureObjectType get_type() const { return m_objectType; }
    int getSubtype() const { return m_subtype; }
    int get_weight() const { return m_weight; }

    TAdventureObjectType m_objectType;
    int m_subtype;
    int m_value;
    int m_weight;
};

SIZE(type_treasure_def, 0x14);

// Evidence: SoD 0x600410, 0x600510 and 0x601000 place the tile
// writers between the generator and object operations. Mac 0x22ed20
// and 0x22ef78 write the frame and flips before the join mark.
inline void type_map_square::set_river_adjacent(bool nearRiver)
{
    m_nearRiver = nearRiver;
}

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

// Connections keep their reservations. Elsewhere setting one mark
// clears the other. Clearing a mark leaves the other one alone.
//
//    requested change           obstacle   path
//    set_should_be_blocked(true)    1        0
//    set_should_be_passable(true)   0        1
//    set_should_be_blocked(false)   0        -
//    set_should_be_passable(false)  -        0
//
// Evidence: SoD 0x600660 and 0x600710 return early for connections.
// Mac 0x24abfc and Complete 0x5469b0 store the requested mark first.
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

// The priority table stays untouched until buildOverlapPriorities.
inline type_object_type_link::type_object_type_link(TObjectType* prototype)
{
    m_prototype = prototype;
    m_placementRule = NULL;
    m_refCount = 0;
    m_prototypeIndex = 0;
    m_preferredTerrain = eTerrainNone;
    m_prioritiesInitialized = false;
}

// A placed object refers to its template and remembers its anchor.
//
// Evidence: Mac 0x2303ec puts the vptr before the template pointer.
class type_object {
public:
    virtual ~type_object();
    virtual void destroy();
    // Finalizing a quest may replace this object's template or transfer
    // ownership of its seer hut to the map.
    virtual bool finalize();
    virtual void write(TAbstractFile* outfile, type_release_version version);

    type_object_type_link* m_properties;              // +0x04
    type_3d_point m_position;                         // +0x08
    // During a trial placement the scorer records how the proposed object
    // would overlap each existing one. These marks belong to the existing
    // object and are cleared after scoring.
    bool m_candidateCovers;
    bool m_candidateBehind;
    bool m_adjacentToCandidate;
    bool m_overlapsCandidate;
    bool m_blockedByCandidate;

    type_object(type_object_type_link* newProperties);
    // Evidence: The Chinese jump to 0x601270 supports get_link.
    // Complete place_object expands the accessor.
    type_object_type_link* get_link() const { return m_properties; }
    // Footprints extend west and north from the bottom-right anchor P.
    // Subtract a mask coordinate from P to find the corresponding tile.
    //
    //      (2,1) (1,1) (0,1)           P = (7,5)
    //      (2,0) (1,0) (0,0) = P       (7,5) - (2,1) = (5,4)
    //
    // Evidence: SoD supports the reference getter and by-value setter.
    // Mac expands the getter in monster, monolith and quest placement.
    const type_3d_point& get_location() const { return m_position; }
    void set_location(type_3d_point position) { m_position = position; }
#if defined(HOMM3_RMG_HOTFIX)
    type_3d_point getEntrance() const;
#endif

    void clearPlacementMarks();

    // Evidence: SoD 0x602340..0x6024b0 gives the ten accessors.
    // Both set_physical_overlap and set_built_on fit the last setter.
    bool is_adjacent() const { return m_adjacentToCandidate; }
    bool is_drawn_after() const { return m_candidateBehind; }
    bool is_drawn_before() const { return m_candidateCovers; }
    bool is_physically_overlapped() const { return m_blockedByCandidate; }
    bool is_visually_overlapped() const { return m_overlapsCandidate; }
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

// A directed edge starts at a zone site. Its twin runs back from
// the neighbouring site. The next and previous links stay at the
// same origin and circle through its neighbours.
//
//       B          A -> B  --next-->  A -> C
//      /           |                   |
//     A---C       twin                twin
//      \           |                   |
//       D          B -> A             C -> A
//
// Evidence: The Chinese SoD constructors at 0x725650 and 0x725740
// build the pair. The jump to 0x60c1f0 admits several names.
class type_edge {
public:
    type_2d_point m_sitePosition;
    type_map_zone* m_zone;
    type_edge* m_twin;
    type_edge* m_next;
    type_edge* m_previous;
    bool m_vertexComputed;
    type_2d_point m_vertex;

    type_edge(type_2d_point sitePosition, type_map_zone* zone,
        type_2d_point twinSitePosition, type_map_zone* twinZone);
protected:
    type_edge(type_2d_point sitePosition, type_map_zone* zone,
        type_edge* twin);
    void initialize();

public:
    void splice(type_edge* other);
    void disconnect();
    void rotate();
    bool point_on_edge(type_2d_point point) const;
    bool point_is_right(type_2d_point point) const;

    // Evidence: SoD 0x60c1d0..0x60c26f gives next, twin, vertex and zone.
    // The site getters return both coordinates by value.
    inline type_edge* get_next() const;
    inline type_edge* get_reverse_edge() const;
    type_edge* get_previous() const
    {
        return m_previous;
    }
    // Chinese SoD 3.1 has no copy of these two and its callers follow
    // the links themselves.
    //
    // Evidence: without two inline members here VC6 emits
    // TRiverOp::TAbstractMap's deleting destructor ahead of
    // place_obstacle (0x5373a0) in the Complete object. Their original
    // names are unknown.
    //
    // FLAGGED FOR CLEANUP (accepted for 100%): nothing calls these two
    // members and SoD 3.1 has no copy of them; they exist only for the
    // emission order of that destructor, and their names are invented.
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
    inline type_2d_point get_voronoi_vertex() const;
    inline type_map_zone* get_zone();
    void set_voronoi_vertex(type_2d_point position)
    {
        m_vertex = position;
        m_vertexComputed = true;
    }
    bool voronoi_vertex_is_set() const
    {
        return m_vertexComputed;
    }
};
SIZE(type_edge, 0x24);

// The map being generated: a grid of cells for each level, which owns
// its cells, or a view of one level of another map (see the
// constructors). It is also the terrain painter's map.
class type_random_map : public TTerrainPlacementOp::TAbstractMap {
public:
    bool m_ownsMapItems;                              // +0x04
    type_map_square* m_mapItems;                      // +0x08
    int m_mapWidth;                                   // +0x0c
    int m_mapHeight;                                  // +0x10
    int m_numberLevels;                               // +0x14

    // Allocate a grid of width * height squares for each level.
    type_random_map(int width, int height, int levels);

    // Borrow the squares of an existing plane. Painting the view changes
    // the original map. Destroying the view leaves the squares in place.
    //
    // Evidence: Mac 0x22d320 stores the fourth argument. All eight
    // callers pass 1. Complete 0x540124 and 0x53efa0 keep the pointer
    // before the dimensions.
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

// The editor's object placer and the full generator share the grid,
// the objects.txt templates and the rules for placing obstacles.
//
// Evidence: The base constructor at 0x536070 and destructor at
// 0x5363b0 cover the fields through the progress pointer. The two
// vtables start at 0x640c3c and 0x640c44. Mac 0x23422c puts the vptr
// before the map.
class t_abstract_random_generator {
public:
    virtual ~t_abstract_random_generator();
protected:
    virtual void place_object(type_object* object, type_3d_point position);
public:
    long m_randomSeed;                                // +0x004
    type_release_version m_mapVersion;                // +0x008
    type_random_map m_map;                            // +0x00c
    TObjectTypeTable m_objectsTxt;                    // +0x024
    std::vector<type_object_type_link*> m_objectPrototypes[ADVENTURE_OBJECT_TRAIT_COUNT];// +0x034
    std::vector<type_obstacle_weight> m_placementRules; // +0xeb4
    std::vector<type_object*> m_objects;              // +0xec4
    type_progress_bar* m_progress;                    // +0xed4
    t_abstract_random_generator(int width, int height, int levels,
        type_progress_bar* progress, int additionalSteps, type_release_version version);
    // Load the object templates before associating the placement rules.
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
    // Evidence: SoD 0x60b930 and 0x601790 support both protected
    // const overloads. Mac 0x2431d4 copies the position twice in the
    // nested point lookup.
    type_map_square* get_terrain_ptr(int x, int y, int z) const
    {
        return m_map.get_square(x, y, z);
    }
    type_map_square* get_terrain_ptr(type_3d_point position) const
    {
        return m_map.get_square(position);
    }
};
SIZE(t_abstract_random_generator, 0xed8);

// The surface comes first in memory. A two-coordinate lookup starts
// at the first square of this map or view. In a whole map that is the
// surface, while a view can begin on either level.
//
//     width = 3, height = 2       index = x + (y + z * 2) * 3
//
//             x = 0  1  2                  x = 0  1  2
//     z=0  y=0    0  1  2          z=1  y=0    6  7  8
//          y=1    3  4  5               y=1    9 10 11
//
// Evidence: SoD 0x601330, 0x601400, 0x6014c0 and 0x601540 each
// add the column to the base before the scaled row. Mac 0x233228
// copies a 2D point and 0x242708 expands the 3D calculation.
inline type_map_square* type_random_map::get_square(type_2d_point point) const
{
    return m_mapItems + point.m_x + point.m_y * m_mapWidth;
}

VA(0x005378E0, 0x27)
VA_AT(h3maped, 0x0049eb6d, 0x20)
inline type_map_square* type_random_map::get_square(type_3d_point point) const
{
    return m_mapItems + point.m_x + (point.m_y + point.m_z * m_mapHeight) * m_mapWidth;
}

// Evidence: The addition at SoD 0x6014c0 keeps this call in the
// nested clearing and outline loops. A subscript always expands.
VA(0x00546990, 0x1E) // anchor-callee reset expansions; Complete-only helper
inline type_map_square* type_random_map::get_square(int x, int y) const
{
    return m_mapItems + x + y * m_mapWidth;
}

inline type_map_square* type_random_map::get_square(int x, int y, int z) const
{
    return m_mapItems + x + (y + z * m_mapHeight) * m_mapWidth;
}

// The object factories below use the game's creature and resource types.
#include "armygrp.h"

// Treasure definitions score a possible reward before the generator
// creates its map object.
//
// Evidence: The constructors identify the vtable for each derived class.
// The editor also retains the class hierarchy descriptors.
class type_shrine_def : public type_treasure_def {
public:
    type_shrine_def(TAdventureObjectType objectType, int value);
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A witch hut.
class type_witch_hut_def : public type_treasure_def {
public:
    type_witch_hut_def();
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A spell scroll of a spell level.
class type_spell_scroll_def : public type_treasure_def {
public:
    int m_spellLevel;

    type_spell_scroll_def(int spellLevel, int value);
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A Pandora's box of creatures of one type (see the creature values).
class type_black_box_creature_def : public type_treasure_def {
public:
    TCreatureType m_creatureType;
    int m_creatureCount;

    type_black_box_creature_def(TCreatureType creatureType);
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
};

// Evidence: Mac 0x231d68..0x232c88 calls these constructors from the
// roster. Windows 0x538b10 expands them at each allocation.
class type_artifact_def : public type_treasure_def {
public:
    type_artifact_def(TAdventureObjectType objectType, int value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// Pandora's boxes of experience, of gold and of spells from a range of
// levels and schools.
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

// A keymaster's tent; it is linked to the border guard of its colour.
class type_key_tent_def : public type_treasure_def {
public:
    type_key_tent_def(int subtype, int value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

// Evidence: The editor places type_flaggable_def between
// type_treasure_def and type_map_dwelling_def. The dwelling constructor
// writes vtable addresses 0x640bac and 0x640bb8 in that order.
class type_flaggable_def : public type_treasure_def {
public:
    type_flaggable_def(TAdventureObjectType objectType, int subtype, int value, int weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A creature dwelling; its value depends on the zone's town.
class type_map_dwelling_def : public type_flaggable_def {
public:
    type_map_dwelling_def(int subtype);

    virtual int get_value(type_map_zone* zone, type_random_map_generator& generator) const;
};

// A resource pile of one resource or a random one.
class type_resource_lump_def : public type_treasure_def {
public:
    type_resource_lump_def(
        TAdventureObjectType objectType, int subtype, int value, int weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A prison with a hero of a given experience.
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

// Seer hut rewards of creatures, experience or gold. Each is placed as a
// quest artifact, and the hut carrying the reward goes elsewhere.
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

// A guard: a stack of one creature type with its count, disposition and
// object id.
//
// Evidence: make_monster allocates 44 bytes. The writer at 0x5331f0
// saves the id, count and disposition. Neither uses the last word.
class type_monster : public type_object {
public:
    int m_objectId;                                   // +0x1c
    int m_count;                                      // +0x20, serialized as two bytes
    int m_disposition;                                // +0x24, serialized as one byte
    int m_unknown28;                                  // +0x28

    type_monster(type_object_type_link* properties, int count,
        int disposition, int objectId);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_monster, 0x2c);

// A town with its owner, fort and object id.
//
// Evidence: The town allocation at 0x54543d includes owner, fort and id.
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

// An object a player can flag: a mine, a creature dwelling or a shipyard.
// It starts unowned; the writer saves an owner byte and three reserved
// bytes after the common object record.
//
// Evidence: Vtable 0x640aa4 overrides the writer at 0x533460.
class type_flaggable : public type_object {
public:
    type_flaggable(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

// A random artifact has no extra fields. Its map record ends with
// one zero byte.
class type_random_artifact : public type_object {
public:
    type_random_artifact(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_random_artifact, 0x1c);

// Evidence: The editor gives type_random_artifact as the direct
// base of type_resource_lump (vtable 0x640ac4).
class type_resource_lump : public type_random_artifact {
public:
    type_resource_lump(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_resource_lump, 0x1c);

// A Pandora's box and its reward: creatures, experience, resources or
// spells.
//
// Evidence: Pandora's Box factories 0x534380/0x534410/0x534490 allocate 0x54 bytes
// and install vtable 0x640ad4. Writer 0x5336f0 identifies each payload field;
// the spell factory 0x534520 appends SpellID values. SoD 0x5fad4e and
// 0x5fae4e use the same vector constructor and destructor as BlackBoxData.
// The 0x6026c6 call goes to push_back<SpellID> at 0x52a320 and the
// name add_spell(SpellID) fits the jump at 0x6026b0.
// The vector begins at +0x44 (its allocator byte), with _First at +0x48.
// These are provisional Complete-only role names, not Dreamcast identities.
class type_black_box : public type_object {
public:
    int m_experience;                                 // +0x1c
    int m_resources[NUM_RESOURCES];                   // +0x20, gold at +0x38
    TCreatureType m_creatureType;                     // +0x3c, -1 means no creature reward
    int m_creatureCount;                              // +0x40
    std::vector<SpellID> m_spells;                    // +0x44

    type_black_box(type_object_type_link* properties);
    inline void add_experience(long experience);
    inline void add_creatures(TCreatureType creatureType, int creatureCount);
    inline void addResource(int resource, int amount);
    inline void add_spell(SpellID spell);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_black_box, 0x54);

// A seer hut: the artifact it asks for and its one reward, experience,
// creatures or resources.
//
// Evidence: Factories 0x534b90, 0x534cc0 and 0x534db0 allocate
// 52 bytes. The writer at 0x533a90 identifies the reward fields.
class type_seer_hut : public type_object {
public:
    TArtifact m_artifact;                             // +0x1c, required quest artifact
    int m_experience;                                 // +0x20
    int m_resourceType;                               // +0x24, defaults to gold (6)
    int m_resourceCount;                              // +0x28
    TCreatureType m_creatureType;                     // +0x2c, defaults to -1
    int m_creatureCount;                              // +0x30

    type_seer_hut(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
    void set_artifact(TArtifact artifact) { m_artifact = artifact; }
    inline void add_experience(long experience);
    inline void add_creatures(TCreatureType creatureType, int creatureCount);
    inline void setResourceReward(int resource, int amount);
};
SIZE(type_seer_hut, 0x34);

// The artifact owns the pending hut until the map takes it. The
// artifact goes into one zone and the hut can go into another.
//
// Evidence: The writer is shared with the ordinary random artifact.
// 0x533a50 clears the hut pointer on success and failure.
class t_quest_artifact : public type_random_artifact {
public:
    type_random_map_generator* m_generator;           // +0x1c
    type_seer_hut* m_seerHut;                         // +0x20
    const type_treasure_def* m_definition;            // +0x24

    t_quest_artifact(type_object_type_link* properties,
        type_random_map_generator* generator, type_seer_hut* seerHut,
        const type_treasure_def* definition);
    virtual ~t_quest_artifact();
    virtual bool finalize();
    // Evidence: SoD 0x621da0, 0x621dc0 and 0x621de0 follow the seer hut's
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

// A key tent needs a matching border guard. If the generator
// cannot place the guard it substitutes another treasure for the tent.
//
// Evidence: The factory at 0x534fd0 stores the generator and value.
// The tent inherits the ordinary object writer.
class type_key_tent : public type_object {
public:
    type_random_map_generator* m_generator;           // +0x1c
    int m_value;                                      // +0x20

    type_key_tent(type_object_type_link* properties,
        type_random_map_generator* generator, int value);
    virtual bool finalize();
};
SIZE(type_key_tent, 0x24);

class type_scholar : public type_object {
public:
    type_scholar(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_scholar, 0x1c);

class type_shrine : public type_object {
public:
    type_shrine(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_shrine, 0x1c);

// A spell scroll and its spell. The map stores the spell in four bytes,
// its id in the first.
class type_spell_scroll : public type_object {
public:
    SpellID m_spell;                                  // +0x1c, role-derived name
    type_spell_scroll(type_object_type_link* properties, SpellID spell);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_spell_scroll, 0x20);

class type_witch_hut : public type_object {
public:
    type_witch_hut(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_witch_hut, 0x1c);

// Creating a prison reserves a hero. Discarding the prison releases
// that hero for use elsewhere.
//
// Evidence: Factory 0x5348d0 reserves the hero before allocation.
// Slot 1 of vtable 0x640b14 calls back into the generator.
class type_hero : public type_object {
public:
    type_random_map_generator* m_generator;           // +0x1c
    int m_objectId;                                   // +0x20
    THeroID m_heroIndex;                              // +0x24
    int m_experience;                                 // +0x28, prison definition experience

    type_hero(type_object_type_link* properties,
        type_random_map_generator* generator, THeroID heroIndex, int experience,
        int objectId);

    virtual void destroy();
    virtual void write(TAbstractFile* outfile, type_release_version version);
};
SIZE(type_hero, 0x2c);

// Evidence: SoD emits the river and road tile constructors at 0x6024d0 and
// 0x602570, after obstacle_weight and before the reward setters. The
// position of the adapter declarations is inferred from that.
#include "lineplacement.h"

// The road and river tools see one plane through these adapters.
// Each writes only its own fields in the shared ground tile.
//
// Evidence: At 0x548120 the road adapter holds a map view at +4.
// Its seven virtual methods index the same 48-byte map squares.
class type_road_map : public TRoadOp::TAbstractMap {
public:
    type_random_map* m_map;

    type_road_map(type_random_map* map);
    virtual void setTileRoadInfo(const TTilePoint& point, const TTileInfo& tile);
    virtual void setTileRoadType(const TTilePoint& point, TRoadType value);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRoadInfo(const TTilePoint& point) const;
    virtual TRoadType getTileRoadType(const TTilePoint& point) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& point) const;
};

class type_river_map : public TRiverOp::TAbstractMap {
public:
    type_random_map* m_map;

    type_river_map(type_random_map* newMap);

    virtual void setTileRiverInfo(
        const TTilePoint& point, const TTileInfo& tile);
    virtual void setTileRiverType(const TTilePoint& point, TRiverType value);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRiverInfo(const TTilePoint& point) const;
    virtual TRiverType getTileRiverType(const TTilePoint& point) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& point) const;
};

// The Pandora's box's rewards.
//
// Evidence: SoD 3.1 emits these four reward helpers together at 0x602610,
// 0x602640, 0x602670 and 0x6026b0. The names are inferred.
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

// The seer hut's reward and the artifact it asks for.
//
// Evidence: SoD 3.1 emits the three reward setters at 0x6026e0, 0x602710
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

// Build the group on a small map first. Keep its outline and guard
// in local coordinates while trying different sites on the full map.
// One translation moves the whole group to its chosen site.
//
//       block             offset            map (level 1)
//       x=0 1 2                             x=7 8 9
//    y=0  . T .                         y=4   . T .
//      1  T T G     +     (7,4,1)   ->    5   T T G
//      2  . . .                           6   . . .
//
//       T = treasure    G = guard at (2,1) -> (9,5,1)
//
// Evidence: 0x547360 constructs a 100-byte local containing the map.
// 0x5469ca stores the translation. 0x53556f saves the guard's x and y.
class type_treasure_block {
public:
    type_random_map m_map;                            // +0x00
    TRmgZoneBounds m_bounds;                          // +0x18
    std::vector<type_object*> m_objects;              // +0x28
    std::vector<type_2d_vector> m_outline;            // +0x38
    bool m_hasGuard;                                  // +0x48, cleared by clear()
    type_2d_vector m_guardPosition;                   // +0x4c
    type_3d_point m_position;                         // +0x54
    bool m_ready;                                     // +0x60, set by mark_perimeter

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

// A connection points to the destination's template row. Its player
// limits determine whether it participates in this map.
struct type_zone_connection {
    type_zone_def* m_destination;                     // +0x00
    int m_value;                                      // +0x04
    bool m_unguarded;                                 // +0x08
    unsigned char m_placeBorderObjects;               // +0x09
    bool m_connected;                                 // +0x0a
    // Evidence: 0x5382c9..0x53832b tests columns 81..84 against the
    // human and total player counts before inserting the connection.
    int m_minimumHumanPlayers;                        // +0x0c
    int m_maximumHumanPlayers;                        // +0x10
    int m_minimumPlayers;                             // +0x14
    int m_maximumPlayers;                             // +0x18
};

enum ERmgTemplateZoneKind {
    RMG_TEMPLATE_HUMAN = 0,
    RMG_TEMPLATE_COMPUTER = 1,
    RMG_TEMPLATE_TREASURE = 2,
    RMG_TEMPLATE_JUNCTION = 3
};

// A template zone's treasure band: the value range and its density.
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

// One zone row in rmg.txt. Town columns start at Castle. The guard
// columns include neutral creatures before the first town.
//
//     column index    0        1       ...    8         9
//     towns           Castle   Rampart ...    Conflux
//     monsters        Neutral  Castle  ...    Fortress  Conflux
//
// Evidence: The connections vector begins at +0xc4. Its two pointers
// at +0xc8 and +0xcc delimit the live records. Using the enum type
// for m_kind changes write_header at 0x549cb0.
class type_zone_def {
public:
    int m_zoneIndex;                                  // +0x00
    int m_kind;                                       // +0x04: ERmgTemplateZoneKind
    int m_size;                                       // +0x08
    int m_minimumHumanPlayers;                        // +0x0c
    int m_maximumHumanPlayers;                        // +0x10
    int m_minimumPlayers;                             // +0x14
    int m_maximumPlayers;                             // +0x18
    int m_playerIndex;                                // +0x1c
    int m_townPlacement[RMG_TOWN_PLACEMENT_PARAMETER_COUNT];
    // Template column 22: preserve zone alignment for neutral towns.
    bool m_neutralTownsMatchZone;                     // +0x40
    unsigned char m_allowedTowns[kNumTownTypes];      // +0x41
    int m_mineCounts[NUM_RESOURCES];
    int m_mineDensities[NUM_RESOURCES];
    // Prefer the native terrain of the zone's town.
    bool m_useNativeTerrain;
    unsigned char m_allowedTerrain[eTerrainWater];    // +0x85
    type_monster_level m_monsterStrength;
    // Template column 56: restrict guards to the zone's town alignment.
    bool m_guardsMatchZone;                           // +0x94
    unsigned char m_allowedMonsters[kNumTownTypes + 1]; // +0x95
    TRmgTreasureRange m_treasure[RMG_TREASURE_BAND_COUNT];     // +0xa0
    std::vector<type_zone_connection> m_connections;  // +0xc4

#if defined(HOMM3_RMG_HOTFIX)
    void getTownCategories(int* densities, int* counts) const;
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

// A named template owns its zone definitions. The generated map
// borrows them for the duration of a generation attempt.
class type_map_def {
public:
    std::string m_name;                               // +0x00
    std::vector<type_zone_def*> m_zones;              // +0x10
    char m_opaque0020[0x10];
    int m_minimumSize;                                // +0x30
    int m_maximumSize;                                // +0x34

    type_map_def();
    ~type_map_def();
    type_zone_def* find_zone(int zoneIndex);
#if defined(HOMM3_RMG_HOTFIX)
    void getPlayerSlots(unsigned char* humanSlots, unsigned char* allSlots) const;
#endif
#if defined(HOMM3_RMG_HOTFIX)
    bool hasPlayerSlots(int humanPlayers, int computerPlayers) const;
    bool isUsable(int humanPlayers, int computerPlayers) const;
#else
    // Evidence: SoD 3.1 /Od 0x5fa280 indexes the zones through the mutable
    // subscript, so the query is not a const member.
    bool hasPlayerSlots(int humanPlayers, int computerPlayers);
#endif
};
SIZE(type_map_def, 0x38);

// A zone on this map borrows a template row. The row lists the
// planned connections. The zone keeps the actual polygon, entrances
// and distances once the generator has picked a layout.
//
//        type_map_def                 type_random_map_generator
//             | m_zones                        | m_zones
//             v                                v
//        type_zone_def  <---------------- type_map_zone
//             |            m_templateZone      |
//        connections                      boundary, entrances
//
// Evidence: Connection records have stride 0x1c. The entrance vector
// at +0x404 is a member of the generated zone.
class type_map_zone {
public:
    type_zone_def* m_templateZone;                    // +0x00
    TTownType m_alignment;                            // +0x04
    // Creature rewards and dwellings use this town type when deciding
    // how useful the creatures are here.
    //
    // Evidence: The dwelling at 0x5347f0 and reward at 0x534324 compare
    // the creature's town against the second town field at +8.
    TTownType m_creatureTownType;
    // Evidence: choose_terrain selects a land terrain. Mine placement
    // uses the result as a terrain-mask index.
    TTerrainType m_terrain;                           // +0x0c
    type_3d_point m_levelPosition;                    // +0x10
    int m_scaledSize;                                 // +0x1c: layout-scaled size
    TRmgZoneBounds m_bounds;                          // +0x20
    type_3d_point m_primaryTownEntrance;              // +0x30: main town
    bool m_hasPrimaryTown;                            // +0x3c
    // The seer hut search scores zones by distance from the artifact
    // and penalizes immediate neighbors.
    int m_questPlacementScore;                        // +0x40
    // Placement and removal update the counts for this zone and the map.
    // Both limits apply when the generator picks a treasure.
    int m_objectCountByType[ADVENTURE_OBJECT_TRAIT_COUNT];// +0x44
    // Distances in zone crossings. Each row starts with a zero for the
    // zone itself and the unreachable value for all other original zones.
    //
    //       A -- B -- C          to  A B C      after propagation
    //       |                  from
    //       +---------D            A 0 1 2
    //                              B 1 0 1
    //                              C 2 1 0
    //                              D 1 2 3
    //
    // Here D is an extra zone. It has a row but no column.
    //
    // Evidence: 0x53dc84..0x53dcb1 initializes the row. The relaxation
    // at 0x53d9ae adds one per edge.
    std::vector<short> m_zoneDistances;               // +0x3e4
    std::vector<type_2d_point> m_boundary;            // +0x3f4: clipped polygon vertices
    std::vector<type_2d_point> m_entrances;           // +0x404

    type_map_zone(type_zone_def* slot);
    ~type_map_zone();
    // How many objects of a type the zone holds; place_object adds one.
    //
    // Evidence: The /Od SoD 3.1 game keeps both out of line (0x6114a0,
    // 0x6114d0, emitted behind place_object, their first caller): place_object
    // sets the zone's count to its read count plus one. Role-derived names.
    int get_object_count(TAdventureObjectType objectType) const
    {
        return m_objectCountByType[objectType];
    }
    void set_object_count(TAdventureObjectType objectType, int count)
    {
        m_objectCountByType[objectType] = count;
    }
    void add_vertex(type_2d_point point) { m_boundary.push_back(point); }
    // Records a cell where a connection enters the zone.
    //
    // Evidence: Mac copies each entrance into a temporary of its own before
    // the out-of-line push_back (createMonolithConnection 0x245dd4,
    // 0x245ff0, 0x246198, 0x246280): an expanded by-value parameter. The
    // ground, shipyard and gate connections call it too. The SoD jump fits
    // this spelling.
    void add_connection(type_2d_point point) { m_entrances.push_back(point); }
    // Evidence: SoD 0x60d180 and 0x6179d0 both call vector::operator[] at
    // 0x623ef0. It uses the const begin (0x626050), distinct from
    // the mutable begin (0x6289f0) that insert calls twice.
    type_2d_point get_vertex(int index) const { return m_boundary[index]; }
    // Evidence: The map editor keeps this accessor out of line right after
    // the island inset (h3maped 0x4a3244, this in ECX), its only caller; the
    // game expands it and drops the body. The SoD jump fits this spelling.
    VA_AT(h3maped, 0x004a3244, 0x19)
    int get_vertex_count() const
    {
        return m_boundary.size();
    }
    type_2d_point get_connection(int index) const { return m_entrances[index]; }
    // Evidence: The map editor keeps this accessor out of line right after
    // the junction pass (0x4a8bfc, this in ECX); its only callers are that
    // pass's entry test and loop bound. The game expands every use and drops
    // the body.
    int get_connection_count() const
    {
        return m_entrances.size();
    }
    // Evidence: The SoD jumps support this getter and setter for
    // the quest score. The vector below stores separate distances.
    int get_zone_distance() const
    {
        return m_questPlacementScore;
    }
    void set_zone_distance(int score)
    {
        m_questPlacementScore = score;
    }
    // Evidence: The nested size call survives at 0x54c3d0 only with
    // the outer getter in update_zone_distances.
    int getZoneDistanceCount() const
    {
        return m_zoneDistances.size();
    }
    // Evidence: Mac update_zone_distances reads both distances through 0x23f510 and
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
    // Records the main town's entrance.
    //
    // Evidence: SoD 3.1 passes the position by value at 0x618d3a. The setter at
    // 0x618e90 copies it to +0x30 and sets the flag at +0x3c. Mac
    // 0x2490c8..0x249108 also copies the three words before both stores.
    void set_town_location(type_3d_point position)
    {
        m_primaryTownEntrance = position;
        m_hasPrimaryTown = true;
    }
    // Evidence: Mac's write_header copies the primary-town coordinate through a
    // separate value at 0x24ebbc and 0x24ec20 before assigning each player
    // entrance, with no call: a header-inline value query. Mine placement
    // instead consumes the entrance XY components directly (Mac
    // 0x2492a4/0x2492b0). An assigned local result shifts the writer's stack
    // homes; keep the direct member result for these whole-value reads.
    type_3d_point get_town_location() const
    {
        return m_primaryTownEntrance;
    }
    // The zone's size, scaled to the map by place_zones. The layout uses it
    // as a radius and the boundary drawers as their roughness.
    //
    // Evidence: the /Od SoD 3.1 game's body 0x60c1b0 returns the member.
    // Role-derived name.
    int get_size() const
    {
        return m_scaledSize;
    }
    const TRmgZoneBounds& getBounds() const
    {
        return m_bounds;
    }
    // The zone's site: on the layout plane while the zones are placed, on
    // the map after place_zones, and the middle of its cells after
    // compute_center.
    //
    // Evidence: Both the level-occupancy pass and the bounds pass in
    // filterZonePositions copy the whole coordinate before selecting a
    // component. Retail Mac expands it in joinExtraZones (0x23f578,
    // 0x23f5b0) where an ordinary member would stay a call, so it is an
    // in-class inline. The /Od SoD 3.1 game's body (0x609ab0) returns the
    // member directly, Mac's single copy; an owned result copy lowers the
    // callers reshaped to their /Od forms (add_locations, fillZoneArea,
    // joinExtraZones, createSubterraneanGate, place_obstacle, make_monster
    // and mark_road_distances). The SoD jump fits this spelling.
    type_3d_point get_center() const
    {
        return m_levelPosition;
    }
    // The zone's town type, eTownNeutral for none.
    //
    // Evidence: The /Od SoD 3.1 game's body (0x609af0, emitted right behind
    // get_center) returns the member; make_monster reads the zone's
    // alignment through it. get_town, set_town_type and get_dwelling_type, all typed
    // TTownType, fit the SoD 3.1 jumps.
    TTownType get_town() const
    {
        return m_alignment;
    }
    // Evidence: place_zones calls these at 0x60acb9 and 0x60aea3 in SoD 3.1.
    void set_town_type(TTownType town) { m_alignment = town; }
    void set_size(int size) { m_scaledSize = size; }
    // Evidence: SoD 3.1 at 0x602fa0, called by both dwelling and creature
    // valuations.
    TTownType get_dwelling_type() const { return m_creatureTownType; }
    // The template zone this zone was made from.
    //
    // Evidence: The distance relaxations and joinExtraZones read the template
    // slot through this; Mac expands it at every site. Role-derived name.
    // SoD 3.1 uses 0x609d60 for the fixed center in add_locations and
    // 0x602fc0 for the zone being moved.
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
    // Whether the zone has its main town.
    //
    // Evidence: The /Od SoD 3.1 game's getter (0x618a20). Role-derived name.
    bool has_town() const { return m_hasPrimaryTown; }
    void set_terrain(TTerrainType terrain) { m_terrain = terrain; }
    TTerrainType get_terrain() const
    {
        return m_terrain;
    }
    // Evidence: SoD 3.1 emits the by-value setter at 0x60a6d0 after
    // filterZonePositions, the first user of this overload.
    void set_location(type_3d_point position)
    {
        m_levelPosition = position;
    }
    // Evidence: The /Od SoD 3.1 game's coordinate setter (0x609d80, behind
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

// Insert the zone centers into a triangulation. Each triangle
// contributes a corner to the Voronoi polygons of its three zones.
// Only the triangulation edits edge pairs.
//
// Evidence: The SoD jumps for both special members and all six
// operations support type_triangle_map.
class type_triangle_map {
public:
    type_edge* m_startingEdge;                        // +0x00
    std::vector<type_edge*> m_edges;                  // +0x04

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

// Evidence: The constructor reads pairs of integers from 0x640718
// and 0x640808.
struct TRmgObjectLimit {
    TAdventureObjectType m_objectType;
    int m_limit;
};

// The random map generator: the template, the zones and their
// connections, the treasure tables and the player seating; make_map runs
// the stages (see rmg.cpp).
class type_random_map_generator : public t_abstract_random_generator {
public:
    unsigned char m_fixedHumanPlayers[kNumPlayers];   // +0x0ed8
    // Put the fixed human players first, then fill the other slots.
    // Adding one to the template owner leaves a slot for neutral zones.
    //
    //     owner in template     -1   0   1   2  ...   7
    //     index in this table    0   1   2   3  ...   8
    //     value                 -1   <--- player numbers --->
    int m_playerIndexMap[kNumPlayers + 1];            // +0x0ee0
    char m_opaque0f04[0x20];                          // +0x0f04
    TTownType m_townChoices[kNumPlayers];             // +0x0f24
    // Object ids start at one. Each new object takes the next id.
    int m_nextObjectId;                               // +0x0f44
    int m_humanPlayerCount;                           // +0x0f48
    int m_humanTeamCount;                             // +0x0f4c
    int m_computerPlayerCount;                        // +0x0f50
    int m_computerTeamCount;                          // +0x0f54
    // Cycle through the available seer hut designs.
    int m_nextSeerHutPrototypeIndex;                  // +0x0f58
    // Retail bug: The constructor leaves the first tent color
    // uninitialized. If the left-over value is no color, the map gets
    // no border guards. After the first placement the generator uses
    // the first remaining color.
    //
    // Evidence: 0x540d6d reads +0xf5c before the scan at 0x540f68.
    // HOMM3_RMG_HOTFIX initializes it to light blue.
    int m_nextKeyTentColor;                           // +0x0f5c
    int m_primaryTownZoneCount;                       // +0x0f60
    int m_primaryTownZoneCountsByAlignment[kNumTownTypes];// +0x0f64
    // Evidence: the header writer's logical_not<bool> and its two
    // transforms over this array fit the SoD 3.1 jumps.
    bool m_disabledHeroes[kNumHeroes];                // +0x0f88
    // Each quest reserves its artifact so a second hut cannot ask for it.
    unsigned char m_usedQuestArtifacts[kNumArtifacts];// +0x1024
    // Stop offering seer huts once fewer than 20 eligible artifacts
    // remain.
    bool m_questArtifactPoolLow;                      // +0x10b4
    int m_waterContent;                               // +0x10b8
    int m_monsterStrength;                            // +0x10bc
    std::string m_templateName;                       // +0x10c0
    // Evidence: 0x537e84 deletes the templates before the vector
    // is destroyed at 0x537fbc.
    std::vector<type_map_def*> m_templates;           // +0x10d0
    std::vector<type_map_zone*> m_zones;              // +0x10e0
    std::vector<type_treasure_def*> m_objectGenerators; // +0x10f0
    // Which keymaster's tent colours are taken.
    //
    // Evidence: SoD 3.1 /Od constructs this member with the vector<bool> bodies the
    // campaign code uses (0x4f6f00), and retail Mac resizes an MSL
    // vector<bool> here and calls its set() (0x252468, 0xe73b8). On VC6 a
    // std::vector<bool> is a plain byte vector.
    std::vector<bool> m_disabledKeyTents;             // +0x1100
    int m_objectCountByType[ADVENTURE_OBJECT_TRAIT_COUNT];// +0x1110
    std::vector<type_3d_point> m_roadTargets;         // +0x14b0
    std::vector<type_object*> m_monolithsOneWay;      // +0x14c0
    std::vector<type_object*> m_monolithsTwoWay;      // +0x14d0

    type_random_map_generator(int width, int height, int levels,
        int humanPlayers, int humanTeams, int computerPlayers, int computerTeams,
        type_map_water waterContent, type_monster_level monsterStrength,
        type_progress_bar* progress, type_release_version version);
    // Evidence: SoD 3.1 at 0x603000, 0x6033a0, 0x6033d0 and
    // 0x603440..0x6034a0. get_castle_count (both), get_border_tent_index and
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
    // Evidence: The SoD jumps support protected access for these
    // steps of make_map.
    void place_mines();
public:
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
    // Evidence: SoD 3.1 /Od 0x60aae0 indexes the template's zones through the const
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
    // Marks the inside of an island's coast as land.
    //
    // Evidence: Complete 0x53cf50; the name is provisional.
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
    // Spreads a zone's distances to every template zone through the
    // connection graph.
    //
    // Evidence: Complete 0x53d8e0 keeps the distances as signed shorts.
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
    // Place a shipyard beside reachable water.
    //
    // Evidence: 0x541ad0 uses the SHIPYARD prototype.
    bool createShipyardConnection(
        type_map_zone* source, type_zone_connection* connection);
    bool canPlaceShipyard(type_3d_point position);
    bool createSubterraneanGate(
        type_map_zone* source, type_zone_connection* connection);
    bool placeMonolithBorderGuard(type_3d_point position, type_map_zone* zone);
    void createMonolithConnection(
        type_map_zone* source,
        type_zone_connection* connection,
        int prototypeIndex);
    void connectZones();
    // Carves the branching paths, the open lanes between the obstacles: a
    // ragged seed line across each level whose midpoints send out side
    // branches (see rmg.cpp).
    void carveBranchingPaths();
    void repairWaterZoneBorders();
    // Follow the path back through its predecessors to open the crossing.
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
    type_object_type_link* selectObjectPrototype(
        int terrain, int objectType, int subtype);
    void count_castles();
    void resetMovementCosts();
protected:
    // Measures the road cost of every cell from one road target.
    void mark_road_distances(type_3d_point position);
public:
    void createRoads();
    // Choose the artifact and try to place the hut. Success transfers
    // the hut to the map.
    bool create_quest(t_quest_artifact* object);
    void calculateQuestZoneDistances(type_map_zone* origin);
    bool placeQuestGroup(type_treasure_block* group, type_map_zone* origin);
    // Places a border guard of the tent's colour in front of a treasure
    // group in another zone.
    bool placeKeyTentGuard(type_object* object, int maxValue);
#if defined(HOMM3_RMG_HOTFIX)
    bool hasRequiredPrototypes() const;
    bool hasPlayerTowns() const;
#endif
    // The fixed human seats and chosen towns of the request.
    //
    // Evidence: SoD 3.1 emits both setters immediately after make_map at
    // 0x622d00 and 0x622d30. The SoD jump fits set_human; the town setter's
    // name is inferred.
    void set_human(int seat)
    {
        m_fixedHumanPlayers[seat] = 1;
    }
    void set_town(int seat, TTownType town)
    {
        m_townChoices[seat] = town;
    }
protected:
    // Removing an object clears the map and its counters. The caller still
    // owns it.
    void remove_object(type_object* object);
public:
    void remove_block(type_treasure_block* group);
    // Shared failure path of the key-tent and quest-artifact placements.
    void replaceObjectWithTreasure(type_object* object, int value);
protected:
    bool make_road(type_3d_point position, TRoadType roadType);
    // Draws a river bed from beside a water wheel to an outlet: a river
    // mouth on the coast or the map's edge, or a river drawn before.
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

// The value of one creature reward per creature level (see rmg.cpp).
//
// Evidence: Retail 0x6824e0 is indexed by the creature-traits level dword before
// type_black_box_creature_def divides by that creature's AI value.
DATA(0x006824e0) extern int g_rmgCreatureValueByLevel[kNumCreatureLevels];

#endif  // HOMM3_RMG_H
