#ifndef HOMM3_FINDPATH_H
#define HOMM3_FINDPATH_H

#include <vector>
#include "fixed_ints.h"
#include "platform.h"
#include "Platform/Rect.h"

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
const i32 BASE_TERRAIN_COST = 100;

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
    u32 visited : 1;
    u32 bIsTrigger : 1;
    u32 in_boat : 1;
    u32 magic_forbidden : 1;
    u32 flying : 1;
    u32 water_walking : 1;
    u32 town_portal : 1;
    u32 dimension_door : 1;
    u32 castle_gate : 1;
    // This route starts by using the monolith or gate under the hero.
    u32 m_startAtTrigger : 1;
    u32 can_stop : 1;
    u32 last_can_stop : 1;
    u32 direction : 4;
    i32 delta_x : 5;
    i32 delta_y : 5;
    u32 flight_cost : 6;
    type_point last_point;
    type_point monster;
    i32 barrier_value;
    i32 danger_value;
    u16 cost;
    u16 adjusted_cost;
    u16 move_left;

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
const i32 COMBAT_PATH_ANY_SIDE = -1;

// Dimensions of one adventure map level.
extern i32 MAP_WIDTH;
extern i32 MAP_HEIGHT;

// Adventure searches distinguish stopping tiles from tiles in transit.
// Combat reuses the start of cellData, one entry per hex.
class searchArray {
public:
    enum { PATH_PLANES_PER_LEVEL = 2 };

    searchArray();
    ~searchArray();
    void Close();

    pathCell* get_hex(i32 x) const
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
    i32 get_danger_value(type_point point) const;

    i32 get_visited_count() const;
    pathCell* get_visited_cell(i32 index);
    void SeedPosition(hero* current_hero, type_point start,
                      type_point target, i32 maxMobility,
                      bool is_boat,
                      type_search_type search_type,
                      i32 iCurTempMobility,
                      bool bSeedContinuation);
    i32 BuildPath(const hero* current_hero, i32 limit);

    void clear_path()
    {
        result.clear();
    }

    i32 get_path_steps() const
    {
        return result.size();
    }

    EMapDirection get_map_step(i32 i) const
    {
        return result[i]->get_map_direction();
    }

    ECombatDirection get_combat_step(i32 i) const
    {
        return result[i]->get_combat_direction();
    }

    const pathCell* get_step_cell(i32 i) const
    {
        return result[i];
    }
    i32 get_travel_time(const army* current_army, i32 hex) const;

    bool is_moat(i16 index) const;
    bool limit_was_reached() const;
    // The drawbridge spans one moat hex or two.
    void lower_door();
    // Outside placement, both searches default to the army's current speed.
    // FindCombatPath and SeedCombatPosition also accept COMBAT_PATH_ANY_SIDE.
    bool FindCombatPath(const army* current_army, i32 current_group,
                        i32 destination, bool in_placement_phase,
                        i32 limit, i32 base_speed = -1);
    void mark_teleport(const army* current_army, ECombatSide current_group);
    void SeedCombatPosition(const army* thisArmy, i32 current_group,
                            i32 limit, bool in_placement_phase,
                            i32 base_speed = -1);

    void set_danger_zones(i32* danger_zone_map);
    void set_rectangle(tagRECT& rect);

private:
    void board_boat(const hero* current_hero, pathCell& cell);

    bool build_combat_path(const army* current_army, i32 start_hex,
                           i32 end_hex, i32 destination);
    bool check_enemy_armies(i32 hex, i32 cost, i32 current_group,
                            i32 destination);
    void check_town_portal(const hero* current_hero,
                           const pathCell& start_cell, i32 maxMobility);
    void Clear(i32 fly_level, i32 start_z, i32 stop_z);
    void enter_gate(const pathCell& cell, const NewmapCell* map_cell,
                    i32 limit);
    bool enter_hostile_trigger(const hero* current_hero,
                               pathCell& cell);
    void enter_lith(const hero* current_hero,
                    const std::vector<type_point>& list, i32 cell_type,
                    i32 colour, i32 excluded, pathCell& entry_point, i32 limit,
                    type_search_type search_type);
    void enterStartTrigger(const hero* currentHero,
                           const pathCell* startCell, i32 maxMobility,
                           type_search_type searchType);
    void enter_town(const hero* current_hero, i32 start_town,
                    const pathCell& path_cell, i32 limit,
                    type_search_type search_type);
    bool enter_trigger(const hero* current_hero, pathCell& cell,
                       i32 limit, type_search_type search_type);
    void Init();
    void mark_enemy(i32 hex, i32 cost);
    void PushCombatPoint(i32 index, ECombatDirection direction, i32 cost,
                         i32 flight_cost, i32 limit);
    void PushPoint(const pathCell& old_cell, pathCell& point, EMapDirection direction,
                   i32 move_cost, i32 limit, i32 barrier_value,
                   type_point monster, i32 isTrigger);
    void set_moat(const army* current_army);
    void TestPossibleDirections(const hero* current_hero, pathCell& source,
                                i32 turn_mobility, i32 maxMobility,
                                bool adjacent_monster,
                                type_point monster_location, TSkillMastery iPathfinding,
                                type_search_type search_type,
                                TTerrainType native_terrain);
    bool valid_move_adjacent(const army* current_army, i32 hex);
    bool valid_move_adjacent(const army* current_army, const army& enemy);

    u32 maxQueueCount;
    bool pay_transition_costs;
    i32 this_turns_movement;
    i32 land_movement;
    i32 sea_movement;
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
    i32* danger_zones;
};

inline i32 searchArray::get_visited_count() const
{
    return visited_points.size();
}

inline pathCell* searchArray::get_visited_cell(i32 index)
{
    return visited_points[index];
}

inline bool searchArray::is_moat(i16 index) const
{
    return bIsMoatSlowed[index];
}

inline bool searchArray::limit_was_reached() const
{
    return limit_reached;
}

inline void searchArray::set_danger_zones(i32* danger_zone_map)
{
    danger_zones = danger_zone_map;
}

inline void searchArray::set_rectangle(tagRECT& rect)
{
    valid_rectangle = rect;
}

inline i32& get_danger_cell(i32* danger_zones, type_point point)
{
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

inline i32 searchArray::get_danger_value(type_point point) const
{
    if (!danger_zones)
        return 0;
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

extern searchArray* gpSearchArray;

// One step on the map. The direction table uses signed x and y deltas.

struct tilePoint {
public:
    i8 m_x;
    i8 m_y;
    u16 : 4;
    u16 m_unknown : 12;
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
i32 CalcTerrainCost(const NewmapCell* cell, EMapDirection dir, i32 points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad, const hero* traveler = NULL);
i32 MinimumTerrainCost(const NewmapCell* cell, i32 points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad, const hero* traveler);
i32 GetTerrainCost(hero* current_hero, type_point start, EMapDirection direction,
                   i32 move_left);

#endif
