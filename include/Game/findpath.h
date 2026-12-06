#ifndef HOMM3_FINDPATH_H
#define HOMM3_FINDPATH_H

#include <vector>
#include "platform.h"
#include "platform.h"

#include "struct.h"
#include "herospec.h"
#include "terrain_type.h"

class army;
class hero;
class NewmapCell;

enum type_search_type {
    const_normal_search = 0,
    const_AI_treasure_search,
    const_AI_allied_search,
    const_AI_enemy_search,
    const_AI_search,
    const_AI_alternate_search
};

// The AI search seeds the monster position with (255, 255, -1).
enum EPathMonsterCoordinate { NO_MONSTER_COORDINATE = 255 };

// A movement allowance no path exhausts: build_path's limit and
// SeedPosition's mobility when a route must not be cut short (the route
// shown for a hero, the AI's treasure scan, a walking hero's path in
// DoAdvCommand).
enum EPathMobilityLimit {
    PATH_UNLIMITED_MOBILITY = 59999
};

// The path grid record.

// The trigger flag lets AI movement process an event at the starting tile. The
// cell's own map point is its public type_point base, not a member.
#pragma pack(push, 1)
struct pathCell : public type_point {
public:
    unsigned int visited : 1;
    unsigned int bIsTrigger : 1;
    unsigned int in_boat : 1;
    unsigned int magic_forbidden : 1;
    unsigned int flying : 1;
    unsigned int water_walking : 1;
    unsigned int town_portal : 1;
    unsigned int dimension_door : 1;
    unsigned int castle_gate : 1;
    // PC-only starting-trigger flag.
    unsigned int m_startAtTrigger : 1;
    unsigned int can_stop : 1;
    unsigned int last_can_stop : 1;
    unsigned int direction : 4;
    int delta_x : 5;
    int delta_y : 5;
    unsigned int flight_cost : 6;
    type_point last_point;
    type_point monster;
    long barrier_value;
    long danger_value;
    unsigned short cost;
    unsigned short adjusted_cost;
    unsigned short move_left;

    // Its type_point base and members already make construction nontrivial.
};
#pragma pack(pop)

// The world's x- and y-extents. Every cell index in the engine is ((z *
// MAP_HEIGHT + y) * MAP_WIDTH + x); get_danger_cell below is the smallest
// reader, game::get_cell the nearest relative (it reads the map record's
// own square Size instead).
extern int MAP_WIDTH;
extern int MAP_HEIGHT;

class searchArray {
public:
    searchArray();
    ~searchArray();
    void Close();

    // Null-checks the pathCell array, then indexes it.
    pathCell* get_hex(long x) const
    {
        if (cellData == NULL)
            return NULL;
        return &cellData[x];
    }

    pathCell* get_cell(type_point point, bool flying) const
    {
        if (!cellData)
            return cellData;
        return &cellData[((point.z * 2 + flying) * MAP_HEIGHT + point.y)
                         * MAP_WIDTH + point.x];
    }
    long get_danger_value(type_point point) const;

    long get_visited_count() const;
    pathCell* get_visited_cell(long index);
    void SeedPosition(hero* current_hero, type_point start,
                      type_point target, int maxMobility,
                      bool is_boat,
                      type_search_type search_type,
                      int iCurTempMobility,
                      bool bSeedContinuation);
    int BuildPath(const hero* current_hero, long limit);

    // vector::clear.
    void clear_path()
    {
        result.clear();
    }

    long get_path_steps() const
    {
        return result.size();
    }

    // The route direction is a byte result read from the indexed pathCell,
    // distinct from get_step_cell's pointer.
    unsigned char get_step(long i) const
    {
        return result[i]->direction;
    }

    const pathCell* get_step_cell(long i) const
    {
        return result[i];
    }
    long get_travel_time(const army* current_army, long hex) const;

    bool is_moat(short index) const;
    bool limit_was_reached() const;
    // Clears the two drawbridge hexes in the moat map.
    void lower_door();
    bool FindCombatPath(const army* current_army, long current_group,
                                 long destination, bool in_placement_phase,
                                 long limit, long base_speed);
    // Rebuilds the teleport-reachable combat cells, then keeps enemy
    // occupied cells marked when they border that reachable set.
    void mark_teleport(const army* current_army, long current_group);
    void SeedCombatPosition(const army* thisArmy, long current_group,
                            long limit, bool in_placement_phase,
                            long base_speed);

    void set_danger_zones(long* danger_zone_map);
    void set_rectangle(tagRECT& rect);

private:
    void board_boat(const hero* current_hero, pathCell& cell);

    bool build_combat_path(const army* current_army, int start_hex,
                         int end_hex, int destination);
    // ValidHex belongs to the ordinary helper.
    bool check_enemy_armies(long hex, long cost, long current_group,
                          long destination);
    void check_town_portal(const hero* current_hero,
                           const pathCell& start_cell, long maxMobility);
    bool valid_move_adjacent(const army* current_army, int hex);
    bool valid_move_adjacent(const army* current_army, const army& enemy);
    unsigned int maxQueueCount;
    bool pay_transition_costs;
    long this_turns_movement;
    long land_movement;
    long sea_movement;
    bool can_summon_boat;
    bool can_cast_teleport;
    bool can_cast_flight;
    bool can_cast_water_walk;
    TSkillMastery water_walk_level;
    TSkillMastery flight_level;
    bool limit_reached;
    pathCell* cellData;

    // Init fills the bounds; the constructor leaves them uninitialized.
    tagRECT valid_rectangle;
    void enterStartTrigger(const hero* currentHero,
                           const pathCell* startCell, long maxMobility,
                           type_search_type searchType);
    // Empties the three vectors, then zeroes the cellData rows inside
    // the valid rectangle for every (z, fly-plane) combination.
    void Clear(long fly_level, long start_z, long stop_z);
    void enter_gate(const pathCell& cell, const NewmapCell* map_cell,
                    long limit);
    bool enter_hostile_trigger(const hero* current_hero,
                                     pathCell& cell);
    void enter_lith(const hero* current_hero,
                    const std::vector<type_point>& list, long cell_type,
                    long excluded, pathCell& entry_point, long limit,
                    type_search_type search_type);
    void enter_town(const hero* current_hero, long start_town,
                    const pathCell& path_cell, long limit,
                    type_search_type search_type);
    bool enter_trigger(const hero* current_hero, pathCell& cell,
                       long limit, type_search_type search_type);
    // Init frees whatever Close would have freed and then re-allocates
    // both maps; SeedCombatPosition calls it whenever cellData is still
    // null.
    void Init();
    void mark_enemy(long hex, long cost);
    void PushCombatPoint(int index, int direction, int cost,
                         int flight_cost, int limit);
    void PushPoint(const pathCell& old_cell, pathCell& point, int direction,
                   int move_cost, int limit, long barrier_value,
                   type_point monster, int isTrigger);
    // Rebuilds bIsMoatSlowed for one acting stack.
    void set_moat(const army* current_army);
    void TestPossibleDirections(const hero* current_hero, pathCell& source,
                                long turn_mobility, long maxMobility,
                                bool adjacent_monster,
                                type_point monster_location, TSkillMastery iPathfinding,
                                type_search_type search_type,
                                TTerrainType native_terrain);
    // - a 30-byte stride on _Last, which only a by-value pathCell gives.
    std::vector<pathCell> queue;
    std::vector<pathCell*> result;
    std::vector<pathCell*> visited_points;
    // One byte per combat hex, indexed by a SIGN-EXTENDED hex - a map,
    // as the dtor's `delete` already implied.
    bool* bIsMoatSlowed;
    long* danger_zones;
};

inline long searchArray::get_visited_count() const
{
    return visited_points.size();
}

inline pathCell* searchArray::get_visited_cell(long index)
{
    return visited_points[index];
}

// FindCombatPath does the neighbour's `+/- 1` on the short parameter in 16-bit arithmetic. Its
// raw-byte return and the 0/1 setters identify a bool map.
inline bool searchArray::is_moat(short index) const
{
    return bIsMoatSlowed[index];
}

inline bool searchArray::limit_was_reached() const
{
    return limit_reached;
}

// MoveHero brackets its move_hero call with this setter.
inline void searchArray::set_danger_zones(long* danger_zone_map)
{
    danger_zones = danger_zone_map;
}

inline void searchArray::set_rectangle(tagRECT& rect)
{
    valid_rectangle = rect;
}

inline long& get_danger_cell(long* danger_zones, type_point point)
{
    return danger_zones[(point.z * MAP_HEIGHT + point.y) * MAP_WIDTH + point.x];
}

inline long searchArray::get_danger_value(type_point point) const
{
    if (!danger_zones)
        return 0;
    return get_danger_cell(danger_zones, point);
}

extern searchArray* gpSearchArray;

// The eight-direction step table, four bytes a row: (dx, dy, 0x10, 0) for
// N, NE, E, SE, S, SW, W, NW in that order. The two legacy stride-four
// aliases are now expressed as fields of this aggregate.
struct tilePoint {
public:
    signed char m_x;
    signed char m_y;
    short m_frameOffset;
};

// Indexed by EMapDirection (struct.h).
extern tilePoint normalDirTable[MAP_DIRECTION_COUNT];

bool check_adjacent_monster(const hero* current_hero,
                            pathCell& entry_point,
                            type_search_type search_type);
int CalcTerrainCost(const NewmapCell* cell, int dir, int points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad);
int MinimumTerrainCost(const NewmapCell* cell, int points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad);
int GetTerrainCost(hero* current_hero, type_point start, int direction,
                   int move_left);

#endif
