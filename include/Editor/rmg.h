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

#include <bitset>
#include <map>
#include <string>
#include <vector>

#include "fixed_ints.h"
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

// A generated map has exactly one of three water levels. Only the request
// can ask for random water. Resolve it once after seeding the generator.
class TRmgWaterContent {
public:
    static TRmgWaterContent resolve(type_map_water request);
    bool hasWater() const { return m_level != eNone; }
    bool isIslandMap() const { return m_level == eIslands; }
    i32 zoneSpacingDivisor() const;
    const char* description() const;
    i32 index() const { return m_level; }

private:
    enum Level {
        eNone = RMG_WATER_NONE,
        eNormal = RMG_WATER_NORMAL,
        eIslands = RMG_WATER_ISLANDS
    };
    enum { kLevelCount = eIslands + 1 };
    explicit TRmgWaterContent(Level level) : m_level(level) {}
    Level m_level;
};

// A map's strength is in [1, 5]. A zone can move its own guards down to
// level zero. Connections use the map strength without a zone adjustment.
class TRmgMonsterStrength {
public:
    static TRmgMonsterStrength fromAdjustment(i32 adjustment);
    i32 guardValue(i32 value, type_monster_level zone = RMG_ZONE_MONSTERS_AVERAGE) const;
    i32 descriptionLevel() const { return m_level; }

private:
    explicit TRmgMonsterStrength(i32 level) : m_level(level) {}
    i32 m_level;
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

class TSpreadsheetResource;
class type_random_map_generator;
class type_zone_def;
class type_map_zone;
class TObjectType;
struct type_object_type_link;
class type_object;

// A rectangle of cells; the maxima are one past the last column and row.
struct TRmgZoneBounds {
    i32 m_minimumX;
    i32 m_minimumY;
    i32 m_maximumX;
    i32 m_maximumY;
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
struct TRmgGroundTile {
    i32 m_landType : 6;
    i32 m_terrainFrame : 8;
    i32 m_riverType : 4;
    i32 m_riverFrame : 8;
    i32 m_roadType : 4;
};

// A cell fenced round a border guard (markBorderObjectArea) and the
// guard's key colour. Such a cell keeps its obstacle request: the cell
// requests below ignore it.
struct TRmgBorderConnection {
    u32 m_present : 1;
    // Read the key colour only if the connection exists.
    u32 m_guardColor : 4;
};

// One cell of the map being generated: the objects on it, its ground
// tile, its zone and requests, and the state of the searches that pass
// over it.
class type_map_square {
public:
    std::vector<type_object*> m_objects;
    type_3d_point m_previousTile;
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
    u32 m_cost : 16;
    u32 m_zonePathCost : 16;
    u32 m_objectDistance : 16;
    i32 m_zone : 8;
    i32 m_connectionZone : 8;
    TRmgGroundTile m_tile;
    i32 m_roadFrame : 8;
    // Bit k bars a river from entering through side k. The direction
    // to the border has eight choices, including the diagonals.
    //
    //       3
    //     2 . 0
    //       1
    u32 m_blockedDirections : 4;
    u32 m_connectionDirection : 3;
    u32 m_terrainFlipX : 1;
    u32 m_terrainFlipY : 1;
    u32 m_riverFlipX : 1;
    u32 m_riverFlipY : 1;
    u32 m_roadFlipX : 1;
    u32 m_roadFlipY : 1;
    u32 m_coastal : 1;
    // The entrance cell can restrict the direction of approach.
    // The outline follows the outside of the object's footprint.
    u32 m_objectEntrance : 1;
    u32 m_placementOutline : 1;
    u32 m_connectionVisited : 1;
    u32 m_passable : 1;
    u32 m_obstacleFill : 1;
    u32 m_pathClearance : 1;
    u32 m_paintZoneTerrain : 1;
    // A river can join another river or an object such as a lake.
    // Coast and map-edge outlets have their own mark.
    u32 m_riverJoinTarget : 1;
    u32 m_riverOutletTarget : 1;
    u32 m_nearRiver : 1;
    TRmgBorderConnection m_connection;

    type_map_square();
    ~type_map_square();
    void clear();
    void save(TAbstractFile* outfile);

    void add_object(type_object* object) { m_objects.push_back(object); }
    // Removing the last object frees this square.
    void remove(type_object* object);
    TAdventureObjectType get_trigger_type() const;

    u32 get_distance_to_border() const { return m_zonePathCost; }
    u32 get_distance_to_center() const { return m_cost; }
    i32 getConnectionZone() const { return m_connectionZone; }
    u32 get_direction_to_border() const
    {
        return m_connectionDirection;
    }
    u32 get_distance_to_trigger() const { return m_objectDistance; }
    u32 getBlockedDirections() const
    {
        return m_blockedDirections;
    }
    type_3d_point get_previous_point() const { return m_previousTile; }
    i32 getGuardColor() const { return m_connection.m_guardColor; }
    bool is_connected() const { return static_cast<bool>(m_connection.m_present); }
    type_object* get_object(i32 index) const { return m_objects[index]; }
    i32 get_object_count() const { return m_objects.size(); }
    i32 get_river_tile() const
    {
        return m_tile.m_riverFrame;
    }
    TRiverType get_river_type() const
    {
        return static_cast<TRiverType>(m_tile.m_riverType);
    }
    i32 get_road_tile() const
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
    i32 get_tile_number() const
    {
        return m_tile.m_terrainFrame;
    }
    i32 get_zone_number() const { return m_zone; }
    bool get_should_fill() const
    {
        return m_paintZoneTerrain != 0;
    }
    bool is_perimeter() const
    {
        return m_placementOutline != 0;
    }
    // The shipyard flood marks each water square it can reach.
    bool is_connected_to_shipyard() const
    {
        return m_connectionVisited != 0;
    }

    void set_should_fill(bool paint)
    {
        m_paintZoneTerrain = paint;
    }
    void set_zone(i32 zone) { m_zone = zone; }
    bool is_flipped_horizontal() const
    {
        return m_terrainFlipX != 0;
    }
    bool is_flipped_vertical() const
    {
        return m_terrainFlipY != 0;
    }

    // Water is passable here. Each caller decides whether it can use water.
    bool is_passable() const
    {
        return m_passable && m_tile.m_landType != eTerrainRock;
    }
    bool is_trigger() const
    {
        return m_objectEntrance != 0;
    }
    void blockDirection(i32 direction)
    {
        m_blockedDirections |= 1 << direction;
    }
    void setConnection(bool present, i32 guardColor)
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
    void set_distance_to_border(u32 cost, u32 direction,
                                i32 connectionZone)
    {
        m_zonePathCost = cost;
        m_connectionDirection = direction;
        m_connectionZone = connectionZone;
    }
    void set_distance_to_center(u32 cost, type_3d_point previous)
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
    void set_distance_to_trigger(u32 distance) { m_objectDistance = distance; }
    inline void set_river_adjacent(bool nearRiver);
    inline void set_river_tile(TRiverType riverType, i32 frame,
        bool flipX, bool flipY);
    inline void set_river_type(TRiverType type);
    inline void set_road_tile(TRoadType roadType, i32 frame,
        bool flipX, bool flipY);
    inline void set_road_type(TRoadType type);
    inline void set_should_be_blocked(bool obstacleFill);
    inline void set_should_be_passable(bool pathClearance);
    inline void set_terrain(TTerrainType terrain, i32 frame,
        bool flipX, bool flipY);
    inline void set_tile(i32 frame);
    inline void set_trigger(bool entrance);
    inline void set_water_sink(bool target);
    inline void set_water_source(bool target);
};

// Each row of rand_trn.txt scores the ground under an obstacle
// and its neighbours. The last two lists have one entry per rule.
struct type_obstacle_weight {
    i32 m_index;
    i32 m_terrainScores[kNumTerrainTypes];
    std::vector<i32> m_adjacentScores;
    std::vector<i32> m_blockedScores;
};

// All instances of a template share one rule, outline and table of
// drawing priorities. The outline and priorities are built on demand.
struct type_object_type_link {
    TObjectType* m_prototype;
    i32 m_preferredTerrain;                           // rand_trn.txt rule binding
    u32 m_refCount;
    i32 m_prototypeIndex;
    type_obstacle_weight* m_placementRule;
    std::vector<type_2d_vector> m_outline;
    i32 m_overlapPriorities[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    bool m_prioritiesInitialized;

    inline type_object_type_link(TObjectType* prototype);
    void update_perimeter();
    void buildOverlapPriorities();
};

// One kind of treasure. A scroll is told apart by the level of its spell, a prison by the
// experience of its hero and a box by what is in it, which the subtype does not show.
struct TRmgKind {
    i32 m_type;
    i32 m_variant;

    TRmgKind(i32 type, i32 variant) : m_type(type), m_variant(variant) {}
    bool operator<(const TRmgKind& other) const
    {
        return m_type < other.m_type || (m_type == other.m_type && m_variant < other.m_variant);
    }
};

// The variants of BLACK_BOX: one of these and the creature, the experience, the gold or the
// levels and schools of the spells.
enum ERmgBoxVariant {
    RMG_BOX_CREATURES = 0x100000,
    RMG_BOX_EXPERIENCE = 0x200000,
    RMG_BOX_GOLD = 0x300000,
    RMG_BOX_SPELLS = 0x400000,
    RMG_BOX_DETAIL = 0x0fffff
};

// A treasure definition is a candidate for the generator to draw.
// A draw uses its weight. The resulting object spends part of the
// zone's treasure allowance and may require a second, linked placement.
class type_treasure_def {
public:
    type_treasure_def(TAdventureObjectType objectType, i32 subtype, i32 value, i32 weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
    virtual TRmgKind get_kind() const { return TRmgKind(m_objectType, m_subtype); }
    virtual ~type_treasure_def() {}

    TAdventureObjectType get_type() const { return m_objectType; }
    i32 getSubtype() const { return m_subtype; }
    i32 get_weight() const { return m_weight; }

    TAdventureObjectType m_objectType;
    i32 m_subtype;
    i32 m_value;
    i32 m_weight;
};

inline void type_map_square::set_river_adjacent(bool nearRiver)
{
    m_nearRiver = nearRiver;
}

inline void type_map_square::set_river_tile(TRiverType riverType, i32 frame,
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
inline void type_map_square::set_road_tile(TRoadType roadType, i32 frame,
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
inline void type_map_square::set_should_be_blocked(bool obstacleFill)
{
    if (m_connection.m_present)
        return;
    m_obstacleFill = obstacleFill;
    if (obstacleFill)
        m_pathClearance = 0;
}

inline void type_map_square::set_should_be_passable(bool pathClearance)
{
    if (m_connection.m_present)
        return;
    m_pathClearance = pathClearance;
    if (pathClearance)
        m_obstacleFill = 0;
}

inline void type_map_square::set_terrain(TTerrainType terrain, i32 frame,
    bool flipX, bool flipY)
{
    m_tile.m_landType = terrain;
    m_tile.m_terrainFrame = frame;
    m_terrainFlipX = flipX;
    m_terrainFlipY = flipY;
}

inline void type_map_square::set_tile(i32 frame)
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
class type_object {
public:
    virtual ~type_object();
    virtual void destroy();
    // Finalizing a quest may replace this object's template or transfer
    // ownership of its seer hut to the map.
    virtual bool finalize();
    virtual void write(TAbstractFile* outfile, type_release_version version);
    // Turns the object into its twin on the underground of a mirrored map.
    virtual void mirror();
    virtual TRmgKind get_kind() const;

    type_object_type_link* m_properties;
    type_3d_point m_position;
    // During a trial placement the scorer records how the proposed object
    // would overlap each existing one. These marks belong to the existing
    // object and are cleared after scoring.
    bool m_candidateCovers;
    bool m_candidateBehind;
    bool m_adjacentToCandidate;
    bool m_overlapsCandidate;
    bool m_blockedByCandidate;

    type_object(type_object_type_link* newProperties);
    type_object_type_link* get_link() const { return m_properties; }
    // Footprints extend west and north from the bottom-right anchor P.
    // Subtract a mask coordinate from P to find the corresponding tile.
    //
    //      (2,1) (1,1) (0,1)           P = (7,5)
    //      (2,0) (1,0) (0,0) = P       (7,5) - (2,1) = (5,4)
    const type_3d_point& get_location() const { return m_position; }
    void set_location(type_3d_point position) { m_position = position; }

    void clearPlacementMarks();

    bool is_adjacent() const { return m_adjacentToCandidate; }
    bool is_drawn_after() const { return m_candidateBehind; }
    bool is_drawn_before() const { return m_candidateCovers; }
    bool is_physically_overlapped() const { return m_blockedByCandidate; }
    bool is_visually_overlapped() const { return m_overlapsCandidate; }
    i32 getOverlapPriority(i32 x, i32 y) const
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

// The map being generated: a grid of cells for each level, which owns
// its cells, or a view of one level of another map (see the
// constructors). It is also the terrain painter's map.
class type_random_map : public TTerrainPlacementOp::TAbstractMap {
public:
    bool m_ownsMapItems;
    type_map_square* m_mapItems;
    i32 m_mapWidth;
    i32 m_mapHeight;
    i32 m_numberLevels;

    // Allocate a grid of width * height squares for each level.
    type_random_map(i32 width, i32 height, i32 levels);

    // Borrow the squares of an existing plane. Painting the view changes
    // the original map. Destroying the view leaves the squares in place.
    type_random_map(type_map_square* items, i32 width, i32 height, i32 levels = 1);

    virtual ~type_random_map();

    virtual void setTileInfo(
        const TTilePoint& point, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& point, u32 value);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& point) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& point) const;
    virtual u32 getTileNum(const TTilePoint& point) const;

    void clear();
    void place_object(type_object* object, type_3d_point position);
    void mark_beach();
    void floodConnectionCosts(type_3d_point position, bool waterZone);

    i32 get_height() const { return m_mapHeight; }
    i32 get_width() const { return m_mapWidth; }
    i32 get_levels() const { return m_numberLevels; }

    inline type_map_square* get_square(type_2d_point point) const;
    inline type_map_square* get_square(type_3d_point point) const;
    inline type_map_square* get_square(i32 x, i32 y) const;
    inline type_map_square* get_square(i32 x, i32 y, i32 z) const;

    void clear_point(i32 x, i32 y, i32 level);
    void mark_obstacle(type_3d_point position);
    type_2d_point traceBranchEnd(type_2d_point from, type_2d_point toward, i32 level);

    bool hasConnectedOutline(
        const std::vector<type_2d_vector>& outline, type_3d_point position,
        u8 allowEntrances, type_map_zone* zone, u8 requirePathClearance);
    bool isPlacementBlocked(
        type_object_type_link* properties, type_3d_point position,
        i32 zoneIndex, u8 rejectObstacleFill);
    bool canPlaceObject(
        type_object_type_link* properties,
        type_3d_point position,
        type_map_zone* zone);
};

// The editor's object placer and the full generator share the grid,
// the objects.txt templates and the rules for placing obstacles.
class t_abstract_random_generator {
public:
    virtual ~t_abstract_random_generator();
protected:
    virtual void place_object(type_object* object, type_3d_point position);
public:
    i32 m_randomSeed;
    type_release_version m_mapVersion;
    type_random_map m_map;
    TObjectTypeTable m_objectsTxt;
    std::vector<type_object_type_link*> m_objectPrototypes[ADVENTURE_OBJECT_TRAIT_COUNT];
    std::vector<type_obstacle_weight> m_placementRules;
    std::vector<type_object*> m_objects;
    type_progress_bar* m_progress;
    t_abstract_random_generator(i32 width, i32 height, i32 levels,
        type_progress_bar* progress, i32 additionalSteps, type_release_version version,
        bool timeSeed = false, i32 seed = RMG_NO_SEED);
    // Load the object templates before associating the placement rules.
    void loadObjectPrototypes();
protected:
    void read_weights();
    bool obstacle_fits(TObjectType* prototype, type_3d_point position);
    i32 obstacle_weight(
        type_object_type_link* properties, type_3d_point position);
    void place_obstacles();
    void place_obstacle(type_3d_point position, i32 progressSteps);
    type_map_square* get_terrain_ptr(i32 x, i32 y, i32 z) const
    {
        return m_map.get_square(x, y, z);
    }
    type_map_square* get_terrain_ptr(type_3d_point position) const
    {
        return m_map.get_square(position);
    }
};

// The surface comes first in memory. A two-coordinate lookup starts
// at the first square of this map or view. In a whole map that is the
// surface, while a view can begin on either level.
//
//     width = 3, height = 2       index = x + (y + z * 2) * 3
//
//             x = 0  1  2                  x = 0  1  2
//     z=0  y=0    0  1  2          z=1  y=0    6  7  8
//          y=1    3  4  5               y=1    9 10 11
inline type_map_square* type_random_map::get_square(type_2d_point point) const
{
    return m_mapItems + point.m_x + point.m_y * m_mapWidth;
}

inline type_map_square* type_random_map::get_square(type_3d_point point) const
{
    return m_mapItems + point.m_x + (point.m_y + point.m_z * m_mapHeight) * m_mapWidth;
}

inline type_map_square* type_random_map::get_square(i32 x, i32 y) const
{
    return m_mapItems + x + y * m_mapWidth;
}

inline type_map_square* type_random_map::get_square(i32 x, i32 y, i32 z) const
{
    return m_mapItems + x + (y + z * m_mapHeight) * m_mapWidth;
}

// The object factories below use the game's creature and resource types.
#include "armygrp.h"

// Treasure definitions score a possible reward before the generator
// creates its map object.
class type_shrine_def : public type_treasure_def {
public:
    type_shrine_def(TAdventureObjectType objectType, i32 value);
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
    i32 m_spellLevel;

    type_spell_scroll_def(i32 spellLevel, i32 value);
    virtual TRmgKind get_kind() const { return TRmgKind(m_objectType, m_spellLevel); }
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A Pandora's box of creatures of one type (see the creature values).
class type_black_box_creature_def : public type_treasure_def {
public:
    TCreatureType m_creatureType;
    i32 m_creatureCount;

    type_black_box_creature_def(TCreatureType creatureType, i32 level);
    virtual TRmgKind get_kind() const { return TRmgKind(m_objectType, RMG_BOX_CREATURES + m_creatureType); }
    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;
};

class type_artifact_def : public type_treasure_def {
public:
    type_artifact_def(TAdventureObjectType objectType, i32 value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// Pandora's boxes of experience, of gold and of spells from a range of
// levels and schools.
class type_black_box_experience_def : public type_treasure_def {
public:
    i32 m_experience;

    type_black_box_experience_def(i32 experience);
    virtual TRmgKind get_kind() const { return TRmgKind(m_objectType, RMG_BOX_EXPERIENCE + m_experience); }

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_black_box_gold_def : public type_treasure_def {
public:
    i32 m_gold;

    type_black_box_gold_def(i32 gold);
    virtual TRmgKind get_kind() const { return TRmgKind(m_objectType, RMG_BOX_GOLD + m_gold); }

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

class type_black_box_spells_def : public type_treasure_def {
public:
    i32 m_minimumLevel;
    i32 m_maximumLevel;
    TSpellSchool m_schoolMask;

    type_black_box_spells_def(
        i32 value, i32 minimumLevel, i32 maximumLevel, TSpellSchool schoolMask);
    virtual TRmgKind get_kind() const
    {
        return TRmgKind(m_objectType,
            RMG_BOX_SPELLS + m_minimumLevel * 256 + m_maximumLevel * 16 + m_schoolMask);
    }

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A keymaster's tent; it is linked to the border guard of its colour.
class type_key_tent_def : public type_treasure_def {
public:
    type_key_tent_def(i32 subtype, i32 value);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

class type_flaggable_def : public type_treasure_def {
public:
    type_flaggable_def(TAdventureObjectType objectType, i32 subtype, i32 value, i32 weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A creature dwelling; its value depends on the zone's town.
class type_map_dwelling_def : public type_flaggable_def {
public:
    type_map_dwelling_def(i32 subtype, TAdventureObjectType objectType = CREATURE_GENERATOR_1);
    void preparePrices(const type_random_map_generator& generator);
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;

private:
    // The neutral alignment (-1) comes first, then the nine town types.
    i32 m_prices[kNumTownTypes + 1];
};

// A resource pile of one resource or a random one.
class type_resource_lump_def : public type_treasure_def {
public:
    type_resource_lump_def(
        TAdventureObjectType objectType, i32 subtype, i32 value, i32 weight);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
};

// A prison with a hero of a given experience.
class type_prison_def : public type_treasure_def {
public:
    i32 m_experience;

    type_prison_def(i32 experience, i32 value);
    virtual TRmgKind get_kind() const { return TRmgKind(m_objectType, m_experience); }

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
    type_quest_creature_def(TCreatureType creatureType, i32 level, i32 questIndex);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

class type_quest_experience_def : public type_treasure_def {
public:
    i32 m_experience;

    type_quest_experience_def(i32 experience, i32 questIndex);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

class type_quest_gold_def : public type_treasure_def {
public:
    i32 m_gold;

    type_quest_gold_def(i32 gold, i32 questIndex);

    virtual type_object* create_object(type_object_type_link* properties,
        type_random_map_generator& generator, type_map_zone* zone) const;
    virtual i32 get_value(type_map_zone* zone, type_random_map_generator& generator) const;
    virtual bool is_linked() const;
};

// A guard: a stack of one creature type with its count, disposition and
// object id.
class type_monster : public type_object {
public:
    i32 m_objectId;
    i32 m_count;                                      // serialized as two bytes
    i32 m_disposition;                                // serialized as one byte
    i32 m_unknown28;

    type_monster(type_object_type_link* properties, i32 count,
        i32 disposition, i32 objectId);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

// A town with its owner, fort and object id.
class type_town : public type_object {
public:
    i32 m_objectId;
    i32 m_player;
    bool m_hasFort;
    type_town(type_object_type_link* properties, i32 player,
        bool hasFort, i32 objectId);
    virtual void write(TAbstractFile* outfile, type_release_version version);
    virtual void mirror();
};

// An object a player can flag: a mine, a creature dwelling or a shipyard.
// It starts unowned; the writer saves an owner byte and three reserved
// bytes after the common object record.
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

class type_resource_lump : public type_random_artifact {
public:
    type_resource_lump(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

// A Pandora's box and its reward: creatures, experience, resources or
// spells.
class type_black_box : public type_object {
public:
    i32 m_experience;
    i32 m_resources[NUM_RESOURCES];
    TCreatureType m_creatureType;                     // -1 means no creature reward
    i32 m_creatureCount;
    std::vector<SpellID> m_spells;
    i32 m_variant;

    type_black_box(type_object_type_link* properties, const type_treasure_def& definition);
    virtual TRmgKind get_kind() const { return TRmgKind(BLACK_BOX, m_variant); }
    inline void add_experience(i32 experience);
    inline void add_creatures(TCreatureType creatureType, i32 creatureCount);
    inline void addResource(i32 resource, i32 amount);
    inline void add_spell(SpellID spell);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

// A seer hut: the artifact it asks for and its one reward, experience,
// creatures or resources.
class type_seer_hut : public type_object {
public:
    TArtifact m_artifact;                             // required quest artifact
    i32 m_experience;
    i32 m_resourceType;                               // defaults to gold (6)
    i32 m_resourceCount;
    TCreatureType m_creatureType;                     // defaults to -1
    i32 m_creatureCount;

    type_seer_hut(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
    void set_artifact(TArtifact artifact) { m_artifact = artifact; }
    inline void add_experience(i32 experience);
    inline void add_creatures(TCreatureType creatureType, i32 creatureCount);
    inline void setResourceReward(i32 resource, i32 amount);
};

// The artifact owns the pending hut until the map takes it. The
// artifact goes into one zone and the hut can go into another.
class t_quest_artifact : public type_random_artifact {
public:
    type_random_map_generator* m_generator;
    type_seer_hut* m_seerHut;
    const type_treasure_def* m_definition;

    t_quest_artifact(type_object_type_link* properties,
        type_random_map_generator* generator, type_seer_hut* seerHut,
        const type_treasure_def* definition);
    virtual ~t_quest_artifact();
    virtual bool finalize();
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

// A key tent needs a matching border guard. If the generator
// cannot place the guard it substitutes another treasure for the tent.
class type_key_tent : public type_object {
public:
    type_random_map_generator* m_generator;
    i32 m_value;

    type_key_tent(type_object_type_link* properties,
        type_random_map_generator* generator, i32 value);
    virtual bool finalize();
};

class type_scholar : public type_object {
public:
    type_scholar(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

class type_shrine : public type_object {
public:
    type_shrine(type_object_type_link* properties);
    virtual void write(TAbstractFile* outfile, type_release_version version);
};

// A spell scroll and its spell. The map stores the spell in four bytes,
// its id in the first.
class type_spell_scroll : public type_object {
public:
    SpellID m_spell;
    i32 m_spellLevel;
    type_spell_scroll(type_object_type_link* properties, SpellID spell, i32 level);
    virtual void write(TAbstractFile* outfile, type_release_version version);
    virtual TRmgKind get_kind() const;
};

class type_witch_hut : public type_object {
public:
    type_witch_hut(type_object_type_link* properties, u32 allowedSkills);
    virtual void write(TAbstractFile* outfile, type_release_version version);

    // The secondary skills the hut may teach, one bit each.
    u32 m_allowedSkills;
};

// Creating a prison reserves a hero. Discarding the prison releases
// that hero for use elsewhere.
class type_hero : public type_object {
public:
    type_random_map_generator* m_generator;
    i32 m_objectId;
    THeroID m_heroIndex;
    i32 m_experience;                                 // prison definition experience

    type_hero(type_object_type_link* properties,
        type_random_map_generator* generator, THeroID heroIndex, i32 experience,
        i32 objectId);

    virtual void destroy();
    virtual void write(TAbstractFile* outfile, type_release_version version);
    virtual void mirror();
};

// A way across a mirrored map: one kind of portal or gate above, another
// one below.
class type_mirror_portal : public type_object {
public:
    type_object_type_link* m_twinProperties;

    type_mirror_portal(type_object_type_link* properties,
        type_object_type_link* twinProperties);
    virtual ~type_mirror_portal();
    virtual void mirror();
};

#include "lineplacement.h"

// The road and river tools see one plane through these adapters.
// Each writes only its own fields in the shared ground tile.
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
inline void type_black_box::add_experience(i32 experience)
{
    m_experience = experience;
}

inline void type_black_box::add_creatures(TCreatureType creatureType, i32 creatureCount)
{
    m_creatureType = creatureType;
    m_creatureCount = creatureCount;
}

inline void type_black_box::addResource(i32 resource, i32 amount)
{
    m_resources[resource] += amount;
}

inline void type_black_box::add_spell(SpellID spell)
{
    m_spells.push_back(spell);
}

// The seer hut's reward and the artifact it asks for.
inline void type_seer_hut::add_experience(i32 experience)
{
    m_experience = experience;
}

inline void type_seer_hut::add_creatures(TCreatureType creatureType, i32 creatureCount)
{
    m_creatureType = creatureType;
    m_creatureCount = creatureCount;
}

inline void type_seer_hut::setResourceReward(i32 resource, i32 amount)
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
class type_treasure_block {
public:
    type_random_map m_map;
    TRmgZoneBounds m_bounds;
    std::vector<type_object*> m_objects;
    std::vector<type_2d_vector> m_outline;
    bool m_hasGuard;                                  // cleared by clear()
    type_2d_vector m_guardPosition;
    type_3d_point m_position;
    bool m_ready;                                     // set by mark_perimeter

    type_treasure_block();
    void clear();
    void destroy();
    void mark_perimeter();
    bool place_monster(type_object* guard);
    bool object_fits(type_object_type_link* properties, type_3d_point position);
    bool place_treasure(type_object* object);
    bool objectsAllowEntrances() const;
    void place_object(type_object* object, type_2d_point point);
    void update_extents();
    void update_perimeter();
};

// In place of a way across: an ordinary connection.
enum ERmgMirrorPortalSentinel {
    RMG_NO_MIRROR_PORTAL = -1
};

// A connection points to the destination's template row. Its player
// limits determine whether it participates in this map.
struct type_zone_connection {
    // Null for a way across a mirrored map, which leads from the zone to
    // the same or another zone below; m_mirrorPortal says which portals.
    type_zone_def* m_destination;
    i32 m_value;
    bool m_unguarded;
    u8 m_placeBorderObjects;
    bool m_connected;
    i32 m_minimumHumanPlayers;
    i32 m_maximumHumanPlayers;
    i32 m_minimumPlayers;
    i32 m_maximumPlayers;
    i32 m_mirrorPortal;
};

// What a mirrored template names in the border guard column of a way
// across: the type and number of the portal above and of the one below. A
// name in place of a number (written r and a number) stands for any number
// no other portal has; the same name gets the same one everywhere.
struct TRmgMirrorPortalKind {
    i32 m_objectType;
    i32 m_colour;
    bool m_named;
};
struct TRmgMirrorPortal {
    // A road leads there.
    bool m_hasRoad;
    // The surface's, then the underground's.
    TRmgMirrorPortalKind m_sides[MAP_LEVELS_WITH_UNDERGROUND];
};

enum ERmgTemplateZoneKind {
    RMG_TEMPLATE_HUMAN = 0,
    RMG_TEMPLATE_COMPUTER = 1,
    RMG_TEMPLATE_TREASURE = 2,
    RMG_TEMPLATE_JUNCTION = 3
};

// A template zone's treasure band: the value range and its density.
struct TRmgTreasureRange {
    i32 m_minimum;
    i32 m_maximum;
    i32 m_density;
};

// One zone row in rmg.txt. Town columns start at Castle. The guard
// columns include neutral creatures before the first town.
//
//     column index    0        1       ...    8         9
//     towns           Castle   Rampart ...    Conflux
//     monsters        Neutral  Castle  ...    Fortress  Conflux
class type_zone_def {
public:
    i32 m_zoneIndex;
    i32 m_kind;                                       // ERmgTemplateZoneKind
    i32 m_size;
    i32 m_minimumHumanPlayers;
    i32 m_maximumHumanPlayers;
    i32 m_minimumPlayers;
    i32 m_maximumPlayers;
    i32 m_playerIndex;
    i32 m_townPlacement[RMG_TOWN_PLACEMENT_PARAMETER_COUNT];
    // Template column 22: preserve zone alignment for neutral towns.
    bool m_neutralTownsMatchZone;
    u8 m_allowedTowns[kNumTownTypes];
    i32 m_mineCounts[NUM_RESOURCES];
    i32 m_mineDensities[NUM_RESOURCES];
    // Prefer the terrain of the zone's town.
    bool m_useNativeTerrain;
    u8 m_allowedTerrain[eTerrainWater];
    type_monster_level m_monsterStrength;
    // Template column 56: restrict guards to the zone's town alignment.
    bool m_guardsMatchZone;
    u8 m_allowedMonsters[kNumTownTypes + 1];
    TRmgTreasureRange m_treasure[RMG_TREASURE_BAND_COUNT];
    std::vector<type_zone_connection> m_connections;

    type_zone_def();
    ~type_zone_def();
    TTownType choose_town();
    const type_zone_connection* find_connection(i32 destinationZone) const;
    type_zone_connection* find_connection(i32 destinationZone);
};

// A named template owns its zone definitions. The generated map
// borrows them for the duration of a generation attempt.
class type_map_def {
public:
    std::string m_name;
    std::vector<type_zone_def*> m_zones;
    char m_opaque0020[0x10];
    i32 m_minimumSize;
    i32 m_maximumSize;

    type_map_def();
    ~type_map_def();
    type_zone_def* find_zone(i32 zoneIndex);
    bool hasPlayerSlots(i32 humanPlayers, i32 computerPlayers);
};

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
class type_map_zone {
public:
    type_zone_def* m_templateZone;
    TTownType m_alignment;
    // Creature rewards and dwellings use this town type when deciding
    // how useful the creatures are here.
    TTownType m_creatureTownType;
    TTerrainType m_terrain;
    type_3d_point m_levelPosition;
    i32 m_scaledSize;                                 // layout-scaled size
    TRmgZoneBounds m_bounds;
    type_3d_point m_primaryTownEntrance;              // main town
    bool m_hasPrimaryTown;
    // The seer hut search scores zones by distance from the artifact
    // and penalizes immediate neighbors.
    i32 m_questPlacementScore;
    // Placement and removal update the counts for this zone and the map.
    // Both limits apply when the generator picks a treasure.
    i32 m_objectCountByType[ADVENTURE_OBJECT_TRAIT_COUNT];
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
    std::vector<i16> m_zoneDistances;
    std::vector<type_2d_point> m_boundary;            // clipped polygon vertices
    std::vector<type_2d_point> m_entrances;

    type_map_zone(type_zone_def* slot);
    ~type_map_zone();
    // How many objects of a type the zone holds; place_object adds one.
    i32 get_object_count(TAdventureObjectType objectType) const
    {
        return m_objectCountByType[objectType];
    }
    void set_object_count(TAdventureObjectType objectType, i32 count)
    {
        m_objectCountByType[objectType] = count;
    }
    void add_vertex(type_2d_point point) { m_boundary.push_back(point); }
    // Records a cell where a connection enters the zone.
    void add_connection(type_2d_point point) { m_entrances.push_back(point); }
    type_2d_point get_vertex(i32 index) const { return m_boundary[index]; }
    i32 get_vertex_count() const
    {
        return m_boundary.size();
    }
    type_2d_point get_connection(i32 index) const { return m_entrances[index]; }
    i32 get_connection_count() const
    {
        return m_entrances.size();
    }
    i32 get_zone_distance() const
    {
        return m_questPlacementScore;
    }
    void set_zone_distance(i32 score)
    {
        m_questPlacementScore = score;
    }
    i32 getZoneDistanceCount() const
    {
        return m_zoneDistances.size();
    }
    i32 get_zone_distance(i32 column) const
    {
        return m_zoneDistances[column];
    }
    void set_zone_distance(i32 column, i32 distance)
    {
        m_zoneDistances[column] = distance;
    }
    // Records the main town's entrance.
    void set_town_location(type_3d_point position)
    {
        m_primaryTownEntrance = position;
        m_hasPrimaryTown = true;
    }
    type_3d_point get_town_location() const
    {
        return m_primaryTownEntrance;
    }
    // The zone's size, scaled to the map by place_zones. The layout uses it
    // as a radius and the boundary drawers as their roughness.
    i32 get_size() const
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
    type_3d_point get_center() const
    {
        return m_levelPosition;
    }
    // The zone's town type, eTownNeutral for none.
    TTownType get_town() const
    {
        return m_alignment;
    }
    void set_town_type(TTownType town) { m_alignment = town; }
    void set_size(i32 size) { m_scaledSize = size; }
    TTownType get_dwelling_type() const { return m_creatureTownType; }
    // The template zone this zone was made from.
    const type_zone_def* get_definition() const
    {
        return m_templateZone;
    }
    type_zone_def* get_definition()
    {
        return m_templateZone;
    }
    void choose_dwelling_type(bool expanded, bool hdPlusRules);
    void choose_terrain();
    // Whether the zone has its main town.
    bool has_town() const { return m_hasPrimaryTown; }
    void set_terrain(TTerrainType terrain) { m_terrain = terrain; }
    TTerrainType get_terrain() const
    {
        return m_terrain;
    }
    void set_location(type_3d_point position)
    {
        m_levelPosition = position;
    }
    void set_location(i32 x, i32 y, i32 level)
    {
        m_levelPosition.m_x = x;
        m_levelPosition.m_y = y;
        m_levelPosition.m_z = level;
    }
    void init_zone_distances(i32 originalZones);
    void update_extent(type_3d_point position);
    bool is_adjacent(const type_map_zone& other) const;
};

// These are the four edge queries used by the zone boundary walk. The
// subdivision also uses this header.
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
class type_triangle_map {
public:
    type_edge* m_startingEdge;
    std::vector<type_edge*> m_edges;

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

struct TRmgObjectLimit {
    TAdventureObjectType m_objectType;
    i32 m_limit;

    // Before applying mod rules and the player's generation settings.
    static void defaults(i32 type, i32& map, i32& zone);
};

// What the settings of the mods say about one kind of treasure. OfGame: as without the mods.
struct TRmgKindRule {
    enum { OfGame = -1 };

    bool m_enabled;
    // At most so many on the map and in one zone.
    i32 m_mapLimit;
    i32 m_zoneLimit;
    i32 m_value;
    i32 m_weight;
};

// What mods add to the generator. The map editor has none.
struct TRmgExtension {
    enum { AnyVariant = -1 };

    // The complete roster for maps in either expansion format.
    std::bitset<kNumHeroes> m_heroPool;
    std::bitset<ADVENTURE_OBJECT_TRAIT_COUNT> m_blocked;
    i32 m_tiers[kNumCreatureTypes];
    // Eligibility is fixed before a map starts. Keep the order of the
    // spell table within each scroll level for the generator's draw.
    struct SpellPool {
        enum { MaxScrollLevel = 6 };
        i32 levels[kNumSpells];
        std::bitset<kNumSpells> boxes;
        std::vector<SpellID> scrolls[MaxScrollLevel + 1];
    };
    SpellPool m_spells[2]; // dry, with water
    // In place of objects.txt.
    std::vector<TObjectType> m_prototypes;
    // Kinds with a value and a weight. They come behind the treasures of the game, in this
    // order. One of a kind that the game has as well is a second chance to draw it.
    std::vector<TRmgKind> m_treasures;
    // Extra dwelling rows use the game's live table. The original rows
    // are always available, including in the standalone map editor.
    typedef std::map<TRmgKind, const TCreatureType*> Dwellings;
    Dwellings m_extraDwellings;
    // The game supplies its pricing rules after main towns are known.
    typedef void (*PriceDwelling)(const TRmgKind& kind, i32 value, const TCreatureType* row,
                                  const type_random_map_generator& generator, i32* prices);
    PriceDwelling m_priceDwelling;
    TRmgExtension() : m_priceDwelling(NULL) {}
    // A rule for AnyVariant holds for the kinds of a type without one of their own.
    std::map<TRmgKind, TRmgKindRule> m_rules;
    // Keep the totals for all kinds of a type even when the settings window
    // requests the unmodified list of treasures, without the rules above.
    struct TypeLimit {
        TAdventureObjectType m_objectType;
        i32 m_map;
        i32 m_zone;
        bool m_zonePerKind;
    };
    std::vector<TypeLimit> m_typeLimits;

    // Optional diagnostic for comparing the candidates of two generators.
    // The weight is the sum *before* admitting this definition. Index -1 is
    // the draw from the finished list.
    typedef void (*TreasureObserver)(i32 zone, i32 minimum, i32 maximum, i32 flags,
                                     i32 definition, i32 value, i32 weight);
    enum { FinishedList = -1 };
    static TreasureObserver s_observeTreasure;

    const TRmgKindRule* findRule(const TRmgKind& kind) const;
};
extern const TRmgExtension* g_rmgExtension;

// One treasure of the list that the generator draws from, for the window that changes them.
struct TRmgTreasure {
    TRmgKind m_kind;
    i32 m_subtype;
    i32 m_value;
    i32 m_weight;
    // The most objects of its type on a map and in a zone.
    i32 m_mapLimit;
    i32 m_zoneLimit;

    TRmgTreasure(const type_treasure_def& definition, i32 mapLimit, i32 zoneLimit)
        : m_kind(definition.get_kind()), m_subtype(definition.getSubtype()),
          m_value(definition.m_value), m_weight(definition.get_weight()),
          m_mapLimit(mapLimit), m_zoneLimit(zoneLimit) {}
};

// The random map generator: the template, the zones and their
// connections, the treasure tables and the player seating; make_map runs
// the stages (see rmg.cpp).
class type_random_map_generator : public t_abstract_random_generator {
    friend class type_map_generator;
    // era/tests/generation.h
    friend struct TRmgInspection;
    type_random_map_generator(const type_map_generator& request, type_progress_bar* progress);

public:
    // Not 0 for the colours of persons. On a mirrored map a bit for each seat
    // of the colour's pair: 1 the seat above, 2 the one below.
    u8 m_fixedHumanPlayers[kNumPlayers];
    // Put the fixed human players first, then fill the other slots.
    // Adding one to the template owner leaves a slot for neutral zones.
    //
    //     owner in template     -1   0   1   2  ...   7
    //     index in this table    0   1   2   3  ...   8
    //     value                 -1   <--- player numbers --->
    i32 m_playerIndexMap[kNumPlayers + 1];
    char m_opaque0f04[0x20];
    TTownType m_townChoices[kNumPlayers];
    // Object ids start at one. Each new object takes the next id.
    i32 m_nextObjectId;
    i32 m_humanPlayerCount;
    i32 m_humanTeamCount;
    i32 m_computerPlayerCount;
    i32 m_computerTeamCount;
    // Cycle through the available seer hut designs.
    i32 m_nextSeerHutPrototypeIndex;
    // The first colour that no border guard has yet.
    i32 m_nextKeyTentColor;
    i32 m_primaryTownZoneCount;
    i32 m_primaryTownZoneCountsByAlignment[kNumTownTypes];
    bool m_disabledHeroes[kNumHeroes];
    // The players' chosen starting heroes, which the HD edition never puts
    // in a prison (pick_hero).
    bool m_reservesStartingHeroes;
    bool m_reservedHeroes[kNumHeroes];
    // Each quest reserves its artifact so a second hut cannot ask for it.
    u8 m_usedQuestArtifacts[kNumArtifacts];
    // Stop offering seer huts once fewer than 20 eligible artifacts
    // remain.
    bool m_questArtifactPoolLow;
    const TRmgWaterContent m_waterContent;
    const TRmgMonsterStrength m_monsterStrength;
    std::string m_templateName;
    // The HD edition's choices from the request (type_map_generator).
    std::string m_templateFile;
    i32 m_roadType;
    std::string m_mapName;
    bool m_teamsByColour;
    u8 m_teamOfColour[kNumPlayers];
    bool m_addedZonesDrawTowns;
    bool m_hdPlusRules;
    // The objects kept off the map (ERmgLeftOutObjects).
    u32 m_leftOutObjects;
    // A mirrored map (rmg_mirror.h): half the players on one level, written
    // twice.
    bool m_mirrored;
    std::vector<TRmgMirrorPortal> m_mirrorPortals;
    TMirrorPortals m_mirrorColours;
    TMirrorPrisoners m_mirrorPrisoners;
    // With HD+'s rules, the seed the description hides.
    i32 m_hiddenSeed;
    std::vector<type_map_def*> m_templates;
    std::vector<type_map_zone*> m_zones;
    std::vector<type_treasure_def*> m_objectGenerators;
    // Which keymaster's tent colours are taken.
    std::vector<bool> m_disabledKeyTents;
    i32 m_objectCountByType[ADVENTURE_OBJECT_TRAIT_COUNT];
    // The same by kind, for the rules of the mods. See countKind.
    std::map<TRmgKind, i32> m_kindCounts;
    std::vector<std::map<TRmgKind, i32> > m_zoneKindCounts;
    std::vector<type_3d_point> m_roadTargets;
    std::vector<type_object*> m_monolithsOneWay;
    std::vector<type_object*> m_monolithsTwoWay;

    // The mods', NULL for the game's own maps. Their objects need the newest format.
    const TRmgExtension* extension() const
    {
        return m_mapVersion >= RMG_MAP_SHADOW_OF_DEATH ? g_rmgExtension : NULL;
    }
    void applyExtension();
    // What a map for SoD can have with these mods, in the order of the draw. Their rules must be
    // empty: they would change the values and leave treasures out.
    static void listTreasures(const TRmgExtension& mods, std::vector<TRmgTreasure>& treasures);
    void prepareKindCounts();
    void countKind(const TRmgKind& kind, i32 zoneIndex);
    bool isKindExhausted(const TRmgKind& kind, i32 zoneIndex) const;
    const TRmgExtension::SpellPool* spellPool() const;
    i32 spellLevel(SpellID spell) const;
    i32 get_castle_count() const { return m_primaryTownZoneCount; }
    inline i32 get_castle_count(TTownType town) const;
    inline i32 get_border_tent_index() const;
    inline i32 getNextObjectId();
    inline i32 get_seer_hut_index() const;
    inline bool isQuestArtifactPoolLow() const;
    inline void set_hero_available(THeroID hero);
    void loadTemplates();
protected:
    void place_mines();
public:
    void prepareZoneConnections();
    void markZoneBoundaryObstacles();
    void populateWaterZoneIslands(type_map_zone* zone);
    void createWaterZoneIsland(const TRmgZoneBounds& bounds, i32 level);
    void floodWaterZoneDistances(type_3d_point position, i32 zoneIndex);
    void buildZoneConnectionPaths();
protected:
    void place_extra_mines(type_map_zone* zone);
    bool place_mine(type_object* object, type_map_zone* zone,
        bool startingMine, i32 spacing);
public:
    bool tryPlaceMine(type_map_zone* zone, i32 resource,
        bool startingMine, i32 spacing);
protected:
    void place_first_town(type_map_zone* zone);
    bool place_first_town(type_map_zone* zone, TTownType town,
        i32 player, bool hasFort);
    void place_zones(const type_map_def& mapTemplate);
    void place_zone(type_map_zone* zone, i32 mapSize);
    void add_locations(const type_map_zone* center, type_map_zone* zone,
        std::vector<type_3d_point>& candidates);
public:
    void getInitialZoneBounds(i32& minimumY, i32& minimumX,
        i32& maximumY, i32& maximumX) const;
    void paintZoneTerrain();
    void calculateZoneBounds();
    void compute_center(type_map_zone* zone);
    void insetIslandZone(type_map_zone* zone);
    // Marks the inside of an island's coast as land.
    void fillIslandInterior(type_map_zone* zone);
protected:
    void mark_island_edge(type_2d_point from, type_2d_point to, i32 zoneIndex, i32 level, i32 roughness);
    void place_towns(type_map_zone* zone);
    bool place_town(type_map_zone* zone, TTownType town,
        i32 player, bool hasFort, i32 spacing);
    void fill_junction_zone(type_map_zone* zone);
public:
    void connectJunctionEntrance(type_2d_point from, type_2d_point to, type_map_zone* zone);
protected:
    void place_treasures(type_map_zone* zone);
public:
    type_object* createTreasureObject(type_map_zone* zone, i32 minimum, i32 maximum,
        i32* value, bool primary, bool allowLinkedPlacement,
        bool compact, type_3d_point position);
    i32 fillTreasureGroup(type_map_zone* zone, type_treasure_block* group,
        bool compact, i32 value);
    bool assembleTreasureGroup(type_map_zone* zone, type_treasure_block* group,
        bool compact, i32 minimum, i32 maximum);
protected:
    bool place_block(type_treasure_block& group, type_map_zone* zone, i32 spacing);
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
    THeroID pick_unreserved_hero();
    // The levels of the map file.
    i32 writtenLevels() const
    {
        return m_mirrored ? i32(MAP_LEVELS_WITH_UNDERGROUND) : m_map.get_levels();
    }
    // A player's number in the map file: on a mirrored map the surface has
    // the even ones.
    i32 writtenPlayer(i32 player) const
    {
        return m_mirrored && player >= 0 ? MIRROR_COPIES * player : player;
    }
    void nameMirrorPortals();
    void drawNamedPortals(i32 fromType, i32 toType, u32& state);
    void placeMirrorPortal(type_map_zone* zone, const type_zone_connection& connection);
    bool canPlaceZone(type_map_zone* zone);
    void create_zones(type_map_def* mapTemplate, i32 level);
protected:
    // Spreads a zone's distances to every template zone through the
    // connection graph.
    void update_zone_distances(type_map_zone* zone);
public:
    void fillZoneArea(type_map_zone* zone, type_edge* first);
    void joinExtraZones(i32 originalZones, type_triangle_map* diagram);
    i32 countPlacedZoneConnections(const type_map_zone* zone);
    void filterZonePositions(
        type_map_zone* zone, std::vector<type_3d_point>& candidates, i32 mapSize);
    void drawIrregularZoneBoundary(
        type_2d_point from, type_2d_point to, i32 zoneIndex, i32 level, i32 roughness);
protected:
    void mark_line(
        type_2d_point from, type_2d_point to, i32 zoneIndex, i32 level);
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
    bool createShipyardConnection(
        type_map_zone* source, type_zone_connection* connection);
    bool canPlaceShipyard(type_3d_point position);
    bool createSubterraneanGate(
        type_map_zone* source, type_zone_connection* connection);
    bool placeMonolithBorderGuard(type_3d_point position, type_map_zone* zone);
    void createMonolithConnection(
        type_map_zone* source,
        type_zone_connection* connection,
        i32 prototypeIndex);
    void connectZones();
    // Carves the branching paths, the open lanes between the obstacles: a
    // ragged seed line across each level whose midpoints send out side
    // branches (see rmg.cpp).
    void carveBranchingPaths();
    void repairWaterZoneBorders();
    // Follow the path back through its predecessors to open the crossing.
    void openConnectionPath(type_3d_point position, u8 narrow);
    void markBorderObjectArea(type_3d_point position, i32 color);
    i32 placeBorderGuard(
        type_3d_point position, i32 count, type_map_zone* zone);
protected:
    type_object* make_monster(i32 value, type_map_zone* zone);
    bool place_object(type_object* object, type_map_zone* zone);
    void make_monster(i32 value, type_3d_point position);
    i32 get_guard_value(type_map_zone* zone, i32 value);
public:
    type_object_type_link* selectObjectPrototype(
        i32 terrain, i32 objectType, i32 subtype);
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
    bool placeKeyTentGuard(type_object* object, i32 maxValue);
protected:
    // Removing an object clears the map and its counters. The caller still
    // owns it.
    void remove_object(type_object* object);
public:
    void remove_block(type_treasure_block* group);
    // Shared failure path of the key-tent and quest-artifact placements.
    void replaceObjectWithTreasure(type_object* object, i32 value);
protected:
    bool make_road(type_3d_point position, TRoadType roadType);
    // Draws a river bed from beside a water wheel to an outlet: a river
    // mouth on the coast or the map's edge, or a river drawn before.
    void routeRiverBedTowardExit(type_3d_point source);
    void mark_water_sources();
    void mark_river_sinks();
public:
    void markRiverCoastTarget(type_3d_point position, i32 direction);
    void createRiverToJoin(type_3d_point source);
    void createRivers();
protected:
    void write_header(TAbstractFile* outfile);
    std::string describe() const;
    std::string describe(const TRmgNames& names) const;
};

// The value of one creature reward per creature level (see rmg.cpp).
extern i32 g_rmgCreatureValueByLevel[kNumCreatureLevels];

#endif
