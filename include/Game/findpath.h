#ifndef HOMM3_FINDPATH_H
#define HOMM3_FINDPATH_H

#include <vector>
#include "platform.h"

#include "struct.h"
#include "armygrp.h"
#include "herospec.h"
#include "path.h"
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

// Allow a route to extend beyond the hero's remaining movement.
enum EPathMobilityLimit {
    PATH_UNLIMITED_MOBILITY = 59999
};

// A straight step on ground, before roads or spells.
const int BASE_TERRAIN_COST = 100;

// Dimension Door and Town Portal spend movement as well as mana.
#define TELEPORT_MOVE_COST 300
#define EXPERT_TELEPORT_MOVE_COST 200

// A restricted trigger cannot be crossed on its north edge.
//
//     7 0 1   0x83  leaving the source to the north
//     6 . 2
//     5 4 3   0x38  entering the destination from the north
#define MAP_STEPS_NORTH ((1 << MAP_DIRECTION_NORTHWEST) \
    | (1 << MAP_DIRECTION_NORTH) | (1 << MAP_DIRECTION_NORTHEAST))
#define MAP_STEPS_SOUTH ((1 << MAP_DIRECTION_SOUTHWEST) \
    | (1 << MAP_DIRECTION_SOUTH) | (1 << MAP_DIRECTION_SOUTHEAST))

// A tile can have two predecessors, depending on whether the hero
// can stop there. last_can_stop selects the predecessor's copy.
//
// The bit fields after the point share one word:
//
//    31     26 25     21 20     16 15  12 11 10  9 8     0
//   +---------+---------+---------+------+--+--+--+-------+
//   | flight  |   dy    |   dx    | dir  |ls|cs|st| modes |
//   +---------+---------+---------+------+--+--+--+-------+
//
// modes from bit 0: visited, trigger, in boat, magic forbidden,
// flying, water walking, town portal, dimension door, castle gate.
// st starts at the trigger under the hero, cs can stop here, ls is
// last_can_stop. dx and dy are signed; flight is the flight cost.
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
    // This route starts by using the monolith or gate under the hero.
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
    // A cross-map route can spend more than 65535 movement points.
    long cost;
    long adjusted_cost;
    unsigned short move_left;

    // Adventure and combat searches use different direction tables.
    EMapDirection get_map_direction() const
    {
        return EMapDirection(direction);
    }

    ECombatDirection get_combat_direction() const
    {
        return ECombatDirection(direction);
    }
};
#pragma pack(pop)

// Berserk's melee search may target either side.
const long COMBAT_PATH_ANY_SIDE = -1;

// Dimensions of one adventure map level.
extern int MAP_WIDTH;
extern int MAP_HEIGHT;

// Adventure searches distinguish stopping tiles from tiles in transit.
// Combat reuses the start of cellData, one entry per hex.
class searchArray {
public:
    enum { PATH_PLANES_PER_LEVEL = 2 };

    searchArray();
    ~searchArray();
    void Close();

    pathCell* get_hex(long x) const
    {
        if (cellData == NULL)
            return NULL;
        return &cellData[x];
    }

    // Each plane spans MAP_WIDTH * MAP_HEIGHT cells, x first.
    // The second plane lets the route cross a tile without stopping.
    //
    //    z = 0                  z = 1 (if present)
    //    [ stop ] [ transit ]   [ stop ] [ transit ]
    pathCell* get_cell(type_point point, bool flying) const
    {
        if (!cellData)
            return NULL;
        return cellData + point.x
            + MAP_WIDTH
                  * (point.y + MAP_HEIGHT * flying
                     + MAP_HEIGHT * PATH_PLANES_PER_LEVEL * point.z);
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

    void clear_path()
    {
        result.clear();
    }

    long get_path_steps() const
    {
        return result.size();
    }

    EMapDirection get_map_step(long i) const
    {
        return result[i]->get_map_direction();
    }

    ECombatDirection get_combat_step(long i) const
    {
        return result[i]->get_combat_direction();
    }

    const pathCell* get_step_cell(long i) const
    {
        return result[i];
    }
    long get_travel_time(const army* current_army, long hex) const;

    bool is_moat(short index) const;
    bool limit_was_reached() const;
    // The drawbridge spans one moat hex or two.
    void lower_door();
    // Outside placement, both searches default to the army's current speed.
    // FindCombatPath and SeedCombatPosition also accept COMBAT_PATH_ANY_SIDE.
    bool FindCombatPath(const army* current_army, long current_group,
                        long destination, bool in_placement_phase,
                        long limit, long base_speed = -1);
    void mark_teleport(const army* current_army, ECombatSide current_group);
    void SeedCombatPosition(const army* thisArmy, long current_group,
                            long limit, bool in_placement_phase,
                            long base_speed = -1);

    void set_danger_zones(long* danger_zone_map);
    void set_rectangle(tagRECT& rect);

private:
    void board_boat(const hero* current_hero, pathCell& cell);

    bool build_combat_path(const army* current_army, int start_hex,
                           int end_hex, int destination);
    bool check_enemy_armies(long hex, long cost, long current_group,
                            long destination);
    void check_town_portal(const hero* current_hero,
                           const pathCell& start_cell, long maxMobility);
    void Clear(long fly_level, long start_z, long stop_z);
    void enter_gate(const pathCell& cell, const NewmapCell* map_cell,
                    long limit);
    bool enter_hostile_trigger(const hero* current_hero,
                               pathCell& cell);
    void enter_lith(const hero* current_hero,
                    const std::vector<type_point>& list, long cell_type,
                    long excluded, pathCell& entry_point, long limit,
                    type_search_type search_type);
    void enterStartTrigger(const hero* currentHero,
                           const pathCell* startCell, long maxMobility,
                           type_search_type searchType);
    void enter_town(const hero* current_hero, long start_town,
                    const pathCell& path_cell, long limit,
                    type_search_type search_type);
    bool enter_trigger(const hero* current_hero, pathCell& cell,
                       long limit, type_search_type search_type);
    void Init();
    void mark_enemy(long hex, long cost);
    void PushCombatPoint(int index, ECombatDirection direction, int cost,
                         int flight_cost, int limit);
    void PushPoint(const pathCell& old_cell, pathCell& point, EMapDirection direction,
                   int move_cost, int limit, long barrier_value,
                   type_point monster, int isTrigger);
    void set_moat(const army* current_army);
    void TestPossibleDirections(const hero* current_hero, pathCell& source,
                                long turn_mobility, long maxMobility,
                                bool adjacent_monster,
                                type_point monster_location, TSkillMastery iPathfinding,
                                type_search_type search_type,
                                TTerrainType native_terrain);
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

    // Init starts with the whole map. The AI can restrict the search.
    tagRECT valid_rectangle;
    // The queue holds copies. The path and the list of visited stops
    // point to the records in cellData.
    std::vector<pathCell> queue;
    std::vector<pathCell*> result;
    std::vector<pathCell*> visited_points;
    // For this stack, each marked hex consumes the rest of the turn.
    bool* bIsMoatSlowed;
    // Borrowed from the AI, one value per map tile.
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

inline bool searchArray::is_moat(short index) const
{
    return bIsMoatSlowed[index];
}

inline bool searchArray::limit_was_reached() const
{
    return limit_reached;
}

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
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

inline long searchArray::get_danger_value(type_point point) const
{
    if (!danger_zones)
        return 0;
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

extern searchArray* gpSearchArray;

// One step on the map. The direction table uses signed x and y deltas.

struct tilePoint {
public:
    signed char m_x;
    signed char m_y;
    unsigned short : 4;
    unsigned short m_unknown : 12;
};

struct MapStepTable {
    tilePoint offsets[MAP_DIRECTION_COUNT];
    const tilePoint& operator[](EMapDirection direction) const
    {
        return offsets[direction];
    }
};

extern const MapStepTable normalDirTable;

// Charge for a guarding monster once per approach.
bool check_adjacent_monster(const hero* current_hero,
                            pathCell& entry_point,
                            type_search_type search_type);
int CalcTerrainCost(const NewmapCell* cell, EMapDirection dir, int points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad);
int MinimumTerrainCost(const NewmapCell* cell, int points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad);
int GetTerrainCost(hero* current_hero, type_point start, EMapDirection direction,
                   int move_left);

#endif
