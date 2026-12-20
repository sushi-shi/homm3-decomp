#ifndef HOMM3_FINDPATH_H
#define HOMM3_FINDPATH_H

#include "va.h"

#include <vector>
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

// Allow a route to extend beyond the hero's remaining movement.
enum EPathMobilityLimit {
    PATH_UNLIMITED_MOBILITY = 59999
};

// A straight step on native ground, before roads or spells.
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
//
// Evidence: Windows packs the record into 30 bytes. Dreamcast type 0x267b is
// 32 bytes and lacks the starting-trigger bit. Windows uses bit 9,
// followed by can_stop and last_can_stop and the four direction bits.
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
    unsigned short cost;
    unsigned short adjusted_cost;
    unsigned short move_left;

    // Dreamcast 0xa115c marks the default constructor as generated.
};
#pragma pack(pop)
SIZE(pathCell, 30);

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

    VA(0x004b3b90, 0x20)  // caller/get_hex correlation
    DC_ADDRESS(0x027fe8, 0x16)
    DC_LOC(194, 3)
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
    VA(0x0042ecc0, 0x62)  // hd-crossbuild + exact body/callers x2
    DC_ADDRESS(0x020064, 0x84)
    DC_LOC(202, 7)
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

    DC_ADDRESS(0x0200e8, 0x20)
    DC_LOC(211, 3)
    void clear_path()
    {
        result.clear();
    }

    DC_ADDRESS(0x020108, 0x24)
    DC_LOC(216, 3)
    long get_path_steps() const
    {
        return result.size();
    }

    DC_ADDRESS(0x02012c, 0x38)
    DC_LOC(221, 3)
    unsigned char get_step(long i) const
    {
        return result[i]->direction;
    }

    DC_ADDRESS(0x028000, 0x18)
    DC_LOC(226, 2)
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
    bool FindCombatPath(const army* current_army, long current_group,
                        long destination, bool in_placement_phase,
                        long limit, long base_speed = -1);
    void mark_teleport(const army* current_army, long current_group);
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
    void PushCombatPoint(int index, int direction, int cost,
                         int flight_cost, int limit);
    void PushPoint(const pathCell& old_cell, pathCell& point, int direction,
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

DC_ADDRESS(0x037e4c, 0x18)
DC_LOC(231, 2)
inline long searchArray::get_visited_count() const
{
    return visited_points.size();
}

DC_ADDRESS(0x037e64, 0x18)
DC_LOC(236, 2)
inline pathCell* searchArray::get_visited_cell(long index)
{
    return visited_points[index];
}

DC_ADDRESS(0x028018, 0xa)
DC_LOC(242, 2)
inline bool searchArray::is_moat(short index) const
{
    return bIsMoatSlowed[index];
}

DC_ADDRESS(0x037e7c, 0x8)
DC_LOC(247, 2)
inline bool searchArray::limit_was_reached() const
{
    return limit_reached;
}

DC_ADDRESS(0x114be4, 0x6)
DC_LOC(252, 2)
inline void searchArray::set_danger_zones(long* danger_zone_map)
{
    danger_zones = danger_zone_map;
}

DC_ADDRESS(0x037e84, 0x12)
DC_LOC(257, 2)
inline void searchArray::set_rectangle(tagRECT& rect)
{
    valid_rectangle = rect;
}

DC_ADDRESS(0x037e98, 0x54)
DC_LOC(265, 2)
inline long& get_danger_cell(long* danger_zones, type_point point)
{
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

// SoD 0x45fc20 indexes the map directly here.
VA(0x0042ed30, 0x4E)
DC_ADDRESS(0x037eec, 0x64)
DC_LOC(270, 3)
inline long searchArray::get_danger_value(type_point point) const
{
    if (!danger_zones)
        return 0;
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

DATA(0x00699284) extern searchArray* gpSearchArray;

// One step on the map. The direction table uses signed x and y deltas.

// Evidence: Dreamcast names tilePoint and normalDirTable. Each row ends in 10 00
// on Windows (0x678150), Dreamcast and Android, and in 00 01 on PowerPC
// (Mac data+0x430c4). Four zero bits followed by a twelve-bit one give
// both orders. No reader establishes what the final field means, or
// whether anything occupies the first four bits.
struct tilePoint {
public:
    signed char m_x;
    signed char m_y;
    unsigned short : 4;
    unsigned short m_unknown : 12;
};
SIZE(tilePoint, 4);

// Indexed by EMapDirection (struct.h).
extern tilePoint normalDirTable[MAP_DIRECTION_COUNT];

// Charge for a guarding monster once per approach.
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

#endif  /* HOMM3_FINDPATH_H */
